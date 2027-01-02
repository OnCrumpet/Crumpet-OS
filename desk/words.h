// The texts of what Crumpet OS adds to Plasma's programs, from words/ and by their English text. Many others show
// theirs in the same program, so each says which names of files and classes are its own.
#pragma once
#include <QByteArrayList>
#include <QHash>
#include <QTranslator>

class Words : public QTranslator
{
    Q_OBJECT
public:
    explicit Words(const QByteArrayList &contexts, QObject *parent = nullptr);
    QString translate(const char *context, const char *text, const char *, int) const override;
    bool isEmpty() const override { return m_words.isEmpty(); }

private:
    void read(const QString &language);
    const QByteArrayList m_contexts;
    QHash<QString, QString> m_words;
};
