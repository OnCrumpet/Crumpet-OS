// One photo on the whole screen. The small picture from the grid is there at once, the sharp one
// takes its place when it is ready.
import QtQuick
import "../ui"

Item {
    id: slide
    property int index: -1
    property var photo: ({})
    property real zoom: 1
    property bool opening: false            // the video, which has a program of its own
    readonly property bool failed: whole.status === Image.Error
    readonly property bool ready: whole.status === Image.Ready || failed
    readonly property size shown: Qt.size(whole.paintedWidth, whole.paintedHeight)
    readonly property string where: photo.path ? (photo.turn || 0) + "/" + encodeURIComponent((photo.video ? "video:" : "") + photo.path) : ""
    readonly property real dots: Screen.devicePixelRatio
    function load(number) { index = number; photo = library.at(number) }

    Image {
        id: whole
        anchors.fill: parent
        sourceSize: Qt.size(Math.round(slide.width * slide.dots), Math.round(slide.height * slide.dots))
        source: slide.where && slide.width > 0 ? "image://photo/" + slide.where : ""
        fillMode: Image.PreserveAspectFit
        asynchronous: true
        mipmap: true
    }
    // More of it than the screen has dots, once it is made larger.
    Image {
        readonly property real more: Math.min(slide.zoom, 8000 / Math.max(1, slide.width * slide.dots))
        anchors.fill: parent
        visible: status === Image.Ready
        sourceSize: Qt.size(Math.round(slide.width * slide.dots * more), Math.round(slide.height * slide.dots * more))
        source: slide.zoom > 1 && !slide.photo.video && whole.status === Image.Ready ? whole.source : ""
        fillMode: Image.PreserveAspectFit
        asynchronous: true
        cache: false
    }
    Column {
        anchors.centerIn: parent
        visible: slide.failed && !slide.photo.video
        spacing: 24 * Look.u
        Sign { anchors.horizontalCenter: parent.horizontalCenter; name: "photos"; size: 110 * Look.u; colour: Look.dim }
        Words { text: qsTr("This photo cannot be opened"); color: Look.dim; font.pixelSize: 32 * Look.u }
    }
    Rectangle {
        visible: (slide.photo.video || false) && !slide.opening
        anchors.centerIn: parent
        width: 170 * Look.u; height: width; radius: width / 2
        color: "#99000000"
        border { width: 4 * Look.u; color: Look.text }
        Sign { anchors.centerIn: parent; name: "begin"; size: 90 * Look.u }
    }
    Rectangle {
        visible: slide.opening
        anchors.centerIn: parent
        width: opens.implicitWidth + 80 * Look.u; height: 84 * Look.u; radius: height / 2
        color: "#99000000"
        Words { id: opens; anchors.centerIn: parent; text: qsTr("Opening the video…"); font.pixelSize: 32 * Look.u }
    }
}
