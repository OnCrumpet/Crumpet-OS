#include "dlna.h"
#include "stage.h"
#include "xml.h"
#include <QDateTime>
#include <QPointer>
#include <QUuid>

using namespace Qt::StringLiterals;

// Each service: its actions, with what goes in and comes out, and the variable each belongs to.
struct Arg { const char *name; bool in; const char *about; };
struct Action { const char *name; QList<Arg> args; };
static const Arg instance{"InstanceID", true, "A_ARG_TYPE_InstanceID"}, channel{"Channel", true, "A_ARG_TYPE_Channel"};

static const QHash<QString, QList<Action>> &services()
{
    static const QHash<QString, QList<Action>> all{
        {u"AVTransport"_s, {
            {"SetAVTransportURI", {instance, {"CurrentURI", true, "AVTransportURI"}, {"CurrentURIMetaData", true, "AVTransportURIMetaData"}}},
            {"SetNextAVTransportURI", {instance, {"NextURI", true, "NextAVTransportURI"}, {"NextURIMetaData", true, "NextAVTransportURIMetaData"}}},
            {"GetMediaInfo", {instance, {"NrTracks", false, "NumberOfTracks"}, {"MediaDuration", false, "CurrentMediaDuration"}, {"CurrentURI", false, "AVTransportURI"},
                              {"CurrentURIMetaData", false, "AVTransportURIMetaData"}, {"NextURI", false, "NextAVTransportURI"}, {"NextURIMetaData", false, "NextAVTransportURIMetaData"},
                              {"PlayMedium", false, "PlaybackStorageMedium"}, {"RecordMedium", false, "RecordStorageMedium"}, {"WriteStatus", false, "RecordMediumWriteStatus"}}},
            {"GetTransportInfo", {instance, {"CurrentTransportState", false, "TransportState"}, {"CurrentTransportStatus", false, "TransportStatus"}, {"CurrentSpeed", false, "TransportPlaySpeed"}}},
            {"GetPositionInfo", {instance, {"Track", false, "CurrentTrack"}, {"TrackDuration", false, "CurrentTrackDuration"}, {"TrackMetaData", false, "CurrentTrackMetaData"},
                                 {"TrackURI", false, "CurrentTrackURI"}, {"RelTime", false, "RelativeTimePosition"}, {"AbsTime", false, "AbsoluteTimePosition"},
                                 {"RelCount", false, "RelativeCounterPosition"}, {"AbsCount", false, "AbsoluteCounterPosition"}}},
            {"GetDeviceCapabilities", {instance, {"PlayMedia", false, "PossiblePlaybackStorageMedia"}, {"RecMedia", false, "PossibleRecordStorageMedia"}, {"RecQualityModes", false, "PossibleRecordQualityModes"}}},
            {"GetTransportSettings", {instance, {"PlayMode", false, "CurrentPlayMode"}, {"RecQualityMode", false, "CurrentRecordQualityMode"}}},
            {"GetCurrentTransportActions", {instance, {"Actions", false, "CurrentTransportActions"}}},
            {"Stop", {instance}},
            {"Play", {instance, {"Speed", true, "TransportPlaySpeed"}}},
            {"Pause", {instance}},
            {"Seek", {instance, {"Unit", true, "A_ARG_TYPE_SeekMode"}, {"Target", true, "A_ARG_TYPE_SeekTarget"}}},
            {"Next", {instance}},
            {"Previous", {instance}}}},
        {u"RenderingControl"_s, {
            {"ListPresets", {instance, {"CurrentPresetNameList", false, "PresetNameList"}}},
            {"SelectPreset", {instance, {"PresetName", true, "A_ARG_TYPE_PresetName"}}},
            {"GetMute", {instance, channel, {"CurrentMute", false, "Mute"}}},
            {"SetMute", {instance, channel, {"DesiredMute", true, "Mute"}}},
            {"GetVolume", {instance, channel, {"CurrentVolume", false, "Volume"}}},
            {"SetVolume", {instance, channel, {"DesiredVolume", true, "Volume"}}}}},
        {u"ConnectionManager"_s, {
            {"GetProtocolInfo", {{"Source", false, "SourceProtocolInfo"}, {"Sink", false, "SinkProtocolInfo"}}},
            {"GetCurrentConnectionIDs", {{"ConnectionIDs", false, "CurrentConnectionIDs"}}},
            {"GetCurrentConnectionInfo", {{"ConnectionID", true, "A_ARG_TYPE_ConnectionID"}, {"RcsID", false, "A_ARG_TYPE_RcsID"}, {"AVTransportID", false, "A_ARG_TYPE_AVTransportID"},
                                          {"ProtocolInfo", false, "A_ARG_TYPE_ProtocolInfo"}, {"PeerConnectionManager", false, "A_ARG_TYPE_ConnectionManager"},
                                          {"PeerConnectionID", false, "A_ARG_TYPE_ConnectionID"}, {"Direction", false, "A_ARG_TYPE_Direction"}, {"Status", false, "A_ARG_TYPE_ConnectionStatus"}}}}}};
    return all;
}

