// One photo at a time, and the slideshow.
//   Left, right   the one before, the next        OK   the buttons; a video plays
//   Made larger: arrows move about, OK makes it larger still, Back leaves
import QtCore
import QtQuick
import "../ui"

FocusScope {
    id: page
    signal leave(int index)
    signal ask(var what)
    signal tell(string text)

    LayoutMirroring.enabled: device.rightToLeft
    LayoutMirroring.childrenInherit: true
    readonly property int forward: device.rightToLeft ? Qt.Key_Left : Qt.Key_Right
    readonly property int backward: device.rightToLeft ? Qt.Key_Right : Qt.Key_Left
    property int index: 0
    property bool playing: false            // the slideshow
    property bool bar: false
    property int knob: 0
    property bool second: false             // which of the two slides is in front
    readonly property Slide front: second ? two : one
    readonly property Slide rear: second ? one : two
    property int wanted: -1                 // waits behind until it can be seen
    property var order: []                  // of the slideshow, when it is mixed
    property real acrossBy: 0
    property real downBy: 0
    readonly property bool large: front.zoom > 1

    Settings {
        id: kept
        location: StandardPaths.writableLocation(StandardPaths.GenericConfigLocation) + "/crumpet-photos.conf"
        category: "slideshow"
        property int seconds: 6
        property bool mixed: false
        property bool videos: false
    }

    readonly property var knobs: (front.photo.video && !playing ? [{ sign: "begin", text: qsTr("Play the video"), run: () => page.watch() }] : []).concat([
        playing ? { sign: "pause", text: qsTr("Pause"), run: () => page.playing = false } : { sign: "photos", text: qsTr("Slideshow"), run: () => page.play() },
    ], front.photo.video ? [] : [{ sign: "zoom", text: qsTr("Larger"), run: () => page.larger() }], [
        { sign: "turn", text: qsTr("Turn"), run: () => { library.turn(page.index); page.front.load(page.index) } },
        // Not for a child: it is the grown-ups' home screen. Nor with high contrast, which shows no picture there.
        ...(phone.grown && !device.contrast && !front.photo.video && !front.failed ? [{ sign: "home", text: qsTr("Put on home screen"), run: () => { page.tell(qsTr("One moment…")); homePicture.use(page.front.photo.path, page.front.photo.turn || 0) } }] : []),
        { sign: "settings", text: qsTr("Slideshow settings"), run: () => page.askSettings() }
    ])

    // One stays on the button one is on, though others come and go with the next photo.
    property string knobSign: ""
    onKnobChanged: knobSign = (knobs[knob] || {}).sign || ""
    onKnobsChanged: {
        const at = knobs.findIndex(one => one.sign === knobSign)
        knob = at >= 0 ? at : Math.min(knob, knobs.length - 1)
        knobSign = knobs[knob].sign
    }

    function show(number, play) {
        stop()
        order = []
        if (play && !fits(number)) number = after(number, 1)
        index = number
        front.load(number)
        rear.load(-1)
        near.restart()
        bar = !play && !front.photo.video
        knob = 0
        rest.restart()
        if (play) page.play()
        // Whoever presses a video wants to see it, and afterwards the others again.
        else if (front.photo.video) { straight = true; watch() }
    }
    property bool straight: false
    function stop() { straight = false; film.stop(); playing = false; wanted = -1; normal(); bar = false }
    function normal() { one.zoom = two.zoom = 1; acrossBy = downBy = 0 }
    function go(number) {
        if (number < 0 || number >= library.count || number === index && wanted < 0) return
        normal()
        index = wanted = number
        rear.load(number)
        change()
    }
    // In front only when it can be seen, so that nothing black comes between two photos.
    function change() {
        if (wanted < 0 || rear.index !== wanted || !rear.ready) return
        wanted = -1
        second = !second
        near.restart()
    }
    function fits(number) { return kept.videos || !library.at(number).video }
    /// The one to show after this in a slideshow. It goes around, and leaves out videos if asked to.
    function after(number, by) {
        const count = library.count
        let place = order.length === count ? order.indexOf(number) : number
        for (let tries = 0; tries < count; tries++) {
            place = (place + by + count) % count
            const next = order.length === count ? order[place] : place
            if (fits(next)) return next
        }
        return number
    }
    function mix() {
        const list = Array.from({ length: library.count }, (_, i) => i)
        for (let i = list.length - 1; i > 0; i--) {
            const j = Math.floor(Math.random() * (i + 1))
            ;[list[i], list[j]] = [list[j], list[i]]
        }
        order = list
    }
    function play() {
        normal()
        if (kept.mixed) mix(); else order = []
        playing = true
        bar = false
        if (front.photo.video && wanted < 0) next()
    }
    function next() {
        const to = after(index, 1)
        if (library.at(to).video && kept.videos && to === index) { watch(); return }
        if (to !== index) go(to)
    }
    function watch() { film.play(front.photo.path, front.photo.title, front.photo.turn || 0) }
    function larger() {
        if (front.photo.video || front.failed) return
        playing = bar = false
        front.zoom = front.zoom >= 4 ? 1 : front.zoom * 2
        acrossBy *= 2                   // what one looks at stays where it is
        downBy *= 2
        move(0, 0)
        if (!large) normal()
    }
    function move(across, down) {
        const mostAcross = Math.max(0, (front.shown.width * front.zoom - width) / 2), mostDown = Math.max(0, (front.shown.height * front.zoom - height) / 2)
        acrossBy = Math.max(-mostAcross, Math.min(mostAcross, acrossBy - across * width * 0.25))
        downBy = Math.max(-mostDown, Math.min(mostDown, downBy - down * height * 0.25))
    }
    function askSettings() {
        const speed = seconds => ({ label: qsTr("%1 seconds each").arg(seconds), kind: "choice", value: kept.seconds === seconds, run: () => { kept.seconds = seconds } })
        page.ask({ title: qsTr("Slideshow"), choices: [speed(3), speed(6), speed(12), speed(30),
            { label: qsTr("Mixed order"), kind: "switch", value: kept.mixed, run: () => { kept.mixed = !kept.mixed; if (page.playing && kept.mixed) page.mix(); else page.order = [] } },
            { label: qsTr("Play videos too"), kind: "switch", value: kept.videos, run: () => { kept.videos = !kept.videos } }] })
    }

    Rectangle { anchors.fill: parent; color: "black" }
    component Layer: Slide {
        width: page.width
        height: page.height
        opening: film.playing && page.front === this
        opacity: page.front === this ? 1 : 0
        z: page.front === this ? 1 : 0
        visible: opacity > 0
        Behavior on opacity { NumberAnimation { duration: page.playing ? Look.slow * 2 : Look.quick } }
        x: page.front === this ? page.acrossBy : 0
        y: page.front === this ? page.downBy : 0
        scale: zoom * drift
        property real drift: 1
        onReadyChanged: Qt.callLater(page.change)
        onPhotoChanged: Qt.callLater(page.change)
        Behavior on x { enabled: page.large; NumberAnimation { duration: Look.quick } }
        Behavior on y { enabled: page.large; NumberAnimation { duration: Look.quick } }
    }
    Layer { id: one }
    Layer { id: two }
    // In a slideshow a photo comes slowly closer.
    NumberAnimation { target: page.front; property: "drift"; running: page.playing && !device.calm && page.wanted < 0; from: 1; to: 1.05; duration: (kept.seconds + 2) * 1000 }
    onPlayingChanged: if (!playing) one.drift = two.drift = 1
    onSecondChanged: front.drift = 1

    // The ones beside it, opened already.
    Timer {
        id: near
        interval: 80
        onTriggered: {
            const source = number => {
                const photo = library.at(number)
                return photo.path && !photo.video ? "image://photo/" + photo.turn + "/" + encodeURIComponent(photo.path) : ""
            }
            following.source = source(page.playing ? page.after(page.index, 1) : page.index + 1)
            before.source = page.playing ? "" : source(page.index - 1)
        }
    }
    component Ahead: Image { visible: false; asynchronous: true; mipmap: true; fillMode: Image.PreserveAspectFit; sourceSize: one.children[0].sourceSize }
    Ahead { id: following }
    Ahead { id: before }

    Timer {
        // Counted from when the photo is there, however long it took to open.
        id: tick
        interval: kept.seconds * 1000
        running: page.playing && page.activeFocus && page.visible && page.wanted < 0 && !film.playing
        repeat: true
        onTriggered: page.next()
        readonly property int photo: page.index
        onPhotoChanged: if (running) restart()
    }
    // In a slideshow a video plays as soon as it is reached.
    readonly property bool reached: playing && wanted < 0 && (front.photo.video || false)
    onReachedChanged: if (reached) Qt.callLater(watch)
    // A photo that nobody looks at any more could burn into the screen.
    Timer { id: rest; interval: 600000; running: page.visible && !page.playing && !film.playing; onTriggered: page.play() }
    Binding { target: device; property: "awake"; value: page.visible && page.playing }

    Connections {
        target: homePicture
        function onDone(well) { page.tell(well ? qsTr("The photo is behind the home screen now") : qsTr("The photo could not be put on the home screen")) }
    }
    Connections {
        target: film
        function onEnded(how) {
            page.forceActiveFocus()
            rest.restart()
            const straight = page.straight
            page.straight = false
            // With no other one there, back to the album. More can still be found while a video plays, so
            // the player is not told beforehand.
            const other = how === "next" && page.index + 1 < library.count || how === "previous" && page.index > 0
            if (straight && !other) {
                if (how === "failed") page.tell(qsTr("This video cannot be played"))
                page.leave(page.index)
            } else if (how === "failed") {
                page.tell(qsTr("This video cannot be played"))
                if (page.playing) page.next()
            } else if (how === "next" && (page.playing || other)) { if (page.playing) page.next(); else page.go(page.index + 1) }
            else if (how === "previous" && (page.playing || other)) page.go(page.playing ? page.after(page.index, -1) : page.index - 1)
            else if (how === "end" && page.playing) page.next()
            else { page.playing = false; page.bar = true; hide.restart() }
        }
    }
    Connections {
        target: library
        // Dates are read after names, and then the order can change.
        function onOpened() {
            const now = page.front.photo.path ? library.indexOf(page.front.photo.path) : -1
            if (!page.visible || now < 0) return
            page.wanted = -1
            page.order = []
            page.index = page.front.index = now
            near.restart()
        }
    }

    // --- The buttons and what this photo is
    Timer { id: hide; interval: 5000; running: page.bar && page.activeFocus; onTriggered: page.bar = false }
    Rectangle {
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
        height: 300 * Look.u
        z: 2
        gradient: Gradient {
            GradientStop { position: 0; color: "transparent" }
            GradientStop { position: 1; color: "#e6000000" }
        }
        opacity: page.bar ? 1 : 0
        visible: opacity > 0
        Behavior on opacity { NumberAnimation { duration: Look.quick } }
        Column {
            anchors { left: parent.left; bottom: parent.bottom; leftMargin: Look.side; bottomMargin: 54 * Look.u }
            width: parent.width - 2 * Look.side
            spacing: 22 * Look.u
            Row {
                anchors.left: parent.left
                spacing: 26 * Look.u
                Words { id: when; text: page.front.photo.when || ""; font { pixelSize: 34 * Look.u; weight: Font.DemiBold } }
                Words { anchors.baseline: when.baseline; color: Look.dim; text: [page.front.photo.folder, page.front.photo.name].filter(one => one).join(" · "); width: Math.min(implicitWidth, 900 * Look.u) }
                Words { anchors.baseline: when.baseline; color: Look.dim; text: qsTr("%1 of %2").arg(count(page.index + 1)).arg(count(library.count)); function count(number) { return Number(number).toLocaleString(Qt.locale(), "f", 0) } }
            }
            Row {
                anchors.left: parent.left
                spacing: 16 * Look.u
                // Long words at the largest size would lead out of the screen.
                scale: Math.min(1, parent.width / width)
                transformOrigin: device.rightToLeft ? Item.BottomRight : Item.BottomLeft
                Repeater {
                    model: page.knobs
                    Knob {
                        required property var modelData
                        required property int index
                        sign: modelData.sign
                        text: modelData.text
                        chosen: page.knob === index
                        onPressed: { page.knob = index; modelData.run() }
                    }
                }
            }
        }
    }

    Hint { zoom: page.front.zoom; covered: page.bar; z: 2 }

    Press {
        id: press
        onPressed: {
            if (page.large) page.larger()
            else if (page.bar) page.knobs[page.knob].run()
            else if (page.front.photo.video && !page.playing) page.watch()
            else { page.knob = 0; page.bar = true }
        }
    }
    Keys.onPressed: event => {
        const key = event.key
        rest.restart()
        hide.restart()
        event.accepted = true
        if (press.isBack(key)) {
            if (event.isAutoRepeat) return
            if (page.large) page.normal()
            else if (page.bar) page.bar = false
            else { page.stop(); page.leave(page.index) }
        } else if ([Qt.Key_MediaPlay, Qt.Key_MediaPause, Qt.Key_MediaTogglePlayPause].includes(key)) { if (page.playing) page.playing = false; else page.play() }
        else if (page.large && [Qt.Key_Left, Qt.Key_Right, Qt.Key_Up, Qt.Key_Down].includes(key))
            page.move(key === Qt.Key_Right ? 1 : key === Qt.Key_Left ? -1 : 0, key === Qt.Key_Down ? 1 : key === Qt.Key_Up ? -1 : 0)
        else if (page.bar && key === page.backward) page.knob = Math.max(0, page.knob - 1)
        else if (page.bar && key === page.forward) page.knob = Math.min(page.knobs.length - 1, page.knob + 1)
        else if (key === page.backward || key === Qt.Key_MediaPrevious) page.go(page.playing ? page.after(page.index, -1) : page.index - 1)
        else if (key === page.forward || key === Qt.Key_MediaNext) page.go(page.playing ? page.after(page.index, 1) : page.index + 1)
        else if (key === Qt.Key_Up || key === Qt.Key_Menu) { page.knob = 0; page.bar = true }
        else if (key === Qt.Key_Down) page.bar = false
        else { event.accepted = false; press.keyDown(event) }
    }
    TapHandler { onTapped: { if (page.front.photo.video) page.watch(); else page.bar = !page.bar } }
}
