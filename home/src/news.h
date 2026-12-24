// What the system says about its updates, in the language of the screen.
#pragma once
#include <QStringList>
#include <QVariantMap>

namespace news {

/// The system says it in English. These are the same sentences (news() in lib/crumpet-os/updater), so
/// that they can be translated: a test compares them. Of a kind that is not known here, the system's
/// stay. `added` is what holds an update back, or empty where that is not known.
QVariantMap inWords(QVariantMap news, const QString &running, const QString &tested, const QStringList &added);

}
