#include "aloud.h"
#include <QDebug>
#include <QHash>
#include <QLocale>
#include <QStandardPaths>

using namespace Qt::StringLiterals;

Aloud::Aloud(QObject *parent)
    : QObject(parent)
    , m_program(QStandardPaths::findExecutable(u"espeak-ng"_s))
    , m_settings(u"crumpet-home"_s, u"settings"_s)
    , m_on(m_settings.value("aloud", false).toBool())
{
    m_voice.setProgram(m_program);
    m_voice.setStandardOutputFile(QProcess::nullDevice());
    connect(&m_voice, &QProcess::finished, this, [this] {
        if (!m_text.isEmpty())
            start();
        else
            Q_EMIT said();
    });
    connect(&m_voice, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error != QProcess::FailedToStart)
            return;
        qWarning() << "The voice did not start:" << m_voice.errorString();
        Q_EMIT said();
    });
    connect(&m_voice, &QProcess::readyReadStandardError, this, [this] { qWarning() << "The voice says:" << m_voice.readAllStandardError().trimmed(); });
    connect(&m_natural, &Natural::changed, this, &Aloud::changed);
    connect(&m_natural, &Natural::said, this, &Aloud::said);
    connect(&m_natural, &Natural::arrived, this, [this](const QString &language) {
        m_rest = QDeadlineTimer();
        // Without it there was nothing to turn on.
        if (!speaks(language))
            setOn(true);
    });
    connect(&m_natural, &Natural::broke, this, [this](const QString &text, const QString &language) {
        m_rest.setRemainingTime(60000);
        if (!text.isEmpty())
            plain(text, language);
    });
}

Aloud::~Aloud()
{
    m_voice.disconnect(this);
    m_voice.kill();
    m_voice.waitForFinished(1000);
}

void Aloud::setOn(bool on)
{
    m_on = on;
    m_missing.clear();
    m_settings.setValue("aloud", on);
    if (!on)
        hush();
    Q_EMIT changed();
}

void Aloud::setNatural(bool wanted)
{
    m_natural.want(m_language, wanted);
    // Without it nothing is left that could read this language.
    if (!wanted && !speaks(m_language))
        setOn(false);
}

void Aloud::setLanguage(const QString &language)
{
    m_language = language;
    m_natural.goOn(language);
    Q_EMIT changed();
}

bool Aloud::speaks(const QString &language)
{
    // Of Japanese it can read the kana only. For every kanji it says "Chinese letter".
    return voice(language) != "ja"_L1;
}

bool Aloud::weak() const
{
    // Where a speech recogniser got more than a quarter of the letters wrong: docs/READING-ALOUD.md.
    static const QStringList all{u"fr"_s, u"ru"_s, u"hi"_s, u"ar"_s, u"ko"_s, u"zh"_s};
    return !naturalHere() && all.contains(m_language.left(2));
}

void Aloud::say(const QString &text, const QString &language)
{
    if (m_program.isEmpty())
        return;
    const QString used = language.isEmpty() ? m_language : language;
    m_natural.hush();
    if (!m_natural.here(used) || !m_rest.hasExpired())
        return plain(text, used);
    m_text.clear();
    m_voice.blockSignals(true);
    m_voice.kill();
    m_voice.waitForFinished(1000);
    m_voice.blockSignals(false);
    m_natural.say(text, used);
}

void Aloud::plain(const QString &text, const QString &used)
{
    const bool known = speaks(used);
    // Better than silence, which sounds as if the device had stopped. But not again with every press.
    const bool told = !known && m_missing == used;
    m_missing = known ? QString() : used;
    if (told) {
        QMetaObject::invokeMethod(this, &Aloud::said, Qt::QueuedConnection);
        return;
    }
    m_text = known ? text : QLocale::languageToString(QLocale(used).language()) + u". There is no voice for it yet."_s;
    m_next = voice(known ? used : u"en"_s);
    // The next one starts when this one is gone, or two would talk at once.
    if (m_voice.state() == QProcess::NotRunning)
        start();
    else
        m_voice.kill();
}

void Aloud::hush()
{
    m_text.clear();
    m_voice.kill();
    // Whatever waits for it goes on.
    if (m_natural.hush())
        QMetaObject::invokeMethod(this, &Aloud::said, Qt::QueuedConnection);
}

void Aloud::start()
{
    // Words a minute. A little slower than the voice's own 175, as it is new to most people here.
    m_voice.setArguments({u"-v"_s, m_next, u"-s"_s, u"160"_s, u"-b"_s, u"1"_s, u"-m"_s, u"--stdin"_s});
    m_voice.start();
    m_voice.write(marked(m_text).toUtf8());
    m_voice.closeWriteChannel();
    m_text.clear();
}

QString Aloud::marked(const QString &text)
{
    QStringList lines = text.split(u'\n');
    for (QString &line : lines) {
        // Reader.qml puts a full stop after everything, also after a key of the keyboard.
        const QString sign = line.size() == 2 && line.endsWith(u'.') ? line.first(1) : line;
        const bool alone = sign.size() == 1 && !sign[0].isLetterOrNumber() && !sign[0].isSpace();
        line = alone ? u"<say-as interpret-as=\"tts:char\">"_s + sign.toHtmlEscaped() + u"</say-as>"_s : line.toHtmlEscaped();
    }
    return lines.join(u'\n');
}

QString Aloud::voice(const QString &language)
{
    const QString plain = language.section(u'_', 0, 0).section(u'-', 0, 0).toLower();
    static const QHash<QString, QString> own{{u"en"_s, u"en-us"_s}, {u"pt"_s, u"pt-br"_s}, {u"zh"_s, u"cmn"_s}};
    return own.value(plain, plain);
}
