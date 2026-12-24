#include "batteries.h"
#include "decide.h"
#include <QDir>
#include <QFile>

using namespace Qt::StringLiterals;

Batteries::Batteries(QObject *parent)
    : QObject(parent)
{
    m_again.setInterval(5 * 60 * 1000);
    connect(&m_again, &QTimer::timeout, this, &Batteries::look);
    m_again.start();
    look();
}

void Batteries::look()
{
    const QString folder = qEnvironmentVariable("CRUMPET_BATTERIES", u"/sys/class/power_supply"_s);
    QVariantList list;
    const auto names = QDir(folder).entryList(QDir::AllEntries | QDir::NoDotAndDotDot);
    for (const QString &name : names) {
        const auto says = [&](const char *what) {
            QFile file(folder + u'/' + name + u'/' + QLatin1StringView(what));
            return file.open(QIODevice::ReadOnly) ? QString::fromUtf8(file.readAll()).trimmed() : QString();
        };
        // The others are this device's own.
        if (says("scope") != "Device"_L1 || says("type") != "Battery"_L1 || says("present") == "0"_L1)
            continue;
        const QString capacity = says("capacity");
        const int percent = decide::batteryOf(capacity, says("capacity_level"));
        const QString model = says("model_name");
        if (percent >= 0)
            list << QVariantMap{{u"id"_s, name}, {u"name"_s, model}, {u"sign"_s, decide::signOf(decide::batteryKind(name, model))},
                {u"percent"_s, percent}, {u"about"_s, capacity.isEmpty()}, {u"charging"_s, says("status") == "Charging"_L1}};
    }
    if (list == m_list)
        return;
    m_list = list;
    Q_EMIT changed();
}
