// The photos and videos there are, by the place they are in. Looked for in the background: a full
// stick takes a while, and what was found so far can already be seen.
#pragma once
#include "drives.h"
#include "read.h"
#include <QFileSystemWatcher>
#include <QHash>
#include <QSettings>
#include <QThreadPool>
#include <QVariantList>
#include <atomic>
#include <memory>

class Library : public QObject
{
    Q_OBJECT
    /// { id, name, looking, albums: [{ id, name, about, count, cover, video, turn }] }  The last three are for its picture.
    Q_PROPERTY(QVariantList places READ places NOTIFY placesChanged)
    /// The album that is open: how many are in it, and how many rows its grid has.
    Q_PROPERTY(QString album READ album NOTIFY opened)
    Q_PROPERTY(QString title MEMBER m_title NOTIFY opened)
    Q_PROPERTY(int count READ count NOTIFY opened)
    Q_PROPERTY(int rows READ rows NOTIFY opened)
    /// { label, index } for each month in it.
    Q_PROPERTY(QVariantList months MEMBER m_months NOTIFY opened)
    Q_PROPERTY(bool oldestFirst READ oldestFirst WRITE setOldestFirst NOTIFY opened)
public:
    static constexpr int columns = 5;
    explicit Library(QObject *parent = nullptr);
    /// Opens the folder of a file that another program wants to have shown, or a folder.
    void show(const QString &path);
    ~Library() override;
    QVariantList places() const;
    QString album() const { return m_place.isEmpty() ? QString() : m_place + u'\n' + m_folder; }
    int rows() const { return int(m_grid.size()); }
    int count() const { return int(m_open.size()); }
    bool oldestFirst() const { return m_oldestFirst; }
    void setOldestFirst(bool oldest);

    Q_INVOKABLE void open(const QString &album);
    Q_INVOKABLE void close();
    /// { path, name, video, when, folder, turn }
    Q_INVOKABLE QVariantMap at(int index) const;
    /// { head, first, count, heads }: a row of the grid, and how many headings come before it.
    Q_INVOKABLE QVariantMap row(int row) const;
    Q_INVOKABLE int rowOf(int index) const;
    /// The row that is Y under the top of the grid, for these heights of a heading and of photos.
    Q_INVOKABLE int rowAt(qreal y, qreal head, qreal photos) const;
    /// The photo above (BY is -1) or below (1) this one, or -1.
    Q_INVOKABLE int beside(int index, int by) const;
    Q_INVOKABLE int indexOf(const QString &path) const;
    /// Turns it a quarter to the right, here and not in the file. It is remembered on this device.
    Q_INVOKABLE void turn(int index);
Q_SIGNALS:
    void placesChanged();
    void opened();
    /// The place the open album was in is gone.
    void lost(const QString &name);
    void cannotOpen(const QString &name);
    /// The file another program asked for has been found.
    void asked(int index);
private:
    struct Place {
        QString id, name;
        QStringList folders = {};
        QList<reading::Album> albums = {};
        bool looking = true;
        std::shared_ptr<std::atomic_bool> stop = std::make_shared<std::atomic_bool>(false);
    };
    /// AGAIN: something changed there, and what is known already stays until all is found.
    void look(Place place, bool again = false);
    void found(const QString &id, const std::shared_ptr<std::atomic_bool> &stop, const QList<reading::Item> &items, const QStringList &folders, bool last);
    void refresh();
    void drivesChanged();
    Place *place(const QString &id);
    static QString keyOf(const reading::Item &item);

    Drives m_drives;
    QFileSystemWatcher m_watcher; // Of this device's folders: a phone or the browser may add to them.
    QTimer m_changed;
    QList<Place> m_places;
    QThreadPool m_pool;
    QSettings m_settings;
    QString m_place, m_folder, m_title, m_asked;
    QList<reading::Item> m_open;
    QList<reading::Row> m_grid;
    QList<int> m_heads; // For each row, how many headings come before it.
    QVariantList m_months;
    bool m_oldestFirst = false;
};
