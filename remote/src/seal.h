// How a phone and this device talk without anyone else on the network listening in or joining in.
//
// Both know a secret that never crosses the network: at first the code on the TV's screen, later a
// key the TV gave to that one phone. Each time they meet, both also make up a key for this once
// (X25519). From all of that come two keys, one for each direction. Every message is sealed with
// them (XSalsa20 and Poly1305, as in NaCl) and counted, so one that was heard cannot be opened,
// changed, left out or sent again. page/remote.js does the same on the phone.
#pragma once
#include <QByteArray>
#include <QString>
#include <optional>

class Seal
{
public:
    static constexpr int keySize = 32;
    static bool begin();
    static QByteArray random(int size);
    /// The secret behind a code.
    static QByteArray secretOf(const QString &code);

    /// Answers a phone that showed `theirs`, its key for this once. Not valid if that is none.
    Seal(const QByteArray &secret, const QByteArray &theirs);
    ~Seal();
    Seal(const Seal &) = delete;
    Seal &operator=(const Seal &) = delete;
    bool isValid() const { return m_valid; }
    /// Our key for this once, to show the phone.
    QByteArray ours() const { return m_ours; }

    /// The next message for the phone.
    QByteArray close(const QByteArray &plain);
    /// The next message from the phone. Nothing if it was not made with the same secret.
    std::optional<QByteArray> open(const QByteArray &sealed);

private:
    bool m_valid = false;
    QByteArray m_ours, m_in, m_out;
    quint64 m_got = 0, m_sent = 0;
};
