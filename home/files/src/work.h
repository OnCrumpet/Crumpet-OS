// What is done to files, one thing after the other, while the person goes on looking around. On
// this device disk.cpp does it, in the background; on the home network KIO.
#pragma once
#include "disk.h"
#include <QObject>
#include <QPointer>
#include <QQueue>
#include <QThreadPool>
#include <QTimer>
#include <memory>

class KJob;
class Network;

class Work : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    /// What is going on, and how far it is: 0 to 1, or -1 if that is not known.
    Q_PROPERTY(QString text MEMBER m_text NOTIFY changed)
    Q_PROPERTY(qreal share READ share NOTIFY changed)
    /// What takeBack() would take back, "" if nothing.
    Q_PROPERTY(QString undo READ undo NOTIFY changed)
public:
    explicit Work(Network *network, QObject *parent = nullptr);
    ~Work() override;
    bool busy() const { return m_now != nullptr; }
    qreal share() const;
    QString undo() const;

    Q_INVOKABLE void copy(const QStringList &items, const QString &folder);
    Q_INVOKABLE void move(const QStringList &items, const QString &folder);
    /// To the bin. On the network there is none: there they are gone, so ask first.
    Q_INVOKABLE void remove(const QStringList &items);
    /// Out of the bin, to where they were or for good.
    Q_INVOKABLE void putBack(const QStringList &items);
    Q_INVOKABLE void erase(const QStringList &items);
    /// For good, without the bin.
    Q_INVOKABLE void removeForGood(const QStringList &items); // "destroy" is taken: every object in QML has one.
    Q_INVOKABLE void rename(const QString &item, const QString &name);
    Q_INVOKABLE void makeFolder(const QString &folder, const QString &name);
    Q_INVOKABLE void takeBack();
    /// This one and all that wait.
    Q_INVOKABLE void stop();
Q_SIGNALS:
    void cleared();
    /// The device is too full to put these into the bin. COPIED: they were moved, and are there already.
    void binFull(const QStringList &items, bool copied);
    void changed();
    /// One line on how it ended.
    void told(const QString &text);
    /// Something is elsewhere now, or gone. PATH is where the remote may want to go, or "".
    void done(const QString &path);
private:
    enum class What { Copy, Move, Remove, PutBack, Erase, Destroy, Rename, MakeFolder, Return };
    /// How to take one step back: MADE goes to WAS, or if that is empty, to the bin or out of it.
    struct Step { QString made, was; };
    struct Task {
        What what;
        QStringList items;
        QString folder, name;
        qsizetype at = 0;
        qint64 total = 0;
        QList<Step> steps = {};
        What undoes = What::Copy;
        QStringList kept = {}; // Originals that found no room in the bin.
    };
    void add(Task task);
    void next();
    void one();
    void oneOnNet(const QString &item);
    void toNet(const QString &item, const QUrl &from);
    void landOnNet(const QString &item, const QString &name, bool isFolder, int number);
    void here(const std::function<disk::Result()> &does);
    void ended(const disk::Result &result, const QString &said = {});
    void finish(const QString &trouble);
    QString sentence(const disk::Result &result) const;
    void follow(KJob *job, const std::function<void()> &then, const std::function<bool(int)> &otherwise = {});
    void look();
    void clearAway(const QString &address, int again = 5);

    Network *m_network;
    std::unique_ptr<Task> m_now;
    QQueue<Task> m_waiting;
    QThreadPool m_pool;
    std::shared_ptr<disk::Meter> m_meter;
    QPointer<KJob> m_job;
    QTimer m_look;
    QString m_text, m_netShop;
    std::shared_ptr<disk::Workshop> m_shop;
    int m_percent = 0;
    bool m_full = false, m_incomplete = false;
    What m_undoWhat = What::Copy;
    QList<Step> m_undo;
};
