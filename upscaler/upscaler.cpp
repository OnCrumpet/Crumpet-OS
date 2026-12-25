// Makes 1080p video sharper on a 4K screen: a KWin effect that draws a full-screen video through
// one of the filters that make-filters.py writes. docs/UPSCALER.md says how and why.
//
// It changes only how the window is drawn on the screen. It keeps no picture, and has nothing
// to do with the browser, the stream or its protection.
//
// Uses KWin's own classes, which change between versions: build it with the KWin it runs in.
// SPDX-License-Identifier: GPL-3.0-only
#include "pace.h"

#include "core/colorspace.h"
#include "core/graphicsbuffer.h"
#include "core/output.h"
#include "core/rendertarget.h"
#include "core/renderviewport.h"
#include "effect/effect.h"
#include "effect/effecthandler.h"
#include "effect/effectwindow.h"
#include "opengl/eglcontext.h"
#include "opengl/glframebuffer.h"
#include "opengl/glshader.h"
#include "opengl/glshadermanager.h"
#include "opengl/gltexture.h"
#include "scene/surfaceitem.h"
#include "scene/windowitem.h"
#include "wayland/subcompositor.h"
#include "wayland/surface.h"

#include <KConfigGroup>
#include <QDBusConnection>
#include <QElapsedTimer>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <array>
#include <epoxy/gl.h>

namespace KWin
{

struct Kind {
    GLenum stored, format, type;
};
static const QHash<QString, Kind> kinds{
    {QStringLiteral("r"), {GL_R16F, GL_RED, GL_HALF_FLOAT}},
    {QStringLiteral("rgb"), {GL_RGB10_A2, GL_RGBA, GL_UNSIGNED_INT_2_10_10_10_REV}},
    {QStringLiteral("rgba"), {GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT}},
    {QStringLiteral("rgba8"), {GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE}},
};

struct Step {
    QString name, kind;
    int wide = 1, high = 1;
    QStringList inputs;
    GLuint program = 0, framebuffer = 0, texture = 0;
};

class Upscaler : public Effect
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "io.github.oncrumpet.Upscaler")

public:
    Upscaler();
    ~Upscaler() override;
    // Without a clock on the chip, nothing would tell that a filter is too slow for it.
    static bool supported() { return effects->isOpenGLCompositing() && effects->openglContext() && effects->openglContext()->supportsTimerQueries(); }

    void reconfigure(ReconfigureFlags) override;
    bool isActive() const override { return m_window; }
    bool blocksDirectScanout() const override { return m_window; }
    bool drawWindow(const RenderTarget &target, const RenderViewport &viewport, EffectWindow *w, int mask, const Region &region, WindowPaintData &data) override;

public Q_SLOTS:
    // What it is doing, for the settings page and for whoever wants to know, as JSON.
    Q_SCRIPTABLE QString state() const;

private:
    void watch(EffectWindow *w);
    void changed(EffectWindow *w);
    void leave();
    const char *unwanted(EffectWindow *w) const;
    bool load(const std::string &filter, const QSize &screen);
    void unload();
    bool run(EffectWindow *w, double scale);
    void readClock();

    Pace m_pace;
    Choice m_choice;
    QElapsedTimer m_time;
    QStringList m_apps;
    bool m_split = false;
    int m_smallest = 3000;
    EffectWindow *m_watched = nullptr; // The one whose changes are counted.
    EffectWindow *m_window = nullptr; // The one being enlarged.
    ItemEffect m_hold; // Keeps KWin from giving the window straight to the screen.

    std::string m_filter, m_last;
    bool m_tooSlow = false;
    QString m_why; // Why the window in front is left alone, for state().
    QSize m_size;
    bool m_dirty = true, m_inside = false;
    QList<Step> m_steps;
    std::unique_ptr<GLTexture> m_screen, m_out;
    std::unique_ptr<GLFramebuffer> m_screenBuffer;
    std::shared_ptr<ColorDescription> m_colours = ColorDescription::sRGB;
    GLuint m_vertices = 0;

    // The chip is asked when it began and ended, and answers some pictures later. Waiting for the
    // answer would make it slower than it is.
    struct Clock {
        std::array<GLuint, 2> asked{};
        std::string filter;
        bool open = false;
    };
    std::array<Clock, 4> m_clocks;
};

