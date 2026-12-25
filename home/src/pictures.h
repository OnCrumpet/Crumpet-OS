// The pictures the interface asks for by name: icons of apps, Crumpet's own signs in any
// colour, the glow behind a page, and windows.
#pragma once
#include <QImage>
#include <QQuickImageProvider>

class QQmlEngine;

namespace Pictures {
void provideTo(QQmlEngine *engine, const QString &uiFolder);
/// A deep colour that goes with an app's icon, for the tile behind it.
QString colourOf(const QString &icon);
/// Whether there is a picture of this name, also in a folder that came after this program started.
bool hasIcon(const QString &name);
/// How large card() makes a picture. For a TV unless a program says otherwise.
void cardSize(const QSize &size, int corner);
/// A window as the home screen shows it: its top, as wide as a card, with round corners.
QImage card(const QImage &window);
void keep(const QString &window, const QImage &picture);
void forget(const QString &window);
}
