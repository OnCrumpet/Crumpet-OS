#include "seal.h"
#include <QtEndian>
#include <sodium.h>

static const unsigned char *in(const QByteArray &bytes) { return reinterpret_cast<const unsigned char *>(bytes.constData()); }
static unsigned char *out(QByteArray &bytes) { return reinterpret_cast<unsigned char *>(bytes.data()); }

static QByteArray hash(const QByteArray &of)
{
    QByteArray sum(crypto_hash_sha512_BYTES, 0);
    crypto_hash_sha512(out(sum), in(of), of.size());
    return sum;
}

static QByteArray nonceOf(quint64 count)
{
    QByteArray nonce(crypto_secretbox_NONCEBYTES, 0);
    qToLittleEndian(count, nonce.data());
    return nonce;
}

bool Seal::begin()
{
    return sodium_init() >= 0;
}

QByteArray Seal::random(int size)
{
    QByteArray bytes(size, 0);
    randombytes_buf(bytes.data(), size);
    return bytes;
}

QByteArray Seal::secretOf(const QString &code)
{
    return hash("crumpet-remote code " + code.toLatin1()).first(keySize);
}

Seal::Seal(const QByteArray &secret, const QByteArray &theirs)
{
    if (secret.size() != keySize || theirs.size() != crypto_scalarmult_BYTES)
        return;
    QByteArray mine = random(crypto_scalarmult_SCALARBYTES), shared(crypto_scalarmult_BYTES, 0);
    m_ours.fill(0, crypto_scalarmult_BYTES);
    crypto_scalarmult_base(out(m_ours), in(mine));
    // It refuses keys with which the result would be known to anyone.
    if (crypto_scalarmult(out(shared), in(mine), in(theirs)) != 0)
        return;
    QByteArray all = "crumpet-remote keys " + secret + shared + theirs + m_ours;
    QByteArray keys = hash(all);
    m_in = keys.first(keySize);
    m_out = keys.sliced(keySize);
    for (QByteArray *gone : {&mine, &shared, &all, &keys})
        sodium_memzero(gone->data(), gone->size());
    m_valid = true;
}

Seal::~Seal()
{
    for (QByteArray *gone : {&m_in, &m_out})
        sodium_memzero(gone->data(), gone->size());
}

QByteArray Seal::close(const QByteArray &plain)
{
    QByteArray sealed(plain.size() + crypto_secretbox_MACBYTES, 0);
    crypto_secretbox_easy(out(sealed), in(plain), plain.size(), in(nonceOf(m_sent++)), in(m_out));
    return sealed;
}

std::optional<QByteArray> Seal::open(const QByteArray &sealed)
{
    if (sealed.size() < qsizetype(crypto_secretbox_MACBYTES))
        return {};
    QByteArray plain(sealed.size() - crypto_secretbox_MACBYTES, 0);
    if (crypto_secretbox_open_easy(out(plain), in(sealed), sealed.size(), in(nonceOf(m_got)), in(m_in)) != 0)
        return {};
    ++m_got;
    return plain;
}