static QString kindOf(const QString &service) { return u"urn:schemas-upnp-org:service:%1:1"_s.arg(service); }

// Everything that mpv plays and that senders have names for.
static QString plays()
{
    QStringList all;
    for (const auto *mime : {"video/mp4", "video/mpeg", "video/x-matroska", "video/webm", "video/quicktime", "video/x-msvideo", "video/avi", "video/x-ms-wmv", "video/vnd.dlna.mpeg-tts",
                             "video/mp2t", "video/3gpp", "video/ogg", "video/x-flv", "application/vnd.apple.mpegurl", "application/x-mpegurl", "application/dash+xml",
                             "audio/mpeg", "audio/mp4", "audio/x-m4a", "audio/aac", "audio/vnd.dlna.adts", "audio/flac", "audio/x-flac", "audio/ogg", "audio/wav", "audio/x-wav",
                             "audio/x-ms-wma", "audio/webm", "audio/L16;rate=44100;channels=2", "audio/L16;rate=48000;channels=2",
                             "image/jpeg", "image/png", "image/gif", "image/webp", "image/bmp"})
        all << u"http-get:*:%1:*"_s.arg(QLatin1StringView(mime));
    return all.join(u',');
}

/// The service's own description, which senders read before they ask for anything.
static QByteArray describe(const QString &service)
{
    static const QHash<QString, QString> types{{u"Mute"_s, u"boolean"_s}, {u"Volume"_s, u"ui2"_s}, {u"A_ARG_TYPE_InstanceID"_s, u"ui4"_s}, {u"NumberOfTracks"_s, u"ui4"_s},
        {u"CurrentTrack"_s, u"ui4"_s}, {u"RelativeCounterPosition"_s, u"i4"_s}, {u"AbsoluteCounterPosition"_s, u"i4"_s}, {u"A_ARG_TYPE_ConnectionID"_s, u"i4"_s},
        {u"A_ARG_TYPE_RcsID"_s, u"i4"_s}, {u"A_ARG_TYPE_AVTransportID"_s, u"i4"_s}};
    static const QHash<QString, QStringList> allowed{{u"TransportState"_s, {u"STOPPED"_s, u"PLAYING"_s, u"PAUSED_PLAYBACK"_s, u"TRANSITIONING"_s, u"NO_MEDIA_PRESENT"_s}},
        {u"TransportStatus"_s, {u"OK"_s, u"ERROR_OCCURRED"_s}}, {u"TransportPlaySpeed"_s, {u"1"_s}}, {u"CurrentPlayMode"_s, {u"NORMAL"_s}},
        {u"A_ARG_TYPE_SeekMode"_s, {u"REL_TIME"_s, u"ABS_TIME"_s}}, {u"A_ARG_TYPE_Channel"_s, {u"Master"_s}}, {u"A_ARG_TYPE_PresetName"_s, {u"FactoryDefaults"_s}},
        {u"A_ARG_TYPE_Direction"_s, {u"Input"_s, u"Output"_s}}, {u"A_ARG_TYPE_ConnectionStatus"_s, {u"OK"_s, u"Unknown"_s}}};
    static const QStringList evented{u"LastChange"_s, u"SourceProtocolInfo"_s, u"SinkProtocolInfo"_s, u"CurrentConnectionIDs"_s};
    QString text = u"<?xml version=\"1.0\" encoding=\"utf-8\"?>\n<scpd xmlns=\"urn:schemas-upnp-org:service-1-0\"><specVersion><major>1</major><minor>0</minor></specVersion><actionList>"_s;
    QStringList known;
    for (const Action &action : services()[service]) {
        text += u"<action><name>%1</name><argumentList>"_s.arg(QLatin1StringView(action.name));
        for (const Arg &arg : action.args) {
            text += u"<argument><name>%1</name><direction>%2</direction><relatedStateVariable>%3</relatedStateVariable></argument>"_s
                        .arg(QLatin1StringView(arg.name), arg.in ? u"in"_s : u"out"_s, QLatin1StringView(arg.about));
            if (!known.contains(QLatin1StringView(arg.about)))
                known << QLatin1StringView(arg.about);
        }
        text += u"</argumentList></action>"_s;
    }
    if (service != "ConnectionManager"_L1)
        known << u"LastChange"_s;
    text += u"</actionList><serviceStateTable>"_s;
    for (const QString &name : std::as_const(known)) {
        text += u"<stateVariable sendEvents=\"%1\"><name>%2</name><dataType>%3</dataType>"_s.arg(evented.contains(name) ? u"yes"_s : u"no"_s, name, types.value(name, u"string"_s));
        if (name == "Volume"_L1)
            text += u"<allowedValueRange><minimum>0</minimum><maximum>100</maximum><step>1</step></allowedValueRange>"_s;
        if (const QStringList values = allowed.value(name); !values.isEmpty())
            text += u"<allowedValueList><allowedValue>%1</allowedValue></allowedValueList>"_s.arg(values.join(u"</allowedValue><allowedValue>"_s));
        text += u"</stateVariable>"_s;
    }
    return (text + u"</serviceStateTable></scpd>"_s).toUtf8();
}

