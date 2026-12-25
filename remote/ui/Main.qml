// What the TV shows: the code for a new phone, and the phones that were paired. It is steered with
// a remote, or with a phone that is paired already.
import QtQuick
import Crumpet.Remote

Window {
    id: window
    title: qsTr("Phone as remote")
    LayoutMirroring.enabled: Application.layoutDirection === Qt.RightToLeft
    LayoutMirroring.childrenInherit: true
    color: ground
    width: 1920
    height: 1080

    // The colours and sizes of the home screen: home/ui/Look.qml.
    readonly property color ground: "#0b0d12"
    readonly property color surface: "#1a1f2b"
    readonly property color ink: "#f3f4f8"
    readonly property color dim: "#aab2c3"
    readonly property color accent: "#f0a070"
    readonly property color onLight: "#0e1014"
    readonly property color bad: "#ff9d9d"
    // As high as the screen, or as high as its width allows.
    readonly property real u: Math.min(height, width * 9 / 16) / 1080
    // Text also grows with the size that was chosen in the home screen's settings.
    property real size: 1
    readonly property real t: u * size * fit
    // Smaller again, a little at a time, where one phone of the list would not fit any more.
    property real fit: 1
    readonly property real spare: list.height - (phones.list.length ? 100 * t : 0)
    // They would only move with the next picture, after more steps than it takes.
    function lay() { for (const part of [both, typed, how]) part.forceLayout() }
    function shrink() {
        if (!visible || all.height <= 0) return
        lay()
        while (spare < 0 && fit > 0.6) { fit -= 0.05; lay() }
    }
    onSpareChanged: Qt.callLater(shrink)
    onSizeChanged: fit = 1
    component Words: Text { color: window.ink; font.family: "Inter"; font.pixelSize: 36 * window.t; textFormat: Text.PlainText; wrapMode: Text.Wrap }

    property string sure: ""        // the phone that was chosen once, and is asked about again
    property string news: ""        // the phone that was just paired
    onVisibleChanged: { fit = 1; Qt.callLater(shrink); sure = ""; news = ""; list.currentIndex = 0 }
    Connections { target: server; function onPaired(name) { window.news = name; window.sure = "" } }

    Item {
        id: all
        // TVs may cut off the edge of the picture.
        anchors { fill: parent; leftMargin: 96 * window.u; rightMargin: 96 * window.u; topMargin: 72 * window.u; bottomMargin: 60 * window.u }
        focus: true
        Keys.onPressed: event => {
            if ([Qt.Key_Escape, Qt.Key_Back, Qt.Key_Backspace].includes(event.key)) {
                event.accepted = true
                if (event.isAutoRepeat) return
                if (window.sure) window.sure = ""
                else window.close()
            } else if (event.key === Qt.Key_Down || event.key === Qt.Key_Up) {
                event.accepted = true
                window.sure = ""
                if (event.key === Qt.Key_Down) list.incrementCurrentIndex(); else list.decrementCurrentIndex()
            } else if ([Qt.Key_Return, Qt.Key_Enter, Qt.Key_Select, Qt.Key_Space].includes(event.key)) {
                event.accepted = true
                if (!event.isAutoRepeat && list.currentItem) list.currentItem.choose()
            }
        }

        Column {
            id: how
            anchors.left: parent.left // so that it changes sides in Arabic
            width: parent.width - square.width - 100 * window.u
            spacing: 26 * window.u
            Words { width: parent.width; text: qsTr("Connect a phone"); font { pixelSize: 64 * window.u * Math.min(window.size, 1.2); weight: Font.Bold; letterSpacing: -1 * window.u } }
            Words {
                width: parent.width
                color: server.blocked ? window.bad : window.dim
                lineHeight: 1.2
                text: !server.blocked && !server.offline ? qsTr("Point the phone's camera at the square and open the link. The phone becomes remote, keyboard and touchpad, and can send photos and files. There is nothing to install.")
                    : server.blocked ? qsTr("Another program on this device is in the way. Do not open the remote on a phone until this device was restarted.")
                                     : qsTr("This device is not on a network yet. Connect it to the Wi-Fi or cable that the phone uses, under Settings on the home screen.")
            }
            Column {
                id: typed
                visible: !server.blocked && !server.offline
                width: parent.width
                spacing: 8 * window.u
                Words { width: parent.width; color: window.dim; font.pixelSize: 32 * window.t; text: qsTr("On a computer, or if it cannot scan, open this address and type the code:") }
                Flow {
                    id: both
                    width: parent.width
                    spacing: 48 * window.u
                    Words { text: server.address; font { pixelSize: 46 * window.t; weight: Font.DemiBold; features: { "tnum": 1 } } }
                    Words { text: server.code; color: window.accent; font { pixelSize: 46 * window.t; weight: Font.DemiBold; letterSpacing: 3 * window.u; features: { "tnum": 1, "zero": 1 } } }
                }
            }
        }

        Rectangle {
            id: square
            anchors.right: parent.right
            width: 480 * window.u
            height: width
            radius: 28 * window.u
            color: server.link ? "white" : window.surface
            Picture {
                anchors { fill: parent; margins: 8 * window.u }
                text: server.link
                Accessible.role: Accessible.Graphic
                Accessible.name: qsTr("The code to scan")
            }
        }

        Words {
            id: heading
            y: Math.max(square.height, how.height) + 36 * window.u
            width: parent.width
            color: phones.unsaved ? window.bad : window.news ? window.accent : window.dim
            font { pixelSize: 32 * window.t; weight: Font.DemiBold }
            text: phones.unsaved ? qsTr("This could not be written down, perhaps because the disk is full. After a restart the list of phones may be different.")
                : window.news ? qsTr("%1 is paired and can be used now").arg(window.news)
                : phones.list.length ? qsTr("Phones that can steer this device") : qsTr("No other phone or computer on your network can steer this device until it was paired here.")
        }
        ListView {
            id: list
            anchors { top: heading.bottom; topMargin: 16 * window.u; bottom: parent.bottom }
            width: parent.width
            clip: true
            spacing: 8 * window.u
            model: phones.list
            onModelChanged: currentIndex = Math.max(0, Math.min(currentIndex, count - 1))
            delegate: Rectangle {
                id: line
                required property var modelData
                required property int index
                readonly property bool chosen: ListView.isCurrentItem
                readonly property bool asking: window.sure === modelData.id
                function choose() {
                    if (asking) { window.sure = ""; window.news = ""; phones.forget(modelData.id) }
                    else window.sure = modelData.id
                }
                width: ListView.view.width
                height: asking ? Math.max(88 * window.t, name.height + 16 * window.u) : 88 * window.t
                radius: 16 * window.u
                color: chosen ? window.ink : "#0fffffff"
                Accessible.role: Accessible.Button
                Accessible.name: name.text + ", " + state.text
                TapHandler { onTapped: { list.currentIndex = line.index; line.choose() } }
                Words {
                    id: name
                    anchors { left: parent.left; leftMargin: 28 * window.u; right: state.left; rightMargin: 20 * window.u; verticalCenter: parent.verticalCenter }
                    text: line.asking ? qsTr("Forget %1? It has to be paired again after that.").arg(line.modelData.name) : line.modelData.name
                    color: line.chosen ? window.onLight : window.ink
                    elide: Text.ElideRight
                    horizontalAlignment: Text.AlignLeft // "iPhone" too starts at the right in Arabic
                    wrapMode: line.asking ? Text.Wrap : Text.NoWrap
                    maximumLineCount: line.asking ? 3 : 1
                    font { pixelSize: (line.asking ? 30 : 36) * window.t; weight: Font.Medium }
                }
                Words {
                    id: state
                    anchors { right: parent.right; rightMargin: 28 * window.u; verticalCenter: parent.verticalCenter }
                    text: line.asking ? qsTr("OK to forget it, Back to keep it") : server.here.includes(line.modelData.id) ? qsTr("Connected")
                        : qsTr("Last used %1").arg(Qt.formatDate(line.modelData.seen, Qt.locale().dateFormat(Locale.ShortFormat)))
                    color: line.chosen ? "#474e5e" : window.dim
                    font.pixelSize: 30 * window.t
                }
            }
        }
    }
}
