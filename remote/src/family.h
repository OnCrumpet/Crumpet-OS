// Whether a grown-up has the TV (docs/FAMILY.md).
#pragma once
#include <QObject>
#include <QString>
#include <functional>

// Where the service answers, what says that this system has it, and how long to wait, in milliseconds.
// For the test, which must not ask the device it runs on.
inline QString familySocket = QStringLiteral("/run/crumpet-os-family");
inline QString familyUnit = QStringLiteral("/usr/lib/systemd/system/crumpet-os-family.socket");
inline int familyPatience = 8000;

/// Tells `then`, unless `who` is gone by then. A child has it also when nobody said yet who is there, or
/// when the service that knows does not answer.
void askForGrownUp(QObject *who, const std::function<void(bool)> &then);
