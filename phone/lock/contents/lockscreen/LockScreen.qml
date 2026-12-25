// The lock screen. KDE's screen locker shows this over everything else and keeps every touch and key
// from the apps. It cannot be got round from here: only a yes from the system ends it (Ask.qml).
//
// If a file here does not load, the locker shows KDE's own plain lock screen instead.
import QtQuick

Item {
    id: lock
    // The screen locker sets these two.
    property bool viewVisible: false
    property bool locked: false

    readonly property bool wide: width > height
    readonly property real travel: 280 * Look.u
    property real lift: 0                          // 0: the clock, 1: the keys. It follows the finger.
    property bool up: false
    property bool leaving: false

    Binding { target: Look; property: "u"; value: Math.max(0.9, Math.min(1.5, Math.min(lock.width, lock.height) / 360)) }

    function raise() {
        idle.restart()
        up = true
        // No password: a swipe is all it takes.
        if (ask.open) { leave(); return }
        ask.begin()
        settle.go(1)
    }
    function lower() { up = false; ask.drop(); settle.go(0) }
    function leave() {
        if (leaving) return
        leaving = true
        goodbye.start()
    }

    focus: true
    Keys.onPressed: event => {
        idle.restart()
        if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter) { if (lock.up) pad.submit(); else lock.raise() }
        else if (event.key === Qt.Key_Backspace) pad.rub()
        else if (event.key === Qt.Key_Escape) lock.lower()
        else if (event.key === Qt.Key_Up || event.key === Qt.Key_Space && !lock.up) lock.raise()
        else if (/^[^\x00-\x1f\x7f]+$/.test(event.text)) { if (!lock.up) lock.raise(); pad.type(event.text) }
        else return
        event.accepted = true
    }

    Ask {
        id: ask
        // Before a question came there is no password, and it takes a swipe. After it, this was the
        // right answer.
        onOpenChanged: if (open && (lock.up || authenticator.hadPrompt)) lock.leave()
        onWrong: { idle.restart(); pad.wrong() }
    }

    Rectangle { anchors.fill: parent; color: Look.ground }
    // Drawn once and kept as a picture: a phone without a graphics driver is slow.
    Image { anchors.fill: parent; source: "glow.svg"; sourceSize: Qt.size(lock.wide ? 780 : 360, lock.wide ? 360 : 780) }

    Item {
        id: all
        anchors.fill: parent

        Column {
            id: clock
            property var now: new Date()
            readonly property real move: lock.wide ? 0 : lock.lift * lock.travel
            width: lock.width
            y: lock.height * (lock.wide ? 0.24 : 0.17) - move
            opacity: Math.max(0, 1 - lock.lift * 1.8)
            visible: opacity > 0
            spacing: 8 * Look.u
            Words {
                anchors.horizontalCenter: parent.horizontalCenter
                // "09 h 25" in Canada's French is as wide as the screen otherwise.
                width: parent.width - 56 * Look.u
                horizontalAlignment: Text.AlignHCenter
                fontSizeMode: Text.HorizontalFit
                text: Say.time(clock.now)
                font { pixelSize: 92 * Look.u; weight: Font.Light }
            }
            Words {
                anchors.horizontalCenter: parent.horizontalCenter
                text: Say.date(clock.now)
                font { pixelSize: 19 * Look.u; weight: Font.Medium }
            }
            Loader { anchors.horizontalCenter: parent.horizontalCenter; source: "Battery.qml" }
            // Exactly when the minute changes.
            Timer {
                running: true; repeat: true; triggeredOnStart: true
                onTriggered: { clock.now = new Date(); interval = 60020 - clock.now.getTime() % 60000 }
            }
        }
        Column {
            anchors { horizontalCenter: parent.horizontalCenter; bottom: parent.bottom; bottomMargin: 30 * Look.u + lock.lift * lock.travel }
            opacity: Math.max(0, 1 - lock.lift * 3)
            visible: opacity > 0
            spacing: 4 * Look.u
            Image {
                id: arrow
                anchors.horizontalCenter: parent.horizontalCenter
                width: 26 * Look.u; height: width
                sourceSize: Qt.size(Math.ceil(width), Math.ceil(width))
                source: "signs/up.svg"
                transform: Translate { id: hint }
                SequentialAnimation {
                    id: nudge
                    NumberAnimation { target: hint; property: "y"; to: -14 * Look.u; duration: 160; easing.type: Easing.OutQuad }
                    NumberAnimation { target: hint; property: "y"; to: 0; duration: 420; easing.type: Easing.OutBounce }
                }
            }
            Words { width: Math.min(implicitWidth, lock.width - 32 * Look.u); wrapMode: Text.Wrap; horizontalAlignment: Text.AlignHCenter; text: Say.it("Swipe up to unlock"); color: Look.dim; font.pixelSize: 15 * Look.u }
        }
        Pad {
            id: pad
            width: lock.width; height: lock.height
            y: (1 - lock.lift) * lock.travel
            opacity: Math.max(0, lock.lift * 1.6 - 0.6)
            visible: opacity > 0
            shown: lock.up
            checking: ask.checking
            trouble: ask.trouble
            wait: ask.wait
            onEntered: text => { idle.restart(); ask.give(text) }
        }
    }

    TapHandler {
        enabled: !lock.up
        // Asked as the finger comes down, so that the answer is there when it goes up.
        onPressedChanged: if (pressed) ask.begin()
        // Without a password a tap is too little: a pocket can do that.
        onTapped: if (ask.open) nudge.restart(); else lock.raise()
    }
    DragHandler {
        id: drag
        property real from: 0
        target: null
        xAxis.enabled: false
        onActiveChanged: {
            if (active) { settle.stop(); from = lock.lift; ask.begin(); return }
            const speed = -centroid.velocity.y / lock.travel      // in screens of travel for each second
            const upward = speed > 1.2 || speed > -1.2 && lock.lift > 0.4
            if (upward) lock.raise(); else lock.lower()
        }
        onActiveTranslationChanged: if (active) lock.lift = Math.max(0, Math.min(1.12, from - activeTranslation.y / lock.travel))
    }
    SpringAnimation {
        id: settle
        function go(to) { stop(); settle.to = to; start() }
        target: lock; property: "lift"
        spring: 5; damping: 0.42; epsilon: 0.002
    }
    // Left alone half way: back to the clock, and what was typed is gone.
    Timer { id: idle; interval: 30000; running: lock.up; onTriggered: lock.lower() }

    SequentialAnimation {
        id: goodbye
        ParallelAnimation {
            NumberAnimation { target: all; property: "opacity"; to: 0; duration: Look.quick }
            NumberAnimation { target: all; property: "y"; to: -60 * Look.u; duration: Look.quick; easing.type: Easing.InQuad }
        }
        ScriptAction { script: Qt.quit() }
    }
}
