#include "things.h"
#include <QFile>
#include <QSet>
#include <linux/input.h>
using namespace Qt::StringLiterals;

/// The kernel writes a set of numbers as words of 64 bits, the highest first.
static bool has(const QString &words, int number)
{
    const auto parts = words.split(u' ', Qt::SkipEmptyParts);
    const int at = parts.size() - 1 - number / 64;
    return at >= 0 && (parts[at].toULongLong(nullptr, 16) >> (number % 64)) & 1;
}

QList<things::Thing> things::in(const QString &list)
{
    QList<Thing> found;
    for (const QString &part : list.split(u"\n\n"_s, Qt::SkipEmptyParts)) {
        QHash<QString, QString> says;
        QString name, place;
        bool wireless = false;
        for (const QString &line : part.split(u'\n')) {
            const QString text = line.mid(3);
            if (line.startsWith("I: "_L1))
                wireless = text.startsWith("Bus=0005"_L1);
            else if (line.startsWith("N: Name="_L1))
                name = text.mid(6).chopped(1).trimmed(); // Between quotation marks.
            else if (line.startsWith("P: Phys="_L1))
                place = text.mid(5);
            else if (line.startsWith("B: "_L1))
                says.insert(text.section(u'=', 0, 0), text.section(u'=', 1));
        }
        const QString keys = says[u"KEY"_s];
        QString kind;
        // Cheap and old controllers call themselves a joystick (pads.cpp).
        if (has(keys, BTN_GAMEPAD) || (has(keys, BTN_THUMB) && has(keys, BTN_THUMB2)))
            kind = u"controller"_s;
        else if (has(keys, BTN_TOUCH) && has(says[u"PROP"_s], INPUT_PROP_DIRECT))
            kind = u"touch"_s;
        // Every letter, as a remote may have a few.
        else if (has(keys, KEY_Q) && has(keys, KEY_A) && has(keys, KEY_Z) && has(keys, KEY_P) && has(keys, KEY_M) && has(keys, KEY_SPACE))
            kind = u"keyboard"_s;
        else if (has(keys, BTN_LEFT))
            kind = u"mouse"_s;
        const Thing thing{kind, name, wireless, kind == "controller"_L1 ? place : QString()};
        // One device often has several parts.
        if (!kind.isEmpty() && !found.contains(thing))
            found << thing;
    }
    return found;
}

bool things::hasTvRemote(const QString &list)
{
    return list.contains("I: Bus=001e"_L1);
}

Things::Things(QObject *parent)
    : QObject(parent)
{
    connect(&m_again, &QTimer::timeout, this, &Things::look);
    m_again.start(2000);
    look();
}

void Things::look()
{
    QFile list(u"/proc/bus/input/devices"_s);
    if (!list.open(QIODevice::ReadOnly))
        return;
    const QString text = QString::fromUtf8(list.readAll());
    const auto found = things::in(text);
    const bool tvRemote = things::hasTvRemote(text);
    if (found == m_found && tvRemote == m_tvRemote)
        return;
    m_found = found;
    m_tvRemote = tvRemote;
    m_plugged.clear();
    m_keyboard = false;
    QSet<QString> kinds;
    for (const auto &thing : found) {
        m_keyboard |= thing.kind == "keyboard"_L1;
        // One line for each kind, except for controllers: a family has several.
        if (thing.wireless || (thing.kind != "controller"_L1 && kinds.contains(thing.kind)))
            continue;
        kinds << thing.kind;
        m_plugged << QVariantMap{{u"kind"_s, thing.kind}, {u"name"_s, thing.name}};
    }
    Q_EMIT changed();
}
