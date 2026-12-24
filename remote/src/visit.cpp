#include "visit.h"
#include "decide.h"
#include "disk.h"
#include "family.h"
#include "hands.h"
#include "phones.h"
#include <QFileInfo>
#include <QFuture>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPromise>
#include <QSysInfo>
#include <QThreadPool>
#include <cmath>
#include <linux/input-event-codes.h>

using namespace Qt::StringLiterals;

Visit::Visit(QWebSocket *socket, const QString &code, const QString &agent, const QString &viewer, bool opens, Phones *phones, Hands *hands, QObject *parent)
    : QObject(parent)
    , m_socket(socket)
    , m_phones(phones)
    , m_hands(hands)
    , m_code(code)
    , m_agent(agent)
    , m_viewer(viewer)
    , m_opens(opens)
{
    socket->setParent(this);
    // Only a file needs more than a line of text.
    socket->setMaxAllowedIncomingFrameSize(partSize + 64);
    socket->setMaxAllowedIncomingMessageSize(partSize + 64);
    connect(socket, &QWebSocket::textMessageReceived, this, &Visit::hello);
    connect(socket, &QWebSocket::binaryMessageReceived, this, &Visit::sealed);
    connect(socket, &QWebSocket::disconnected, this, [this] {
        m_ended = true;
        letGo();
        // Half of what it wanted to send may be here.
        announce();
        Q_EMIT ended();
    });
    m_patience.setSingleShot(true);
    connect(&m_patience, &QTimer::timeout, this, [this] { end(u"slow"_s); });
    m_patience.start(10000);

    // A phone that is put away just falls silent.
    connect(socket, &QWebSocket::pong, this, [this] { m_alive = true; });
    connect(&m_pulse, &QTimer::timeout, this, [this] {
        if (!m_alive)
            return end(u"silent"_s);
        m_alive = false;
        m_socket->ping();
    });
    m_pulse.setParent(this);
    m_pulse.setObjectName("pulse");
    m_pulse.start(15000);

    // What waits to be sent is short. It is looked at until the socket is gone, also after end().
    auto *look = new QTimer(m_socket);
    connect(look, &QTimer::timeout, m_socket, [this] {
        if (m_socket->bytesToWrite() > mostUnsent)
            m_socket->abort();
    });
    look->start(250);

    // While a button is held, the phone says so all the time. If the network drops out just then,
    // it must not go on scrolling by itself.
    m_held.setSingleShot(true);
    m_held.setInterval(700);
    m_held.setObjectName("held"); // for the test
    m_held.setParent(this);
    m_opened.setParent(this);
    m_opened.setObjectName("opened"); // for the test
    m_opened.setSingleShot(true);
    m_opened.setInterval(1000);
    connect(&m_opened, &QTimer::timeout, this, &Visit::openNext);
    // Room is kept for a file, so nobody may only announce one.
    m_waits.setParent(this);
    m_waits.setObjectName("waits");
    m_waits.setSingleShot(true);
    m_waits.setInterval(partTime);
    connect(&m_waits, &QTimer::timeout, this, [this] { end(u"silent"_s); });
    connect(&m_held, &QTimer::timeout, this, &Visit::letGo);
}

Visit::~Visit()
{
    letGo();
}

void Visit::end(const QString &why)
{
    if (m_ended)
        return;
    m_ended = true;
    letGo();
    m_arrivals.drop();
    m_socket->close(QWebSocketProtocol::CloseCodePolicyViolated, why);
    // One that does not answer would otherwise stay.
    QTimer::singleShot(2000, m_socket, [this] { m_socket->abort(); });
}

void Visit::codeGone()
{
    if (!isIn() && m_asked == "code"_L1)
        end(u"code"_s);
    m_code.clear();
}

void Visit::hello(const QString &text)
{
    if (m_ended)
        return;
    const QJsonObject said = QJsonDocument::fromJson(text.toUtf8()).object();
    m_asked = said[u"who"].toString();
    if (m_seal || m_asked.isEmpty())
        return end(u"odd"_s);
    const Phone *phone = m_phones->find(m_asked);
    if (m_asked == "code"_L1 ? m_code.isEmpty() : !phone)
        return end(m_asked == "code"_L1 ? u"code"_s : u"unknown"_s);
    m_seal = std::make_unique<Seal>(phone ? phone->key : Seal::secretOf(m_code), QByteArray::fromBase64(said[u"key"].toString().toLatin1()));
    if (!m_seal->isValid())
        return end(u"odd"_s);
    // It has to prove itself first. Something sealed for it before that would let anyone who asks
    // try all codes on it at home.
    m_socket->sendTextMessage(QString::fromLatin1(QJsonDocument(QJsonObject{{u"key"_s, QString::fromLatin1(m_seal->ours().toBase64())}}).toJson(QJsonDocument::Compact)));
}

