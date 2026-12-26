// Radio stations as Radio Browser (https://www.radio-browser.info) lists them, made into what a person wants
// to choose from. Anybody can add a station there, so nothing in it is believed. It knows no network and no
// screen, and tests/radio.cpp tests it.
#pragma once
#include <QHash>
#include <QJsonObject>
#include <QList>
#include <QStringList>

namespace stations {

struct Station {
    QString id = {};      // Of Radio Browser, which stays the same when the address changes
    QString name = {};
    QString address = {}; // Of the sound
    QString country = {}; // Two letters
    QString about = {};   // Where it is from, and what it plays
    QStringList kinds = {}; // "jazz", "news": see kinds()
    int liked = 0;   // How often it was chosen of late
    bool operator==(const Station &) const = default;
};

/// What can be asked for: "jazz" and the like. The words for the screen are in the app.
const QStringList &kinds();
/// Without what is only there to stand first in a list, and without how good the sound is.
QString cleaned(const QString &name);
/// Whether this address may be opened: on the internet, and not a device at home that a stranger wrote down.
bool isOutside(const QString &address);
/// An answer of Radio Browser. GOOD says whether it was one at all.
QList<Station> read(const QByteArray &answer, bool *good = nullptr);
/// For a page: each station once, and first those that people in the country know, in the order of KNOWN.
QList<Station> arrange(const QList<Station> &all, const QStringList &known);
QList<Station> ofKind(const QList<Station> &all, const QString &kind);

QJsonObject pack(const Station &station);
/// Nothing without an address that may be opened.
Station unpack(const QJsonObject &from);

/// What a station says that it plays now, or "" if that says nothing.
QString nowOf(const QString &said, const QString &station);

}
