// The device itself: the time, the version, updates, the picture, and turning it off.
#pragma once
#include <KScreen/Config>
#include <QDateTime>
#include <QFileSystemWatcher>
#include <QObject>
#include <QSettings>
#include <QSysInfo>
#include <QTimer>
#include <QVariantList>

class Device : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString time MEMBER m_time NOTIFY timeChanged)
    Q_PROPERTY(QString date MEMBER m_date NOTIFY timeChanged)
    Q_PROPERTY(QString zone READ zone NOTIFY timeChanged)
    Q_PROPERTY(bool halfDays READ halfDays WRITE setHalfDays NOTIFY timeChanged)
    Q_PROPERTY(bool calm READ calm WRITE setCalm NOTIFY looksChanged)
    /// Black and white instead of soft greys, for who sees poorly.
    Q_PROPERTY(bool contrast READ contrast WRITE setContrast NOTIFY looksChanged)
    Q_PROPERTY(bool showTools READ showTools WRITE setShowTools NOTIFY looksChanged)
    /// The row of things to start with.
    /// What is not suggested any more, until the row is switched on again.
    Q_PROPERTY(QStringList refused READ refused NOTIFY looksChanged)
    /// What stands before the apps, because somebody likes to watch or hear it. The first setup writes it as well.
    Q_PROPERTY(QStringList liked READ liked NOTIFY looksChanged)
    /// Which picture is behind the home screen, a number that changes with it. "" if there is none.
    Q_PROPERTY(QString behind READ behind NOTIFY behindChanged)
    Q_PROPERTY(bool suggests READ suggests WRITE setSuggests NOTIFY looksChanged)
    /// Small sounds when one moves and presses.
    Q_PROPERTY(bool clicks READ clicks WRITE setClicks NOTIFY looksChanged)
    /// The name of a colour in ui/Look.qml.
    Q_PROPERTY(QString colour READ colour WRITE setColour NOTIFY looksChanged)
    /// When what apps say is shown over everything: "film" is not during one, "always" or "never".
    Q_PROPERTY(QString messages READ messages WRITE setMessages NOTIFY looksChanged)
    /// "x86_64" or "arm64".
    Q_PROPERTY(QString machine READ machine CONSTANT)
    Q_PROPERTY(qreal size READ size WRITE setSize NOTIFY looksChanged)
    Q_PROPERTY(QString version MEMBER m_version CONSTANT)
    /// "none" (this is not Crumpet OS), "idle", "checking", "available", "installing",
    /// "restart" or "failed". "busy" when something else is changing the system, such as an update
    /// that comes by itself.
    Q_PROPERTY(QString update MEMBER m_update NOTIFY updateChanged)
    Q_PROPERTY(QString updateVersion MEMBER m_updateVersion NOTIFY updateChanged)
    /// The version before, if this device can go back to it.
    Q_PROPERTY(QString previous MEMBER m_previous NOTIFY systemChanged)
    /// This version is new and still being checked. Until then it cannot be left.
    Q_PROPERTY(bool trial MEMBER m_trial NOTIFY systemChanged)
    /// Other systems on this device, such as Windows: { id, name, disk }.
    Q_PROPERTY(QVariantList others MEMBER m_others NOTIFY othersChanged)
    Q_PROPERTY(bool erasing MEMBER m_erasing NOTIFY systemChanged)
    Q_PROPERTY(QString updateSays MEMBER m_updateSays NOTIFY updateChanged)
    Q_PROPERTY(int updateDone MEMBER m_updateDone NOTIFY updateChanged)
    /// One thing to tell the person once: { id, kind, version, title, text }, or empty. "kind" is
    /// "pin_off", "failed", "went_back" or "held_back". The words are the system's, in the language of the screen.
    Q_PROPERTY(QVariantMap news MEMBER m_news NOTIFY systemChanged)
    /// Whether updates come by themselves: "install", "look" or "off".
    Q_PROPERTY(QString automatic MEMBER m_automatic WRITE setAutomatic NOTIFY systemChanged)
    /// When the server was last asked, in words, or empty.
    Q_PROPERTY(QString looked MEMBER m_looked NOTIFY systemChanged)
    /// An update that does not go together with what was added, or empty, and the packages at fault:
    /// all that were added, where the system does not know which.
    Q_PROPERTY(QStringList added MEMBER m_added NOTIFY systemChanged)
    Q_PROPERTY(QString heldBack MEMBER m_heldBack NOTIFY systemChanged)
    /// The system knows which packages are at fault, so it can take only those away.
    Q_PROPERTY(bool knowsWhich MEMBER m_knowsWhich NOTIFY systemChanged)
    Q_PROPERTY(QVariantList modes MEMBER m_modes NOTIFY pictureChanged)
    /// Of the TV as it is connected: "on", "off", or "no" where it does not offer it.
    Q_PROPERTY(QString hdr MEMBER m_hdr NOTIFY pictureChanged)
    Q_PROPERTY(QString vrr MEMBER m_vrr NOTIFY pictureChanged)
    Q_PROPERTY(QString screen MEMBER m_screen NOTIFY pictureChanged)
    /// How many seconds are left to say that the new picture can be seen, or 0.
    Q_PROPERTY(int keepPicture MEMBER m_keepPicture NOTIFY pictureChanged)
