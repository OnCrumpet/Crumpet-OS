#include "keyboard.h"
#include <QDir>
#include <QFile>
#include <QLocale>
#include <QMouseEvent>
#include <QScreen>
#include <QStandardPaths>
#include <QTouchEvent>
#include <xkbcommon/xkbcommon-keysyms.h>

using namespace Qt::StringLiterals;

Keyboard::Keyboard(const QString &ours, InputMethod *method)
    : m_ours(ours)
    , m_theirs(QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + u"/crumpet-phone/keyboard"_s)
    , m_method(method)
    , m_settings(QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + u"/crumpet-phone/keyboard.conf"_s, QSettings::IniFormat)
{
    m_clock.start();
    m_tick.setInterval(15);
    connect(&m_tick, &QTimer::timeout, this, [this] { m_board.tick(m_clock.elapsed()); after(); });
    // From one field to the next, or one app to the next, the keyboard stays where it is.
    m_gone.setSingleShot(true);
    m_gone.setInterval(80);
    connect(&m_gone, &QTimer::timeout, this, [this] { setShown(false); });
    connect(method, &InputMethod::fieldChanged, this, &Keyboard::fieldChanged);

    // The one of the phone's language, where there is one, and English beside it.
    QStringList usual{QLocale::languageToCode(QLocale::system().language()), u"en"_s};
    usual.removeDuplicates();
    QList<Layout> layouts;
    for (const QString &name : m_settings.value("languages", usual).toStringList())
        if (const Layout layout = read(name.trimmed()); !layout.isEmpty())
            layouts << layout;
    if (layouts.isEmpty())
        layouts << read(u"en"_s);
    m_board.setLayouts(layouts, read(u"signs"_s));
    m_board.setLanguage(m_settings.value("language").toString());
    m_board.setEmoji(emojiList(), m_settings.value("emoji").toStringList());
}

Emoji Keyboard::emojiList() const
{
    for (const QString &name : {m_theirs + u"/emoji-test.txt"_s, u"/usr/share/unicode/emoji/emoji-test.txt"_s})
        if (QFile file(name); file.open(QIODevice::ReadOnly))
            if (const Emoji emoji = Emoji::read(QString::fromUtf8(file.readAll())); !emoji.isEmpty())
                return emoji;
    qWarning("There is no list of emoji, so there is no key for them");
    return {};
}

Layout Keyboard::read(const QString &name) const
{
    // The person's own one first. One that does not work must not leave them without a keyboard.
    for (const QString &folder : {m_theirs, m_ours}) {
        QFile file(folder + u"/layouts/"_s + name + u".keys"_s);
        if (name.contains(u'/') || !file.open(QIODevice::ReadOnly))
            continue;
        QString wrong;
        const Layout layout = Layout::read(name, QString::fromUtf8(file.readAll()), &wrong);
        if (!layout.isEmpty())
            return layout;
        qWarning().noquote() << file.fileName() << "was left out:" << wrong;
    }
    return {};
}

void Keyboard::setWindow(QQuickWindow *window)
{
    m_window = window;
    window->installEventFilter(this);
    connect(window, &QWindow::screenChanged, this, &Keyboard::size);
    const auto follow = [this](QScreen *screen) { connect(screen, &QScreen::geometryChanged, this, &Keyboard::size, Qt::UniqueConnection); };
    follow(window->screen());
    connect(window, &QWindow::screenChanged, this, follow);
    size();
}

void Keyboard::size()
{
    const QSize screen = m_window->screen()->size();
    // A sideways phone is low, so its keys are as low as a finger still hits them. A wide screen
    // does not make wider keys than a hand can reach.
    const double row = qBound(screen.width() > screen.height() ? 44.0 : 50.0, qRound(screen.height() * 0.07) * 1.0, 60.0);
    m_board.setSize(screen.width(), qMin(screen.width() - 6, 640), head() + 4, row);
    after();
}

void Keyboard::fieldChanged()
{
    TextField *field = m_method->field();
    if (!field) {
        m_board.cancel();
        m_gone.start();
        after();
        return;
    }
    m_gone.stop();
    m_begins = true;
    connect(field, &TextField::wants, this, [this](uint hint, uint purpose) {
        const Wants wants = Wants::from(hint, purpose);
        if (std::exchange(m_begins, false))
            m_board.begin(wants);
        else
            m_board.setWants(wants);
        after();
    });
    connect(field, &TextField::around, this, [this](const QString &before, const QString &rest) {
        m_board.setAround(before, rest, m_clock.elapsed());
        after();
    });
    connect(field, &TextField::told, this, [this] {
        // An app that asks for the keyboard after it was put away only sends all of it again.
        if (m_clock.elapsed() - m_hidden > 500)
            setShown(true);
    });
    setShown(true);
}