static const QString place = QStringLiteral(FILTERS);

Upscaler::Upscaler()
{
    m_time.start();
    reconfigure(ReconfigureAll);
    connect(effects, &EffectsHandler::windowAdded, this, &Upscaler::watch);
    connect(effects, &EffectsHandler::windowDeleted, this, [this](EffectWindow *w) {
        if (w == m_watched) {
            leave();
        }
    });
    for (auto w : effects->stackingOrder()) {
        watch(w);
    }
    QDBusConnection::sessionBus().registerObject(QStringLiteral("/Upscaler"), this, QDBusConnection::ExportScriptableSlots);
}

Upscaler::~Upscaler()
{
    QDBusConnection::sessionBus().unregisterObject(QStringLiteral("/Upscaler"));
    if (effects->makeOpenGLContextCurrent()) {
        unload();
        for (auto &c : m_clocks) {
            glDeleteQueries(2, c.asked.data());
        }
        glDeleteVertexArrays(1, &m_vertices);
    }
}

void Upscaler::reconfigure(ReconfigureFlags)
{
    const KConfigGroup group = effects->config()->group(QStringLiteral("Effect-crumpet_upscaler"));
    // Programs that show video made by others, and are not games. A video player such as mpv
    // enlarges by itself, and better than the plain way that this takes back.
    m_apps = group.readEntry("Apps", QStringList{QStringLiteral("io.github.oncrumpet.browser"), QStringLiteral("crumpet-browser"),
                                                 QStringLiteral("firefox"), QStringLiteral("chromium"), QStringLiteral("google-chrome")});
    // Below this there is nothing to win: 1080p fits as it is.
    m_smallest = group.readEntry("SmallestScreen", 3000);
    m_split = group.readEntry("SideBySide", false);
    std::vector<std::string> filters;
    for (const auto &f : group.readEntry("Filters", QStringList{QStringLiteral("fsrcnnx"), QStringLiteral("anime4k"), QStringLiteral("lanczos")})) {
        filters.push_back(f.toStdString());
    }
    m_choice = Choice(std::move(filters), group.readEntry("Share", 60) / 100.);
    m_dirty = true;
    m_tooSlow = false;
    m_last.clear();
    m_filter.clear(); // Loads it again too: it may be one that could not be drawn before.
    effects->addRepaintFull();
}

QString Upscaler::state() const
{
    const auto cost = m_choice.cost(m_last);
    return QString::fromUtf8(QJsonDocument(QJsonObject{
        {QStringLiteral("enlarging"), m_window && !m_filter.empty() && !m_tooSlow && !m_choice.broken()},
        {QStringLiteral("video"), m_window != nullptr},
        {QStringLiteral("filter"), QString::fromStdString(m_last)},
        {QStringLiteral("milliseconds"), cost ? QJsonValue(*cost) : QJsonValue()},
        {QStringLiteral("pictureEvery"), m_pace.gap()},
        {QStringLiteral("tooSlow"), m_tooSlow && !m_choice.broken()},
        {QStringLiteral("broken"), m_choice.broken()},
        {QStringLiteral("changesInASecond"), m_pace.count()},
        {QStringLiteral("leftAloneBecause"), m_why},
    }).toJson(QJsonDocument::Compact));
}

void Upscaler::watch(EffectWindow *w)
{
    connect(w, &EffectWindow::windowDamaged, this, &Upscaler::changed);
    connect(w, &EffectWindow::windowFullScreenChanged, this, [this](EffectWindow *w) {
        if (w == m_watched && !w->isFullScreen()) {
            leave();
        }
    });
}

