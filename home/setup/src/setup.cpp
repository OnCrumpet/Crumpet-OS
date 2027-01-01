#include "setup.h"
#include <KConfigGroup>
#include <KSharedConfig>
#include <QCollator>
#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusReply>
#include <QDateTime>
#include <QFile>
#include <QFontDatabase>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QStandardPaths>
#include <QTimeZone>
#include <libintl.h>
#include <locale.h>
#include <utility>

using namespace Qt::StringLiterals;

static const auto done = u"/var/lib/crumpet-os/settings/setup/done"_s;
static const auto after = u"/var/lib/crumpet-os/settings/setup/next"_s;

static QString contents(const QString &path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? QString::fromUtf8(file.readAll()) : QString();
}

bool Words::read(const QStringList &files)
{
    m_words.clear();
    for (const QString &file : files) {
        const QJsonObject all = QJsonDocument::fromJson(contents(file).toUtf8()).object();
        for (auto one = all.begin(); one != all.end(); ++one)
            m_words.insert(one.key(), one.value().toString());
    }
    return !m_words.isEmpty();
}

QString Words::translate(const char *, const char *text, const char *, int) const
{
    return m_words.value(QString::fromUtf8(text));
}

Setup::Setup(const QString &folder, const QStringList &moreWords, QObject *parent)
    : QObject(parent)
    , m_folder(folder)
    , m_edition(contents(u"/usr/lib/crumpet-os/edition"_s).trimmed())
    , m_moreWords(moreWords)
    , m_layouts(choose::layoutsIn(contents(u"/usr/share/X11/xkb/rules/base.lst"_s)))
{
    // Or Arabic words among others are drawn in a hand that is made for Urdu.
    QFontDatabase::addApplicationFallbackFontFamily(QChar::Script_Arabic, u"Noto Sans Arabic"_s);
    // By how each language writes its own name, Latin letters first.
    static const struct { const char *id, *name; } known[] = {
        {"de", "Deutsch"}, {"en", "English"}, {"es", "Español"}, {"fr", "Français"}, {"it", "Italiano"}, {"pt", "Português"},
        {"ru", "Русский"}, {"ar", "العربية"}, {"hi", "हिन्दी"}, {"ja", "日本語"}, {"ko", "한국어"}, {"zh", "中文"},
    };
    for (const auto &[id, name] : known) {
        Words words;
        words.read({folder + u"/words/"_s + QLatin1String(id) + u".json"_s});
        const char *title = "Choose your language";
        const QString said = words.translate(nullptr, title, nullptr, 0);
        const char *help = "Is your remote not paired yet? For now, plug in a USB keyboard, mouse or controller. You can pair the remote a few steps later.";
        const QString helps = words.translate(nullptr, help, nullptr, 0);
        const char *offer = m_edition == "desk"_L1 ? "To hear what is on the screen, press Escape three times." : "To hear what is on the screen, press Back three times.";
        const QString offers = words.translate(nullptr, offer, nullptr, 0);
        const char *how = "Up and down move, OK or Enter chooses.";
        const QString hows = words.translate(nullptr, how, nullptr, 0);
        m_languages << QVariantMap{{u"id"_s, QLatin1String(id)}, {u"name"_s, QString::fromUtf8(name)}, {u"title"_s, said.isEmpty() ? QLatin1String(title) : said},
                                   {u"help"_s, helps.isEmpty() ? QLatin1String(help) : helps}, {u"offer"_s, offers.isEmpty() ? QLatin1String(offer) : offers}, {u"how"_s, hows.isEmpty() ? QLatin1String(how) : hows}};
    }
}

void Setup::ask(QDBusMessage call)
{
    auto *watcher = new QDBusPendingCallWatcher(QDBusConnection::systemBus().asyncCall(call), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher] {
        if (watcher->isError())
            Q_EMIT couldNot(watcher->error().message());
        watcher->deleteLater();
    });
}

/// Whether the C library has it. Programs given a language that it lacks fall back to English.
static bool installed(const QString &locale)
{
    const auto found = newlocale(LC_ALL_MASK, locale.toLatin1().constData(), nullptr);
    if (found)
        freelocale(found);
    return found;
}

