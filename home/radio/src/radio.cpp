#include "radio.h"
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QDeadlineTimer>
#include <QRandomGenerator>

using namespace Qt::StringLiterals;
using stations::Station;

Radio::Radio(Library *library, Finder *finder, Deck::Wall wall, const QString &data, const QString &known, const QString &home, QObject *parent)
    : QObject(parent), m_library(library), m_finder(finder), m_kept(data + u"/kept.json"_s), m_marks(data + u"/marks.json"_s), m_deck(std::move(wall)), m_settings(data + u"/radio.conf"_s, QSettings::IniFormat)
{
    // The whole world has a name in the file, as "nothing chosen yet" is something else.
    m_country = m_settings.value("country", home).toString();
    if (m_country == "world"_L1)
        m_country.clear();
    if (QFile file(known); file.open(QIODevice::ReadOnly)) {
        const auto all = QJsonDocument::fromJson(file.readAll()).object();
        for (auto one = all.begin(); one != all.end(); ++one)
            m_known[one.key()] = one->toVariant().toStringList();
    }
    connect(&m_kept, &Kept::changed, this, &Radio::keptChanged);
    connect(&m_kept, &Kept::changed, this, &Radio::nowChanged);
    connect(&m_kept, &Kept::couldNot, this, [this] { Q_EMIT told(tr("That could not be saved. Is the storage full?")); });
    connect(&m_deck, &Deck::changed, this, [this] {
        // Not while it only waits for the next song.
        m_library->setInUse(!m_deck.folders().isEmpty() && m_deck.state() != Deck::Nothing);
        rest();
        Q_EMIT nowChanged();
        Q_EMIT moved();
    });
    connect(&m_deck, &Deck::moved, this, &Radio::moved);
    // Now and then, as a device can be turned off at the wall.
    connect(&m_deck, &Deck::moved, this, [this] {
        if (!m_deck.track().episode || qAbs(m_deck.place() - m_marked) < 15)
            return;
        m_marked = m_deck.place();
        m_marks.set(m_deck.track().id, m_marked, m_deck.length());
    });
    connect(&m_deck, &Deck::rested, this, [this](const Track &track, int place, int length) { m_marks.set(track.id, place, length); });
    connect(&m_deck, &Deck::heard, this, [this](const Track &track) { m_marks.setDone(track.id, true); });
    m_deck.setSpeed(m_settings.value("speed", 1.0).toDouble());
    connect(&m_deck, &Deck::failed, this, &Radio::failed);
    connect(&m_deck, &Deck::silent, this, [this] { Q_EMIT told(tr("It plays, but this device makes no sound right now. If it stays like that, turn it off and on again.")); });
    // Pulled out while it plays: the songs that mpv still knows are gone.
    connect(library, &Library::gone, this, [this](const QString &place) {
        if (m_deck.state() != Deck::Nothing && !m_deck.track().station && !m_deck.track().episode && m_deck.track().id.startsWith(place + u'\n'))
            m_deck.stop();
    });
    // A copy, as it forgets itself.
    const auto there = [this] { if (const auto waiting = m_waiting) waiting(); };
    connect(library, &Library::placesChanged, this, there);
    connect(library, &Library::changed, this, there);
    m_wait.setSingleShot(true);
    connect(&m_wait, &QTimer::timeout, this, [this] {
        forgetWaiting();
        Q_EMIT told(tr("That music is not there now"));
    });
    m_rest.setSingleShot(true);
    connect(&m_rest, &QTimer::timeout, this, &Radio::done);
}

void Radio::forgetWaiting()
{
    m_waiting = {};
    m_wait.stop();
    if (!m_coming.isEmpty()) {
        m_coming.clear();
        Q_EMIT nowChanged();
    }
}

void Radio::rest()
{
    if (!m_hidden || m_deck.state() == Deck::Playing || m_deck.state() == Deck::Opening)
        m_rest.stop();
    else if (!m_rest.isActive())
        m_rest.start(patience);
}

void Radio::setCountry(const QString &country)
{
    m_country = country;
    m_settings.setValue("country", country.isEmpty() ? u"world"_s : country);
    m_search.clear();
    look();
}

void Radio::setKind(const QString &kind)
{
    m_kind = kind;
    m_search.clear();
    look();
}

void Radio::setSearch(const QString &search)
{
    m_search = search.simplified();
    look();
}