static bool highRange(const std::shared_ptr<ColorDescription> &c)
{
    const auto type = c->transferFunction().type;
    return type == TransferFunction::PerceptualQuantizer || type == TransferFunction::HLG || type == TransferFunction::linear;
}

static void each(SurfaceInterface *s, const std::function<void(SurfaceInterface *)> &tell)
{
    tell(s);
    for (const auto &children : {s->below(), s->above()}) {
        for (auto child : children) {
            each(child->surface(), tell);
        }
    }
}

// Why this window is to be left alone, or nothing.
const char *Upscaler::unwanted(EffectWindow *w) const
{
    if (!w->surface() || w->isDeleted() || w != effects->activeWindow()) {
        return "it is not the window in use";
    }
    if (!w->isFullScreen()) {
        return "it does not fill the screen";
    }
    if (!w->screen() || w->screen()->pixelSize().width() < m_smallest) {
        return "the screen is too small";
    }
    const auto names = w->windowClass().split(QLatin1Char(' '));
    if (std::ranges::none_of(names, [this](const QString &n) { return m_apps.contains(n, Qt::CaseInsensitive); })) {
        return "the app is not on the list";
    }
    const char *why = nullptr;
    each(w->surface(), [&why](SurfaceInterface *s) {
        if (s->contentType() == ContentType::Game) {
            why = "it is a game";
        } else if (s->colorDescription() && highRange(s->colorDescription())) {
            why = "it is HDR"; // The networks have only learned ordinary pictures.
        }
    });
    return why;
}

void Upscaler::changed(EffectWindow *w)
{
    const char *why = unwanted(w);
    if (w == effects->activeWindow()) {
        m_why = why ? QStringLiteral("%1: %2").arg(w->windowClass(), QLatin1String(why)) : QString();
    }
    if (why) {
        if (w == m_watched) {
            leave();
        }
        return;
    }
    if (w != m_watched) {
        leave();
        m_watched = w;
    }
    double share = 0;
    each(w->surface(), [&share, w](SurfaceInterface *s) {
        const Rect box = s->bufferDamage().boundingRect();
        const QSizeF buffer = s->buffer() ? s->buffer()->size() : QSize();
        if (!buffer.isEmpty()) {
            const double part = double(box.width()) * box.height() / (buffer.width() * buffer.height());
            share = std::max(share, part * s->size().width() * s->size().height() / (w->width() * w->height()));
        }
    });
    m_pace.changed(m_time.elapsed(), share);
    if (!m_pace.playing()) {
        if (m_window) {
            m_window = nullptr;
            m_hold = ItemEffect();
            w->addRepaintFull();
        }
        return;
    }
    // One video after the other can play in the same window, which then never stops being one.
    if (m_pace.paused() || !m_window) {
        m_choice.anotherVideo(m_time.elapsed());
    }
    if (!m_window) {
        m_window = w;
        m_hold = ItemEffect(w->windowItem());
    }
    m_dirty = true;
    w->addRepaintFull(); // A changed pixel changes its neighbours too.
}

void Upscaler::leave()
{
    if (m_watched && !m_watched->isDeleted()) {
        m_watched->addRepaintFull();
    }
    m_hold = ItemEffect();
    m_watched = m_window = nullptr;
    m_pace.forget();
    if (!m_steps.isEmpty() && effects->makeOpenGLContextCurrent()) {
        unload(); // Some hundred megabytes that a game may want.
    }
}

static GLuint compile(const QByteArray &fragment)
{
    static const QByteArray vertex = "#version 300 es\nout vec2 P;void main(){vec2 v=vec2((gl_VertexID<<1)&2,gl_VertexID&2);P=v;gl_Position=vec4(v*2.-1.,0,1);}";
    const GLuint program = glCreateProgram();
    for (const auto &[kind, source] : {std::pair(GL_VERTEX_SHADER, vertex.constData()), std::pair(GL_FRAGMENT_SHADER, fragment.constData())}) {
        const GLuint shader = glCreateShader(kind);
        glShaderSource(shader, 1, &source, nullptr);
        glCompileShader(shader);
        glAttachShader(program, shader);
        glDeleteShader(shader);
    }
    glLinkProgram(program);
    GLint ok = 0;
    glGetProgramiv(program, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[1000] = {};
        glGetProgramInfoLog(program, sizeof log, nullptr, log);
        qWarning("upscaler: a filter does not work on this graphics chip: %s", log);
        glDeleteProgram(program);
        return 0;
    }
    return program;
}