static QByteArray reply(const QByteArray &state, const QByteArray &body = {}, const QByteArray &more = {})
{
    return "HTTP/1.1 " + state + "\r\nServer: Linux UPnP/1.0 CrumpetCast/1\r\nConnection: close\r\nEXT:\r\n" + more
        + (body.isEmpty() ? QByteArray() : "Content-Type: text/xml; charset=\"utf-8\"\r\n") + "Content-Length: " + QByteArray::number(body.size()) + "\r\n\r\n" + body;
}

QStringList Dlna::kinds(const QString &id)
{
    return {u"upnp:rootdevice"_s, u"uuid:"_s + id, u"urn:schemas-upnp-org:device:MediaRenderer:1"_s, kindOf(u"AVTransport"_s), kindOf(u"RenderingControl"_s), kindOf(u"ConnectionManager"_s)};
}

Dlna::Dlna(Stage *stage, const QString &tv, const QString &id, QObject *parent)
    : QObject(parent)
    , m_stage(stage)
    , m_tv(tv)
    , m_id(id)
{
    // The specification asks for no more than five of these a second.
    m_soon.setSingleShot(true);
    m_soon.setInterval(200);
    connect(&m_soon, &QTimer::timeout, this, &Dlna::tell);
    const auto soon = [this] { if (!m_soon.isActive()) m_soon.start(); };
    connect(stage, &Stage::changed, this, soon);
    connect(stage, &Stage::turned, this, [this, soon] {
        // Another way in took over, or it is over.
        const auto &items = m_stage->items();
        m_ours = !items.isEmpty() && items[m_stage->at()].url == m_chosen.url;
        soon();
    });
    connect(stage, &Stage::failed, this, [this] { m_bad = true; });
    connect(stage->player(), &Player::finished, this, [this, soon] {
        if (m_ours && !m_next.url.isEmpty()) {
            m_chosen = std::exchange(m_next, {});
            m_about = std::exchange(m_nextAbout, {});
            play(m_from);
        }
        soon();
    });
}

void Dlna::sendAway() { m_listeners.clear(); }