void Setup::setLanguage(const QString &language)
{
    // Someone who only went back to look keeps their other answers.
    if (m_asking && m_language != language) {
        m_country.clear();
        m_keyboard.clear();
    }
    m_language = language;
    QCoreApplication::removeTranslator(&m_words);
    QStringList files{m_folder + u"/words/"_s + language + u".json"_s};
    for (const QString &folder : m_moreWords)
        files << folder + u'/' + language + u".json"_s;
    if (m_words.read(files))
        QCoreApplication::installTranslator(&m_words);
    Q_EMIT changed();
    Q_EMIT spoken();
}

bool Setup::takeUp(const QString &fromInstaller)
{
    const QStringList lines = contents(fromInstaller).split(u'\n');
    for (const QVariant &one : std::as_const(m_languages))
        if (const QString id = one.toMap()[u"id"_s].toString(); lines.contains(u"language="_s + id)) {
            setLanguage(id);
            m_languageKnown = true;
        }
    return lines.contains(u"aloud=yes"_s);
}

/// As a person would look for them in this language, with those in `first` at the top.
static void sortByName(QVariantList &list, const QString &language, const QStringList &first = {})
{
    const QCollator order{QLocale(language)};
    const auto place = [&](const QVariantMap &one) { const auto at = first.indexOf(one[u"id"_s].toString()); return at < 0 ? first.size() : at; };
    std::sort(list.begin(), list.end(), [&](const QVariant &a, const QVariant &b) {
        const auto x = a.toMap(), y = b.toMap();
        if (place(x) != place(y))
            return place(x) < place(y);
        return order.compare(x[u"name"_s].toString(), y[u"name"_s].toString()) < 0;
    });
}

/// Tells of each line which letter it is under, for the lists that are too long to go through.
static void addLetters(QVariantList &list, const QString &language)
{
    QStringList names;
    for (const QVariant &one : std::as_const(list))
        names << one.toMap()[u"name"_s].toString();
    const QStringList letters = choose::initials(names, language);
    for (qsizetype i = 0; i < letters.size(); ++i) {
        QVariantMap one = list[i].toMap();
        one[u"letter"_s] = letters[i];
        list[i] = one;
    }
}

QVariantList Setup::countries(bool all) const
{
    const QLocale::Language language = QLocale(m_language).language();
    const QString most = QLocale::territoryToCode(QLocale(m_language).territory());
    QHash<QString, QString> names;
    const auto speaking = QLocale::matchingLocales(language, QLocale::AnyScript, QLocale::AnyTerritory);
    for (const QLocale &one : speaking)
        // Asked for again without a script: English is also written in Shavian and Deseret letters,
        // and hardly anyone could read the United States in those.
        if (const QString code = QLocale::territoryToCode(one.territory()); code.size() == 2 && installed(m_language + u'_' + code + u".UTF-8"_s))
            names.insert(code, QLocale(language, one.territory()).nativeTerritoryName());
    if (all) {
        // In the language that was chosen, and as they call themselves.
        QHash<QString, QString> others;
        const QString zones = contents(u"/usr/share/zoneinfo/zone.tab"_s);
        for (int i = QLocale::AnyTerritory + 1; i <= QLocale::LastTerritory; ++i) {
            const auto territory = QLocale::Territory(i);
            const QString code = QLocale::territoryToCode(territory);
            if (code.size() != 2 || names.contains(code) || choose::zonesOf(zones, code).isEmpty())
                continue;
            const QLocale there(QLocale::AnyLanguage, territory);
            // Nobody has made one for the Antarctic, and Qt gives that of another country then.
            const QString own = there.territory() == territory ? there.nativeTerritoryName() : QString(), name = choose::countryName(code, m_language);
            others.insert(code, own.isEmpty() || own == name ? name : u"%1 (%2)"_s.arg(name, own));
        }
        names = others;
    }
    // Most people find theirs without going down the list.
    static const QHash<QString, QStringList> large = {{u"en"_s, {u"US"_s, u"GB"_s, u"CA"_s, u"AU"_s, u"IN"_s}}, {u"es"_s, {u"ES"_s, u"MX"_s, u"CO"_s, u"AR"_s, u"US"_s}}};
    QVariantList list;
    for (auto one = names.begin(); one != names.end(); ++one)
        list << QVariantMap{{u"id"_s, one.key()}, {u"name"_s, one.value()}, {u"large"_s, large.value(m_language).contains(one.key())}};
    sortByName(list, m_language, large.value(m_language, {most}));
    if (all)
        addLetters(list, m_language);
    return list;
}

