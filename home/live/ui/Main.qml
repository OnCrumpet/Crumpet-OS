// The picture, and over it one of four pages: watching, the guide, all channels, and finding channels.
import QtQuick
import Crumpet.Live
import "../ui"

Window {
    id: window
    title: qsTr("Live TV")
    visible: true
    visibility: Window.FullScreen
    color: "black"
    width: 1920
    height: 1080
    Binding { target: Look; property: "lines"; value: Math.min(window.height, window.width * 9 / 16) }

    property string page: ""
    readonly property bool small: page === "guide" || page === "list"
    function show(name) {
        page = name
        ;({ watch: watch, guide: guide, list: list, find: find })[name].forceActiveFocus()
    }
    /// No channel to watch: all were put away, which only the list can undo, or none was found yet.
    function showNone() { if (live.everyChannel.length && page !== "list") { list.open(); show("list") } else if (page === "find") Qt.quit(); else show("find") }
    // Someone went to the home screen. The quick menu is something else: it leaves this window active.
    // In a corner of the TV, as its small second picture, it is watched without the keys (home/src/corner.h).
    readonly property bool watched: active || width < Screen.width / 2
    onWatchedChanged: if (watched) live.comeBack(); else live.leave()

    Rectangle { anchors.fill: parent; color: Look.ground; visible: window.page !== "watch" }
    GuidePage {
        id: guide
        anchors.fill: parent
        visible: window.page === "guide"
        onLeave: window.show("watch")
        onAsk: what => { sheet.from = guide; sheet.ask(what) }
        onWatch: id => { live.watchId(id); window.show("watch"); watch.tell() }
    }
    ListPage {
        id: list
        anchors.fill: parent
        visible: window.page === "list"
        onLeave: if (live.channels.length) { if (live.at < 0) live.begin(); window.show("watch") } else Qt.quit()
        onAsk: what => { sheet.from = list; sheet.ask(what) }
        onWatch: id => { live.watchId(id); window.show("watch"); watch.tell() }
        onFind: { live.stop(); window.show("find") }
    }
    // It goes on in a corner while one looks what else there is.
    Picture {
        id: picture
        property real inset: window.small ? 1 : 0
        Behavior on inset { NumberAnimation { duration: Look.smooth; easing.type: Easing.OutCubic } }
        readonly property real smallWidth: 480 * Look.u
        visible: window.page === "watch" || (window.small && live.channels.length > 0)
        // The last picture would stay while a radio station plays, or all night after a pause.
        opacity: live.resting || (seen && (live.channels[live.at] || {}).radio) ? 0 : 1
        covered: window.small || watch.bar !== ""
        width: window.width + (smallWidth - window.width) * inset
        height: window.height + (smallWidth * 9 / 16 - window.height) * inset
        x: (device.rightToLeft ? Look.side : window.width - smallWidth - Look.side) * inset
        y: 60 * Look.u * inset
    }
    WatchPage {
        id: watch
        anchors.fill: parent
        visible: window.page === "watch"
        picture: picture
        onLeave: Qt.quit()
        onGuide: { guide.open(); window.show("guide") }
        onList: { list.open(); window.show("list") }
        onAsk: what => { sheet.from = watch; sheet.ask(what) }
    }
    FindPage {
        id: find
        anchors.fill: parent
        visible: window.page === "find"
        onLeave: if (live.channels.length) { live.begin(); window.show("watch") } else window.showNone()
        onDone: { live.begin(); window.show("watch"); watch.tell() }
    }
    Sheet { id: sheet; LayoutMirroring.enabled: device.rightToLeft; LayoutMirroring.childrenInherit: true }

    Connections {
        target: live
        // The last one was taken away.
        function onChannelsChanged() { if (!live.channels.length && window.page === "watch") window.showNone() }
    }
    Component.onCompleted: {
        live.setPicture(picture)
        if (live.channels.length) { live.begin(); show("watch"); watch.tell() } else showNone()
    }
}
