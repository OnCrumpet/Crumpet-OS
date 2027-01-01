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
    /// What was chosen when the stick was made, or nothing.
    Q_PROPERTY(QVariantMap plan MEMBER m_plan NOTIFY looked)
    Q_PROPERTY(bool looking MEMBER m_looking NOTIFY looked)
    /// "writing", "checking" or "starting", and how far all of it is.
    Q_PROPERTY(QString at MEMBER m_at NOTIFY moved)
    Q_PROPERTY(int percent MEMBER m_percent NOTIFY moved)
public:
    explicit Engine(const QString &place, QObject *parent = nullptr) : QObject(parent), m_place(place) {}
    /// `more` is what the installer takes for who wants more: "remove", "outside", "files" and so on.
    Q_INVOKABLE void look(const QVariantMap &more = {});
    Q_INVOKABLE void put(const QVariantMap &disk, const QString &how, const QString &language, bool aloud, const QVariantMap &more = {});
    /// "try", "restart", "off" or "shell".
    Q_INVOKABLE void then(const QString &what);
Q_SIGNALS:
    void looked();
    void moved();
    /// What to know about it: "order" if the firmware did not put it first, "chosen" if it was not to.
    void done(const QStringList &notes);
    /// The terminal was left.
    void back();
    /// While doing `what`: the word of the installer, and what a program said.
    void failed(const QString &what, const QString &why, const QString &detail);

private:
    void ask(const QJsonObject &request);
    void hear(const QString &what, const QJsonObject &answer);
    const QString m_place;
    QVariantList m_disks;
    QString m_version, m_at;
    QVariantMap m_plan, m_more;
    bool m_looking = false, m_again = false;
    int m_percent = 0;
};
