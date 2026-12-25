// Says out loud what is on the screen, for who cannot see or read it. The voice is espeak-ng, a
// small program of its own that needs no network, or a natural one where the person added it.
// ui/Reader.qml decides what is said and when.
#pragma once
#include "natural.h"
#include <QDeadlineTimer>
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
    /// The voice that is there is hard to understand in this language.
    Q_PROPERTY(bool weak READ weak NOTIFY changed)
    /// A natural voice for this language: its download in megabytes (0 if there is none), from
    /// which sites, whether it is wanted and here, how far it is in percent (-1 while nothing comes), and that it failed.
    Q_PROPERTY(int naturalSize READ naturalSize NOTIFY changed)
    Q_PROPERTY(QString naturalFrom READ naturalFrom NOTIFY changed)
    Q_PROPERTY(bool natural READ natural WRITE setNatural NOTIFY changed)
    Q_PROPERTY(bool naturalHere READ naturalHere NOTIFY changed)
    Q_PROPERTY(int naturalGot READ naturalGot NOTIFY changed)
    Q_PROPERTY(bool naturalFailed READ naturalFailed NOTIFY changed)
    /// What texts are in when nothing else is said about them, "de".
    Q_PROPERTY(QString language READ language WRITE setLanguage NOTIFY changed)
public:
    /// `voices` and `kept` are Natural's.
    explicit Aloud(QObject *parent = nullptr, const QString &voices = QStringLiteral("/usr/lib/crumpet-voice"), const QString &kept = {});
    ~Aloud() override;
    bool able() const { return !m_program.isEmpty() && (speaks(m_language) || naturalHere()); }
    bool on() const { return !m_program.isEmpty() && m_on; }
    void setOn(bool on);
    /// It may have been changed in another program, as Crumpet Help shares it.
    void readAgain();
    bool offered() const { return m_settings.value("offered", false).toBool(); }
    void setOffered(bool offered) { m_settings.setValue("offered", offered); Q_EMIT changed(); }
    bool weak() const;
    int naturalSize() const { return qRound(m_natural.size(m_language) / 1e6); }
    QString naturalFrom() const { return m_natural.from(m_language); }
    bool natural() const { return m_natural.wanted(m_language); }
    void setNatural(bool wanted);
    bool naturalHere() const { return m_natural.here(m_language); }
    int naturalGot() const { return m_natural.fetching(m_language) ? m_natural.got(m_language) : -1; }
    bool naturalFailed() const { return m_natural.failed(m_language); }
    QString language() const { return m_language; }
    void setLanguage(const QString &language);

    /// Now, instead of what is being said.
    Q_INVOKABLE void say(const QString &some, const QString &language = {});
    Q_INVOKABLE void hush();

    Q_INVOKABLE static bool speaks(const QString &language);
    /// For the voice: a sign that stands alone is called by its name, or nothing would be heard.
    static QString marked(const QString &text);
    /// Without long runs of single letters or of one letter, which say nothing and upset a voice.
    static QString tidy(const QString &text);
    /// What the voice calls a language.
    static QString voice(const QString &language);
    /// Milliseconds that the natural voice is left alone after it could not even start, or was too slow.
    int rest = 60000;
    void setPatience(int milliseconds) { m_natural.patience = milliseconds; }
Q_SIGNALS:
    void changed();
    /// It came to the end or was silenced, and has nothing more to say.
    void said();

private:
    void start();
    void plain(const QString &text, const QString &language);
    const QString m_program;
    QSettings m_settings;
    bool m_on = false;
    QString m_language = QStringLiteral("en"), m_text, m_next;
    /// The language that was last said to have no voice.
    QString m_missing;
    QProcess m_voice;
    Natural m_natural;
    /// It stopped before it said anything, so it is left alone for a while.
    QDeadlineTimer m_rest;
};
