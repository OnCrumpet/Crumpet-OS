#include "question.h"
#include <QCoreApplication>
#include <QRegularExpression>
#include <QStringList>

using namespace Qt::StringLiterals;

namespace {

struct Agent { Q_DECLARE_TR_FUNCTIONS(Agent) };
const auto tr = [](const char *text) { return Agent::tr(text); };

/// As much as fits above the keys, and as much as fits below that.
constexpr qsizetype shortly = 48, atLength = 180;

QString cut(const QString &text, qsizetype most) { return text.size() > most ? text.first(most - 1) + u'…' : text; }

/// What stands for the "%I" of a service: "-" is a slash there, and \x20 a space.
QString unescaped(const QString &instance)
{
    QByteArray bytes;
    const QByteArray from = instance.toUtf8();
    for (qsizetype i = 0; i < from.size(); i++) {
        if (from.mid(i, 2) == "\\x") {
            bytes += char(from.mid(i + 2, 2).toInt(nullptr, 16));
            i += 3;
        } else
            bytes += from[i] == '-' ? '/' : from[i];
    }
    return QString::fromUtf8(bytes);
}

/// How many are left out is always said, or the one that matters could hide at the end.
QString names(const QStringList &packages)
{
    QString some = cut(packages.first(), shortly);
    qsizetype shown = 1;
    while (shown < packages.size() && some.size() + 2 + packages[shown].size() <= shortly)
        some += u", "_s + packages[shown++];
    return shown == packages.size() ? some : tr("%1 and %2 more").arg(some, QString::number(packages.size() - shown));
}

}

question::Question question::of(const QString &action, const QString &message, const QString &unit)
{
    const QString pin = tr("This needs the PIN that guards the system.");
    // Another question can have such a name in it without being about that service.
    if (action != "org.freedesktop.systemd1.manage-units"_L1)
        return {cut(message, atLength), pin};
    if (unit == "crumpet-os-reset.service"_L1)
        return {tr("Erase this device?"), pin};
    if (unit == "crumpet-os-rollback.service"_L1)
        return {tr("Go back to the version before?"), pin};
    if (unit == "crumpet-os-automatic@off.service"_L1)
        return {tr("Turn automatic updates off?"), pin};
    if (unit == "crumpet-os-again@changes.service"_L1)
        return {tr("Try the version with changes again?"), pin};

    static const QRegularExpression change(u"^crumpet-os-change@(.*)\\.service$"_s), space(u"\\s+"_s), package(u"\\A[a-z0-9@_][a-z0-9@._+-]*\\z"_s);
    const auto found = change.match(unit);
    if (!found.hasMatch())
        return {cut(message, atLength), pin};
    // Read as change() in lib/crumpet-os/updater does.
    QStringList what = unescaped(found.captured(1)).split(space, Qt::SkipEmptyParts);
    const bool plain = std::all_of(what.cbegin(), what.cend(), [](const QString &word) { return package.match(word).hasMatch(); });
    QString verb = plain && !what.isEmpty() ? what.takeFirst() : QString();
    if (verb == "install"_L1)
        verb = !what.isEmpty() && what.takeFirst() == "without"_L1 ? u"without"_s : QString();
    if (verb == "newest"_L1)
        return {tr("Use newer programs than the tested ones?"), pin};
    if (verb == "tested"_L1)
        return {tr("Go back to the tested system?"), pin};
    const QString title = verb == "add"_L1 ? tr("Add %1 to the system?") : verb == "remove"_L1 ? tr("Take %1 off the system?") : verb == "without"_L1 ? tr("Update without %1?") : QString();
    if (title.isEmpty() || what.isEmpty())
        return {tr("Change the system?"), tr("It cannot be shown what this would change. Only go on if you have just asked for it.")};
    const QString all = what.join(u", "_s), some = names(what);
    return {title.arg(some), some == all ? pin : cut(all, atLength)};
}
