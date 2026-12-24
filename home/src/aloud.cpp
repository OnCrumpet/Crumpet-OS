#include "aloud.h"
#include <QDebug>
#include <QHash>
#include <QLocale>
#include <QRegularExpression>
#include <QStandardPaths>

using namespace Qt::StringLiterals;

Aloud::Aloud(QObject *parent, const QString &voices, const QString &kept)
    : QObject(parent)
    , m_program(QStandardPaths::findExecutable(u"espeak-ng"_s))
    , m_settings(u"crumpet-home"_s, u"settings"_s)
    , m_on(m_settings.value("aloud", false).toBool())
    , m_natural(voices, kept)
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
        m_rest.setRemainingTime(rest);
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

/// Whether a line is only a sign, such as a key of the keyboard. Reader.qml puts a full stop after everything.
static QString signOf(const QString &line)
{
    const QString sign = line.size() == 2 && line.endsWith(u'.') ? line.first(1) : line;
    return sign.size() == 1 && !sign[0].isLetterOrNumber() && !sign[0].isSpace() ? sign : QString();
}

/// The natural voice leaves out a sign that stands alone, and the built-in one cannot help in Japanese.
static QString japanese(const QString &sign)
{
    static const QHash<QString, QString> all{{u"."_s, u"ドット"_s}, {u","_s, u"カンマ"_s}, {u"?"_s, u"クエスチョンマーク"_s}, {u"!"_s, u"ビックリマーク"_s},
        {u"-"_s, u"ハイフン"_s}, {u"_"_s, u"アンダーバー"_s}, {u"@"_s, u"アットマーク"_s}, {u"#"_s, u"シャープ"_s}, {u"+"_s, u"プラス"_s},
        {u"="_s, u"イコール"_s}, {u"*"_s, u"アスタリスク"_s}, {u"/"_s, u"スラッシュ"_s}, {u"\\"_s, u"バックスラッシュ"_s}, {u"|"_s, u"縦線"_s},
        {u":"_s, u"コロン"_s}, {u";"_s, u"セミコロン"_s}, {u"\""_s, u"ダブルクォート"_s}, {u"'"_s, u"アポストロフィ"_s}, {u"`"_s, u"バッククォート"_s},
        {u"("_s, u"かっこ"_s}, {u")"_s, u"かっこ閉じ"_s}, {u"["_s, u"角かっこ"_s}, {u"]"_s, u"角かっこ閉じ"_s}, {u"{"_s, u"波かっこ"_s}, {u"}"_s, u"波かっこ閉じ"_s},
        {u"<"_s, u"小なり"_s}, {u">"_s, u"大なり"_s}, {u"&"_s, u"アンド"_s}, {u"%"_s, u"パーセント"_s}, {u"$"_s, u"ドル"_s}, {u"€"_s, u"ユーロ"_s},
        {u"£"_s, u"ポンド"_s}, {u"¥"_s, u"円マーク"_s}, {u"^"_s, u"ハット"_s}, {u"~"_s, u"チルダ"_s}};
    return all.value(sign, u"記号"_s) + u"。"_s;
}

void Aloud::say(const QString &some, const QString &language)
{
    QString text = tidy(some);
    if (m_program.isEmpty())
        return;
    const QString used = language.isEmpty() ? m_language : language;
    m_natural.hush();
    if (!m_natural.here(used) || !m_rest.hasExpired())
        return plain(text, used);
    QStringList lines = text.split(u'\n');
    for (QString &line : lines) {
        const QString sign = signOf(line);
        if (sign.isEmpty())
            continue;
        if (speaks(used))
            return plain(text, used);
        line = japanese(sign);
    }
    text = lines.join(u'\n');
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
        const QString sign = signOf(line);
        line = !sign.isEmpty() ? u"<say-as interpret-as=\"tts:char\">"_s + sign.toHtmlEscaped() + u"</say-as>"_s : line.toHtmlEscaped();
    }
    return lines.join(u'\n');
}

QString Aloud::tidy(const QString &text)
{
    static const QRegularExpression dotted(u"(?:[^\\s.。．｡۔।]{1,4}[^\\S\\n]*[.。．｡۔।][^\\S\\n]*){8,}"_s), dots(u"[.。．｡۔।]"_s), same(u"(\\p{L})\\1{4,}"_s);
    QString tidied = text, some;
    tidied.replace(same, u"\\1\\1\\1\\1"_s);
    qsizetype last = 0;
    for (const QRegularExpressionMatch &one : dotted.globalMatch(tidied)) {
        some += QStringView(tidied).mid(last, one.capturedStart() - last) + one.captured().replace(dots, u" "_s);
        last = one.capturedEnd();
    }
    return some + QStringView(tidied).mid(last);
}

QString Aloud::voice(const QString &language)
{
    const QString plain = language.section(u'_', 0, 0).section(u'-', 0, 0).toLower();
    static const QHash<QString, QString> own{{u"en"_s, u"en-us"_s}, {u"pt"_s, u"pt-br"_s}, {u"zh"_s, u"cmn"_s}};
    return own.value(plain, plain);
}