QString Dlna::state() const
{
    if (m_chosen.url.isEmpty())
        return u"NO_MEDIA_PRESENT"_s;
    if (m_asks)
        return u"TRANSITIONING"_s;
    if (!m_ours)
        return u"STOPPED"_s;
    switch (m_stage->player()->state()) {
    case Player::Loading: return u"TRANSITIONING"_s;
    case Player::Playing: return u"PLAYING"_s;
    case Player::Paused: return u"PAUSED_PLAYBACK"_s;
    case Player::Idle: break;
    }
    return u"STOPPED"_s;
}

static Item readChosen(const QString &address, const QString &about)
{
    const xml::About said = xml::readAbout(about);
    Item item;
    item.url = QUrl(address.trimmed(), QUrl::TolerantMode);
    item.title = rules::plain(said.title, 120);
    item.mime = said.mime.contains(u'/') ? said.mime
        : said.kind.startsWith("object.item.imageItem"_L1) ? u"image/*"_s : said.kind.startsWith("object.item.audioItem"_L1) ? u"audio/*"_s : u"video/*"_s;
    // The live screen of a computer never comes this way.
    if (rules::isScreen(item))
        item.mime = u"video/*"_s;
    return item;
}

int Dlna::play(const QHostAddress &from)
{
    if (m_chosen.url.isEmpty())
        return 701;
    m_asks = true;
    m_bad = false;
    m_from = from;
    m_stage->show({from, tr("A phone or computer")}, {m_chosen}, 0, [this, now = ++m_try](const QString &why) {
        // Many senders press twice. Only the last time counts.
        if (now != m_try)
            return;
        m_asks = false;
        m_bad = !why.isEmpty();
        m_soon.start();
    });
    // The question at the TV takes longer than a sender waits. It sees what became of it in the state.
    return 0;
}

void Dlna::takeBack(const QHostAddress &from)
{
    if (!m_asks)
        return;
    ++m_try;
    m_asks = false;
    // Another who was let in may choose, and that leaves the question about this one alone.
    if (from == m_from)
        m_stage->guests()->withdraw(from);
}

bool Dlna::mayKnow(const QHostAddress &from) const
{
    return m_stage->guests()->knows(from) || ((from == m_from || m_from.isNull()) && !m_stage->busy());
}

