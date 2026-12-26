// Turns what somebody says into words, on this device: pw-record hears it, whisper.cpp reads it. What it needs
// to know of languages is a download of its own (speech/get), and only comes when somebody asked for it. The
// sound is never written to a file, goes to nobody and is gone as soon as it was read.
#pragma once
#include "ear.h"
#include <QObject>
#include <QProcess>
#include <QSettings>
#include <QTimer>
#include <memory>
#include <sys/resource.h>

class Listen : public QObject
{
    Q_OBJECT
    /// The programs are here. Without them nothing offers it.
    Q_PROPERTY(bool able READ able CONSTANT)
    /// It knows the languages, so it can begin.
    Q_PROPERTY(bool ready READ ready NOTIFY changed)
    /// "", "hears" or "thinks"
    Q_PROPERTY(QString does READ does NOTIFY changed)
    Q_PROPERTY(double level READ level NOTIFY leveled)
    /// Of the download, 0 to 99, then 100 while it is tried, or -1 while there is none.
    Q_PROPERTY(int got READ got NOTIFY changed)
    /// It was cut off, as when the TV was turned off. Not when it failed: that was said, and is for a person to try again.
    Q_PROPERTY(bool begun READ begun NOTIFY changed)
    /// The download is here, but this TV took too long with it. It may only have been busy, so it stays for another try.
    Q_PROPERTY(bool weak READ weak NOTIFY changed)
    /// Whether somebody was asked about the download. Once is enough: after that it is in the settings.
    Q_PROPERTY(bool offered READ offered WRITE setOffered NOTIFY changed)
    /// In millions of bytes, and the site that it comes from.
    Q_PROPERTY(int size READ size CONSTANT)
    Q_PROPERTY(QString from READ from CONSTANT)
public:
    explicit Listen(const QString &folder = QStringLiteral("/usr/lib/crumpet-speech"), const QString &kept = {}, QObject *parent = nullptr);
    ~Listen() override;
    void setLanguage(const QString &language) { m_language = language.left(2); }

    bool able() const;
    bool ready() const;
    QString does() const { return m_does; }
    double level() const { return m_ear ? m_ear->level() : 0; }
    int got() const;
    bool begun() const { return got() < 0 && m_settings.value("speech/comes", false).toBool(); }
    bool weak() const { return here() && m_settings.value("speech/weak", false).toBool(); }
    int size() const { return int((m_size + 500000) / 1000000); }
    QString from() const { return m_from; }
    bool offered() const { return m_settings.value("speech/offered", false).toBool(); }
    void setOffered(bool offered) { m_settings.setValue("speech/offered", offered); Q_EMIT changed(); }

    /// `hint` has words that are likely, such as a few examples in the language of whoever speaks.
    Q_INVOKABLE void begin(const QString &hint);
    /// Whoever speaks is done.
    Q_INVOKABLE void finish();
    /// Nobody wants to know any more.
    Q_INVOKABLE void cancel();
    Q_INVOKABLE void get();
    /// Stops the download, or takes away what it brought.
    Q_INVOKABLE void forget();
    /// What the program wrote, without what it says of sounds: "[MUSIC]", "(wind)".
    static QString wordsOf(const QString &written);
    /// Milliseconds after which reading is given up.
    int patience = 90000;
    /// The same for the try after the download, whose sentence is as long to read as any other. The first run may take
    /// three times that: it also brings the download from the disk, which made it three times slower on an old TV.
    int bearable = 20000;
    /// And after which a microphone without any sound is given up.
    int deaf = 5000;
Q_SIGNALS:
    void changed();
    void leveled();
    /// Empty when nothing was understood.
    void heard(const QString &words);
    /// "deaf": no sound came from a microphone. "quiet": it came, but nobody spoke. "slow", "broken": reading it.
    /// "lost", "full": the download. "weak", "unable": the try after it, in the same way.
    void failed(const QString &why);
    /// The download is here, and this TV can read with it.
    void came();

private:
    void tryOut(bool again = false);
    static void stop(QProcess &one);
    void arrived(const QString &why);
    void read();
    /// It only gets its name once it is whole and its sum is right.
    bool here() const;
    QStringList how(const QString &language, const QString &hint) const;
    void end();
    QString file() const { return m_kept + u'/' + m_name; }
    const QString m_folder, m_kept;
    QString m_name, m_from, m_language = QStringLiteral("en"), m_does, m_hint;
    qint64 m_size = 0;
    std::unique_ptr<Ear> m_ear;
    QProcess m_recorder, m_reader, m_get, m_try;
    QTimer m_late, m_look, m_tooLong;
    bool m_again = false;
    rlim_t m_dumps = RLIM_INFINITY;
    QSettings m_settings;
};
