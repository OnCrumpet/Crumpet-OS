// Which emoji there are, in the order people expect: read from the list that Unicode publishes for keyboards
// (emoji-test.txt), which the package unicode-emoji brings.
#pragma once
#include <QHash>
#include <QList>
#include <QStringList>

struct Emoji {
    /// As on the keys at the bottom. The sign is what ui/Sign.qml draws for it.
    struct Group {
        QString sign;
        QStringList all;
    };
    QList<Group> groups;
    QHash<QString, QStringList> tones; ///< for those that come in colours of skin: the plain one, then the others

    static Emoji read(const QString &text);
    bool isEmpty() const { return groups.isEmpty(); }
};
