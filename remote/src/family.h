// Whether a grown-up has the TV (docs/FAMILY.md).
#pragma once
#include <QObject>
#include <functional>

/// Tells `then`, unless `who` is gone by then. A child has it also when nobody said yet who is there, or
/// when the service that knows does not answer.
void askForGrownUp(QObject *who, const std::function<void(bool)> &then);
