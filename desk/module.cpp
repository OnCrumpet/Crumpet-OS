#include "module.h"
#include <KPluginFactory>
#include <QCoreApplication>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>

using namespace Qt::StringLiterals;

K_PLUGIN_CLASS_WITH_JSON(LockModule, "kcm_crumpet_lock.json")

Words::Words(QObject *parent)
    : QTranslator(parent)
{
    // The system says "PIN". This one says "password", and the others come over it.
    read(u"en"_s);
    for (const QString &language : QLocale().uiLanguages()) {
        const QString name = language.section(u'-', 0, 0);
        if (name == "en"_L1)
            break;
        if (QFile::exists(QStringLiteral(WORDS_DIR "/%1.json").arg(name))) {
            read(name);
            break;
        }
    }
}

void Words::read(const QString &language)
{
    QFile file(QStringLiteral(WORDS_DIR "/%1.json").arg(language));
    if (!file.open(QIODevice::ReadOnly)) {
        qWarning("Could not read the words for the lock password in %ls", qUtf16Printable(file.fileName()));
        return;
    }
    const QJsonObject all = QJsonDocument::fromJson(file.readAll()).object();
    for (auto one = all.begin(); one != all.end(); ++one)
        m_words.insert(one.key(), one.value().toString());
}

QString Words::translate(const char *context, const char *text, const char *, int) const
{
    if (qstrcmp(context, "Pin") != 0 && qstrcmp(context, "LockPassword") != 0)
        return {};
    return m_words.value(QString::fromUtf8(text));
}

LockModule::LockModule(QObject *parent, const KPluginMetaData &data)
    : KQuickConfigModule(parent, data)
    , m_words(nullptr)
    , m_lock(Pin::LockScreen)
{
    setButtons(NoAdditionalButton);
    QCoreApplication::installTranslator(&m_words);
}

LockModule::~LockModule()
{
    QCoreApplication::removeTranslator(&m_words);
}

#include "module.moc"