void Upscaler::unload()
{
    QSet<GLuint> textures;
    for (const auto &s : std::as_const(m_steps)) {
        glDeleteProgram(s.program);
        glDeleteFramebuffers(1, &s.framebuffer);
        textures << s.texture;
    }
    for (const GLuint t : std::as_const(textures)) {
        glDeleteTextures(1, &t);
    }
    m_steps.clear();
    m_out.reset();
    m_screenBuffer.reset();
    m_screen.reset();
    m_filter.clear();
    m_size = QSize();
}

bool Upscaler::load(const std::string &filter, const QSize &screen)
{
    unload();
    const QString folder = place + QLatin1Char('/') + QString::fromStdString(filter) + QLatin1Char('/');
    QFile list(folder + QStringLiteral("steps"));
    if (!list.open(QIODevice::ReadOnly)) {
        qWarning("upscaler: there is no filter %s", filter.c_str());
        return false;
    }
    const auto lines = QString::fromUtf8(list.readAll()).split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    for (int i = 0; i < lines.size(); ++i) {
        const auto words = lines[i].split(QLatin1Char(' '));
        QFile program(folder + QStringLiteral("%1.frag").arg(i, 2, 10, QLatin1Char('0')));
        if (words.size() < 5 || !kinds.contains(words[3]) || !program.open(QIODevice::ReadOnly)) {
            return false;
        }
        m_steps << Step{.name = words[0], .kind = words[3], .wide = words[1].toInt(), .high = words[2].toInt(), .inputs = words.mid(4)};
        if (!(m_steps.last().program = compile(program.readAll()))) {
            return false;
        }
    }

    m_screen = GLTexture::allocate(GL_RGBA8, screen);
    if (!m_screen) {
        return false;
    }
    m_screen->setFilter(GL_LINEAR);
    m_screen->setWrapMode(GL_CLAMP_TO_EDGE);
    m_screen->bind(); // Only this applies the two above.
    m_screen->unbind();
    m_screenBuffer = std::make_unique<GLFramebuffer>(m_screen.get());

    // A picture in between is needed until the last step that looks at it. After that another step
    // of the same size draws over it, which saves more than half of the memory.
    const QSize video = screen / 2;
    QHash<QString, QList<GLuint>> spare;
    const auto shelf = [](const Step &s) { return QStringLiteral("%1x%2 %3").arg(s.wide).arg(s.high).arg(s.kind); };
    const auto lastLook = [this](int made) {
        int last = made;
        for (int i = made + 1; i < m_steps.size(); ++i) {
            if (m_steps[i].inputs.contains(m_steps[made].name)) {
                last = i;
            }
            if (m_steps[i].name == m_steps[made].name) {
                break;
            }
        }
        return last;
    };
    for (int i = 0; i < m_steps.size(); ++i) {
        Step &s = m_steps[i];
        if (auto &same = spare[shelf(s)]; !same.isEmpty()) {
            s.texture = same.takeLast();
        } else {
            const Kind kind = kinds[s.kind];
            glGenTextures(1, &s.texture);
            glBindTexture(GL_TEXTURE_2D, s.texture);
            glTexImage2D(GL_TEXTURE_2D, 0, kind.stored, video.width() * s.wide, video.height() * s.high, 0, kind.format, kind.type, nullptr);
            for (const auto &[what, value] : {std::pair(GL_TEXTURE_MIN_FILTER, GL_LINEAR), std::pair(GL_TEXTURE_MAG_FILTER, GL_LINEAR),
                                              std::pair(GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE), std::pair(GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE)}) {
                glTexParameteri(GL_TEXTURE_2D, what, value);
            }
        }
        glGenFramebuffers(1, &s.framebuffer);
        glBindFramebuffer(GL_FRAMEBUFFER, s.framebuffer);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, s.texture, 0);
        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
            qWarning("upscaler: this graphics chip cannot draw %s", qPrintable(s.name));
            return false;
        }
        for (int j = 0; j < i; ++j) {
            if (lastLook(j) == i) {
                spare[shelf(m_steps[j])] << m_steps[j].texture;
            }
        }
    }
    glBindTexture(GL_TEXTURE_2D, 0);
    m_out = GLTexture::createNonOwningWrapper(m_steps.last().texture, GL_RGBA8, video * 2);
    m_filter = filter;
    m_size = screen;
    return true;
}

