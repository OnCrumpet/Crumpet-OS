// A phone on its side has the hole for its camera at the left or at the right. That much of the screen stays black and empty,
// so that no app puts a button there. A film that fills the whole screen still does.
import QtQuick
import org.kde.layershell as LayerShell

Window {
    id: beside
    required property bool atLeft
    readonly property real wide: atLeft ? cutout.left : cutout.right
    transientParent: null
    LayerShell.Window.scope: "crumpet-beside"
    LayerShell.Window.layer: LayerShell.Window.LayerTop
    LayerShell.Window.anchors: LayerShell.Window.AnchorTop | LayerShell.Window.AnchorBottom | (atLeft ? LayerShell.Window.AnchorLeft : LayerShell.Window.AnchorRight)
    LayerShell.Window.keyboardInteractivity: LayerShell.Window.KeyboardInteractivityNone
    LayerShell.Window.exclusionZone: width
    title: "Crumpet beside"
    color: "black"
    width: Math.max(1, Math.ceil(wide))
    visible: wide > 0
}