int Dlna::act(const QString &service, const QString &name, const QHash<QString, QString> &with, const QHostAddress &from, Values *out)
{
    Player *player = m_stage->player();
    const auto give = [&](const QString &what, const QString &value) { out->emplace_back(what, value); };
    const bool in = m_stage->guests()->knows(from), mine = mayKnow(from);
    if (service == "ConnectionManager"_L1) {
        if (name == "GetProtocolInfo"_L1) {
            give(u"Source"_s, {});
            give(u"Sink"_s, plays());
        } else if (name == "GetCurrentConnectionIDs"_L1) {
            give(u"ConnectionIDs"_s, u"0"_s);
        } else {
            if (with.value(u"ConnectionID"_s) != "0"_L1)
                return 706;
            for (const auto &[what, value] : {std::pair{u"RcsID"_s, u"0"_s}, {u"AVTransportID"_s, u"0"_s}, {u"ProtocolInfo"_s, QString()}, {u"PeerConnectionManager"_s, QString()},
                                              {u"PeerConnectionID"_s, u"-1"_s}, {u"Direction"_s, u"Input"_s}, {u"Status"_s, u"OK"_s}})
                give(what, value);
        }
        return 0;
    }
    if (with.value(u"InstanceID"_s) != "0"_L1)
        return service == "AVTransport"_L1 ? 718 : 702;
    if (name == "SetAVTransportURI"_L1) {
        const Item item = readChosen(with.value(u"CurrentURI"_s), with.value(u"CurrentURIMetaData"_s));
        if (!item.url.isEmpty() && !rules::mayFetch(item.url, {}))
            return 716;
        // Someone who was not let in must not change what another has chosen, or stop it.
        if (!in && (m_ours || m_asks) && from != m_from)
            return 701;
        takeBack(from);
        const bool goesOn = in && m_ours && player->state() == Player::Playing;
        m_chosen = item;
        m_about = with.value(u"CurrentURIMetaData"_s);
        m_next = {};
        m_nextAbout.clear();
        m_ours = m_bad = false;
        m_from = from;
        m_soon.start();
        // Players that go from song to song only say what is next, and expect it to go on.
        return goesOn && !item.url.isEmpty() ? play(from) : 0;
    }
    if (name == "Play"_L1) {
        if (m_ours && player->state() == Player::Paused && m_stage->guests()->isIn(from)) {
            player->pause(false);
            return 0;
        }
        if (m_ours && m_stage->busy() && in)
            return 0;
        return from == m_from || in ? play(from) : 701;
    }
    if (name == "GetTransportInfo"_L1) {
        give(u"CurrentTransportState"_s, mine ? state() : u"STOPPED"_s);
        give(u"CurrentTransportStatus"_s, mine && m_bad ? u"ERROR_OCCURRED"_s : u"OK"_s);
        give(u"CurrentSpeed"_s, u"1"_s);
        return 0;
    }
    const QString length = rules::clock(mine && m_ours ? player->length() : 0), at = rules::clock(mine && m_ours ? player->at() : 0);
    const QString address = mine ? m_chosen.url.toString(QUrl::FullyEncoded) : QString(), about = mine ? m_about : QString();
    if (name == "GetPositionInfo"_L1) {
        for (const auto &[what, value] : {std::pair{u"Track"_s, address.isEmpty() ? u"0"_s : u"1"_s}, {u"TrackDuration"_s, length}, {u"TrackMetaData"_s, about}, {u"TrackURI"_s, address},
                                          {u"RelTime"_s, at}, {u"AbsTime"_s, at}, {u"RelCount"_s, u"2147483647"_s}, {u"AbsCount"_s, u"2147483647"_s}})
            give(what, value);
        return 0;
    }
    if (name == "GetMediaInfo"_L1) {
        for (const auto &[what, value] : {std::pair{u"NrTracks"_s, address.isEmpty() ? u"0"_s : u"1"_s}, {u"MediaDuration"_s, length}, {u"CurrentURI"_s, address}, {u"CurrentURIMetaData"_s, about},
                                          {u"NextURI"_s, mine ? m_next.url.toString(QUrl::FullyEncoded) : QString()}, {u"NextURIMetaData"_s, mine ? m_nextAbout : QString()},
                                          {u"PlayMedium"_s, u"NETWORK"_s}, {u"RecordMedium"_s, u"NOT_IMPLEMENTED"_s}, {u"WriteStatus"_s, u"NOT_IMPLEMENTED"_s}})
            give(what, value);
        return 0;
    }
    if (name == "GetDeviceCapabilities"_L1) {
        give(u"PlayMedia"_s, u"NETWORK"_s);
        give(u"RecMedia"_s, u"NOT_IMPLEMENTED"_s);
        give(u"RecQualityModes"_s, u"NOT_IMPLEMENTED"_s);
        return 0;
    }
    if (name == "GetTransportSettings"_L1) {
        give(u"PlayMode"_s, u"NORMAL"_s);
        give(u"RecQualityMode"_s, u"NOT_IMPLEMENTED"_s);
        return 0;
    }
    if (name == "GetCurrentTransportActions"_L1) {
        give(u"Actions"_s, m_chosen.url.isEmpty() ? QString() : u"Play,Pause,Stop,Seek"_s);
        return 0;
    }
    if (name == "ListPresets"_L1) {
        give(u"CurrentPresetNameList"_s, u"FactoryDefaults"_s);
        return 0;
    }
    if (name == "SelectPreset"_L1)
        return 0;
    if (name == "GetVolume"_L1) {
        give(u"CurrentVolume"_s, QString::number(qRound(player->volume() * 100)));
        return 0;
    }
    if (name == "GetMute"_L1) {
        give(u"CurrentMute"_s, player->muted() ? u"1"_s : u"0"_s);
        return 0;
    }

    // From here on it changes what others see. Some set the volume before they were let in: that is
    // no reason for them to give up, so it says yes and does nothing.
    if (name == "Stop"_L1) {
        if (from == m_from)
            takeBack(from);
        // Also when another chose something since.
        m_stage->guests()->withdraw(from);
    }
    if (!m_stage->guests()->isIn(from))
        return service == "RenderingControl"_L1 || name == "Stop"_L1 ? 0 : 701;
    if (name == "SetVolume"_L1) {
        bool good = false;
        const int to = with.value(u"DesiredVolume"_s).toInt(&good);
        if (!good || to < 0 || to > 100)
            return 601;
        player->setVolume(to / 100.0);
    } else if (name == "SetMute"_L1) {
        const QString to = with.value(u"DesiredMute"_s).toLower();
        player->setMuted(to == "1"_L1 || to == "true"_L1 || to == "yes"_L1);
    } else if (name == "SetNextAVTransportURI"_L1) {
        const Item item = readChosen(with.value(u"NextURI"_s), with.value(u"NextURIMetaData"_s));
        if (!item.url.isEmpty() && !rules::mayFetch(item.url, {}))
            return 716;
        m_next = item;
        m_nextAbout = with.value(u"NextURIMetaData"_s);
    } else if (!m_ours) {
        return name == "Stop"_L1 ? 0 : 701;
    } else if (name == "Stop"_L1) {
        m_next = {};
        m_stage->finish();
    } else if (name == "Pause"_L1) {
        player->pause(true);
    } else if (name == "Seek"_L1) {
        const QString unit = with.value(u"Unit"_s);
        if (unit != "REL_TIME"_L1 && unit != "ABS_TIME"_L1)
            return 710;
        const double to = rules::seconds(with.value(u"Target"_s));
        if (to < 0)
            return 711;
        player->seek(to);
    } else if (name == "Next"_L1 && !m_next.url.isEmpty()) {
        m_chosen = std::exchange(m_next, {});
        m_about = std::exchange(m_nextAbout, {});
        return play(from);
    } else {
        return 711; // There is only one at a time.
    }
    return 0;
}

