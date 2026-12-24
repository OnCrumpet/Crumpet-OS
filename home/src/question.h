// What someone is asked the owner's PIN for, in words. Whoever types it has to see what it allows:
// any program can ask, also right before something that the person started.
#pragma once
#include <QString>

namespace question {

struct Question {
    QString title, text; ///< No title: it cannot be shown, so nobody should be asked.
};

/// `unit` is the service that is to be started, by the name that systemd gives it. The names of
/// packages in it come from whoever asks, and only what is a name for the updater too is shown.
Question of(const QString &action, const QString &message, const QString &unit);

}
