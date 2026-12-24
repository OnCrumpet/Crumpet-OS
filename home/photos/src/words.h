// The texts in the language of the device, from words/. Without a file for it they stay English.
#pragma once
#include <QCoreApplication>
#include <QFile>
#include <QFontDatabase>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>
#include <QTranslator>

class Words : public QTranslator
{
public:
    explicit Words(const QString &folder)
    {
        QFile file(folder + u'/' + QLocale::languageToCode(QLocale().language()) + QStringLiteral(".json"));
        if (file.open(QIODevice::ReadOnly))
            m_words = QJsonDocument::fromJson(file.readAll()).object();
        QCoreApplication::installTranslator(this);
        // As the home screen does, or Arabic words are drawn in a hand that is made for Urdu.
        QFontDatabase::addApplicationFallbackFontFamily(QChar::Script_Arabic, QStringLiteral("Noto Sans Arabic"));
    }
    QString translate(const char *, const char *text, const char *, int) const override { return m_words[QString::fromUtf8(text)].toString(); }
    bool isEmpty() const override { return m_words.isEmpty(); }

private:
    QJsonObject m_words;
};
