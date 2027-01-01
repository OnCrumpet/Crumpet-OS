// Asks /usr/lib/crumpet-os/installer, which has administrator's rights, what disks there are, and to put the
// system on one. What can be asked and what it answers is written there.
#pragma once
#include <QJsonObject>
#include <QLocalSocket>
#include <QObject>
#include <QVariantList>

class Engine : public QObject
{
    Q_OBJECT
    /// As "look" answers.
    Q_PROPERTY(QVariantList disks MEMBER m_disks NOTIFY looked)
    Q_PROPERTY(QString version MEMBER m_version NOTIFY looked)
    Q_PROPERTY(bool looking MEMBER m_looking NOTIFY looked)
    /// "writing", "checking" or "starting", and how far all of it is.
    Q_PROPERTY(QString at MEMBER m_at NOTIFY moved)
    Q_PROPERTY(int percent MEMBER m_percent NOTIFY moved)
public:
    explicit Engine(const QString &place, QObject *parent = nullptr) : QObject(parent), m_place(place) {}
    Q_INVOKABLE void look();
    Q_INVOKABLE void put(const QVariantMap &disk, const QString &how, const QString &language, bool aloud);
    /// "try", "restart" or "off".
    Q_INVOKABLE void then(const QString &what);
Q_SIGNALS:
    void looked();
    void moved();
    /// What went wrong that does not matter for the system: "order".
    void done(const QStringList &notes);
    /// While doing `what`: the word of the installer, and what a program said.
    void failed(const QString &what, const QString &why, const QString &detail);

private:
    void ask(const QJsonObject &request);
    void hear(const QString &what, const QJsonObject &answer);
    const QString m_place;
    QVariantList m_disks;
    QString m_version, m_at;
    bool m_looking = false;
    int m_percent = 0;
};
