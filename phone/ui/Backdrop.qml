// The light behind the home screen. The bar, the page and the strip are three windows, and each
// shows its own piece of one picture.
import QtQuick
import "../ui"

Item {
    id: backdrop
    property real from: 0
    property real whole: 780
    anchors.fill: parent
    clip: true
    Image { y: -backdrop.from; width: parent.width; height: backdrop.whole; source: "image://glow/7a4226"; sourceSize.width: 640 }
}
