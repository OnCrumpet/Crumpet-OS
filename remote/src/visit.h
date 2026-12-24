// One phone, from the moment it connects until it leaves. What it asks for is done only after it
// has shown that it knows the code on the screen, or the key it was given then.
#pragma once
#include "arrivals.h"
#include "seal.h"
#include <QObject>
#include <QSet>
#include <QTimer>
#include <QWebSocket>
#include <memory>

class Hands;
class Phones;
class QJsonObject;

class Visit : public QObject
{
    Q_OBJECT
public:
    /// `code` is what the screen shows at this moment, or nothing. `viewer` shows pictures, if there
    /// is one.
    Visit(QWebSocket *socket, const QString &code, const QString &agent, const QString &viewer, Phones *phones, Hands *hands, QObject *parent);
    ~Visit() override;
    QHostAddress from() const { return m_socket->peerAddress(); }
    QString phone() const { return m_phone; }
    bool isIn() const { return !m_phone.isEmpty(); }
    /// The code it wants to use is not on the screen any more.
    void codeGone();
    /// `why` is a word that the page knows.
    void end(const QString &why);

    /// How a phone sends its part of a file, and the most that can come in one message.
    static constexpr int partSize = 256 * 1024;

Q_SIGNALS:
    void paired(const QString &name);
    void brought(const QString &name, int files, const QString &place);
    /// The phone asks for one of the pictures or videos that it sent just now, and for no other.
    void show(const QString &place);
    void ended();

private:
    void hello(const QString &text);
    void sealed(const QByteArray &bytes);
    void welcome(const QByteArray &first);
    void take(const QByteArray &plain);
    void press(const QJsonObject &said);
    void say(const QJsonObject &what);
    void letGo();
    QWebSocket *m_socket;
    Phones *m_phones;
    Hands *m_hands;
    QString m_code, m_agent, m_viewer, m_asked, m_phone;
    std::unique_ptr<Seal> m_seal;
    Arrivals m_arrivals;
    int m_brought = 0;
    QString m_place;
    QStringList m_kept;
    QTimer m_patience, m_pulse;
    bool m_alive = true, m_ended = false;
    QSet<int> m_keys, m_buttons;
    QTimer m_held;
};
