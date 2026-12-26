#include "looks.h"
#include <KConfigGroup>
#include <KSharedConfig>
#include <QFile>
#include <QFont>
#include <QProcess>
#include <QStandardPaths>

using namespace Qt::StringLiterals;

/// Plasma has no size for everything that also works without a restart of the session, but all of
/// it grows with the fonts. System Settings shows and changes these same lines.
static void setFonts(qreal size)
{
    const auto config = KSharedConfig::openConfig(u"kdeglobals"_s, KConfig::FullConfig);
    static const struct { const char *group, *key; int points; } fonts[] = {
        {"General", "font", 10}, {"General", "menuFont", 10}, {"General", "toolBarFont", 10},
        {"General", "smallestReadableFont", 8}, {"General", "fixed", 10}, {"WM", "activeFont", 10},
    };
    for (const auto &[group, key, points] : fonts) {
        KConfigGroup lines(config, QLatin1String(group));
        lines.revertToDefault(key);
        QFont font(key == "fixed"_L1 ? u"Hack"_s : u"Noto Sans"_s, points);
        if (const QString set = lines.readEntry(key, QString()); !set.isEmpty())
            font.fromString(set);
        font.setPointSizeF(font.pointSizeF() * size);
        if (size != 1)
            lines.writeEntry(key, font.toString());
    }
    config->syncNow();
}

Looks::Looks(const QString &edition, QObject *parent)
    : QObject(parent)
    , m_tv(edition == "tv"_L1)
    , m_home(u"crumpet-home"_s, u"settings"_s)
{
    // Also after a setup that was broken off.
    if (m_tv) {
        m_size = qBound(1.0, m_home.value("size", 1.0).toDouble(), 1.6);
        m_contrast = m_home.value("contrast", false).toBool();
    }
    QFile chosen(QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + u"/crumpet-home/chosen"_s);
    m_ownHome = m_tv && !(chosen.open(QIODevice::ReadOnly) && chosen.readAll().trimmed() == "bigscreen");
}

void Looks::setSize(qreal size)
{
    m_size = size;
    if (m_tv)
        m_home.setValue("size", size);
    else
        setFonts(size);
    Q_EMIT changed();
}

void Looks::like(const QString &id, bool on)
{
    QStringList all = liked();
    all.removeAll(id);
    if (on)
        all << id;
    m_home.setValue("liked", all);
    Q_EMIT changed();
}

void Looks::readAloud(bool on)
{
    if (!m_tv) {
        const auto config = KSharedConfig::openConfig(u"kaccessrc"_s, KConfig::NoGlobals);
        KConfigGroup(config, u"ScreenReader"_s).writeEntry("Enabled", on);
        config->syncNow();
    } else if (on && !m_ownHome) {
        m_ownHome = m_switched = QProcess::execute(u"crumpet-home-switch"_s, {u"--only-set"_s, u"crumpet"_s}) == 0;
        Q_EMIT changed();
    } else if (!on && m_switched) {
        // It was only for the voice.
        m_ownHome = m_switched = QProcess::execute(u"crumpet-home-switch"_s, {u"--only-set"_s, u"bigscreen"_s}) != 0;
        Q_EMIT changed();
    }
}

void Looks::setContrast(bool contrast)
{
    m_contrast = contrast;
    m_home.setValue("contrast", contrast);
    Q_EMIT changed();
}
