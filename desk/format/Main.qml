import QtQuick
import QtQuick.Controls as QQC2

QQC2.ApplicationWindow {
    id: window
    property alias wanted: page.wanted
    title: page.title
    visible: true
    width: 520
    height: Math.max(360, page.implicitHeight)
    minimumWidth: 420
    minimumHeight: height
    LayoutMirroring.enabled: Qt.locale().textDirection === Qt.RightToLeft
    LayoutMirroring.childrenInherit: true
    // Closing it would not stop it, only hide how it went.
    onClosing: close => { close.accepted = page.step !== "working" }
    Shortcut { sequences: [StandardKey.Cancel]; onActivated: page.back() }
    Format { id: page; anchors.fill: parent; onDone: window.close() }
}