QLocale Setup::locale() const
{
    return m_country.isEmpty() ? QLocale(m_language) : choose::formatsOf(m_language, m_country, installed);
}

void Setup::saveLocale()
{
    const QString locale = choose::localeOf(m_language, m_country, installed);
    auto call = QDBusMessage::createMethodCall(u"org.freedesktop.locale1"_s, u"/org/freedesktop/locale1"_s, u"org.freedesktop.locale1"_s, u"SetLocale"_s);
    call << QStringList{u"LANG="_s + locale} << false;
    ask(call);
    if (const QString wrong = choose::keepCountry(m_country, locale); !wrong.isEmpty()) {
        qWarning() << "Could not keep the country:" << wrong;
        // Later, as the page that turns with this answer would take the message away.
        QMetaObject::invokeMethod(this, [this, wrong] { Q_EMIT couldNot(wrong); }, Qt::QueuedConnection);
    }
    Q_EMIT localeSaved(locale);
}

void Setup::changeLanguage(const QString &language)
{
    setLanguage(language);
    if (m_country.isEmpty())
        m_country = QLocale::territoryToCode(QLocale(language).territory());
    saveLocale();
    Q_EMIT changed();
}

void Setup::readDevice()
{
    m_asking = false;
    const auto read = [](const QString &name) {
        auto call = QDBusMessage::createMethodCall(u"org.freedesktop.locale1"_s, u"/org/freedesktop/locale1"_s, u"org.freedesktop.DBus.Properties"_s, u"Get"_s);
        call << u"org.freedesktop.locale1"_s << name;
        // It is started for this, so give it a moment, but do not keep a TV black for long.
        const QDBusReply<QVariant> reply = QDBusConnection::systemBus().call(call, QDBus::Block, 3000);
        return reply.isValid() ? reply.value() : QVariant();
    };
    // What was signed in with may be older than what was chosen since.
    QString locale = qEnvironmentVariable("LANG");
    for (const QString &one : read(u"Locale"_s).toStringList())
        if (one.startsWith("LANG="_L1))
            locale = one.mid(5);
    const QLocale now(locale.section(u'.', 0, 0));
    const bool known = now.language() != QLocale::C;
    setLanguage(known ? QLocale::languageToCode(now.language()) : u"en"_s);
    m_zone = QString::fromUtf8(QTimeZone::systemTimeZoneId());
    m_country = known && locale.contains(u'_') ? choose::countryKept(locale) : QString();
    m_keyboard = choose::together(read(u"X11Layout"_s).toString(), read(u"X11Variant"_s).toString());
    Q_EMIT changed();
}

void Setup::setCountry(const QString &country)
{
    if (m_asking && m_country != country)
        m_keyboard.clear();
    m_country = country;
    saveLocale();
    const QVariantList all = zones();
    if (all.size() == 1)
        setZone(all.first().toMap()[u"id"_s].toString());
    Q_EMIT changed();
}

QVariantList Setup::zones() const
{
    const auto ids = choose::zonesOf(contents(u"/usr/share/zoneinfo/zone.tab"_s), m_country);
    const QDateTime now = QDateTime::currentDateTimeUtc();
    const QLocale formats = locale();
    // Now, and in each month of the year to come.
    const auto clock = [&](const QTimeZone &zone) {
        QList<int> offsets;
        for (int month = 0; month <= 12; ++month)
            offsets << zone.offsetFromUtc(now.addMonths(month));
        return offsets;
    };
    QList<std::pair<QList<int>, QVariantMap>> found;
    for (const QString &id : ids) {
        const QTimeZone zone(id.toUtf8());
        if (!zone.isValid())
            continue;
        const auto offsets = clock(zone);
        const auto same = std::find_if(found.begin(), found.end(), [&](const auto &one) { return one.first == offsets; });
        if (same == found.end())
            found << std::pair(offsets, QVariantMap{{u"id"_s, id}, {u"name"_s, choose::cityOf(id, m_language)}, {u"time"_s, formats.toString(now.toTimeZone(zone).time(), QLocale::ShortFormat)}});
        else if (QStringList others = same->second[u"others"_s].toStringList(); others.size() < 5)
            same->second[u"others"_s] = others << choose::cityOf(id, m_language);
    }
    if (!found.isEmpty())
        found.first().second[u"likely"_s] = true;
    std::sort(found.begin(), found.end(), [](const auto &a, const auto &b) { return a.first < b.first; });
    QVariantList list;
    for (const auto &one : std::as_const(found))
        list << one.second;
    return list;
}