void Radio::look(bool fresh)
{
    const int turn = ++m_turn;
    m_list.clear();
    m_looking = true;
    m_silent = false;
    Q_EMIT listChanged();
    const auto show = [this, turn](const QList<Station> &found, bool good) {
        if (turn != m_turn)
            return;
        m_list = found;
        m_silent = !good;
        m_looking = false;
        Q_EMIT listChanged();
    };
    if (!m_search.isEmpty()) {
        m_finder->named(m_search, [show](const QList<Station> &found, bool good) { show(stations::arrange(found, {}), good); });
        return;
    }
    const QStringList known = m_known.value(m_country, m_known.value(QString()));
    struct Heard { bool country = false, world = false; };
    const auto heard = std::make_shared<Heard>();
    m_finder->country(m_country, fresh, [this, turn, show, known, heard, kind = m_kind](const QList<Station> &all, bool good) {
        if (heard->country) { // They are shown already, and now nobody answers. The list stays as it is.
            if (turn == m_turn && !heard->world) {
                m_silent = true;
                Q_EMIT listChanged();
            }
            return;
        }
        heard->country = true;
        if (kind.isEmpty()) {
            show(stations::arrange(all, known), good);
            return;
        }
        const auto some = stations::arrange(stations::ofKind(all, kind), known);
        if (some.size() >= 12 || !good || turn != m_turn) {
            show(some, good);
            return;
        }
        // Small countries have few of one kind, so those of the world come behind. Nobody waits for them.
        if (!some.isEmpty())
            show(some, true);
        m_finder->ofKind(kind, [show, some, heard](const QList<Station> &more, bool answered) {
            heard->world = answered;
            QList<Station> list = some;
            for (const Station &one : stations::arrange(more, {}))
                if (std::none_of(some.begin(), some.end(), [&](const Station &is) { return is.id == one.id; }))
                    list << one;
            show(list, answered);
        });
    });
}

static QVariantMap about(const Station &one) { return {{u"kind"_s, u"station"_s}, {u"id"_s, one.id}, {u"name"_s, one.name}, {u"about"_s, one.about}, {u"kinds"_s, one.kinds}}; }

QVariantList Radio::list() const
{
    QVariantList out;
    for (const Station &one : m_list)
        out << about(one);
    return out;
}

QVariantList Radio::own() const
{
    QVariantList out;
    for (const Station &one : m_kept.own())
        out << about(one);
    return out;
}

QVariantList Radio::lately() const
{
    QVariantList out;
    for (const auto &one : m_kept.lately())
        if (!one.grown || (m_podcasts && m_podcasts->grown()))
            out << (one.kind == "station"_L1 ? about(one.station) : QVariantMap{{u"kind"_s, one.kind}, {u"id"_s, one.album}, {u"name"_s, one.name}, {u"about"_s, one.by}, {u"cover"_s, one.cover}});
    return out;
}

QVariantList Radio::shows() const
{
    QVariantList out;
    for (const auto &one : m_kept.shows())
        if (!one.grown || (m_podcasts && m_podcasts->grown()))
            out << QVariantMap{{u"kind"_s, u"show"_s}, {u"id"_s, one.feed}, {u"name"_s, one.name}, {u"about"_s, one.by}, {u"by"_s, one.by}, {u"cover"_s, Podcasts::coverOf(one.cover)}};
    return out;
}

void Radio::setPodcasts(Podcasts *podcasts)
{
    m_podcasts = podcasts;
    Q_EMIT keptChanged();
}

void Radio::playEpisode(int index, bool beginning)
{
    if (!m_podcasts || index < 0 || index >= m_podcasts->episodes())
        return;
    const shows::Episode &one = m_podcasts->feed().episodes[index];
    const QVariantMap show = m_podcasts->show();
    const QString feed = show[u"id"_s].toString();
    hear({.kind = u"episode"_s, .album = Podcasts::idOf(feed, one), .name = one.name, .by = show[u"name"_s].toString(), .cover = one.cover.isEmpty() ? show[u"cover"_s].toString() : Podcasts::coverOf(one.cover),
             .feed = feed, .address = one.address, .length = one.length, .grown = one.grown || show[u"grown"_s].toBool()}, beginning);
}

void Radio::playAgain(const QString &id)
{
    for (const auto &one : m_kept.lately())
        if (one.kind == "episode"_L1 && one.album == id && (!one.grown || (m_podcasts && m_podcasts->grown()))) {
            const Kept::Heard what = one; // A copy, as that list is about to change.
            hear(what, false);
            return;
        }
}

void Radio::hear(Kept::Heard what, bool beginning)
{
    ++m_choice;
    forgetWaiting();
    if (m_deck.track().episode && m_deck.track().id == what.album && m_deck.state() != Deck::Nothing) {
        if (beginning)
            m_deck.seek(0);
        m_deck.pause(false);
        return;
    }
    const Marks::Mark mark = m_marks.of(what.album);
    // A little before: one has to find the way back into what was said.
    const int from = beginning ? 0 : qMax(0, mark.at - 3);
    m_marked = from;
    m_deck.play({Track{.id = what.album, .address = m_podcasts ? m_podcasts->wayTo(what.address) : what.address, .title = what.name, .by = what.by, .album = what.by, .cover = what.cover,
                     .length = mark.length ? mark.length : what.length, .episode = true, .from = from}}, 0);
    m_kept.heard(what);
}

