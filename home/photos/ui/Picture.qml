// A photo, or the first picture of a video, cut to fill its place.
import QtQuick
import "../ui"

Rectangle {
    id: picture
    property string path
    property bool video: false
    property int turn: 0
    property real signSize: 44 * Look.u
    color: Look.surface
    Image {
        id: image
        anchors.fill: parent
        // In steps, so that the same photo is not opened again for a few dots more.
        sourceSize: Qt.size(Math.ceil(width * Screen.devicePixelRatio / 40) * 40, Math.ceil(height * Screen.devicePixelRatio / 40) * 40)
        source: picture.path && width > 0 ? "image://thumb/" + picture.turn + "/" + encodeURIComponent((picture.video ? "video:" : "") + picture.path) : ""
        fillMode: Image.PreserveAspectCrop
        asynchronous: true
        cache: false                // image://thumb keeps them itself, and knows how many
        opacity: status === Image.Ready ? 1 : 0
        Behavior on opacity { NumberAnimation { duration: Look.quick } }
    }
    Sign { visible: image.status === Image.Error; anchors.centerIn: parent; name: picture.video ? "begin" : "photos"; colour: Look.dim; size: picture.signSize }
    Rectangle {
        visible: picture.video && image.status === Image.Ready
        anchors.centerIn: parent
        width: picture.signSize * 1.6; height: width; radius: width / 2
        color: "#99000000"
        Sign { anchors.centerIn: parent; name: "begin"; size: picture.signSize }
    }
}
