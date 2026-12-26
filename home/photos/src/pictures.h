// Opens photos, small for the grid and as large as the screen for looking at.
#pragma once
#include <QImage>
#include <QQmlEngine>
#include <QSize>

namespace photo {

/// No larger than it has to be to fit into BOUND, or with COVER to fill it, upright, in the
/// screen's colours. EVERY also opens what Qt itself cannot. Null if it cannot be opened.
QImage open(const QString &path, QSize bound, bool cover, bool every);
/// The same for one that has to fill BOUND, also what Qt cannot open. It takes a while.
QImage whole(const QString &path, int turn, QSize bound);
/// image://photo/TURN/PATH and image://thumb/TURN/PATH
void provideTo(QQmlEngine *engine);

}
