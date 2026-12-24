#include "news.h"
#include <QCoreApplication>

using namespace Qt::StringLiterals;

namespace {
struct Device { Q_DECLARE_TR_FUNCTIONS(Device) };
const auto tr = [](const char *text) { return Device::tr(text); };
}

QVariantMap news::inWords(QVariantMap news, const QString &running, const QString &tested, const QStringList &added)
{
    const QString kind = news[u"kind"_s].toString(), version = news[u"version"_s].toString();
    const auto say = [&news](const QString &title, const QString &text) {
        news[u"title"_s] = title;
        news[u"text"_s] = text;
    };
    // What was added to a version is another version: 20261220.7.1 is 20261220.7 with something.
    const bool ofTested = !tested.isEmpty() && version.startsWith(tested + u'.');
    if (kind == "held_back"_L1)
        say(tr("What you added holds back an update"),
            added.isEmpty() ? tr("Version %1 does not go together with the changes to this system. Until that is taken away, this device gets no fixes.").arg(version)
                            : tr("Version %1 does not go together with %2. Until that is taken away, this device gets no fixes.").arg(version, added.join(u", "_s)));
    else if (kind == "failed"_L1)
        say(tr("This device went back to version %1").arg(running),
            (ofTested ? tr("The last change to the system did not work here.") : tr("Version %1 did not work here.").arg(version)) + u' '
                + tr("Your files and settings are as they were, and there is nothing you need to do."));
    else if (kind == "went_back"_L1 && ofTested && running == tested)
        say(tr("This is the tested system again"), tr("Version %1 is running, without what was added to it. Your files are as they were.").arg(running));
    else if (kind == "went_back"_L1)
        say(tr("This device is back on version %1").arg(running),
            tr("Your files are as they were. Fixes that came with version %1 are missing until a newer version comes, or you try it again.").arg(version));
    else if (kind == "pin_off"_L1)
        say(tr("The PIN of this device was switched off"),
            tr("Somebody chose \"Forgot the PIN?\" on the repair screen, and nobody cancelled it for an hour. If you want a PIN, choose a new one. Your files are as they were."));
    return news;
}
