// One phone, from the moment it connects until it leaves. What it asks for is done only after it
// has shown that it knows the code on the screen, or the key it was given then.
#pragma once
#include "arrivals.h"
#include "seal.h"
#include <QObject>
#include <QSet>
#include <QTimer>
#include <QWebSocket>
#include <functional>
#include <memory>

class Hands;
class Phones;
class QJsonObject;

class Visit : public QObject
{
    Q_OBJECT
public:
    /// `code` is what the screen shows at this moment, or nothing. `viewer` shows pictures, if there
    /// is one, and `opens` tells whether there is a browser.
    Visit(QWebSocket *socket, const QString &code, const QString &agent, const QString &viewer, bool opens, Phones *phones, Hands *hands, QObject *parent);
    ~Visit() override;
    QHostAddress from() const { return m_socket->peerAddress(); }
    /// What only its own page knows.
    QString id() const { return m_id; }
    QString phone() const { return m_phone; }
    bool isIn() const { return !m_phone.isEmpty(); }
    /// The code it wants to use is not on the screen any more.
    void codeGone();
    /// `why` is a word that the page knows.
    void end(const QString &why);

    /// How a phone sends its part of a file, and the most that can come in one message. Small, so that
    /// both hear from each other every few seconds on a slow network too.
    static constexpr int partSize = 64 * 1024;
    /// So long, in milliseconds, a part of a file is on its way at the most.
    static constexpr int partTime = 60000;
    /// With more bytes than this waiting to be sent, the connection is cut.
    static constexpr int mostUnsent = 1024 * 1024;

Q_SIGNALS:
    void paired(const QString &name);
    void brought(const QString &name, int files, const QString &place);
    /// The phone asks for one of the pictures or videos that it sent just now, and for no other.
    void show(const QString &place);
    /// It asks for this web address on the TV.
    void open(const QString &link);
    /// The page was connected before under this name, and has given that up.
    void replaces(const QString &id);
    void ended();

private:
    void hello(const QString &text);
    void sealed(const QByteArray &bytes);
    void welcome(const QByteArray &first);
    void take(const QByteArray &plain);
    /// All of a file is here: puts it away once it is on the disk.
    void finish();
    void put(bool there);
    void refuse(const QString &why);
    /// Tells the people at the TV what came.
    void announce();
    void openNext();
    /// Tells the phone too: while a child has the TV, nothing is opened for it. It could bring up what a
    /// grown-up left open.
    void unlessAChildIsThere(const QJsonObject &answer, const std::function<void()> &then);
    void press(const QJsonObject &said);
    void say(const QJsonObject &what);
    void letGo();
    QWebSocket *m_socket;
    Phones *m_phones;
    Hands *m_hands;
    const QString m_id = QString::fromLatin1(Seal::random(8).toHex());
    QString m_code, m_agent, m_viewer, m_asked, m_phone, m_name;
    std::unique_ptr<Seal> m_seal;
    Arrivals m_arrivals;
    int m_brought = 0, m_turn = 0;
    QString m_place;
    QStringList m_kept;
    const bool m_opens;
    /// The web address that has to wait, as another was opened just now.
    QString m_link;
    QTimer m_opened;
    QTimer m_patience, m_pulse;
    bool m_alive = true, m_ended = false;
    QSet<int> m_keys, m_buttons;
    QTimer m_held, m_waits;
};
