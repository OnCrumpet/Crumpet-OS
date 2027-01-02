#include "words.h"
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>

using namespace Qt::StringLiterals;

Words::Words(const QByteArrayList &contexts, QObject *parent)
    : QTranslator(parent)
    , m_contexts(contexts)
{
    // The system says "PIN". The page for the lock screen says "password", and the others come over it.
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
        qWarning("Could not read the words of Crumpet OS in %ls", qUtf16Printable(file.fileName()));
        return;
    }
    const QJsonObject all = QJsonDocument::fromJson(file.readAll()).object();
    for (auto one = all.begin(); one != all.end(); ++one)
        m_words.insert(one.key(), one.value().toString());
}

QString Words::translate(const char *context, const char *text, const char *, int) const
{
    return m_contexts.contains(context) ? m_words.value(QString::fromUtf8(text)) : QString();
}
