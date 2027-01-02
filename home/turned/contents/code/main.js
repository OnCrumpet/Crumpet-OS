// A device that is turned while it is locked: apps draw nothing then, so they answer KWin with their old shape,
// and KWin 6.8.4 takes that for what they want. After unlocking, a window would still stand upright on a screen on
// its side, and come back like that with every later turn, since KWin remembers it. Installed for phone and desk.
let turned = false

function fit() {
    turned = false
    for (const window of workspace.stackingOrder) {
        const area = window.fullScreen ? KWin.FullScreenArea : window.maximizeMode === 3 ? KWin.MaximizeArea : null
        if (area === null || !window.normalWindow) continue
        const room = workspace.clientArea(area, window), is = window.frameGeometry
        const near = (one, other) => Math.abs(one - other) < 2 // Enlarged, the sizes are no whole numbers.
        if (near(is.x, room.x) && near(is.y, room.y) && near(is.width, room.width) && near(is.height, room.height)) continue
        window.frameGeometry = room
        turned = true // Looked at once more when the next window goes, in case it did not listen.
    }
}

// The lock screen is a window too. Just after it has gone the apps may draw, and then they take their new shape.
const soon = new QTimer()
soon.singleShot = true
soon.interval = 300
soon.timeout.connect(fit)
workspace.virtualScreenGeometryChanged.connect(() => { turned = true })
workspace.windowRemoved.connect(() => { if (turned) soon.start() })