void Setup::setZone(const QString &zone)
{
    m_zone = zone;
    auto call = QDBusMessage::createMethodCall(u"org.freedesktop.timedate1"_s, u"/org/freedesktop/timedate1"_s, u"org.freedesktop.timedate1"_s, u"SetTimezone"_s);
    call << zone << false;
    ask(call);
    Q_EMIT changed();
}

namespace {

/// The names of keyboards come with their list, translated by the people who make it. gettext takes
/// the language from the environment, which apps get from the home screen, so it is there only as
/// long as this is.
class KeyboardNames
{
public:
    explicit KeyboardNames(const QString &language)
        : m_before(qgetenv("LANGUAGE"))
        , m_locale(setlocale(LC_MESSAGES, nullptr))
    {
        qputenv("LANGUAGE", language == "zh"_L1 ? "zh_CN" : language == "pt"_L1 ? "pt_BR" : language.toLatin1());
        // It looks at it only when there is a locale, and again when that is set.
        setlocale(LC_MESSAGES, "en_US.UTF-8");
        bind_textdomain_codeset("xkeyboard-config", "UTF-8");
    }
    ~KeyboardNames()
    {
        if (m_before.isEmpty())
            qunsetenv("LANGUAGE");
        else
            qputenv("LANGUAGE", m_before);
        setlocale(LC_MESSAGES, m_locale.constData());
    }
    Q_DISABLE_COPY(KeyboardNames)
    QString of(const QString &name) const { return QString::fromUtf8(dgettext("xkeyboard-config", name.toUtf8().constData())); }

private:
    QByteArray m_before, m_locale;
};

}

QVariantMap Setup::signsFor(const QString &sound) const
{
    const auto found = choose::signsFor(sound, traditional());
    return {{u"letters"_s, QVariant::fromValue(found.letters)}, {u"signs"_s, found.signs}};
}

QString Setup::wholeWords(const QString &sound) const { return choose::wholeWords(sound, traditional()); }

bool Setup::isSounds(const QString &letters) const { return choose::isSounds(letters, traditional()); }

bool Setup::traditional() const { return QStringList{u"TW"_s, u"HK"_s, u"MO"_s}.contains(m_country); }

QVariantList Setup::keyboards(bool all) const
{
    const KeyboardNames known(m_language);
    QVariantList list;
    const auto add = [&](const QString &layouts) {
        QStringList names;
        for (const QString &id : layouts.split(u',')) {
            const auto one = std::find_if(m_layouts.begin(), m_layouts.end(), [&](const auto &layout) { return layout.id == id; });
            // One that was set by a command may be in no list.
            names << (one == m_layouts.end() ? id : known.of(one->name));
        }
        list << QVariantMap{{u"id"_s, layouts}, {u"name"_s, names.join(u" + "_s)}};
    };
    if (!all) {
        for (const QString &layouts : choose::keyboardsFor(m_language, m_country, m_asking ? QString() : m_keyboard))
            add(layouts);
        return list;
    }
    for (const auto &layout : m_layouts)
        list << QVariantMap{{u"id"_s, choose::withLatin(layout.id).layouts}, {u"name"_s, known.of(layout.name)}};
    sortByName(list, m_language);
    addLetters(list, m_language);
    return list;
}