void Visit::sealed(const QByteArray &bytes)
{
    if (m_ended)
        return;
    const auto plain = m_seal ? m_seal->open(bytes) : std::nullopt;
    if (!plain && !isIn() && m_asked == "code"_L1) {
        // Slowly, for one that tries codes. Until then it takes up one of its few places.
        disconnect(m_socket, &QWebSocket::binaryMessageReceived, this, nullptr);
        QTimer::singleShot(1000, this, [this] { end(u"code"_s); });
        return;
    }
    if (!plain)
        return end(isIn() ? u"odd"_s : u"unknown"_s);
    m_alive = true; // On a slow network its pong waits behind a file.
    if (isIn())
        take(*plain);
    else
        welcome(*plain);
}

void Visit::welcome(const QByteArray &first)
{
    QJsonObject answer{{u"t"_s, u"in"_s}, {u"tv"_s, QSysInfo::machineHostName()}, {u"visit"_s, m_id}, {u"part"_s, partSize}, {u"steers"_s, m_hands->able()}, {u"opens"_s, m_opens}};
    const QJsonObject said = QJsonDocument::fromJson(first).object();
    const QString before = said[u"before"].toString();
    if (m_asked == "code"_L1) {
        // It may have been paired before. Then this takes the place of that.
        const Phone phone = m_phones->add(decide::phoneKind(m_agent), said[u"was"].toString());
        if (phone.id.isEmpty())
            return end(u"full"_s);
        m_phone = phone.id;
        m_name = phone.name;
        Q_EMIT replaces(before);
        answer[u"id"_s] = phone.id;
        answer[u"key"_s] = QString::fromLatin1(phone.key.toBase64());
        answer[u"name"_s] = phone.name;
        m_patience.stop();
        say(answer);
        Q_EMIT paired(phone.name);
        return;
    }
    // It may have been forgotten in the meantime.
    const Phone *phone = m_phones->find(m_asked);
    if (!phone)
        return end(u"unknown"_s);
    m_phone = m_asked;
    m_name = phone->name;
    Q_EMIT replaces(before);
    answer[u"name"_s] = phone->name;
    m_patience.stop();
    say(answer);
    m_phones->saw(m_phone);
}

void Visit::say(const QJsonObject &what)
{
    m_socket->sendBinaryMessage(m_seal->close(QJsonDocument(what).toJson(QJsonDocument::Compact)));
}

void Visit::letGo()
{
    m_held.stop();
    for (const int key : std::as_const(m_keys))
        m_hands->key(key, false);
    for (const int button : std::as_const(m_buttons))
        m_hands->button(button, false);
    m_keys.clear();
    m_buttons.clear();
}

void Visit::press(const QJsonObject &said)
{
    const bool click = said[u"t"] == "click"_L1, down = said[u"down"].toBool();
    const int code = click ? (said[u"right"].toBool() ? BTN_RIGHT : BTN_LEFT) : decide::keyFor(said[u"key"].toString());
    QSet<int> &held = click ? m_buttons : m_keys;
    if (!code || held.contains(code) == down)
        return;
    if (down)
        held.insert(code);
    else
        held.remove(code);
    click ? m_hands->button(code, down) : m_hands->key(code, down);
    if (m_keys.isEmpty() && m_buttons.isEmpty())
        m_held.stop();
    else
        m_held.start();
}

void Visit::refuse(const QString &why)
{
    say({{u"t"_s, u"refused"_s}, {u"why"_s, why}});
}

void Visit::finish()
{
    if (!m_arrivals.isWhole())
        return m_waits.start();
    m_waits.stop();
    auto done = std::make_shared<QPromise<bool>>();
    done->start();
    // The connection may be gone by then, or the phone may want something else.
    done->future().then(this, [this, turn = ++m_turn](bool there) {
        if (!m_ended && turn == m_turn && m_arrivals.isWhole())
            put(there);
    });
    QThreadPool::globalInstance()->start([file = m_arrivals.handle(), done] {
        done->addResult(file >= 0 && syncFile(file) == 0);
        done->finish();
        if (file >= 0)
            ::close(file);
    });
}