QVariantMap Radio::now() const
{
    static const char *const states[]{"", "opening", "playing", "paused"};
    if (!m_coming.isEmpty())
        return m_coming;
    if (m_deck.state() == Deck::Nothing)
        return {{u"state"_s, QString()}};
    const Track &track = m_deck.track();
    const QString said = track.station ? m_deck.said() : QString();
    return {{u"state"_s, QString::fromLatin1(states[m_deck.state()])}, {u"station"_s, track.station}, {u"episode"_s, track.episode}, {u"feed"_s, track.episode ? track.id.section(u'\n', 0, 0) : QString()}, {u"id"_s, track.id}, {u"name"_s, track.title}, {u"said"_s, said},
        {u"by"_s, track.by}, {u"album"_s, track.album}, {u"cover"_s, track.cover}, {u"own"_s, track.station && m_kept.isOwn(track.id)},
        {u"next"_s, m_deck.hasNext()}, {u"previous"_s, m_deck.hasPrevious()}};
}

Station Radio::known(const QString &id) const
{
    for (const auto *list : {&m_list, &m_kept.own(), &m_played})
        for (const Station &one : *list)
            if (one.id == id)
                return one;
    for (const auto &one : m_kept.lately())
        if (one.kind == "station"_L1 && one.station.id == id)
            return one.station;
    return {};
}

void Radio::playStation(const QString &id, const QString &from)
{
    QList<Station> all;
    if (from == "own"_L1)
        all = m_kept.own();
    else if (from == "lately"_L1)
        for (const auto &one : m_kept.lately())
            if (one.kind == "station"_L1)
                all << one.station;
    if (from == "list"_L1)
        all = m_list;
    QList<Track> tracks;
    int at = -1;
    for (const Station &one : std::as_const(all)) {
        if (one.id == id)
            at = int(tracks.size());
        tracks << Track{.station = true, .id = one.id, .address = one.address, .title = one.name, .by = one.about};
    }
    if (at < 0)
        return;
    ++m_choice;
    forgetWaiting();
    m_retried.clear();
    // OK on the one that is on already is to see it, and not to begin anew.
    if (m_deck.track().station && m_deck.track().id == id && m_deck.state() != Deck::Nothing) {
        m_deck.pause(false);
        return;
    }
    const Station chosen = all[at];
    m_played = all;
    m_deck.play(tracks, at);
    m_kept.heard({.kind = u"station"_s, .station = chosen});
    if (counts())
        m_finder->count(id);
}

void Radio::keep(const QString &id, bool is)
{
    if (const Station station = known(id); !station.id.isEmpty())
        m_kept.setOwn(station, is);
}

void Radio::playAlbum(const QString &id, int from, bool mixed)
{
    ++m_choice;
    forgetWaiting();
    m_library->open();
    // A shared folder or a stick can take seconds.
    QVariantMap coming = m_library->album(id);
    for (const auto &one : m_kept.lately())
        if (coming.isEmpty() && one.kind == "album"_L1 && one.album == id)
            coming = {{u"name"_s, one.name}, {u"by"_s, one.by}, {u"cover"_s, one.cover}};
    playSongs(coming, [this, id](int &) { return m_library->pieces(id); }, from, mixed);
}

void Radio::setPlaylists(Playlists *playlists)
{
    m_playlists = playlists;
    connect(playlists, &Playlists::renamed, &m_kept, &Kept::renamed);
    connect(playlists, &Playlists::removed, &m_kept, [this](const QString &name) { m_kept.renamed(name, {}); });
    connect(playlists, &Playlists::couldNotSave, &m_kept, &Kept::couldNot);
    connect(playlists, &Playlists::notThere, this, [this] { Q_EMIT told(tr("That music is not there now")); });
}

void Radio::playPlaylist(const QString &name, int from, bool mixed)
{
    if (!m_playlists)
        return;
    ++m_choice;
    forgetWaiting();
    m_library->open();
    const QVariantMap list = m_playlists->list(name);
    if (list.isEmpty()) { // Taken away by another program.
        m_kept.renamed(name, {});
        Q_EMIT told(tr("That music is not there now"));
        return;
    }
    // Some of it may be on a stick or in a folder that is only being looked at now. That is waited for, but not long: one of
    // them may be gone for good.
    constexpr int patience = 6000;
    const QDeadlineTimer until(patience);
    playSongs(list, [this, name, until, all = list[u"songs"_s].toList().size()](int &from) {
        const auto there = m_playlists ? m_playlists->pieces(name, from) : QList<Library::Piece>();
        return there.size() < all && m_library->looking() && !until.hasExpired() ? QList<Library::Piece>() : there;
    }, from, mixed,
        {.kind = u"playlist"_s, .album = name, .name = name, .cover = list[u"cover"_s].toString()});
    QTimer::singleShot(patience + 50, this, [this, choice = m_choice] { if (const auto waiting = m_waiting; waiting && choice == m_choice) waiting(); });
}