void Setup::setKeyboard(const QString &layouts)
{
    m_keyboard = layouts;
    // The last is the one that was picked, also when a Latin one was put before it.
    const QString options = choose::withLatin(layouts.section(u',', -1)).options;
    const auto [names, variants] = choose::apart(layouts);
    auto call = QDBusMessage::createMethodCall(u"org.freedesktop.locale1"_s, u"/org/freedesktop/locale1"_s, u"org.freedesktop.locale1"_s, u"SetX11Keyboard"_s);
    call << names << QString() << variants << options << true << false;
    ask(call);
    // The desktop keeps the person's own choice, and does not look at the device's.
    KConfigGroup own(KSharedConfig::openConfig(u"kxkbrc"_s, KConfig::NoGlobals), u"Layout"_s);
    // KWin listens for this and takes the new layout at once.
    own.writeEntry("Use", true, KConfig::Notify);
    own.writeEntry("LayoutList", names, KConfig::Notify);
    own.writeEntry("VariantList", variants, KConfig::Notify);
    own.writeEntry("Options", options, KConfig::Notify);
    own.writeEntry("ResetOldOptions", true, KConfig::Notify);
    own.syncNow();
    Q_EMIT changed();
}

/// The code that opens the files of a phone after a restart is kept by another one, as it is no PIN but a key.
static QString protector(const QString &page) { return page == u"files"_s ? u"crumpet-os-start-code"_s : u"crumpet-os-protect"_s; }

/// The PIN of the screen lock is another one than that of the system, with the same command.
static QStringList about(const QString &page, const QStringList &what)
{
    return page == u"lock"_s ? QStringList{u"lock-screen"_s} + what : what;
}

bool Setup::canProtect(const QString &page) const
{
    QProcess process;
    process.start(protector(page), about(page, {u"status"_s}));
    if (!process.waitForFinished(page == u"files"_s ? 15000 : 3000) || process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0)
        return false;
    // Changing a choice needs the PIN of before, and is for the settings.
    const auto status = QJsonDocument::fromJson(process.readAllStandardOutput()).object();
    // Files always open somehow, so for them it is the choice of before only if it is a code. It needs the PIN of the
    // system if there is one, which this setup has not heard.
    return page == u"files"_s ? status["mode"_L1] == "open"_L1 && !status["pins"_L1].toArray().contains("system"_L1) : status.contains("mode"_L1) && status["mode"_L1].isNull();
}

void Setup::protect(const QString &page, const QString &mode, const QString &pin)
{
    // A second tap, before the first was done with, would also answer the next page.
    if (std::exchange(m_protecting, true))
        return;
    auto *process = new QProcess(this);
    connect(process, &QProcess::finished, this, [this, process, page, mode, pin](int code, QProcess::ExitStatus how) {
        m_protecting = false;
        // Until there is a start code: whoever wants none may think again and come back.
        if (code == 0 && (page == u"lock"_s || mode == u"ask"_s))
            m_lock = page == u"lock"_s ? pin : QString();
        if (const QString key = QString::fromLatin1(process->readAllStandardOutput()).trimmed(); code == 0 && !key.isEmpty())
            Q_EMIT recoveryKey(key);
        if (code == 0 && how == QProcess::NormalExit)
            Q_EMIT isProtected();
        else
            Q_EMIT couldNotProtect(QString::fromUtf8(process->readAllStandardError()).trimmed());
        process->deleteLater();
    });
    connect(process, &QProcess::errorOccurred, this, [this, process](QProcess::ProcessError error) {
        // Then it never finishes either.
        if (error != QProcess::FailedToStart)
            return;
        m_protecting = false;
        Q_EMIT couldNotProtect(process->errorString());
        process->deleteLater();
    });
    process->start(protector(page), about(page, {u"choose"_s, mode}));
    // Not as an argument: every program can read those.
    if (page == u"files"_s && !pin.isEmpty())
        process->write(m_lock.toUtf8() + '\n'); // It was chosen a page before, and a first start code needs it.
    if (!pin.isEmpty())
        process->write(pin.toUtf8() + '\n');
    process->closeWriteChannel();
}

QString Setup::takeNext()
{
    const QString next = contents(after).trimmed();
    QFile::remove(after);
    return next;
}

void Setup::finish(const QString &next)
{
    QFile::remove(after);
    if (!next.isEmpty()) {
        QFile file(after);
        if (!file.open(QIODevice::WriteOnly) || file.write(next.toUtf8()) < 0)
            qWarning() << "Could not note what comes next:" << file.errorString();
    }
    QFile mark(done);
    // Without it this would come again at the next start, which is better than being stuck here.
    if (!mark.open(QIODevice::WriteOnly))
        qWarning() << "Could not note that the setup was done:" << mark.errorString();
    mark.close();
    Q_EMIT finishing();
}