QByteArray Dlna::answer(const Asked &asked, const QHostAddress &from)
{
    const QString path = QString::fromLatin1(asked.path);
    const QString service = path.section(u'/', 2, 2);
    const bool known = services().contains(service);
    if (asked.method == "GET" || asked.method == "HEAD") {
        QByteArray body;
        if (path == "/device.xml"_L1) {
            QString text = u"<?xml version=\"1.0\" encoding=\"utf-8\"?>\n<root xmlns=\"urn:schemas-upnp-org:device-1-0\"><specVersion><major>1</major><minor>0</minor></specVersion><device>"
                "<deviceType>urn:schemas-upnp-org:device:MediaRenderer:1</deviceType><friendlyName>%1</friendlyName><manufacturer>Crumpet OS</manufacturer>"
                "<modelName>Crumpet Cast</modelName><UDN>uuid:%2</UDN><dlna:X_DLNADOC xmlns:dlna=\"urn:schemas-dlna-org:device-1-0\">DMR-1.50</dlna:X_DLNADOC><serviceList>"_s
                .arg(m_tv.toHtmlEscaped(), m_id);
            for (const QString &one : {u"RenderingControl"_s, u"ConnectionManager"_s, u"AVTransport"_s})
                text += u"<service><serviceType>%1</serviceType><serviceId>urn:upnp-org:serviceId:%2</serviceId><SCPDURL>/about/%2</SCPDURL><controlURL>/control/%2</controlURL><eventSubURL>/events/%2</eventSubURL></service>"_s
                            .arg(kindOf(one), one);
            body = (text + u"</serviceList></device></root>"_s).toUtf8();
        } else if (path.startsWith("/about/"_L1) && known) {
            body = describe(service);
        } else {
            return reply("404 Not Found");
        }
        QByteArray all = reply("200 OK", body);
        return asked.method == "HEAD" ? all.chopped(body.size()) : all;
    }
    if (path.startsWith("/events/"_L1) && known && (asked.method == "SUBSCRIBE" || asked.method == "UNSUBSCRIBE"))
        return subscribe(service, asked, from);
    if (asked.method != "POST" || !path.startsWith("/control/"_L1) || !known)
        return reply(asked.method == "POST" ? "404 Not Found" : "405 Method Not Allowed");
    // A web page in someone's browser cannot send this header here without being asked first.
    if (!asked.headers.contains("soapaction"))
        return reply("400 Bad Request");

    const xml::Call call = xml::readCall(asked.body);
    const auto &actions = services()[service];
    const auto action = std::find_if(actions.begin(), actions.end(), [&](const Action &one) { return call.name == QLatin1StringView(one.name); });
    Values out;
    int wrong = call.service != kindOf(service) || action == actions.end() ? 401 : 0;
    if (!wrong && std::any_of(action->args.begin(), action->args.end(), [&](const Arg &arg) { return arg.in && !call.with.contains(QLatin1StringView(arg.name)); }))
        wrong = 402;
    if (!wrong)
        wrong = act(service, call.name, call.with, from, &out);
    const QString start = u"<?xml version=\"1.0\" encoding=\"utf-8\"?>\n<s:Envelope xmlns:s=\"http://schemas.xmlsoap.org/soap/envelope/\" s:encodingStyle=\"http://schemas.xmlsoap.org/soap/encoding/\"><s:Body>"_s;
    const QString end = u"</s:Body></s:Envelope>"_s;
    if (wrong)
        return reply("500 Internal Server Error", (start + u"<s:Fault><faultcode>s:Client</faultcode><faultstring>UPnPError</faultstring><detail><UPnPError xmlns=\"urn:schemas-upnp-org:control-1-0\">"
            "<errorCode>%1</errorCode><errorDescription>Not possible now</errorDescription></UPnPError></detail></s:Fault>"_s.arg(wrong) + end).toUtf8());
    QString body;
    for (const auto &[name, value] : std::as_const(out))
        body += u'<' + name + u'>' + value.toHtmlEscaped() + u"</"_s + name + u'>';
    return reply("200 OK", (start + u"<u:%1Response xmlns:u=\"%2\">"_s.arg(call.name, kindOf(service)) + body + u"</u:%1Response>"_s.arg(call.name) + end).toUtf8());
}