void Visit::put(bool there)
{
    if (!there)
        m_arrivals.drop(); // And then it says why.
    if (const QString why = m_arrivals.keep(); !why.isEmpty())
        return refuse(why);
    ++m_brought;
    m_place = m_arrivals.place();
    QJsonObject saved{{u"t"_s, u"saved"_s}, {u"name"_s, QFileInfo(m_place).fileName()}};
    if (!m_viewer.isEmpty() && decide::shelfFor(m_place) != decide::Shelf::Downloads) {
        saved[u"show"_s] = int(m_kept.size());
        m_kept << m_place;
    }
    say(saved);
}

void Visit::announce()
{
    if (m_brought)
        Q_EMIT brought(m_name, m_brought, m_place);
    m_brought = 0;
}

void Visit::openNext()
{
    if (m_link.isEmpty())
        return;
    m_opened.start();
    unlessAChildIsThere({{u"t"_s, u"opened"_s}}, [this, link = std::exchange(m_link, {})] { Q_EMIT open(link); });
}

void Visit::unlessAChildIsThere(const QJsonObject &answer, const std::function<void()> &then)
{
    askForGrownUp(this, [this, answer, then](bool grown) {
        if (m_ended)
            return;
        if (grown)
            then();
        QJsonObject said = answer;
        said[u"ok"_s] = grown;
        if (!grown)
            said[u"why"_s] = u"child"_s;
        say(said);
    });
}

void Visit::take(const QByteArray &plain)
{
    if (plain.startsWith('\x01')) {
        // The phone can be ahead of an answer that said no.
        if (!m_arrivals.isComing() || plain.size() == 1) // An empty one is not a sign that more comes.
            return;
        if (const QString why = m_arrivals.take(plain.sliced(1)); !why.isEmpty()) {
            m_waits.stop();
            return refuse(why);
        }
        say({{u"t"_s, u"got"_s}, {u"size"_s, m_arrivals.got()}});
        return finish();
    }
    const QJsonObject said = QJsonDocument::fromJson(plain).object();
    const QString what = said[u"t"].toString();
    // A finite number, and never more than a hand could mean.
    const auto along = [&](const QString &way) { return std::clamp(said[way].toDouble(), -2000.0, 2000.0); };
    if (what == "key"_L1 || what == "click"_L1) {
        press(said);
    } else if (what == "holding"_L1) {
        if (m_held.isActive())
            m_held.start();
    } else if (what == "type"_L1) {
        m_hands->erase(std::clamp(said[u"erase"].toInt(), 0, 2000));
        m_hands->type(said[u"text"].toString().left(4000));
    } else if (what == "move"_L1) {
        m_hands->move({along(u"x"_s), along(u"y"_s)});
    } else if (what == "scroll"_L1) {
        m_hands->scroll({along(u"x"_s), along(u"y"_s)});
    } else if (what == "file"_L1) {
        ++m_turn;
        m_waits.stop();
        const double size = said[u"size"].toDouble(-1);
        if (const QString why = m_arrivals.begin(said[u"name"].toString(), size >= 0 && size < 1e15 ? qint64(size) : -1); !why.isEmpty())
            return refuse(why);
        say({{u"t"_s, u"ready"_s}});
        finish(); // An empty one.
    } else if (what == "show"_L1) {
        const int which = said[u"which"].toInt(-1);
        if (which >= 0 && which < m_kept.size())
            unlessAChildIsThere({{u"t"_s, u"shown"_s}, {u"which"_s, which}}, [this, place = m_kept[which]] { Q_EMIT show(place); });
    } else if (what == "open"_L1) {
        // Each starts a program, so not as fast as a phone can ask.
        if (!m_opens)
            return;
        const QString link = decide::webLink(said[u"link"].toString());
        if (link.isEmpty())
            return say({{u"t"_s, u"opened"_s}, {u"ok"_s, false}});
        m_link = link;
        if (!m_opened.isActive())
            openNext();
    } else if (what == "stop"_L1) {
        ++m_turn;
        m_waits.stop();
        m_arrivals.drop();
    } else if (what == "there"_L1) {
        // Its browser does not tell it when the TV is gone.
        say({{u"t"_s, u"here"_s}});
    } else if (what == "files done"_L1) {
        announce();
    } else if (what == "forget me"_L1) {
        m_phones->forget(m_phone);
    }
}
