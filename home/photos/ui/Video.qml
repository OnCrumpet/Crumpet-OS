// A video, played by crumpet-photos-open.
//   OK stops and goes on    Left, right   ten seconds, and more when held    Back leaves
//   Stopped: left, right    one picture    Up   larger, and then as with a photo: arrows move
//   about, OK makes it larger still, Back leaves
//   Menu, or down while the buttons are there: which sound and subtitles, if there are several
import QtMultimedia
import QtQuick
import "../ui"

Window {
    id: window
    title: player.title
    visible: true
    visibility: Window.FullScreen
    color: "black"
    width: 1920
    height: 1080
    Binding { target: Look; property: "lines"; value: Math.min(window.height, window.width * 9 / 16) }

    onClosing: say("closed")            // from the home screen, and that means the whole app
    property real target: -1            // where to go, while a key is held
    readonly property real place: target >= 0 ? target : video.position
    property bool bar: true
    property bool over: false
    property bool seen: false           // the film has begun
    readonly property bool plays: video.playbackState === MediaPlayer.PlayingState
    property bool taps: true            // not the one that ends the choice of sound
    property bool stepping: false       // by the key that is down
    property real zoom: 1
    // Where one looked last, in parts of the whole picture: what is worth it is often there again.
    property point looked: Qt.point(0, 0)
    property real acrossBy: 0
    property real downBy: 0
    readonly property bool large: zoom > 1
    readonly property bool steps: !plays && video.seekable && player.steps

    function clock(time) {
        const all = Math.floor(time / 1000), two = number => String(number).padStart(2, "0")
        return (all >= 3600 ? Math.floor(all / 3600) + ":" + two(Math.floor(all / 60) % 60) : Math.floor(all / 60)) + ":" + two(all % 60)
    }
    function say(how) { if (!over) { over = true; player.say(how); video.pause() } }
    function wake() { bar = true; hide.restart() }
    // Whoever presses OK again while a slow film opens does not want it to stand still then.
    function toggle() { if (!seen) return; if (plays) video.pause(); else video.play(); wake() }
    // The buttons go: one looks at the picture, and old tapes have their date down there.
    function step(by, again) {
        if (!seen) return
        bar = false
        stepping = true
        seek.stop()
        target = -1
        player.step(by, video.duration, again)
    }
    // Which sound and which subtitles, when there is something to choose.
    readonly property bool several: video.audioTracks.length > 1 || video.subtitleTracks.length > 0
    function choose() {
        const one = (tracks, used, set) => tracks.map((track, i) => player.called(track, i + 1)).map((name, i, all) => ({
            label: all.filter(other => other === name).length > 1 ? name + " " + (i + 1) : name, kind: "choice", value: used === i, run: () => set(i) }))
        const sound = video.audioTracks.length > 1 ? [{ kind: "head", label: qsTr("Sound") }].concat(one(video.audioTracks, video.activeAudioTrack, i => { video.activeAudioTrack = i })) : []
        const words = video.subtitleTracks.length ? [{ kind: "head", label: qsTr("Subtitles") }, { label: qsTr("None"), kind: "choice", value: video.activeSubtitleTrack < 0, run: () => { video.activeSubtitleTrack = -1 } }]
            .concat(one(video.subtitleTracks, video.activeSubtitleTrack, i => { video.activeSubtitleTrack = i })) : []
        bar = false
        sheet.ask({ title: player.title, choices: sound.concat(words) })
    }
    function normal() { zoom = 1; acrossBy = downBy = 0 }
    function larger() {
        if (!seen) return
        bar = false
        zoom = zoom >= 4 ? 1 : zoom * 2
        acrossBy = looked.x * width * zoom
        downBy = looked.y * height * zoom
        move(0, 0)
    }
    function move(across, down) {
        const turned = player.turn % 2, seenAs = screen.contentRect
        const mostAcross = Math.max(0, ((turned ? seenAs.height : seenAs.width) * zoom - width) / 2), mostDown = Math.max(0, ((turned ? seenAs.width : seenAs.height) * zoom - height) / 2)
        acrossBy = Math.max(-mostAcross, Math.min(mostAcross, acrossBy - across * width * 0.25))
        downBy = Math.max(-mostDown, Math.min(mostDown, downBy - down * height * 0.25))
        if (across || down) looked = Qt.point(acrossBy / width / zoom, downBy / height / zoom)
    }
    // Someone went to the home screen. The quick menu is something else: it leaves this window active.
    property bool waits: false
    // As the small second picture of the TV it goes on without the keys (home/src/corner.h).
    readonly property bool watched: active || width < Screen.width / 2
    onWatchedChanged: {
        if (!watched && plays) { waits = true; video.pause() }
        else if (watched && waits) { waits = false; if (!over) video.play(); wake() }
    }
    property int held: 0
    function jump(by, again) {
        wake()
        if (!video.seekable || video.duration <= 0) return
        player.endSteps()
        held = again ? held + 1 : 0
        const far = Math.min(10000 * (1 + Math.floor(held / 8)), video.duration / 20 + 5000)
        // Not onto the very end: that would leave, and one looks for something.
        target = Math.max(0, Math.min(Math.max(0, video.duration - 1000), place + by * far))
        seek.restart()
    }

    MediaPlayer {
        id: video
        source: player.file
        videoOutput: screen
        audioOutput: AudioOutput {}
        autoPlay: true
        property bool begun: false
        onMediaStatusChanged: if (!begun && [MediaPlayer.LoadedMedia, MediaPlayer.BufferedMedia].includes(mediaStatus)) {
            begun = true
            // One that was seen to its end begins anew.
            if (player.start > 0 && seekable && player.start < duration - 1000) position = player.start
        } else if (mediaStatus === MediaPlayer.EndOfMedia) window.say("end"); else if (mediaStatus === MediaPlayer.InvalidMedia) window.say("failed")
        onErrorOccurred: (error, text) => { console.warn(text); window.say("failed") }
        onPlaybackStateChanged: {
            const plays = playbackState === MediaPlayer.PlayingState    // window.plays follows only after this
            player.playing = device.awake = plays
            if (plays) { window.normal(); player.endSteps() }
        }
        onPositionChanged: place => {
            if (place <= 0) return
            if (place !== player.start) window.seen = true  // The jump there comes before all pictures. A film without any has begun too.
            player.at(place, duration)
        }
    }
    VideoOutput {
        id: screen
        anchors { centerIn: parent; horizontalCenterOffset: window.acrossBy; verticalCenterOffset: window.downBy }
        scale: window.zoom
        Component.onCompleted: player.watch(videoSink)
        width: player.turn % 2 ? parent.height : parent.width
        height: player.turn % 2 ? parent.width : parent.height
        rotation: player.turn * 90
    }
    Connections {
        target: player
        function onPlay() { video.play() }
        function onPause() { video.pause(); window.wake() }
        function onPictured() { window.seen = true }
        function onGo(place) { video.position = place }
    }
    Timer { id: seek; interval: 260; onTriggered: { video.position = window.target; settle.restart() } }
    Timer { id: settle; interval: 300; onTriggered: window.target = -1 }
    // Longer when it stopped, as there is more to read then. Nobody could see the picture under it.
    Timer { id: hide; interval: window.plays ? 3500 : 7000; running: window.seen; onTriggered: window.bar = false }

    Item {
        anchors.fill: parent
        id: remote
        focus: true
        Press { id: press; onPressed: window.toggle() }
        Keys.onPressed: event => {
            event.accepted = true
            const key = event.key
            if (!event.isAutoRepeat) window.stepping = false
            if (window.large && press.isBack(key)) { if (!event.isAutoRepeat) window.normal() }
            else if (window.large && press.isOk(key)) { if (!event.isAutoRepeat) window.larger() }
            else if (window.large && [Qt.Key_Left, Qt.Key_Right, Qt.Key_Up, Qt.Key_Down].includes(key))
                window.move(key === Qt.Key_Right ? 1 : key === Qt.Key_Left ? -1 : 0, key === Qt.Key_Down ? 1 : key === Qt.Key_Up ? -1 : 0)
            else if (press.isBack(key) || key === Qt.Key_MediaStop) { if (!event.isAutoRepeat) window.say("back") }
            // A key that is still held from a step does not jump, if the film turns out not to have any.
            else if (event.isAutoRepeat && !window.steps && window.stepping && (key === Qt.Key_Left || key === Qt.Key_Right)) return
            else if (window.steps && (key === Qt.Key_Left || key === Qt.Key_Right)) window.step(key === Qt.Key_Right ? 1 : -1, event.isAutoRepeat)
            else if (!window.plays && key === Qt.Key_Up) window.larger()
            else if (!window.plays && key === Qt.Key_Down) { if (!event.isAutoRepeat) { if (window.bar) window.bar = false; else window.wake() } }
            else if (key === Qt.Key_Left || key === Qt.Key_AudioRewind) window.jump(-1, event.isAutoRepeat)
            else if (key === Qt.Key_Right || key === Qt.Key_AudioForward) window.jump(1, event.isAutoRepeat)
            else if (key === Qt.Key_MediaNext) { if (player.next) window.say("next") }
            else if (key === Qt.Key_MediaPrevious) { if (player.previous) window.say("previous") }
            else if ([Qt.Key_MediaPlay, Qt.Key_MediaPause, Qt.Key_MediaTogglePlayPause].includes(key)) window.toggle()
            else if (window.several && !event.isAutoRepeat && (key === Qt.Key_Menu || (key === Qt.Key_Down && window.bar))) window.choose()
            else if ([Qt.Key_Up, Qt.Key_Down, Qt.Key_Menu].includes(key)) window.wake()
            else { event.accepted = false; press.keyDown(event) }
        }
        TapHandler { enabled: window.taps; onTapped: window.toggle() }
    }

    Rectangle {
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
        height: hint.visible ? 300 * Look.u + hint.height : 260 * Look.u
        gradient: Gradient {
            GradientStop { position: 0; color: "transparent" }
            // Old tapes have the date in this corner, in bright letters.
            GradientStop { position: 0.35; color: hint.visible ? "#d9000000" : "#50000000" }
            GradientStop { position: 1; color: "#e6000000" }
        }
        opacity: window.bar ? 1 : 0
        Behavior on opacity { NumberAnimation { duration: Look.quick } }
        Column {
            anchors { left: parent.left; right: parent.right; bottom: parent.bottom; leftMargin: Look.side; rightMargin: Look.side; bottomMargin: 60 * Look.u }
            spacing: 24 * Look.u
            Row {
                spacing: 20 * Look.u
                Sign { name: window.plays || !window.seen ? "begin" : "pause"; size: 40 * Look.u; anchors.verticalCenter: parent.verticalCenter }
                Words { text: player.title; font { pixelSize: 32 * Look.u; weight: Font.DemiBold } }
            }
            Item {
                width: parent.width
                height: 28 * Look.u
                Words { id: now; text: window.clock(window.place); font { pixelSize: 26 * Look.u; features: { "tnum": 1 } } anchors.verticalCenter: parent.verticalCenter }
                Words { id: all; text: window.clock(video.duration); anchors { right: parent.right; verticalCenter: parent.verticalCenter } font { pixelSize: 26 * Look.u; features: { "tnum": 1 } } }
                Rectangle {
                    anchors { left: now.right; right: all.left; margins: 24 * Look.u; verticalCenter: parent.verticalCenter }
                    height: 10 * Look.u; radius: height / 2; color: "#50ffffff"
                    Rectangle { width: parent.width * (video.duration > 0 ? window.place / video.duration : 0); height: parent.height; radius: height / 2; color: Look.accent }
                }
            }
            Words {
                id: hint
                visible: window.seen && (!window.plays || window.several)
                horizontalAlignment: Text.AlignLeft   // as the lines above, in Arabic too
                width: parent.width
                wrapMode: Text.WordWrap               // with large letters, in German
                font.pixelSize: 30 * Look.u
                text: window.plays ? qsTr("Down: sound and subtitles") : (window.steps ? [qsTr("Left and right: one picture")] : []).concat(qsTr("Up: larger"), qsTr("Down: hide this"), qsTr("OK: go on")).join("   ·   ")
            }
        }
    }
    Hint { zoom: window.zoom; covered: window.bar }
    Words {
        visible: !window.seen
        anchors.centerIn: parent
        text: qsTr("Opening the video…")
        font.pixelSize: 32 * Look.u
    }
    Sheet {
        id: sheet
        from: remote
        onVisibleChanged: if (visible) window.taps = false; else Qt.callLater(() => { window.taps = true })
        LayoutMirroring.enabled: device.rightToLeft
        LayoutMirroring.childrenInherit: true
    }
}
