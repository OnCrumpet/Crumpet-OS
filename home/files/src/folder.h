// What is in one folder: of this device, of a stick, of the home network, or what was deleted.
#pragma once
#include "disk.h"
#include <QAbstractListModel>
#include <QFileSystemWatcher>
#include <QPointer>
#include <QSet>
#include <QTimer>

class KJob;
class Network;

class Folder : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(QString path MEMBER m_path NOTIFY opened)
    Q_PROPERTY(QString title READ title NOTIFY opened)
    Q_PROPERTY(bool looking MEMBER m_looking NOTIFY changed)
    /// Why nothing can be shown, "" if it can.
    Q_PROPERTY(QString trouble MEMBER m_trouble NOTIFY changed)
    Q_PROPERTY(bool wantsPassword MEMBER m_wantsPassword NOTIFY changed)
    /// Files can be put in here.
    Q_PROPERTY(bool takes READ takes NOTIFY changed)
    Q_PROPERTY(int count READ count NOTIFY changed)
    Q_PROPERTY(QStringList chosen READ chosen NOTIFY chosenChanged)
    Q_PROPERTY(QString chosenSize READ chosenSize NOTIFY chosenChanged)
    /// "name", "new" or "size". It is remembered, as is the next one.
    Q_PROPERTY(QString order READ order WRITE setOrder NOTIFY changed)
    Q_PROPERTY(bool hidden READ hidden WRITE setHidden NOTIFY changed)
    Q_PROPERTY(bool onlyFolders MEMBER m_onlyFolders)
public:
    enum Role { Item = Qt::UserRole, Chosen };
    explicit Folder(QObject *parent = nullptr);
    ~Folder() override;
    static void use(Network *network) { s_network = network; }

    int rowCount(const QModelIndex &parent = {}) const override { return parent.isValid() ? 0 : count(); }
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override { return {{Item, "item"}, {Chosen, "marked"}}; }

    Q_INVOKABLE void open(const QString &path);
    Q_INVOKABLE void close();
    Q_INVOKABLE void again();
    /// { path, name, folder, sign, size, when, from, picture, video, fixed }
    Q_INVOKABLE QVariantMap at(int index) const;
    Q_INVOKABLE int indexOf(const QString &path) const;
    /// The folder around this one, "" where that is not for people.
    Q_INVOKABLE QString above() const;
    Q_INVOKABLE void choose(int index);
    Q_INVOKABLE void chooseAll();
    Q_INVOKABLE void chooseNone();

    QString title() const;
    bool takes() const;
    int count() const { return int(m_items.size()); }
    QStringList chosen() const;
    QString chosenSize() const;
    QString order() const;
    void setOrder(const QString &order);
    bool hidden() const;
    void setHidden(bool hidden);
Q_SIGNALS:
    void opened();
    void changed();
    void chosenChanged();
    /// The list was read: the remote is to go where it was.
    void filled();
private:
    struct Thing { disk::Entry entry; QString from; };
    void read();
    void readNet();
    void fill(QList<Thing> things, const QString &trouble = {});
    static Network *s_network;
    QString m_path, m_trouble;
    QList<Thing> m_items;
    QSet<QString> m_chosen;
    QFileSystemWatcher m_watcher;
    QTimer m_soon;
    QPointer<KJob> m_job;
    int m_reading = 0; // Only the answer to the last question counts.
    bool m_looking = false, m_wantsPassword = false, m_onlyFolders = false;
};
