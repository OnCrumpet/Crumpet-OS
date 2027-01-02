// Playlists that a person made. Each is a file of its own in the form that other players read too (.m3u8), in
// Music/Playlists, so that it can be copied, changed elsewhere, or put there from a computer.
#pragma once
#include "library.h"
#include <QFileSystemWatcher>
#include <QObject>
#include <QTimer>
#include <QVariantMap>

class Playlists : public QObject
{
    Q_OBJECT
    /// { kind, id, name, count, cover }: the id is its name
    Q_PROPERTY(QVariantList all READ all NOTIFY changed)
public:
    Playlists(Library *library, const QString &folder, QObject *parent = nullptr);
    /// Where they are, given where music and the app's own things are.
    static QString folderIn(const QString &music, const QString &data);

    QVariantList all() const;
    /// The same with { length, songs: [{ title, by, length, number, id, there, line }] }, or nothing if it is not there any more.
    /// `line` is what stands in the file, to know the song again.
    Q_INVOKABLE QVariantMap list(const QString &name) const;
    /// Puts songs at its end, by their ids in the library, or a whole ALBUM. What it has already is left out. How many
    /// were put there, or -1 if that did not work, which is told.
    Q_INVOKABLE int add(const QString &name, const QStringList &ids);
    Q_INVOKABLE QStringList songsOfAlbum(const QString &album) const;
    /// A new one. What it is called, as not every name can be one of a file, or nothing when it could not be saved.
    Q_INVOKABLE QString make(const QString &name, const QStringList &ids = {});
    /// LINE: the song that is expected there, as the file may have changed meanwhile.
    Q_INVOKABLE bool take(const QString &name, int at, const QString &line);
    Q_INVOKABLE bool move(const QString &name, int from, int to, const QString &line);
    /// What it is called then, or nothing.
    Q_INVOKABLE QString rename(const QString &name, const QString &to);
    /// Into the bin, where Files finds it.
    Q_INVOKABLE bool remove(const QString &name);

    /// Looks again. A folder that was not there before is not watched.
    Q_INVOKABLE void look();
    /// What plays: the songs that are there now. AT is a place in the list, and after that one among these.
    QList<Library::Piece> pieces(const QString &name, int &at) const;

    struct Item { QStringList above = {}; QString line = {}; }; // What stands before it in the file is kept as it is.
    struct Sheet { QStringList top = {}; QList<Item> items = {}; QStringList below = {}; }; // `top` is about the whole list.
    static Sheet read(const QByteArray &text);
    static QByteArray write(const Sheet &sheet);
Q_SIGNALS:
    void changed();
    void couldNotSave();
    /// The list or the songs went away while somebody chose.
    void notThere();
    void renamed(const QString &from, const QString &to);
    void removed(const QString &name);
private:
    QString fileOf(const QString &name) const { return m_folder + u'/' + name + QStringLiteral(".m3u8"); }
    /// Only the name of a file, and no path.
    bool has(const QString &name) const { return m_all.contains(name); }
    QString freeName(const QString &name) const;
    QString keyOf(const QString &line) const;
    Item itemOf(const Library::Piece &piece) const;
    bool save(const QString &name, const Sheet &sheet);
    void findSongs();
    const QString m_folder;
    Library *m_library;
    QMap<QString, Sheet> m_all;
    QHash<QString, Library::Piece> m_songs; // Those of all lists that are there now, by keyOf()
    QFileSystemWatcher m_watcher;
    QTimer m_changed;
};