// --- Telling those who asked to be told

QByteArray Dlna::news(const QString &service, bool mine) const
{
    QString all;
    if (service == "ConnectionManager"_L1) {
        all = u"<e:property><SourceProtocolInfo></SourceProtocolInfo></e:property><e:property><SinkProtocolInfo>%1</SinkProtocolInfo></e:property><e:property><CurrentConnectionIDs>0</CurrentConnectionIDs></e:property>"_s
                  .arg(plays());
    } else {
        const Player *player = m_stage->player();
        QString now;
        const auto add = [&](const QString &name, const QString &value, const QString &more = {}) { now += u"<%1%2 val=\"%3\"/>"_s.arg(name, more, value.toHtmlEscaped()); };
        if (service == "AVTransport"_L1) {
            add(u"TransportState"_s, mine ? state() : u"STOPPED"_s);
            add(u"TransportStatus"_s, mine && m_bad ? u"ERROR_OCCURRED"_s : u"OK"_s);
            add(u"CurrentTransportActions"_s, u"Play,Pause,Stop,Seek"_s);
            add(u"CurrentTrackDuration"_s, rules::clock(mine && m_ours ? player->length() : 0));
        } else {
            add(u"Volume"_s, QString::number(qRound(player->volume() * 100)), u" channel=\"Master\""_s);
            add(u"Mute"_s, player->muted() ? u"1"_s : u"0"_s, u" channel=\"Master\""_s);
        }
        const QString change = u"<Event xmlns=\"urn:schemas-upnp-org:metadata-1-0/%1/\"><InstanceID val=\"0\">%2</InstanceID></Event>"_s.arg(service == "AVTransport"_L1 ? u"AVT"_s : u"RCS"_s, now);
        all = u"<e:property><LastChange>%1</LastChange></e:property>"_s.arg(change.toHtmlEscaped());
    }
    return (u"<?xml version=\"1.0\" encoding=\"utf-8\"?>\n<e:propertyset xmlns:e=\"urn:schemas-upnp-org:event-1-0\">"_s + all + u"</e:propertyset>"_s).toUtf8();
}

