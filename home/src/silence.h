// What to do about the sound of one app, for hush.cpp.
#pragma once
#include <QStringList>
#include <QVariantMap>

namespace silence {

/// By what WirePlumber knows a sound again, and so for whom it remembers that they were silent: the first of
/// these that there is (formKey() in its state-stream.lua, 0.5.21). Several apps can share one.
inline QString keyOf(const QVariantMap &says)
{
    for (const char *name : {"application.id", "application.name", "media.name", "node.name"})
        if (const QString value = says.value(QLatin1String(name)).toString(); !value.isEmpty())
            return QLatin1String(name) + u':' + value;
    return {};
}

enum class Do { Nothing, Silence, Restore, CrossOut };

/// `theirs`: it is of the app that is to be silent. `listed`: something with its key was silenced here.
/// `shared`: a sound of the app that is to be silent has the same key. `restored`: it got its sound back here
/// since something with its key was silenced. Only then has the sound server stored that again.
inline Do about(bool theirs, bool muted, bool listed, bool shared, bool restored)
{
    if (theirs)
        return muted ? Do::Nothing : Do::Silence;
    if (!listed)
        return Do::Nothing; // Somebody else silenced it, or nobody.
    return muted ? Do::Restore : restored && !shared ? Do::CrossOut : Do::Nothing;
}

}
