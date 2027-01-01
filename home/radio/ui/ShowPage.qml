// One podcast: its cover, what it says of itself, and its episodes.
import QtQuick
import "../photos" as Photos
import "../ui"

FocusScope {
    id: page
    signal leave
    signal playing
    readonly property var it: podcasts.show
    property string zone: "knobs"       // or "list"
    property string knob: "play"
    property bool turned: false         // the other way round than it usually is
    property int version: 0
    readonly property int count: podcasts.episodes
    /// The first one on top, for one that tells a story.
    readonly property bool oldest: !!it.inOrder !== turned
    LayoutMirroring.enabled: device.rightToLeft
    LayoutMirroring.childrenInherit: true
    readonly property int forward: device.rightToLeft ? Qt.Key_Left : Qt.Key_Right
    readonly property int backward: device.rightToLeft ? Qt.Key_Right : Qt.Key_Left
    readonly property var spokenTitle: [it.name || "", it.by || ""]
    readonly property bool own: { version; return podcasts.isOwn(it.id) }
    /// What "Play" begins with: what plays already, what was begun last, or the next one that was not heard.
    readonly property int first: {
        version
        let begun = -1, when = 0, next = -1
        for (let i = 0; i < count; ++i) {
            const one = episode(i)
            if (one.id && one.id === radio.now.id) return i
            if (one.at > 0 && one.heard > when) { begun = i; when = one.heard }
            if (next < 0 && !one.done && !one.at) next = i
        }
        return begun >= 0 ? begun : Math.max(0, next)
    }
    readonly property bool goesOn: { version; return count > 0 && (episode(first).at > 0 || episode(first).id === radio.now.id) }
    readonly property var knobs: [
        // Always there, so that the remote does not land on the next button when the episodes come.
        count ? { id: "play", sign: "begin", text: goesOn ? qsTr("Go on listening") : qsTr("Play"), run: () => page.play(page.first) }
            : podcasts.opening ? { id: "play", sign: "clock", text: qsTr("Looking for episodes…"), run: () => {} } : { id: "play", sign: "restart", text: qsTr("Try again"), run: () => podcasts.open(page.it.id) },
        { id: "own", sign: "heart", text: own ? qsTr("Kept") : qsTr("Keep"), run: () => podcasts.keep(page.it.id, !page.own) },
        ...(count > 1 ? [{ id: "order", sign: oldest ? "up" : "down", text: oldest ? qsTr("Oldest first") : qsTr("Newest first"), run: () => { page.turned = !page.turned; page.goToLine(0) } }] : []),
        ...(radio.now.state ? [{ id: "playing", sign: "sound", text: qsTr("Playing now"), run: () => page.playing() }] : [])
    ]
    readonly property int button: Math.max(0, knobs.findIndex(one => one.id === knob))
    function goTo(index) { knob = knobs[Math.max(0, Math.min(knobs.length - 1, index))].id }
    function place(index) { return oldest ? count - 1 - index : index }
    function episode(index) { const one = podcasts.episode(place(index)); return one.id ? one : ({}) }
    property string stay: ""            // the episode that the remote is on
    function goToLine(index) { list.currentIndex = Math.max(0, Math.min(count - 1, index)); stay = episode(list.currentIndex).id || "" }
    function enter() { zone = "knobs"; knob = "play"; turned = false; version++; goToLine(0); list.positionViewAtBeginning() }
    function play(index, beginning) { radio.playEpisode(place(index), !!beginning); playing() }
    function minutes(seconds) { return qsTr("%1 min").arg(Number(Math.max(1, Math.round(seconds / 60))).toLocaleString(Qt.locale(), "f", 0)) }
    function day(seconds) { return seconds > 0 ? new Date(seconds * 1000).toLocaleDateString(Qt.locale(), Locale.ShortFormat) : "" }
    /// "12/26/26 · 24 min left"
    function about(one) {
        return [day(one.day), one.done ? qsTr("Heard") : one.at > 0 && one.length > one.at ? qsTr("%1 left").arg(minutes(one.length - one.at)) : one.length > 0 ? minutes(one.length) : "", one.grown ? qsTr("For grown-ups") : ""].filter(text => text).join(" · ")
    }
    // What was heard in the meantime is on this page, too.
    onVisibleChanged: if (visible) version++
    Connections {
        target: podcasts
        function onShowChanged() {
            page.version++
            if (!page.count) page.zone = "knobs"
            // A new one may have come, and the remote stays where it was.
            let same = -1
            if (page.zone === "list") for (let i = 0; i < page.count && same < 0; ++i) if (page.episode(i).id === page.stay) same = i
            page.goToLine(page.zone !== "list" ? 0 : same >= 0 ? same : list.currentIndex)
        }
    }
    Connections { target: radio; function onKeptChanged() { page.version++ } }

    Press {
        id: press
        holds: page.zone === "list"
        onPressed: if (page.zone === "knobs") page.knobs[page.button].run(); else page.play(list.currentIndex)
        // Heard elsewhere, or to be heard once more.
        onHeld: { const at = list.currentIndex; podcasts.setDone(page.place(at), !page.episode(at).done) }
    }
    onActiveFocusChanged: if (!activeFocus) press.letGo()
    Keys.onPressed: event => {
        const key = event.key
        event.accepted = true
        if (press.isBack(key)) { if (!event.isAutoRepeat) leave() }
        else if (zone === "knobs") {
            if (key === backward) goTo(button - 1)
            else if (key === forward) goTo(button + 1)
            else if (key === Qt.Key_Down) { if (count) zone = "list" }
            else if (key !== Qt.Key_Up) { event.accepted = false; press.keyDown(event) }
        }
        else if (key === Qt.Key_Up) { if (list.currentIndex > 0) goToLine(list.currentIndex - 1); else zone = "knobs" }
        else if (key === Qt.Key_Down) goToLine(list.currentIndex + 1)
        else if (key === Qt.Key_PageUp) goToLine(list.currentIndex - 7)
        else if (key === Qt.Key_PageDown) goToLine(list.currentIndex + 7)
        else if (key === backward || key === forward) return
        else { event.accepted = false; press.keyDown(event) }
    }
    Keys.onReleased: event => press.keyUp(event)

    Plate {
        id: cover
        anchors { left: parent.left; leftMargin: Look.side; top: parent.top; topMargin: 96 * Look.u }
        width: 440 * Look.u
        height: width
        letters: 50 * Look.u
        item: page.it
    }
    // Of the podcast, or of the episode that the remote is on.
    Words {
        anchors { left: cover.left; right: cover.right; top: cover.bottom; topMargin: 30 * Look.u; bottom: parent.bottom; bottomMargin: 50 * Look.u }
        text: { page.version; return page.zone === "list" && page.episode(list.currentIndex).about || page.it.about || "" }
        wrapMode: Text.Wrap
        maximumLineCount: Math.max(1, Math.floor(height / (36 * Look.u)))
        lineHeightMode: Text.FixedHeight
        lineHeight: 36 * Look.u
        color: Look.dim
        font.pixelSize: 26 * Look.u
    }
    Column {
        id: head
        anchors { left: cover.right; leftMargin: 64 * Look.u; right: parent.right; rightMargin: Look.side; top: cover.top }
        spacing: 14 * Look.u
        Words { width: parent.width; text: page.it.name || ""; wrapMode: Text.Wrap; maximumLineCount: 2; font { pixelSize: 54 * Look.u; weight: Font.Bold; letterSpacing: -1 * Look.u } }
        Words { width: parent.width; color: Look.dim; font.pixelSize: 28 * Look.u; text: [page.it.grown ? qsTr("For grown-ups") : "", page.it.by, page.count ? qsTr("Episodes: %1").arg(Number(page.count).toLocaleString(Qt.locale(), "f", 0)) : ""].filter(one => one).join(" · ") }
        Row {
            spacing: 16 * Look.u
            topPadding: 12 * Look.u
            Repeater {
                // By number: the words on a button change while the remote is on it.
                model: page.knobs.length
                Photos.Knob {
                    required property int index
                    readonly property var about: page.knobs[index] || {}
                    sign: about.sign || ""
                    text: about.text || ""
                    chosen: page.zone === "knobs" && page.button === index && page.activeFocus
                    onPressed: { page.zone = "knobs"; page.knob = about.id; about.run() }
                }
            }
        }
    }
    Words {
        visible: !page.count && !podcasts.opening
        anchors { left: head.left; right: head.right; top: head.bottom; topMargin: 60 * Look.u }
        wrapMode: Text.Wrap
        color: Look.dim
        font.pixelSize: 30 * Look.u
        text: podcasts.missing ? qsTr("This podcast does not answer right now.") : qsTr("There is nothing here to hear right now.")
    }
    ListView {
        id: list
        /// For the voice: a button, or the episode.
        readonly property var spoken: {
            page.version
            if (page.zone === "knobs") return [(page.knobs[page.button] || {}).text]
            const one = page.episode(currentIndex)
            return [one.name, page.about(one)]
        }
        focus: true
        anchors { left: head.left; right: head.right; top: head.bottom; topMargin: 30 * Look.u; bottom: parent.bottom }
        model: page.count
        clip: true
        spacing: 6 * Look.u
        bottomMargin: 50 * Look.u
        keyNavigationEnabled: false
        highlightMoveDuration: Look.smooth
        highlightMoveVelocity: -1
        highlightRangeMode: ListView.ApplyRange
        preferredHighlightBegin: height * 0.15
        preferredHighlightEnd: height * 0.85
        delegate: Rectangle {
            id: line
            required property int index
            readonly property var one: { page.version; return page.episode(index) }
            readonly property bool chosen: page.zone === "list" && ListView.isCurrentItem && page.activeFocus
            readonly property bool on: radio.now.state !== "" && !!one.id && radio.now.id === one.id
            readonly property color ink: chosen ? Look.onLight : Look.text
            width: ListView.view.width
            height: 96 * Look.u
            radius: Look.corner
            color: chosen ? Look.text : "transparent"
            Accessible.role: Accessible.Button
            Accessible.name: [one.name, page.about(one)].join(", ")
            Accessible.focused: chosen
            Sign { id: drawn; anchors { left: parent.left; leftMargin: 22 * Look.u; verticalCenter: parent.verticalCenter } name: line.on ? "sound" : line.one.done ? "check" : "begin"; size: 32 * Look.u; colour: line.chosen ? line.ink : line.on ? Look.accent : Look.dim }
            Column {
                anchors { left: drawn.right; leftMargin: 26 * Look.u; right: parent.right; rightMargin: 24 * Look.u; verticalCenter: parent.verticalCenter }
                spacing: 2 * Look.u
                Words { width: parent.width; text: line.one.name || ""; color: line.one.done && !line.chosen ? Look.dim : line.ink; font { pixelSize: 29 * Look.u; weight: Font.DemiBold } }
                Words { width: parent.width; text: page.about(line.one); color: line.chosen ? line.ink : Look.dim; font.pixelSize: 25 * Look.u }
            }
            // How far one came.
            Rectangle {
                visible: !line.one.done && line.one.at > 0 && line.one.length > 0
                anchors { left: parent.left; bottom: parent.bottom; leftMargin: 80 * Look.u; bottomMargin: 3 * Look.u }
                width: visible ? (parent.width - 104 * Look.u) * Math.min(1, line.one.at / line.one.length) : 0
                height: 4 * Look.u
                radius: height / 2
                color: line.chosen ? Look.deepAccent : Look.accent
            }
            TapHandler { onTapped: { page.zone = "list"; page.goToLine(line.index); page.play(line.index) } }
        }
    }
}
