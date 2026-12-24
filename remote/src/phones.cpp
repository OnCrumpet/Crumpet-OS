#include "phones.h"
#include "seal.h"
#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>

using namespace Qt::StringLiterals;

Phones::Phones(const QString &file, QObject *parent)
    : QObject(parent)
    , m_file(file)
{
    QFile saved(file);
    if (!saved.open(QFile::ReadOnly))
        return;
    for (const QJsonValue &value : QJsonDocument::fromJson(saved.readAll()).array()) {
        const Phone phone{value[u"id"].toString(), value[u"name"].toString(), QByteArray::fromBase64(value[u"key"].toString().toLatin1()),
                          QDateTime::fromString(value[u"seen"].toString(), Qt::ISODate)};
        if (!phone.id.isEmpty() && phone.key.size() == Seal::keySize)
            m_phones << phone;
    }
}

bool Phones::save() const
{
    // The program starts by itself only while this file is there.
    if (m_phones.isEmpty())
        return !QFile::exists(m_file) || QFile::remove(m_file);
    QJsonArray all;
    for (const Phone &phone : m_phones)
        all << QJsonObject{{u"id"_s, phone.id}, {u"name"_s, phone.name}, {u"key"_s, QString::fromLatin1(phone.key.toBase64())}, {u"seen"_s, phone.seen.toString(Qt::ISODate)}};
    QDir().mkpath(QFileInfo(m_file).path());
    QSaveFile file(m_file);
    return file.open(QFile::WriteOnly) && file.setPermissions(QFile::ReadOwner | QFile::WriteOwner)
        && file.write(QJsonDocument(all).toJson()) > 0 && file.commit();
}

QVariantList Phones::list() const
{
    QVariantList list;
    for (const Phone &phone : m_phones)
        list << QVariantMap{{u"id"_s, phone.id}, {u"name"_s, phone.name}, {u"seen"_s, phone.seen}};
    return list;
}

Phone Phones::add(const QString &name)
{
    // Two of the same kind in one home need names that tell them apart.
    QString own = name;
    const auto taken = [&] { return std::any_of(m_phones.begin(), m_phones.end(), [&](const Phone &phone) { return phone.name == own; }); };
    for (int again = 2; taken(); ++again)
        own = u"%1 (%2)"_s.arg(name).arg(again);
    m_phones << Phone{QString::fromLatin1(Seal::random(16).toHex()), own, Seal::random(Seal::keySize), QDateTime::currentDateTimeUtc()};
    if (!save()) {
        m_phones.removeLast();
        return {};
    }
    Q_EMIT changed();
    return m_phones.last();
}

const Phone *Phones::find(const QString &id) const
{
    const auto it = std::find_if(m_phones.begin(), m_phones.end(), [&](const Phone &phone) { return phone.id == id; });
    return it == m_phones.end() ? nullptr : &*it;
}

void Phones::saw(const QString &id)
{
    for (Phone &phone : m_phones)
        if (phone.id == id)
            phone.seen = QDateTime::currentDateTimeUtc();
    save();
    Q_EMIT changed();
}

void Phones::forget(const QString &id)
{
    if (!m_phones.removeIf([&](const Phone &phone) { return phone.id == id; }))
        return;
    save();
    Q_EMIT changed();
    Q_EMIT forgotten(id);
}
