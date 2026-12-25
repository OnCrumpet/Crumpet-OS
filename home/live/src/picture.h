// Shows what the store holds, with mpv, through KDE's MpvQt. Qt's own player does not take the stripes out
// of interlaced pictures, which is how most HD channels from an aerial are sent.
#pragma once
#include "store.h"
#include <MpvAbstractItem>
#include <QtQml/qqmlregistration.h>
#include <memory>

class Picture : public MpvAbstractItem
{
    Q_OBJECT
    /// The first picture of the channel is there, or its sound for a radio station.
    Q_PROPERTY(bool seen MEMBER m_seen NOTIFY seenChanged)
    /// { id, kind, code, name, chosen, described }: other sound, and subtitles
    Q_PROPERTY(QVariantList tracks MEMBER m_tracks NOTIFY tracksChanged)
    /// Something lies over the lower part. Captions there would be two texts in one place.
    Q_PROPERTY(bool covered READ covered WRITE setCovered NOTIFY coveredChanged)
public:
    explicit Picture(QQuickItem *parent = nullptr);
    ~Picture() override;
    /// Begins at this place of it. CAPTIONS: it can have some as North America sends them.
    void show(const std::shared_ptr<Store> &store, qint64 place, bool captions);
    void clear();
    /// Closes a store that it showed, once mpv knows what comes instead. Before that it would take it for the
    /// end of the next one.
    void letGo(const std::shared_ptr<Store> &store);
    void setPaused(bool is);
    bool seen() const { return m_seen; }
    bool covered() const { return m_covered; }
    void setCovered(bool is);
    /// Which place of the store is on the screen, more or less.
    qint64 place() const;
    /// KIND: "audio" or "sub". ID 0: none. What is chosen holds for the next channels too, as far as they have it.
    Q_INVOKABLE void choose(const QString &kind, int id);
    struct Source;
Q_SIGNALS:
    void seenChanged();
    void tracksChanged();
    void coveredChanged();
    /// It cannot go on from here.
    void ended();
private:
    void readTracks(const QVariant &list);
    void prefer();
    std::shared_ptr<Source> m_source;
    /// What somebody chose, by language and for whom, since numbers are of one channel only.
    QString m_sound;
    int m_sub = 0, m_tries = 0;
    bool m_seen = false, m_current = false, m_loaded = false, m_listed = false, m_captions = false, m_described = false, m_covered = false;
    double m_ahead = 0;
    int m_shows = 0;
    QVariantList m_tracks;
};
