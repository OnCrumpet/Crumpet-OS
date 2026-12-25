// There is no mouse to move or size a window with, and many programs, above all those made for X11,
// ask for a size and place of their own. So an app's window fills the screen here, and anything
// smaller that it asks is in the middle.

function near(a, b) { return Math.abs(a - b) < 2 }

function arrange(window) {
    if (window.deleted || window.fullScreen || window.minimized) return
    const area = workspace.clientArea(KWin.MaximizeArea, window), is = window.frameGeometry
    if (!window.transient && !window.dialog && window.maximizable) {
        // One that asks for the whole screen by itself still has a title bar.
        if (near(is.width, area.width) && near(is.height, area.height) && window.noBorder) return
        window.noBorder = true
        window.setMaximize(true, true)
        return
    }
    // A game may start with a small picture of a fixed size. Nobody has a mouse for its title bar.
    if (!window.transient && !window.dialog && !window.noBorder) window.noBorder = true
    const x = Math.round(area.x + (area.width - is.width) / 2), y = Math.round(Math.max(area.y, area.y + (area.height - is.height) / 2))
    if (!near(is.x, x) || !near(is.y, y)) window.frameGeometry = { x: x, y: y, width: is.width, height: is.height }
}

function added(window) {
    // Not menus, panels, the pictures that programs show while they start, or the home screen. What that
    // lays over an app, like the volume, goes by a name of its own and belongs at the edge.
    if (!(window.normalWindow || window.dialog) || window.popupWindow || /^(io\.github\.oncrumpet\.home$|crumpet-)/.test(window.resourceClass.toString())) return
    // A program may size its window again, as a player does for each film. One that insists wins:
    // two that keep correcting each other would never end.
    let times = 0
    window.frameGeometryChanged.connect(() => { if (times < 30) { times++; arrange(window) } })
    window.fullScreenChanged.connect(() => { times = 0; arrange(window) })
    arrange(window)
}

workspace.windowAdded.connect(added)
workspace.windowList().forEach(added)
