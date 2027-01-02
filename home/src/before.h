// The system that Crumpet OS was installed from and stands beside: its files can come over, and then it can go and leave
// its room to ours (crumpet-os-old-system).
#pragma once
#include <QJsonObject>
#include <QObject>

class Before : public QObject
{
    Q_OBJECT
    /// Empty if there is none, or none any more.
    Q_PROPERTY(QString name READ name NOTIFY changed)
    /// Empty, "moving": our files are on their way to its place, or "restart": that takes a restart.
    Q_PROPERTY(QString state READ state NOTIFY changed)
    /// Of the copy, or of what is moving.
    Q_PROPERTY(int percent MEMBER m_percent NOTIFY changed)
    /// What we would get, in bytes, and why it cannot be had: "room" if our files need more than that.
    Q_PROPERTY(double gets READ gets NOTIFY changed)
    Q_PROPERTY(QString why READ why NOTIFY changed)
    Q_PROPERTY(bool encrypted READ encrypted NOTIFY changed)
    /// Its files can be read at all.
    Q_PROPERTY(bool readable READ readable NOTIFY changed)
    /// They came over once already.
    Q_PROPERTY(bool copied READ copied NOTIFY changed)
    /// "copy" or "remove", while that is done.
    Q_PROPERTY(QString busy MEMBER m_busy NOTIFY changed)
public:
    explicit Before(QObject *parent = nullptr);
    QString name() const { return m_is["name"].toString(); }
    QString state() const { return m_is["state"].toString(); }
    double gets() const { return m_is["gets"].toDouble(); }
    QString why() const { return m_is["why"].toString(); }
    bool encrypted() const { return m_is["encrypted"].toBool(); }
    bool readable() const { return m_is["readable"].toBool(); }
    bool copied() const { return m_is["copied"].toBool(); }
    Q_INVOKABLE void look();
    Q_INVOKABLE void copy(const QString &passphrase);
    Q_INVOKABLE void remove();
Q_SIGNALS:
    void changed();
    /// Into this folder of theirs.
    void came(const QString &folder);
    /// It is gone, and our files begin to move.
    void removed();
    /// In a word, with what it says about that: "passphrase", "full", "read", "empty", "used", "busy", "room", "asked"...
    void couldNot(const QString &what, const QString &why, const QJsonObject &detail);
private:
    void run(const QString &what, const QByteArray &line);
    QString m_program, m_busy;
    QJsonObject m_is;
    int m_percent = 0;
};
