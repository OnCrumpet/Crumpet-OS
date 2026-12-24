// The device itself: the time, the version, updates, the picture, and turning it off.
#pragma once
#include <KScreen/Config>
#include <QDateTime>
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
    Q_PROPERTY(bool suggests READ suggests WRITE setSuggests NOTIFY looksChanged)
    /// "x86_64" or "arm64".
    Q_PROPERTY(QString machine READ machine CONSTANT)
    Q_PROPERTY(qreal size READ size WRITE setSize NOTIFY looksChanged)
    Q_PROPERTY(QString version MEMBER m_version CONSTANT)
    /// "none" (this is not Crumpet OS), "idle", "checking", "available", "installing",
    /// "restart" or "failed".
    Q_PROPERTY(QString update MEMBER m_update NOTIFY updateChanged)
    Q_PROPERTY(QString updateVersion MEMBER m_updateVersion NOTIFY updateChanged)
    Q_PROPERTY(QString updateSays MEMBER m_updateSays NOTIFY updateChanged)
    Q_PROPERTY(int updateDone MEMBER m_updateDone NOTIFY updateChanged)
    Q_PROPERTY(QVariantList modes MEMBER m_modes NOTIFY pictureChanged)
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
    static QString machine() { return QSysInfo::currentCpuArchitecture(); }
    /// The language or the country is another one now.
    void speakAgain();
    qreal size() const { return qBound(0.8, m_settings.value("size", 1.0).toDouble(), 1.6); }
    void setSize(qreal size);

    Q_INVOKABLE QStringList regions() const;
    Q_INVOKABLE QVariantList zonesIn(const QString &region) const;
    Q_INVOKABLE void setZone(const QString &zone);

    Q_INVOKABLE void sleep() { power(QStringLiteral("Suspend")); }
    Q_INVOKABLE void restart() { power(QStringLiteral("Reboot")); }
    Q_INVOKABLE void turnOff() { power(QStringLiteral("PowerOff")); }
    /// Back to Plasma Bigscreen, from now on.
    Q_INVOKABLE void useBigscreen();

    Q_INVOKABLE void checkForUpdate();
    Q_INVOKABLE void installUpdate();

    Q_INVOKABLE void readPicture();
    Q_INVOKABLE void setMode(const QString &mode);
    Q_INVOKABLE void keepMode();
    Q_INVOKABLE void undoMode();
Q_SIGNALS:
    void timeChanged();
    void looksChanged();
    void updateChanged();
    void pictureChanged();
    void couldNot(const QString &what);

private:
    void tick();
    QString clock(const QDateTime &when) const;
    void power(const QString &method);
    void ask(const QStringList &arguments, const std::function<void(bool, const QByteArray &, const QString &)> &then);
    void setUpdate(const QString &state, const QString &says = {});
    void showPicture();
    void applyMode(const QString &mode);
    void goBack();
    QSettings m_settings;
    QString m_time, m_date, m_version, m_update = QStringLiteral("none"), m_updateVersion, m_updateSays, m_screen;
    int m_updateDone = 0, m_keepPicture = 0, m_backTries = 0;
    QVariantList m_modes;
    QTimer m_tick, m_keep;
    KScreen::ConfigPtr m_config;
};
