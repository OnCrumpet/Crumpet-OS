// A voice that sounds like a person: Piper, a program of its own from voice/, with a download for each
// language that the person asks for. It stays running, as it takes a moment to get ready.
#pragma once
#include <QHash>
#include <QObject>
#include <QProcess>
#include <QSettings>
#include <QStringList>
#include <QTemporaryDir>
#include <QTimer>

class Natural : public QObject
{
    Q_OBJECT
public:
    /// `folder` has the program, the list of voices and what gets them. `kept` is where they are put.
    explicit Natural(const QString &folder = QStringLiteral("/usr/lib/crumpet-voice"), const QString &kept = {}, QObject *parent = nullptr);
    ~Natural() override;

    /// Of the download, in bytes. 0 where there is no such voice.
    qint64 size(const QString &language) const { return m_sizes.value(language); }
    /// The sites that the download comes from.
    QString from(const QString &language) const { return m_sites.value(language).join(QStringLiteral(", ")); }
    bool here(const QString &language) const;
    /// It is the one that the list means now. Until that is here, an older one goes on speaking.
    bool current(const QString &language) const;
    bool wanted(const QString &language) const;
    /// Gets it, now or as soon as that works, or takes it away again.
    void want(const QString &language, bool wanted);
    /// Goes on with one that was wanted before.
    void goOn(const QString &language);
    /// Of the one that is being fetched, 0 to 100.
    int got(const QString &language) const;
    bool fetching(const QString &language) const { return m_fetching == language && m_get.state() != QProcess::NotRunning; }
    /// It cannot be had, and trying again would not help.
    bool failed(const QString &language) const { return m_failed == language; }

    void say(const QString &text, const QString &language);
    /// Whether there was something to silence.
    bool hush();
    /// What a voice is given at once. One long text would keep it busy for minutes, and nothing could
    /// stop it: a film's title can be as long as its maker likes.
    static QStringList pieces(const QString &text);
    /// Milliseconds after which a piece is given up. The first one has longer, as the voice is loaded then.
    int patience = 15000;
    /// And between two tries to get a voice.
    int waits = 60000;
Q_SIGNALS:
    void changed();
    /// `first`: there was none before.
    void arrived(const QString &language, bool first);
    void said();
    /// The program ended or did not start. This is what was still to be said.
    /// `worked`: it had said something before and stopped by itself, so it may have been the text. One that
    /// took too long may be too much for this device, and would be so with the next text as well.
    void broke(const QString &text, const QString &language, bool worked);

private:
    void ask();
    void play();
    void stop();
    QString kept(const QString &language) const { return m_kept + u'/' + language; }
    const QString m_folder, m_kept;
    QHash<QString, qint64> m_sizes;
    QHash<QString, QStringList> m_sites;
    /// The lines of the list for one language. Those that a voice was fetched by lie beside it.
    QHash<QString, QByteArray> m_lists;
    QSettings m_settings;
    QString m_fetching, m_then, m_failed, m_running;
    QProcess m_get, m_speaker, m_player;
    QTimer m_again, m_look, m_late;
    QTemporaryDir m_sounds;
    QStringList m_lines, m_ready;
    QString m_asked, m_left, m_leftLanguage;
    bool m_waiting = false, m_stale = false, m_fresh = false, m_first = false, m_slow = false, m_worked = false;
};