void Keyboard::setShown(bool shown)
{
    if (!m_window || m_window->isVisible() == shown)
        return;
    m_window->setVisible(shown);
}

void Keyboard::after()
{
    TextField *field = m_method->field();
    for (const Act &act : m_board.take()) {
        if (act.what == Act::Hide) {
            m_hidden = m_clock.elapsed();
            setShown(false);
        }
        if (!field)
            continue;
        switch (act.what) {
        case Act::Type: field->type(act.text); break;
        case Act::Swap: field->swap(act.text); break;
        case Act::Delete: field->press(XKB_KEY_BackSpace); break;
        case Act::Enter: field->press(XKB_KEY_Return); break;
        case Act::Left: field->press(XKB_KEY_Left); break;
        case Act::Right: field->press(XKB_KEY_Right); break;
        case Act::Hide: break;
        }
    }
    if (m_board.recentEmoji() != m_settings.value("emoji").toStringList())
        m_settings.setValue("emoji", m_board.recentEmoji());
    if (m_board.busy() != m_tick.isActive())
        m_board.busy() ? m_tick.start() : m_tick.stop();
    if (m_board.keys() != m_shownKeys) {
        m_shownKeys = m_board.keys();
        if (m_settings.value("language") != m_board.language())
            m_settings.setValue("language", m_board.language());
        if (m_window) {
            const int width = m_window->screen()->size().width(), height = qRound(m_board.height()) + 4;
            m_window->resize(width, height);
            // KWin takes the part that can be touched for the size of the keyboard. What is above
            // is only for letters that pop up.
            m_window->setMask(QRect(0, qRound(head()), width, height - qRound(head())));
        }
        Q_EMIT keysChanged();
    }
    Q_EMIT changed();
}

QVariantList Keyboard::keys() const
{
    static const QString kinds[] = {u"letter"_s, u"space"_s, u"shift"_s, u"delete"_s, u"enter"_s, u"page"_s, u"globe"_s, u"hide"_s, u"emoji"_s, u"group"_s, u"gap"_s};
    QVariantList all;
    for (const Key &key : m_shownKeys)
        all << QVariantMap{{u"x"_s, key.place.x()}, {u"y"_s, key.place.y()}, {u"wide"_s, key.place.width()}, {u"high"_s, key.place.height()},
                           {u"kind"_s, kinds[key.kind]}, {u"lower"_s, key.lower}, {u"upper"_s, key.upper}, {u"page"_s, key.page}};
    return all;
}

QString Keyboard::enter() const
{
    const Wants &wants = m_board.wants();
    if (wants.field == Field::Url)
        return u"go"_s;
    return wants.lines || wants.field == Field::Text ? u"enter"_s : u"done"_s;
}

bool Keyboard::eventFilter(QObject *window, QEvent *event)
{
    const qint64 now = m_clock.elapsed();
    switch (event->type()) {
    case QEvent::TouchBegin:
    case QEvent::TouchUpdate:
    case QEvent::TouchEnd: {
        // Those that are up first: a quick typist lifts one finger as the next comes down.
        const auto points = static_cast<QTouchEvent *>(event)->points();
        for (const QEventPoint &point : points)
            if (point.state() == QEventPoint::Released)
                m_board.up(point.id(), now);
        for (const QEventPoint &point : points) {
            if (point.state() == QEventPoint::Pressed)
                m_board.down(point.id(), point.position(), now);
            else if (point.state() == QEventPoint::Updated)
                m_board.move(point.id(), point.position(), now);
        }
        break;
    }
    case QEvent::TouchCancel:
        m_board.cancel();
        break;
    case QEvent::MouseButtonPress:
    case QEvent::MouseButtonDblClick:
        m_board.down(-1, static_cast<QMouseEvent *>(event)->position(), now);
        break;
    case QEvent::MouseMove:
        m_board.move(-1, static_cast<QMouseEvent *>(event)->position(), now);
        break;
    case QEvent::MouseButtonRelease:
        m_board.up(-1, now);
        break;
    default:
        return QObject::eventFilter(window, event);
    }
    event->accept();
    after();
    return true;
}
