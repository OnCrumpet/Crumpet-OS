// The TV listens for one sentence, and shows that it does for as long as it does. OK says that one is done.
import QtQuick

FocusScope {
    id: page
    property Item from: null
    property var done: null            // hears the words
    property var types: null           // for who would rather type
    property string about
    property string hint
    property string trouble
    property bool covered: false      // by something that takes the keys, or an app
    readonly property bool thinks: listen.does === "thinks"
    readonly property var spokenTitle: [title.text, state.text]
    anchors.fill: parent
    visible: false

    /// { about, hint, done(words), types() }
    function ask(what) {
        if (covered) return
        about = what.about || ""; hint = what.hint || ""; done = what.done; types = what.types
        visible = true
        buttons.toFirst()
        buttons.forceActiveFocus()
        again()
    }
    function again() { trouble = ""; sound.pauseAll(); listen.begin(hint) }
    function hide() { if (!visible) return; visible = false; if (from) from.forceActiveFocus() }
    // However it goes away, no microphone is on from here on.
    onCoveredChanged: if (covered) hide()
    onVisibleChanged: if (!visible) listen.cancel()
    Connections {
        target: listen
        enabled: page.visible
        function onHeard(words) {
            if (!words) { page.trouble = qsTr("Nothing was understood. Say it once more, closer to the microphone."); return }
            const then = page.done
            page.hide()
            then(words)
        }
        function onFailed(why) { if (why === "lost" || why === "full") return; page.trouble = why === "deaf" ? qsTr("No sound came from the microphone.") : qsTr("That did not work") }
    }
    Keys.onPressed: event => {
        event.accepted = true
        if (event.key === Qt.Key_Escape || event.key === Qt.Key_Back) hide()
    }

    Rectangle { anchors.fill: parent; color: "#e605070b" }
    Column {
        anchors.centerIn: parent
        scale: Math.min(1, 0.94 * page.height / height)
        spacing: 30 * Look.u
        width: Math.min(1100 * Look.u, page.width * 0.94)
        Words { id: title; width: parent.width; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.Wrap; text: qsTr("What do you feel like?"); font { pixelSize: 48 * Look.u; weight: Font.Bold } }
        Words { width: parent.width; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.Wrap; text: page.about; color: Look.dim; font.pixelSize: 28 * Look.u }
        Item {
            width: parent.width; height: 260 * Look.u
            Rectangle {
                objectName: "loud"
                anchors.centerIn: parent
                width: (150 + 110 * (listen.does === "hears" ? listen.level : 0)) * Look.u; height: width; radius: width / 2
                color: Look.accent
                opacity: 0.35
                Behavior on width { enabled: Look.quick > 0; NumberAnimation { duration: 90 } }
            }
            Rectangle {
                anchors.centerIn: parent
                width: 150 * Look.u; height: width; radius: width / 2
                color: listen.does === "hears" ? Look.accent : Look.surface
                Sign { anchors.centerIn: parent; name: "microphone"; size: 76 * Look.u; colour: Look.text }
            }
        }
        Words { id: state; width: parent.width; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.Wrap; text: page.trouble || (page.thinks ? qsTr("One moment") : qsTr("The TV is listening. Say it now.")); font.pixelSize: 32 * Look.u }
        ButtonRow {
            id: buttons
            anchors.horizontalCenter: parent.horizontalCenter
            size: 120 * Look.u
            gap: 110 * Look.u
            list: [page.trouble ? { sign: "microphone", label: qsTr("Try again"), run: () => page.again() }
                                : { sign: "check", label: qsTr("That was all"), run: () => listen.finish() },
                   { sign: "keyboard", label: qsTr("Type it"), run: () => { const then = page.types; page.hide(); then() } }]
        }
    }
}
