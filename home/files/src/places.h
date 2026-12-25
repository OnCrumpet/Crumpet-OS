// The first page: what came last, the folders of this device, of the home network, and what is
// plugged in.
#pragma once
#include "../../photos/src/drives.h"
#include <QFileSystemWatcher>
#include <QObject>
#include <QTimer>
#include <QVariantList>

class Network;

class Places : public QObject
{
    Q_OBJECT
    /// { id, name, cards: [{ id, path, name, about, sign, kind, picture, video }] }
    /// kind: "file", "folder", "net" for one of the network that can be taken off, or "find"
    Q_PROPERTY(QVariantList rows MEMBER m_rows NOTIFY changed)
    /// How much room there is, in words.
    Q_PROPERTY(QString room MEMBER m_room NOTIFY changed)
public:
    explicit Places(Network *network, QObject *parent = nullptr);
    /// Where something can be put: { path, name, sign }
    Q_INVOKABLE QVariantList targets() const;
    Q_INVOKABLE QString nameOf(const QString &address) const;
    Q_INVOKABLE QString folderOf(const QString &path) const;
    Q_INVOKABLE void soon() { if (!m_soon.isActive()) m_soon.start(); }
Q_SIGNALS:
    void changed();
    void cannotOpen(const QString &name);
private:
    void look();
    Network *m_network;
    Drives m_drives;
    QFileSystemWatcher m_watcher;
    QTimer m_soon;
    QVariantList m_rows;
    QString m_room;
    int m_looks = 0;
};