void Upscaler::readClock()
{
    for (auto &c : m_clocks) {
        GLuint ready = 0; // Not GLint: Nvidia's OpenGL ES never answers glGetQueryObjectiv.
        if (c.open) {
            glGetQueryObjectuiv(c.asked[1], GL_QUERY_RESULT_AVAILABLE, &ready);
        }
        if (ready) {
            GLuint64 from = 0, to = 0;
            glGetQueryObjectui64v(c.asked[0], GL_QUERY_RESULT, &from);
            glGetQueryObjectui64v(c.asked[1], GL_QUERY_RESULT, &to);
            c.open = false;
            m_choice.took(c.filter, (to - from) / 1e6, m_time.elapsed());
        }
    }
}

// Draws the window as it would have been, and runs the filter on that.
bool Upscaler::run(EffectWindow *w, double scale)
{
    m_colours = w->surface() && w->surface()->colorDescription() ? w->surface()->colorDescription() : ColorDescription::sRGB;
    const RenderTarget target(m_screenBuffer.get(), m_colours);
    const RenderViewport viewport(w->frameGeometry(), scale, target, QPoint());
    GLFramebuffer::pushFramebuffer(m_screenBuffer.get());
    glClearColor(0, 0, 0, 1);
    glClear(GL_COLOR_BUFFER_BIT);
    WindowPaintData plain;
    m_inside = true;
    const bool drawn = effects->drawWindow(target, viewport, w, PAINT_WINDOW_TRANSFORMED | PAINT_WINDOW_TRANSLUCENT, Region::infinite(), plain);
    m_inside = false;
    if (drawn) {
        // KWin expects to find everything as it left it.
        GLint program, vertices, unit;
        glGetIntegerv(GL_CURRENT_PROGRAM, &program);
        glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &vertices);
        glGetIntegerv(GL_ACTIVE_TEXTURE, &unit);
        const bool scissor = glIsEnabled(GL_SCISSOR_TEST), blend = glIsEnabled(GL_BLEND);
        glDisable(GL_SCISSOR_TEST);
        glDisable(GL_BLEND);
        if (!m_vertices) {
            glGenVertexArrays(1, &m_vertices);
        }
        glBindVertexArray(m_vertices);

        const auto clock = std::ranges::find(m_clocks, false, &Clock::open);
        if (clock != m_clocks.end()) {
            if (!clock->asked[0]) {
                glGenQueries(2, clock->asked.data());
            }
            clock->filter = m_filter;
            glQueryCounter(clock->asked[0], GL_TIMESTAMP);
        } else {
            m_choice.unanswered();
        }
        QHash<QString, GLuint> pictures{{QStringLiteral("SCREEN"), m_screen->texture()}};
        int most = 0;
        for (const auto &s : std::as_const(m_steps)) {
            glBindFramebuffer(GL_FRAMEBUFFER, s.framebuffer);
            glViewport(0, 0, m_size.width() / 2 * s.wide, m_size.height() / 2 * s.high);
            glUseProgram(s.program);
            for (int i = 0; i < s.inputs.size(); ++i) {
                glActiveTexture(GL_TEXTURE0 + i);
                glBindTexture(GL_TEXTURE_2D, pictures.value(s.inputs[i]));
                glUniform1i(glGetUniformLocation(s.program, qPrintable(QStringLiteral("T%1").arg(i))), i);
            }
            glUniform1i(glGetUniformLocation(s.program, "split"), m_split);
            glDrawArrays(GL_TRIANGLES, 0, 3);
            pictures[s.name] = s.texture;
            most = std::max<int>(most, s.inputs.size());
        }
        if (clock != m_clocks.end()) {
            glQueryCounter(clock->asked[1], GL_TIMESTAMP);
            clock->open = true;
        }

        while (most-- > 0) {
            glActiveTexture(GL_TEXTURE0 + most);
            glBindTexture(GL_TEXTURE_2D, 0);
        }
        glBindVertexArray(vertices);
        glUseProgram(program);
        glActiveTexture(unit);
        if (scissor) {
            glEnable(GL_SCISSOR_TEST);
        }
        if (blend) {
            glEnable(GL_BLEND);
        }
    }
    GLFramebuffer::popFramebuffer();
    return drawn;
}