QByteArray Dlna::subscribe(const QString &service, const Asked &asked, const QHostAddress &from)
{
    m_listeners.removeIf([](const auto &one) { return one.value().until.hasExpired(); });
    QString sid = QString::fromLatin1(asked.headers.value("sid"));
    const auto old = m_listeners.find(sid);
    if (!sid.isEmpty() && (old == m_listeners.end() || old->address != from || old->service != service))
        return reply("412 Precondition Failed");
    if (asked.method == "UNSUBSCRIBE") {
        if (sid.isEmpty())
            return reply("412 Precondition Failed");
        m_listeners.erase(old);
        return reply("200 OK");
    }
    constexpr int lasts = 1800;
    if (!sid.isEmpty()) {
        old->until = QDeadlineTimer(lasts * 1000);
    } else {
        const QByteArray where = asked.headers.value("callback");
        const QUrl url(QString::fromLatin1(where.mid(where.indexOf('<') + 1).split('>').first()), QUrl::StrictMode);
        // Only to the one who asks. Otherwise anyone could have this device knock on other doors,
        // a known fault of many such devices (CVE-2020-12695).
        if (asked.headers.value("nt") != "upnp:event" || url.scheme() != "http"_L1 || !QHostAddress(url.host()).isEqual(from, QHostAddress::TolerantConversion))
            return reply("412 Precondition Failed");
        const auto same = std::count_if(m_listeners.begin(), m_listeners.end(), [&](const Listener &one) { return one.address == from; });
        if (m_listeners.size() >= 48 || same >= 12)
            return reply("503 Service Unavailable");
        sid = u"uuid:"_s + QUuid::createUuid().toString(QUuid::WithoutBraces);
        m_listeners.insert(sid, {service, from, quint16(url.port(80)), url.path(QUrl::FullyEncoded).toLatin1() + (url.hasQuery() ? '?' + url.query(QUrl::FullyEncoded).toLatin1() : QByteArray()), QDeadlineTimer(lasts * 1000)});
        // After the answer, which has the number that this one comes with.
        QTimer::singleShot(100, this, [this, sid] { deliver(sid); });
    }
    return reply("200 OK", {}, "SID: " + sid.toLatin1() + "\r\nTIMEOUT: Second-" + QByteArray::number(lasts) + "\r\n");
}

void Dlna::tell()
{
    const auto all = m_listeners.keys();
    for (const QString &sid : all)
        if (m_listeners.value(sid).count) // Or its first one is still to come.
            deliver(sid);
}

void Dlna::deliver(const QString &sid)
{
    const auto one = m_listeners.find(sid);
    if (one == m_listeners.end() || one->busy)
        return;
    const QByteArray what = news(one->service, mayKnow(one->address));
    if (what == one->last)
        return;
    one->last = what;
    one->busy = true;
    auto *socket = new QTcpSocket(this);
    const QByteArray message = "NOTIFY " + (one->path.isEmpty() ? QByteArray("/") : one->path) + " HTTP/1.1\r\nHost: " + one->address.toString().toLatin1() + ':' + QByteArray::number(one->port)
        + "\r\nContent-Type: text/xml; charset=\"utf-8\"\r\nNT: upnp:event\r\nNTS: upnp:propchange\r\nSID: " + sid.toLatin1() + "\r\nSEQ: " + QByteArray::number(one->count++)
        + "\r\nConnection: close\r\nContent-Length: " + QByteArray::number(what.size()) + "\r\n\r\n" + what;
    connect(socket, &QTcpSocket::connected, socket, [socket, message] { socket->write(message); });
    connect(socket, &QTcpSocket::readyRead, socket, [socket] { socket->abort(); }); // It heard.
    connect(socket, &QTcpSocket::errorOccurred, socket, &QObject::deleteLater);
    connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
    QTimer::singleShot(5000, socket, [socket] { socket->abort(); socket->deleteLater(); });
    connect(socket, &QObject::destroyed, this, [this, sid] {
        const auto done = m_listeners.find(sid);
        if (done == m_listeners.end())
            return;
        done->busy = false;
        // Something may have changed in the meantime.
        deliver(sid);
    });
    socket->connectToHost(one->address, one->port);
}
