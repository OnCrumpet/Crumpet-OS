// The texts of broadcasts, which come in many writings.
#pragma once
#include <QByteArrayView>
#include <QString>

namespace text {
/// As DVB writes it (EN 300 468, Annex A). Empty where a broadcaster uses a code of its own.
QString dvb(QByteArrayView bytes);
/// As ATSC writes it (A/65, 6.10): the first language of a "multiple string structure".
QString atsc(QByteArrayView bytes);
}