public:
    explicit Device(QObject *parent = nullptr);
    QString zone() const;
    bool halfDays() const;
    void setHalfDays(bool half);
    bool calm() const { return m_settings.value("calm", false).toBool(); }
    void setCalm(bool calm);
    bool contrast() const { return m_settings.value("contrast", false).toBool(); }
    void setContrast(bool contrast);
    bool showTools() const { return m_settings.value("tools", false).toBool(); }
    void setShowTools(bool show);
    bool suggests() const { return m_settings.value("suggest", true).toBool(); }
    void setSuggests(bool suggest);
    QStringList refused() const { return m_settings.value("refused").toStringList(); }
    QStringList liked() const { return m_settings.value("liked").toStringList(); }
    Q_INVOKABLE void like(const QString &id, bool on);
    /// This one was taken off the row, or somebody removed the app it stands for (a website leaves it).
    Q_INVOKABLE void refuse(const QString &id);
    bool clicks() const { return m_settings.value("clicks", true).toBool(); }
    void setClicks(bool click);
    QString behind() const { return m_behind; }
    /// Takes the picture away.
    Q_INVOKABLE void clearBehind();
    QString colour() const { return m_settings.value("colour", "orange").toString(); }
    void setColour(const QString &colour);
    QString messages() const { return m_settings.value("messages", "film").toString(); }
    void setMessages(const QString &when);
    static QString machine() { return QSysInfo::currentCpuArchitecture(); }
    /// The language or the country is another one now.
    void speakAgain();
    qreal size() const { return qBound(0.8, m_settings.value("size", 1.0).toDouble(), 1.6); }
    void setSize(qreal size);

    Q_INVOKABLE QStringList regions() const;
    Q_INVOKABLE QVariantList zonesIn(const QString &region) const;
    Q_INVOKABLE void setZone(const QString &zone);

    Q_INVOKABLE void sleep() { power(QStringLiteral("Suspend")); }
    /// Sleeps, or turns off where it cannot sleep. For the sleep timer: nobody is there to choose.
    void endTheDay();
    Q_INVOKABLE void restart() { power(QStringLiteral("Reboot")); }
    Q_INVOKABLE void lookForOthers();
    /// Into one of the others, once. Ask first.
    Q_INVOKABLE void restartInto(const QString &id);
    Q_INVOKABLE void turnOff() { power(QStringLiteral("PowerOff")); }
    /// Back to Plasma Bigscreen, from now on.
    Q_INVOKABLE void useBigscreen();

    Q_INVOKABLE void checkForUpdate();
    Q_INVOKABLE void installUpdate() { change({QStringLiteral("install")}); }
    /// Takes away everything that was added, from the next restart on.
    Q_INVOKABLE void useTested() { change({QStringLiteral("tested")}); }
    /// Installs the update that is held back, without these packages.
    Q_INVOKABLE void updateWithout(const QStringList &packages);
    /// Gives the version that the person went back from another try, at the next restart.
    Q_INVOKABLE void tryAgain();
    /// To the version before, at the next restart. Files stay.
    Q_INVOKABLE void goBackAVersion();
    /// Erases every file, app, account and setting, and restarts at once. Ask first.
    Q_INVOKABLE void eraseEverything();
    Q_INVOKABLE void readSystem();
    /// The person has read this one. Another may have come since it was shown.
    Q_INVOKABLE void seenNews(const QString &id);
    void setAutomatic(const QString &mode);

    Q_INVOKABLE void readPicture();
    Q_INVOKABLE void setMode(const QString &mode);
    Q_INVOKABLE void setHdr(bool on);
    Q_INVOKABLE void setVrr(bool on);
    Q_INVOKABLE void keepMode();
    Q_INVOKABLE void undoMode();
Q_SIGNALS:
    void timeChanged();
    void looksChanged();
    void behindChanged();
    void updateChanged();
    void systemChanged();
    void othersChanged();
    void pictureChanged();
    void couldNot(const QString &what);
    /// The sleep timer is over, and the device neither sleeps nor turns off.
    void staysOn();
    void wentBack();

private:
    void lookBehind();
    void tick();
    QString clock(const QDateTime &when) const;
    void power(const QString &method, bool unasked = false);
    void askProgram(const QString &program, const QStringList &arguments, const std::function<void(bool, const QByteArray &, const QString &)> &then);
    void ask(const QStringList &arguments, const std::function<void(bool, const QByteArray &, const QString &)> &then);
    void change(const QStringList &what);
    void setUpdate(const QString &state, const QString &says = {});
    void showPicture();
    void tryPicture(const QString &mode, bool hdr);
    void applyMode(const QString &mode, bool hdr);
    void apply();
    void goBack();
    QSettings m_settings;
    QString m_time, m_date, m_version, m_update = QStringLiteral("none"), m_updateVersion, m_updateSays, m_screen, m_behind;
    int m_updateDone = 0, m_keepPicture = 0, m_backTries = 0;
    QVariantList m_modes;
    QString m_hdr = QStringLiteral("no"), m_vrr = QStringLiteral("no");
    QVariantMap m_news;
    QVariantList m_others;
    QString m_automatic = QStringLiteral("install"), m_looked, m_heldBack, m_previous;
    QStringList m_added;
    bool m_knowsWhich = false, m_trial = false, m_erasing = false, m_leaving = false;
    QFileSystemWatcher m_watcher;
    QTimer m_tick, m_keep, m_soon;
    KScreen::ConfigPtr m_config;
};
