// Watching. Nothing is over the picture unless somebody presses a key.
//   Up, down     the next channel, the one before     Left, right   ten seconds back and on
//   Digits       to this channel                      Play          stop, go on
//   OK           the buttons                          Back          leaves
import QtQuick
import "../ui"

FocusScope {
    id: page
    property var picture
    signal leave
    signal guide
    signal list
    signal ask(var what)
    /// "": nothing is over the picture, "tells": what is on, "knobs": and the buttons
    property string bar: ""
    property int knob: 0
    property string typed: ""
    // Behind what is live there is still something to watch when the signal goes.
    readonly property string trouble: live.resting ? "resting" : live.behind > 2 && live.trouble !== "unplayable" ? "" : live.trouble
    readonly property var channel: live.channels[live.at] || ({})
    readonly property var on: { live.news; live.behind; return channel.id ? live.nowAndNext(channel.id) : [] }
    readonly property var now: on[0] || ({})
    readonly property var sounds: picture.tracks.filter(track => track.kind === "audio")
    readonly property var captions: picture.tracks.filter(track => track.kind === "sub")
    readonly property bool captioned: captions.some(track => track.chosen)
    LayoutMirroring.enabled: device.rightToLeft
    LayoutMirroring.childrenInherit: true

    readonly property var knobs: [
        { id: "guide", sign: "calendar", text: qsTr("Guide"), run: () => { page.bar = ""; page.guide() } },
        { id: "list", sign: "list", text: qsTr("Channels"), run: () => { page.bar = ""; page.list() } },
        { id: "pause", sign: live.paused ? "begin" : "pause", text: live.paused ? qsTr("Go on") : qsTr("Pause"), run: () => live.pause(!live.paused) },
        ...(live.behind ? [{ id: "live", sign: "next", text: qsTr("Back to live"), run: () => live.toLive() }] : []),
        ...(captions.length ? [{ id: "captions", sign: "captions", text: captioned ? qsTr("Captions off") : qsTr("Captions"), run: () => page.chooseCaptions() }] : []),
        ...(sounds.length > 1 ? [{ id: "sound", sign: "sound", text: qsTr("Sound"), run: () => page.chooseSound() }] : []),
        { id: "favourite", sign: "heart", text: channel.favourite ? qsTr("No longer a favourite") : qsTr("Favourite"), run: () => live.setFavourite(page.channel.id, !page.channel.favourite) }
    ]
    // Buttons come and go, and the remote stays on the same one.
    property string stay: "guide"
    onKnobsChanged: { const same = knobs.findIndex(one => one.id === stay); knob = same >= 0 ? same : Math.min(knob, knobs.length - 1) }
    function to(at) { knob = Math.max(0, Math.min(knobs.length - 1, at)); stay = knobs[knob].id }

    function tell() { if (bar !== "knobs") bar = "tells"; hide.restart() }
    function step(by) { live.step(by); tell() }
    function nameOf(track, index) {
        return (track.name || qsTr("Number %1").arg(index + 1)) + (track.described ? " · " + qsTr("for people who cannot see the picture") : "")
    }
    function chooseCaptions() {
        if (captioned) picture.choose("sub", 0)
        else if (captions.length === 1) picture.choose("sub", captions[0].id)
        else ask({ title: qsTr("Captions"), choices: captions.map((track, index) => ({ label: nameOf(track, index), run: () => page.picture.choose("sub", track.id) })) })
    }
    function chooseSound() {
        ask({ title: qsTr("Sound"), choices: sounds.map((track, index) => ({ label: nameOf(track, index), kind: "choice", value: track.chosen, run: () => page.picture.choose("audio", track.id) })) })
    }
    function type(digit) {
        typed += digit
        // With a number that is complete one need not wait.
        gone.restart()
    }
    function finishTyping() {
        const number = typed
        typed = ""
        if (number && !live.type(number)) nothing.restart()
        tell()
    }
    function minutes(seconds) {
        const two = number => String(number).padStart(2, "0")
        return (seconds >= 3600 ? Math.floor(seconds / 3600) + ":" + two(Math.floor(seconds / 60) % 60) : Math.floor(seconds / 60)) + ":" + two(seconds % 60)
    }

    Timer { id: hide; interval: page.bar === "knobs" ? 8000 : 5000; running: page.bar !== "" && page.activeFocus && !live.paused; onTriggered: page.bar = "" }
    Timer { id: gone; interval: 1800; onTriggered: page.finishTyping() }
    Timer { id: nothing; interval: 3000 }
    // A picture that stands still can burn into a screen.
    Rectangle { anchors.fill: parent; color: "black"; opacity: longPaused.passed ? 0.75 : 0; Behavior on opacity { NumberAnimation { duration: Look.slow } } }
    Timer { id: longPaused; property bool passed: false; interval: 600000; running: live.paused; onRunningChanged: if (!running) passed = false; onTriggered: passed = true }

    Press { id: press; onPressed: { if (live.resting) { live.pause(false); page.tell() } else if (page.bar === "knobs") page.knobs[page.knob].run(); else { page.to(0); page.bar = "knobs" } hide.restart() } }
    Keys.onPressed: event => {
        const key = event.key, forward = device.rightToLeft ? Qt.Key_Left : Qt.Key_Right, backward = device.rightToLeft ? Qt.Key_Right : Qt.Key_Left
        event.accepted = true
        hide.restart()
        if (page.typed && press.isOk(key)) { gone.stop(); page.finishTyping() }
        else if (press.isBack(key)) {
            if (event.isAutoRepeat) return
            if (page.typed) { gone.stop(); page.typed = "" }
            else if (page.bar) page.bar = ""
            else page.leave()
        }
        else if (key >= Qt.Key_0 && key <= Qt.Key_9) { if (page.typed.length < 6) page.type(String(key - Qt.Key_0)) }
        else if ([Qt.Key_Period, Qt.Key_Comma, Qt.Key_Minus].includes(key)) { if (page.typed && !page.typed.includes(".")) page.type(".") }
        else if (key === Qt.Key_Up || key === Qt.Key_ChannelUp || key === Qt.Key_PageUp || key === Qt.Key_MediaNext) page.step(1)
        else if (key === Qt.Key_Down || key === Qt.Key_ChannelDown || key === Qt.Key_PageDown || key === Qt.Key_MediaPrevious) page.step(-1)
        else if (page.bar === "knobs" && (key === forward || key === backward)) page.to(page.knob + (key === forward ? 1 : -1))
        // Time runs the same way everywhere, as on every player.
        else if (key === Qt.Key_Left || key === Qt.Key_AudioRewind) { live.jump(-10); page.tell() }
        else if (key === Qt.Key_Right || key === Qt.Key_AudioForward) { live.jump(10); page.tell() }
        else if ([Qt.Key_MediaPlay, Qt.Key_MediaPause, Qt.Key_MediaTogglePlayPause].includes(key)) { live.pause(!live.paused && !live.resting); page.tell() }
        else if (key === Qt.Key_Guide) { page.bar = ""; page.guide() }
        else if (key === Qt.Key_Info) page.tell()
        else if (key === Qt.Key_Subtitle && page.captions.length) page.chooseCaptions()
        else if (key === Qt.Key_Menu) { page.to(0); page.bar = "knobs" }
        else { event.accepted = false; press.keyDown(event) }
    }
    TapHandler { onTapped: { page.to(0); page.bar = page.bar ? "" : "knobs" } }

    // --- What is wrong, or that it is on its way
    Rectangle { anchors.fill: parent; visible: page.trouble !== ""; color: "#e0000000" } // over the last picture
    Column {
        anchors.centerIn: parent
        width: 1100 * Look.u
        spacing: 22 * Look.u
        visible: page.trouble !== "" || (!page.picture.seen && !slow.running)
        Sign { anchors.horizontalCenter: parent.horizontalCenter; visible: page.trouble !== ""; name: ({ encrypted: "lock", resting: "pause", unplayable: "warning" })[page.trouble] || "aerial"; size: 110 * Look.u; colour: Look.dim }
        Words {
            width: parent.width; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.Wrap
            font { pixelSize: 42 * Look.u; weight: Font.DemiBold }
            Accessible.role: Accessible.AlertMessage; Accessible.name: text
            text: ({
                tuner: qsTr("The TV tuner is not plugged in"),
                busy: qsTr("Another program uses the TV tuner"),
                other: qsTr("This TV tuner is for another kind of television"),
                signal: qsTr("No signal"),
                resting: qsTr("Paused"),
                encrypted: qsTr("This channel is encrypted"),
                unplayable: qsTr("This channel cannot be played")
            })[page.trouble] || qsTr("One moment…")
        }
        Words {
            width: parent.width; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.Wrap
            visible: text !== ""
            color: Look.dim
            font.pixelSize: 28 * Look.u
            text: ({
                tuner: qsTr("It goes on by itself when you plug it in again."),
                signal: qsTr("Is the aerial plugged in? A place near a window, or higher up, often helps."),
                resting: qsTr("Press OK to watch what is on now."),
                encrypted: qsTr("Only its broadcaster can open it, with a box or card of its own."),
                unplayable: qsTr("Its signal may be too weak, or it sends picture or sound of a kind that this app does not know.")
            })[page.trouble] || ""
        }
    }
    // Said only when it takes long: most channels are there within two seconds.
    Timer { id: slow; interval: 2500 }
    Connections { target: page.picture; function onSeenChanged() { if (!page.picture.seen && !live.failing) slow.restart() } }
    Column {
        anchors.centerIn: parent
        spacing: 26 * Look.u
        visible: !!page.channel.radio && page.picture.seen && page.trouble === ""
        Sign { anchors.horizontalCenter: parent.horizontalCenter; name: "music"; size: 150 * Look.u; colour: Look.accent }
        Words { anchors.horizontalCenter: parent.horizontalCenter; text: page.channel.name || ""; font { pixelSize: 52 * Look.u; weight: Font.Bold } }
    }

    // --- The number that is being typed
    Rectangle {
        anchors { right: parent.right; top: parent.top; rightMargin: Look.side; topMargin: 60 * Look.u }
        visible: page.typed !== "" || nothing.running
        width: number.width + 64 * Look.u
        height: 110 * Look.u
        radius: Look.corner
        color: "#e0000000"
        Words { id: number; anchors.centerIn: parent; text: page.typed || qsTr("There is no such channel"); font { pixelSize: (page.typed ? 64 : 34) * Look.u; weight: Font.Bold; features: { "tnum": 1 } } }
    }

    // --- What is on, and the buttons
    Rectangle {
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
        height: inside.height + 190 * Look.u
        gradient: Gradient {
            GradientStop { position: 0; color: "transparent" }
            GradientStop { position: 0.45; color: "#c0000000" }
            GradientStop { position: 1; color: "#f0000000" }
        }
        opacity: page.bar ? 1 : 0
        visible: opacity > 0
        Behavior on opacity { NumberAnimation { duration: Look.quick } }
        Column {
            id: inside
            anchors { left: parent.left; right: parent.right; bottom: parent.bottom; leftMargin: Look.side; rightMargin: Look.side; bottomMargin: 54 * Look.u }
            spacing: 18 * Look.u
            Item {
                width: parent.width
                height: name.height
                Row {
                    id: name
                    anchors.left: parent.left
                    spacing: 20 * Look.u
                    Words { visible: text !== ""; text: page.channel.number || ""; color: Look.accent; font { pixelSize: 34 * Look.u; weight: Font.Bold; features: { "tnum": 1 } } }
                    Words { text: page.channel.name || ""; font { pixelSize: 34 * Look.u; weight: Font.DemiBold } }
                    Sign { visible: !!page.channel.favourite; name: "heart"; size: 28 * Look.u; colour: Look.accent; anchors.verticalCenter: parent.verticalCenter }
                }
                Row {
                    anchors { right: parent.right; verticalCenter: parent.verticalCenter }
                    spacing: 14 * Look.u
                    Rectangle { width: 14 * Look.u; height: width; radius: width / 2; color: live.behind ? Look.dim : Look.bad; anchors.verticalCenter: parent.verticalCenter }
                    Words {
                        font { pixelSize: 26 * Look.u; features: { "tnum": 1 } }
                        text: live.paused ? qsTr("Paused, %1 behind").arg(page.minutes(live.behind)) : live.behind ? qsTr("%1 behind").arg(page.minutes(live.behind)) : qsTr("Live")
                    }
                }
            }
            Words { width: parent.width; text: page.now.title || qsTr("No guide for this channel yet"); color: page.now.title ? Look.text : Look.dim; font { pixelSize: 48 * Look.u; weight: Font.Bold } }
            Item {
                visible: !!page.now.title
                width: parent.width
                height: 32 * Look.u
                Words { id: begun; text: live.clock(page.now.start || 0); anchors { left: parent.left; verticalCenter: parent.verticalCenter } font { pixelSize: 26 * Look.u; features: { "tnum": 1 } } }
                Words { id: ends; text: live.clock(page.now.end || 0); anchors { right: parent.right; verticalCenter: parent.verticalCenter } font { pixelSize: 26 * Look.u; features: { "tnum": 1 } } }
                Rectangle {
                    anchors { left: begun.right; right: ends.left; margins: 22 * Look.u; verticalCenter: parent.verticalCenter }
                    height: 10 * Look.u; radius: height / 2; color: "#50ffffff"
                    Rectangle {
                        anchors.left: parent.left
                        height: parent.height; radius: height / 2; color: Look.accent
                        width: { live.news; live.behind; page.bar; return parent.width * Math.max(0, Math.min(1, (Date.now() / 1000 - live.behind - page.now.start) / (page.now.end - page.now.start))) || 0 }
                    }
                }
            }
            Words {
                visible: text !== "" && page.bar === "knobs"
                anchors.left: parent.left
                width: Math.min(parent.width, 1400 * Look.u)
                text: page.now.about || ""
                color: Look.dim
                wrapMode: Text.Wrap
                maximumLineCount: 3
                horizontalAlignment: Text.AlignLeft
            }
            Words {
                readonly property var next: page.on[1] || ({})
                visible: !!next.title
                width: parent.width
                color: Look.dim
                horizontalAlignment: Text.AlignLeft
                text: qsTr("Next, %1: %2").arg(live.clock(next.start || 0)).arg(next.title || "")
            }
            Row {
                visible: page.bar === "knobs"
                anchors.left: parent.left
                topPadding: 10 * Look.u
                spacing: 16 * Look.u
                Repeater {
                    model: page.knobs
                    Knob {
                        required property var modelData
                        required property int index
                        sign: modelData.sign
                        text: modelData.text
                        chosen: page.knob === index && page.activeFocus
                        onPressed: { page.to(index); modelData.run() }
                    }
                }
            }
        }
    }
}
