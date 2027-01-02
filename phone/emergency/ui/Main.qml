// Emergency calls: a number to choose or type, and then the call. It lies over the lock screen, for whoever holds
// the phone. So it does nothing else, and shows nothing of the person whose phone it is.
import QtQuick
import "../ui"

Window {
    id: window
    title: qsTr("Emergency call")
    color: Look.ground
    width: 390
    height: 780
    Binding { target: Look; property: "lines"; value: Math.min(window.width, window.height * (window.wide ? 0.95 : 0.55)) / 390 * 1080 }
    LayoutMirroring.enabled: place.rightToLeft
    LayoutMirroring.childrenInherit: true

    readonly property bool wide: width > height
    readonly property bool inCall: help.busy || help.state === "ended" || help.state === "failed"
    property string typed
    property bool keys: false                      // those that the other side hears, during a call
    property string heard
    property int seconds: 0

    function press(key) {
        idle.restart()
        if (window.inCall) {
            help.tone(key)
            window.heard = (window.heard + key).slice(-12)
            return
        }
        help.forget()
        if (/\d/.test(key) && window.typed.length < 6) window.typed += key
    }
    function rub() { idle.restart(); help.forget(); window.typed = window.typed.slice(0, -1) }
    function call(number) { idle.restart(); window.seconds = 0; window.heard = ""; window.keys = false; help.call(number) }
    function back() {
        if (help.busy) return
        if (window.inCall) { help.forget(); window.typed = "" }
        else Qt.quit()
    }
    onClosing: event => { if (help.busy && !event.spontaneous) event.accepted = false }

    // Opened by a pocket, or done with: the lock screen can go dark again. Never during a call.
    Timer { id: idle; interval: 60000; running: !help.busy; onTriggered: Qt.quit() }
    Timer { running: help.state === "active"; interval: 1000; repeat: true; onTriggered: window.seconds += 1 }

    Item {
        focus: true
        Keys.onPressed: event => {
            if (/^[0-9*#]$/.test(event.text)) window.press(event.text)
            else if (event.key === Qt.Key_Backspace) window.rub()
            else if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter) { if (!window.inCall && window.typed) window.call(window.typed) }
            else if (event.key === Qt.Key_Escape || event.key === Qt.Key_Back) window.back()
            else return
            event.accepted = true
        }
    }

    Item {
        id: head
        y: window.wide ? 0 : cutout.top // The camera looks through the screen there.
        width: parent.width
        height: 64 * Look.u
        Round {
            id: leave
            visible: !help.busy
            anchors { left: parent.left; leftMargin: 12 * Look.u; verticalCenter: parent.verticalCenter }
            width: 48 * Look.u
            plain: true
            sign: "close"
            name: qsTr("Close")
            onPressed: window.back()
        }
        Words {
            anchors { left: parent.left; right: parent.right; leftMargin: 64 * Look.u; rightMargin: 64 * Look.u; verticalCenter: parent.verticalCenter }
            horizontalAlignment: Text.AlignHCenter
            text: window.title
            font { pixelSize: 20 * Look.u; weight: Font.DemiBold }
        }
    }

    // What is said, above the keys or beside them.
    Item {
        id: said
        width: window.wide ? parent.width / 2 : parent.width
        anchors { top: head.bottom; bottom: window.wide ? parent.bottom : pad.visible ? pad.top : buttons.top }
        Column {
            visible: !window.inCall
            anchors.centerIn: parent
            width: parent.width - 40 * Look.u
            spacing: 20 * Look.u
            Flow {
                id: offers
                anchors.horizontalCenter: parent.horizontalCenter
                // As wide as what is in it, so that it stands in the middle.
                width: Math.min(parent.width, shown.length * 84 * Look.u - 10 * Look.u)
                spacing: 10 * Look.u
                readonly property var shown: help.numbers.slice(0, 4)
                Repeater {
                    model: offers.shown
                    Rectangle {
                        id: offer
                        required property string modelData
                        readonly property bool chosen: window.typed === modelData
                        width: 74 * Look.u; height: 48 * Look.u; radius: height / 2
                        color: chosen ? Look.accent : one.pressed ? "#333b4f" : Look.surface
                        border { width: Look.contrast ? 2 : 0; color: Look.line }
                        Accessible.role: Accessible.Button
                        Accessible.name: modelData
                        Accessible.onPressAction: choose()
                        // Only chosen: a pocket can touch once, and the call is another touch elsewhere.
                        function choose() { idle.restart(); help.forget(); window.typed = modelData }
                        Words { anchors.centerIn: parent; width: parent.width - 16 * Look.u; horizontalAlignment: Text.AlignHCenter; fontSizeMode: Text.HorizontalFit; minimumPixelSize: 9 * Look.u; text: offer.modelData; color: offer.chosen ? Look.onLight : Look.text; font { pixelSize: 20 * Look.u; weight: Font.DemiBold } }
                        TapHandler { id: one; onTapped: offer.choose() }
                    }
                }
            }
            Words {
                width: parent.width
                height: 48 * Look.u
                horizontalAlignment: Text.AlignHCenter
                verticalAlignment: Text.AlignVCenter
                text: window.typed
                font { pixelSize: 40 * Look.u; weight: Font.Light }
            }
            Words {
                width: parent.width
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.Wrap
                maximumLineCount: 3
                color: help.state === "refused" ? Look.bad : Look.dim
                font.pixelSize: 15 * Look.u
                text: help.state === "refused" ? qsTr("%1 is not an emergency number here.").arg(help.asked) : qsTr("Only emergency numbers can be called here.")
                Accessible.role: Accessible.AlertMessage
                Accessible.name: text
            }
        }
        Column {
            visible: window.inCall
            anchors.centerIn: parent
            width: parent.width - 40 * Look.u
            spacing: 14 * Look.u
            Words {
                width: parent.width
                horizontalAlignment: Text.AlignHCenter
                text: help.number
                font { pixelSize: 64 * Look.u; weight: Font.Light }
            }
            Words {
                width: parent.width
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.Wrap
                maximumLineCount: 4
                readonly property bool unsure: help.unsure && help.state === "ended"
                color: unsure || help.state === "failed" ? Look.bad : Look.text
                font.pixelSize: 19 * Look.u
                text: unsure ? qsTr("The modem did not confirm that the call has ended. Turn the phone off to be sure.")
                    : help.state === "calling" ? qsTr("Calling") : help.state === "ringing" ? qsTr("It rings") : help.state === "active" ? qsTr("Connected")
                    : help.state === "ended" ? qsTr("The call has ended") : qsTr("The call did not go through. Try again, or use another phone.")
                Accessible.role: Accessible.AlertMessage
                Accessible.name: text
            }
            Words {
                width: parent.width
                horizontalAlignment: Text.AlignHCenter
                visible: help.state === "active"
                color: Look.dim
                font.pixelSize: 19 * Look.u
                text: Math.floor(window.seconds / 60) + ":" + String(window.seconds % 60).padStart(2, "0")
            }
            Words {
                width: parent.width
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.Wrap
                maximumLineCount: 3
                visible: help.number !== help.asked
                color: Look.dim
                font.pixelSize: 15 * Look.u
                text: qsTr("%1 could not be called now, so this is %2.").arg(help.asked).arg(help.number)
            }
            Words { width: parent.width; horizontalAlignment: Text.AlignHCenter; visible: window.keys; text: window.heard; font.pixelSize: 24 * Look.u }
        }
    }

    Grid {
        id: pad
        visible: !window.inCall || window.keys
        columns: 3
        // Numbers stand the same way round in every language.
        LayoutMirroring.enabled: false
        readonly property real key: Math.min(72 * Look.u, (window.height - (window.wide ? 100 : 400) * Look.u) / 4)
        rowSpacing: 12 * Look.u
        columnSpacing: 26 * Look.u
        x: window.wide ? window.width * 0.75 - width / 2 : (window.width - width) / 2
        anchors { bottom: buttons.top; bottomMargin: 14 * Look.u }
        Repeater {
            model: ["1", "2", "3", "4", "5", "6", "7", "8", "9", window.inCall ? "*" : "", "0", window.inCall ? "#" : "delete"]
            Round {
                required property string modelData
                width: pad.key
                opacity: modelData ? 1 : 0
                enabled: modelData !== ""
                plain: modelData === "delete"
                label: modelData === "delete" ? "" : modelData
                sign: modelData === "delete" ? "delete" : ""
                name: modelData === "delete" ? qsTr("Delete") : modelData
                onPressed: modelData === "delete" ? window.rub() : window.press(modelData)
            }
        }
    }

    Row {
        id: buttons
        anchors { bottom: parent.bottom; bottomMargin: (window.wide ? 16 : 44) * Look.u }
        x: window.wide ? window.width * 0.75 - width / 2 : (window.width - width) / 2
        spacing: 12 * Look.u
        // During a call there are three, and they share the room.
        readonly property real each: Math.min(132 * Look.u, ((window.wide ? window.width / 2 : window.width) - 48 * Look.u) / 3)
        Wide {
            visible: help.busy
            width: buttons.each
            sign: "sound"
            label: qsTr("Loudspeaker")
            on: help.loud
            onPressed: help.setLoud(!help.loud)
        }
        Wide {
            visible: help.state === "active"
            width: buttons.each
            sign: "keyboard"
            label: qsTr("Keys")
            on: window.keys
            onPressed: window.keys = !window.keys
        }
        Wide {
            visible: help.busy
            width: buttons.each
            sign: "close"
            label: qsTr("End the call")
            colour: "#c03a3a"
            onPressed: help.hangUp()
        }
        Wide {
            visible: !help.busy
            enabled: window.inCall || window.typed.length > 1
            width: 240 * Look.u
            label: window.inCall ? qsTr("Call again") : qsTr("Call")
            colour: "#2f8a50"
            onPressed: window.call(window.inCall ? help.asked : window.typed)
        }
    }
}
