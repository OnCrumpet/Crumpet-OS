// What the TV says, in the language of the device. words/ has a file for each language with the
// texts of the phone's page too; English is in the program itself.
#pragma once
#include <QGuiApplication>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>
#include <QTranslator>

class Words : public QTranslator
{
public:
    explicit Words(const QString &folder) : m_folder(folder) { }
    /// `lang` as in LANG: "es_MX.UTF-8".
    void speak(const QString &lang)
    {
        const QLocale locale(lang);
        QLocale::setDefault(locale);
        QGuiApplication::setLayoutDirection(locale.textDirection());
        QFile file(m_folder + u'/' + QLocale::languageToCode(locale.language()) + QStringLiteral(".json"));
        QCoreApplication::removeTranslator(this);
        m_words = file.open(QFile::ReadOnly) ? QJsonDocument::fromJson(file.readAll()).object() : QJsonObject();
        if (!m_words.isEmpty())
            QCoreApplication::installTranslator(this);
    }
    QString translate(const char *, const char *text, const char *, int) const override { return m_words.value(QString::fromUtf8(text)).toString(); }
    bool isEmpty() const override { return m_words.isEmpty(); }

private:
    const QString m_folder;
    QJsonObject m_words;
};