void Radio::playSongs(const QVariantMap &coming, std::function<QList<Library::Piece>(int &from)> songs, int from, bool mixed, const Kept::Heard &as)
{
    m_coming = {{u"state"_s, u"opening"_s}, {u"station"_s, false}, {u"id"_s, QString()}, {u"name"_s, coming[u"name"_s]}, {u"by"_s, coming[u"by"_s]}, {u"cover"_s, coming[u"cover"_s]}};
    Q_EMIT nowChanged();
    const auto start = [this, songs, from, mixed, as] {
        int at = from;
        auto pieces = songs(at);
        if (pieces.isEmpty())
            return false;
        if (mixed)
            std::shuffle(pieces.begin(), pieces.end(), *QRandomGenerator::global());
        // What is on the screen can be longer than what is there by now.
        begin(pieces, mixed ? 0 : qBound(0, at, int(pieces.size()) - 1), as);
        return true;
    };
    if (start())
        return;
    // Chosen from what was listened to lately: its stick or folder is only being opened now.
    m_waiting = [this, start] {
        if (start()) {
            m_waiting = {};
            m_wait.stop();
        } else if (!m_library->looking() && m_wait.remainingTime() > 3000) {
            m_wait.start(3000); // A stick needs a moment before anybody knows of it.
        }
    };
    m_wait.start(20000);
}

void Radio::begin(QList<Library::Piece> pieces, int from, const Kept::Heard &as)
{
    QStringList places;
    for (const auto &one : std::as_const(pieces))
        if (!places.contains(one.place))
            places << one.place;
    m_library->reach(places, [this, pieces, from, as, choice = m_choice](const QHash<QString, QString> &bases, const QStringList &folders, const QString &trouble) {
        if (choice != m_choice) // Something else was chosen meanwhile.
            return;
        m_coming.clear();
        QList<Track> tracks;
        int at = 0;
        for (int i = 0; i < pieces.size(); ++i) {
            const auto &one = pieces[i];
            if (!bases.contains(one.place))
                continue;
            if (i <= from)
                at = int(tracks.size());
            tracks << Track{.id = one.place + u'\n' + one.path, .address = bases[one.place] + one.path, .title = one.title, .by = one.by, .album = one.name, .cover = one.cover, .length = one.length};
        }
        if (tracks.isEmpty()) {
            Q_EMIT nowChanged();
            Q_EMIT told(trouble.isEmpty() ? tr("That music is not there now") : trouble);
            return;
        }
        const auto &first = pieces[from];
        m_deck.play(tracks, at, folders);
        // All of them mixed is no album that one could come back to.
        if (!as.kind.isEmpty()) {
            Kept::Heard heard = as;
            // Chosen before the music was read.
            for (const auto &before : m_kept.lately())
                if (heard.cover.isEmpty() && before.kind == heard.kind && before.album == heard.album)
                    heard.cover = before.cover;
            m_kept.heard(heard);
        }
        else if (std::all_of(pieces.begin(), pieces.end(), [&](const auto &one) { return one.album == first.album; }))
            m_kept.heard({.kind = u"album"_s, .album = first.album, .name = first.name, .by = first.by, .cover = first.cover});
    });
}

void Radio::failed(const Track &track)
{
    if (track.episode) {
        Q_EMIT told(tr("%1 cannot be heard right now").arg(track.title));
        return;
    }
    if (!track.station) {
        Q_EMIT told(tr("“%1” cannot be played").arg(track.title));
        return;
    }
    const auto sorry = [this, name = track.title] { Q_EMIT told(tr("%1 cannot be heard right now").arg(name)); };
    if (m_retried == track.id) {
        sorry();
        return;
    }
    // It may have moved. Radio Browser knows where to.
    m_retried = track.id;
    m_finder->again(track.id, [this, track, sorry](const QList<Station> &found, bool good) {
        if (m_deck.track().id != track.id || m_deck.state() == Deck::Playing || m_deck.state() == Deck::Opening)
            return;
        if (!good) {
            Q_EMIT told(tr("There is no answer from the internet. Is this device connected?"));
        } else if (found.isEmpty() || found[0].address == track.address) {
            sorry();
        } else {
            m_kept.moved(found[0]);
            for (Station &one : m_list)
                if (one.id == track.id)
                    one.address = found[0].address;
            m_deck.renew(track.id, found[0].address);
        }
    });
}