bool Upscaler::drawWindow(const RenderTarget &target, const RenderViewport &viewport, EffectWindow *w, int mask, const Region &region, WindowPaintData &data)
{
    // Moved, shrunk or see-through, as in the overview or while it closes: that is not watching.
    const bool still = !(mask & (PAINT_SCREEN_TRANSFORMED | PAINT_WINDOW_TRANSFORMED)) && data.opacity() == 1 && data.brightness() == 1 && data.saturation() == 1;
    if (w != m_window || m_inside || !still) {
        return effects->drawWindow(target, viewport, w, mask, region, data);
    }
    const double scale = w->screen()->scale();
    // An odd line at the edge has no partner to make it from.
    const QSize screen = (w->frameGeometry().size() * scale).toSize();
    readClock();
    std::string filter = m_choice.pick(m_pace.gap());
    if (screen.width() % 2 || screen.height() % 2) {
        return effects->drawWindow(target, viewport, w, mask, region, data);
    }
    if (!filter.empty() && (filter != m_filter || screen != m_size)) {
        GLint before;
        glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &before);
        while (!filter.empty() && !load(filter, screen)) {
            unload();
            m_choice.cannot(filter, m_time.elapsed());
            filter = m_choice.pick(m_pace.gap());
        }
        glBindFramebuffer(GL_FRAMEBUFFER, before);
        if (!filter.empty()) {
            m_last = filter;
        }
        m_dirty = true;
    }
    m_tooSlow = filter.empty();
    if (m_tooSlow) {
        return effects->drawWindow(target, viewport, w, mask, region, data);
    }
    if (m_dirty) {
        if (!run(w, scale)) {
            return false;
        }
        m_dirty = false;
    }

    ShaderBinder binder(ShaderTrait::MapTexture | ShaderTrait::TransformColorspace);
    QMatrix4x4 matrix = viewport.projectionMatrix();
    const auto at = w->frameGeometry().topLeft() * viewport.scale();
    matrix.translate(std::round(at.x()), std::round(at.y()));
    binder.shader()->setUniform(GLShader::Mat4Uniform::ModelViewProjectionMatrix, matrix);
    binder.shader()->setColorspaceUniforms(m_colours, target.colorDescription(), RenderingIntent::Perceptual);
    // Only where KWin asked: what lies above the window is not drawn again elsewhere.
    const bool part = region != Region::infinite();
    if (part) {
        glEnable(GL_SCISSOR_TEST);
    }
    m_out->bind();
    m_out->render(part ? viewport.transform().map(region, target.transformedSize()) : region, w->frameGeometry().size() * viewport.scale(), part);
    m_out->unbind();
    if (part) {
        glDisable(GL_SCISSOR_TEST);
    }
    return true;
}

KWIN_EFFECT_FACTORY_SUPPORTED_ENABLED(Upscaler, "upscaler.json", return Upscaler::supported();, return false;)

}

#include "upscaler.moc"
