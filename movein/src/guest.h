// The old device, from the moment it connects until it leaves. It can only hand over files, and only
// after it has shown that it knows the code on the screen, or the key it was given then.
#pragma once
#include "../../remote/src/seal.h"
#include <QJsonArray>
#include <QObject>
#include <QTimer>
#include <QWebSocket>
#include <memory>

class Keeper;
class QJsonObject;

class Guest : public QObject
{
    Q_OBJECT
public:
    /// `code` is what the screen shows at this moment, or nothing. `key` is what the last one got when
    /// it came in, to come back with after the network was gone, or nothing.
    Guest(QWebSocket *socket, const QString &code, const QByteArray &key, QObject *parent);
    QHostAddress from() const { return m_socket->peerAddress(); }
    bool isIn() const { return m_in; }
    /// "Windows computer"
    QString name() const { return m_name; }
    /// What it can come back with.
    QByteArray key() const { return m_key; }
    /// The code it wants to use is not on the screen any more.
    void codeGone();
    /// What it wants to come back with is not worth anything any more.
    void keyGone();
    /// `why` is a word that the page knows.
    void end(const QString &why);
    /// Tells it that it is in. What it brings goes to this one from now on, and the answers back.
    void serve(Keeper *keeper);

    /// How it sends its part of a file, and the most that can come in one message.
    static constexpr int partSize = 256 * 1024;
    /// How much may wait for the disk: more than the page ever sends ahead. Beyond it, someone only wants
    /// to fill the memory. A test has less of it.
    static inline qint64 mostWaiting = 64LL * 1024 * 1024;
    /// How much may wait for a device that does not listen, whether it is in or not.
    static constexpr qint64 mostUnheard = 4LL * 1024 * 1024;
    /// Only what the keeper needs of a list. Whatever else is in it could take many times the memory
    /// that it had as text.
    static QJsonArray plainList(const QJsonArray &files);
    /// How long it may take to come in, to give a sign of life, and to hang up, in milliseconds. A test can't wait so long.
    static inline int patience = 10'000, pulse = 20'000, goodbye = 2000;

Q_SIGNALS:
    /// It has proved itself. Now it waits to be served.
    void cameIn();
    /// All that it wants to bring, as far as it knows by now.
    void announced(qint64 files, qint64 bytes);
    /// All that stayed on the old device, as it could not be read there or not kept here. `first` are
    /// some of them: { name, why }
    void leftBehind(int count, const QJsonArray &first);
    /// There is nothing more to come for now.
    void rests();
    void ended();
    // For the keeper, which is in another thread.
    void check(const QJsonArray &files, qint64 weight);
    void begin(int id, const QString &shelf, const QString &path, qint64 size, qint64 when, qint64 weight);
    void part(const QByteArray &bytes, qint64 weight);
    void stop(qint64 weight = 0);

private:
    void hello(const QString &text);
    void sealed(const QByteArray &bytes);
    void take(const QByteArray &plain);
    void say(const QJsonObject &what);
    QWebSocket *m_socket;
    Keeper *m_keeper = nullptr;
    QString m_code, m_asked, m_name;
    QByteArray m_key;
    std::unique_ptr<Seal> m_seal;
    QTimer m_patience, m_pulse, m_unheard;
    bool m_alive = true, m_ended = false, m_in = false;
};
