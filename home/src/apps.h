// The apps on this device, in the groups the home screen shows, and starting them.
#pragma once
#include <QObject>
#include <QSettings>
#include <QTimer>
#include <QVariantList>
#include <KService>

class Apps : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QVariantList home MEMBER m_home NOTIFY changed)
    Q_PROPERTY(QVariantList others MEMBER m_others NOTIFY changed)
    Q_PROPERTY(QVariantList tools MEMBER m_tools NOTIFY changed)
    /// What a child may open, while one is there. The other lists are empty then.
    Q_PROPERTY(QVariantList allowed MEMBER m_allowed NOTIFY changed)
    /// The app being started, until it has a window.
    Q_PROPERTY(QVariantMap starting READ starting NOTIFY startingChanged)
public:
    explicit Apps(QObject *parent = nullptr);
    QVariantMap starting() const { return m_starting; }
    QVariantMap about(const QString &id) const;
    /// The entry a window belongs to, or an empty text.
    QString entryFor(const QString &windowName) const;
    /// The app that was starting is there, or there is no use in waiting for it.
    Q_INVOKABLE void arrived();
    /// Only `ids` can be started from now on, or everything again.
    void hold(bool on, const QStringList &ids);
    /// Every app that a child could be given: not Crumpet Market, which adds others.
    Q_INVOKABLE QVariantList forChildren() const;
    /// Their names, in the language the device has now.
    void readAgain() { m_otherLanguage = true; read(); }
    static KService::Ptr service(const QString &id);

    Q_INVOKABLE void start(const QString &id);
    /// Opens the app's page in Crumpet Market.
    Q_INVOKABLE void showInMarket(const QString &id);
    Q_INVOKABLE void move(const QString &id, int by);
    Q_INVOKABLE void addToHome(const QString &id);
    Q_INVOKABLE void removeFromHome(const QString &id);
Q_SIGNALS:
    void changed();
    void startingChanged();
    void couldNotStart(const QString &name, const QString &why);

private:
    void read();
    void save(const QStringList &row);
    void run(const KService::Ptr &service, const QList<QUrl> &urls = {});
    QSettings m_settings;
    QVariantList m_home, m_others, m_tools, m_allowed;
    QVariantMap m_starting;
    QStringList m_ids, m_row, m_removed, m_may, m_offered;
    bool m_held = false;
    bool m_otherLanguage = false;
    QHash<QString, QString> m_classes;
    QTimer m_waited;
};
