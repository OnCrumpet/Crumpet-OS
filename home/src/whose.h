// Which app a player or a sound is from. A window says the name of its app and a number of its program,
// but the sound of a browser comes from another program than its window. What systemd started together
// is one app, and in a Flatpak, where the numbers are other ones, the name is what counts.
#pragma once
#include <QFile>
#include <QString>

struct Whose
{
    QString app;  // its entry's name
    QString unit; // as unitOf() says it

    bool nobody() const { return app.isEmpty() && unit.isEmpty(); }
    bool has(const QString &otherApp, const QString &otherUnit) const
    {
        return (!app.isEmpty() && app == otherApp) || (!unit.isEmpty() && unit == otherUnit);
    }
    /// The app's part of what a file /proc/N/cgroup says. Empty for what is of no app: the home screen
    /// itself, and whatever has this number outside of a Flatpak.
    static QString unitIn(const QString &cgroup)
    {
        const QString path = cgroup.trimmed().section(QLatin1String("::"), 1);
        const auto parts = path.split(u'/');
        for (qsizetype i = 0; i < parts.size(); i++)
            if (parts[i].startsWith(QLatin1String("app-")) && (parts[i].endsWith(QLatin1String(".scope")) || parts[i].endsWith(QLatin1String(".service"))))
                return parts[i];
        return {};
    }
    static QString unitOf(quint32 pid)
    {
        QFile file(QStringLiteral("/proc/%1/cgroup").arg(pid));
        return pid && file.open(QIODevice::ReadOnly) ? unitIn(QString::fromUtf8(file.readAll())) : QString();
    }
};
