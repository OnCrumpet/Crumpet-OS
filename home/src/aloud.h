// Says out loud what is on the screen, for who cannot see or read it. The voice is espeak-ng, a
// small program of its own that needs no network. ui/Reader.qml decides what is said and when.
#pragma once
#include <QObject>
#include <QProcess>
#include <QSettings>

class Aloud : public QObject
{
    Q_OBJECT
    /// Whether this device has the voice, and the voice the language.
    Q_PROPERTY(bool able READ able NOTIFY changed)
    /// What the person chose. The first setup and the home screen share it.
    Q_PROPERTY(bool on READ on WRITE setOn NOTIFY changed)
    /// Someone silenced it on the first page, so it does not speak up by itself there again.
    Q_PROPERTY(bool offered READ offered WRITE setOffered NOTIFY changed)
    /// What texts are in when nothing else is said about them, "de".
    Q_PROPERTY(QString language READ language WRITE setLanguage NOTIFY changed)
public:
    explicit Aloud(QObject *parent = nullptr);
    ~Aloud() override;
    bool able() const { return !m_program.isEmpty() && speaks(m_language); }
    bool on() const { return !m_program.isEmpty() && m_on; }
    void setOn(bool on);
    /// It may have been changed in another program, as Crumpet Help shares it.
    void readAgain();
    bool offered() const { return m_settings.value("offered", false).toBool(); }
    void setOffered(bool offered) { m_settings.setValue("offered", offered); Q_EMIT changed(); }
    QString language() const { return m_language; }
    void setLanguage(const QString &language);

    /// Now, instead of what is being said.
    Q_INVOKABLE void say(const QString &text, const QString &language = {});
    Q_INVOKABLE void hush();

    Q_INVOKABLE static bool speaks(const QString &language);
    /// For the voice: a sign that stands alone is called by its name, or nothing would be heard.
    static QString marked(const QString &text);
    /// What the voice calls a language.
    static QString voice(const QString &language);
Q_SIGNALS:
    void changed();
    /// It came to the end or was silenced, and has nothing more to say.
    void said();

private:
    void start();
    const QString m_program;
    QSettings m_settings;
    bool m_on = false;
    QString m_language = QStringLiteral("en"), m_text, m_next;
    /// The language that was last said to have no voice.
    QString m_missing;
    QProcess m_voice;
};
