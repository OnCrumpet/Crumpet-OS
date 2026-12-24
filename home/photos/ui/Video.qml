// A video, played by crumpet-photos-open.
//   OK stops and goes on    Left, right   ten seconds, and more when held    Back leaves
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

    function clock(time) {
        const all = Math.floor(time / 1000), two = number => String(number).padStart(2, "0")
        return (all >= 3600 ? Math.floor(all / 3600) + ":" + two(Math.floor(all / 60) % 60) : Math.floor(all / 60)) + ":" + two(all % 60)
    }
    function say(how) { if (!over) { over = true; player.say(how); video.pause() } }
    function wake() { bar = true; hide.restart() }
    function toggle() { if (video.playbackState === MediaPlayer.PlayingState) video.pause(); else video.play(); wake() }
    // Someone went to the home screen. The quick menu is something else: it leaves this window active.
    property bool waits: false
    onActiveChanged: {
        if (!active && video.playbackState === MediaPlayer.PlayingState) { waits = true; video.pause() }
        else if (active && waits) { waits = false; if (!over) video.play(); wake() }
    }
    property int held: 0
    function jump(by, again) {
        wake()
        if (!video.seekable || video.duration <= 0) return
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
        onMediaStatusChanged: if (mediaStatus === MediaPlayer.EndOfMedia) window.say("end"); else if (mediaStatus === MediaPlayer.InvalidMedia) window.say("failed")
        onErrorOccurred: (error, text) => { console.warn(text); window.say("failed") }
        onPlaybackStateChanged: { player.playing = playbackState === MediaPlayer.PlayingState; device.awake = player.playing }
    }
    VideoOutput {
        id: screen
        anchors.centerIn: parent
        width: player.turn % 2 ? parent.height : parent.width
        height: player.turn % 2 ? parent.width : parent.height
        rotation: player.turn * 90
    }
    Connections {
        target: player
        function onPlay() { video.play() }
        function onPause() { video.pause(); window.wake() }
    }
    Timer { id: seek; interval: 260; onTriggered: { video.position = window.target; settle.restart() } }
    Timer { id: settle; interval: 300; onTriggered: window.target = -1 }
    Timer { id: hide; interval: 3500; running: true; onTriggered: if (video.playbackState === MediaPlayer.PlayingState) window.bar = false; else restart() }

    Item {
        anchors.fill: parent
        focus: true
        Press { id: press; onPressed: window.toggle() }
        Keys.onPressed: event => {
            event.accepted = true
            const key = event.key
            if (press.isBack(key) || key === Qt.Key_MediaStop) { if (!event.isAutoRepeat) window.say("back") }
            else if (key === Qt.Key_Left || key === Qt.Key_AudioRewind) window.jump(-1, event.isAutoRepeat)
            else if (key === Qt.Key_Right || key === Qt.Key_AudioForward) window.jump(1, event.isAutoRepeat)
            else if (key === Qt.Key_MediaNext) window.say("next")
            else if (key === Qt.Key_MediaPrevious) window.say("previous")
            else if ([Qt.Key_MediaPlay, Qt.Key_MediaPause, Qt.Key_MediaTogglePlayPause].includes(key)) window.toggle()
            else if ([Qt.Key_Up, Qt.Key_Down, Qt.Key_Menu].includes(key)) window.wake()
            else { event.accepted = false; press.keyDown(event) }
        }
        TapHandler { onTapped: window.toggle() }
    }

    Rectangle {
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
        height: 260 * Look.u
        gradient: Gradient {
            GradientStop { position: 0; color: "transparent" }
            GradientStop { position: 1; color: "#e6000000" }
        }
        opacity: window.bar ? 1 : 0
        Behavior on opacity { NumberAnimation { duration: Look.quick } }
        Column {
            anchors { left: parent.left; right: parent.right; bottom: parent.bottom; leftMargin: Look.side; rightMargin: Look.side; bottomMargin: 60 * Look.u }
            spacing: 24 * Look.u
            Row {
                spacing: 20 * Look.u
                Sign { name: video.playbackState === MediaPlayer.PlayingState ? "begin" : "pause"; size: 40 * Look.u; anchors.verticalCenter: parent.verticalCenter }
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
        }
    }
}
