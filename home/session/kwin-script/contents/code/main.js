// There is no mouse to move or size a window with, and many programs, above all those made for X11,
// ask for a size and place of their own. So an app's window fills the screen here, and anything
// smaller that it asks is in the middle.

// The small second picture: src/corner.h says which window it is, and in which corner, or `at` which place
// instead: left, top, width and height, as parts of the screen.
let small = { window: "", spot: "" }
// Counts its changes, so that each window may be corrected anew after one.
let turn = 0
// The one that is on its way to being small: { window, woken }. Woken is one that was off the screen, and goes
// back there if nothing comes of it, or it would lie over the home screen.
let coming = null
function isSmall(window) { return small.window !== "" && window.internalId.toString() === small.window }

/// It fits when it takes no more than half of the screen either way: some programs have a smallest size.
function tuck(window) {
    const area = workspace.clientArea(KWin.MaximizeArea, window), edge = Math.round(area.height * 0.04), is = window.frameGeometry
    // As large as asked, unless the program made it larger. Its shape is the screen's, or a film would get smaller still.
    const width = Math.round(area.width * 0.3), height = Math.round(area.height * 0.3)
    const its = { width: is.width > area.width / 2 ? width : Math.max(width, is.width), height: is.height > area.height / 2 ? height : Math.max(height, is.height) }
    // Where it has a place of its own, it is as large as that, even if it was larger in its corner. A program that
    // says that it cannot be that small stays in its corner, or it would hang over the edge and over the tiles.
    if (small.at && !(window.minSize.width > area.width * small.at[2] || window.minSize.height > area.height * small.at[3])) {
        const its = { x: Math.round(area.x + area.width * small.at[0]), y: Math.round(area.y + area.height * small.at[1]), width: Math.round(area.width * small.at[2]), height: Math.round(area.height * small.at[3]) }
        if (!near(is.x, its.x) || !near(is.y, its.y) || !near(is.width, its.width) || !near(is.height, its.height)) window.frameGeometry = its
        return
    }
    const x = Math.round(/left/.test(small.spot) ? area.x + edge : area.x + area.width - its.width - edge)
    const y = Math.round(/top/.test(small.spot) ? area.y + edge : area.y + area.height - its.height - edge)
    if (!near(is.x, x) || !near(is.y, y) || !near(is.width, its.width) || !near(is.height, its.height)) window.frameGeometry = { x: x, y: y, width: its.width, height: its.height }
}
function isTucked(window) {
    const area = workspace.clientArea(KWin.MaximizeArea, window), is = window.frameGeometry
    return is.width <= area.width / 2 && is.height <= area.height / 2
}

// KWin puts the full screen that is in use above all that is "kept above", so the small one would vanish behind
// a film. What is "kept below" stays below even then. So while there is a small one, all others are, the home
// screen too: they keep their order among themselves.
function below(window) {
    if ((window.normalWindow || window.dialog) && !/^crumpet-/.test(window.resourceClass.toString())) window.keepBelow = small.window !== "" && !isSmall(window)
}

function near(a, b) { return Math.abs(a - b) < 2 }

function fills(window) {
    const area = workspace.clientArea(KWin.MaximizeArea, window), is = window.frameGeometry
    return window.fullScreen || (near(is.width, area.width) && near(is.height, area.height))
}

function arrange(window) {
    if (window.deleted) return
    if (isSmall(window)) {
        // Some leave the screen by themselves when they are no longer in front.
        if (window.minimized) window.minimized = false
        // A program that is told that it no longer has the whole screen shows its bars again, and a website the
        // rest of its page. So it goes on believing that, only that the screen is small.
        if (!window.fullScreen) window.setMaximize(false, false)
        window.noBorder = true
        window.keepAbove = true
        tuck(window)
        return
    }
    if (window.fullScreen || window.minimized) return
    const area = workspace.clientArea(KWin.MaximizeArea, window), is = window.frameGeometry
    if (!window.transient && !window.dialog && window.maximizable) {
        // One that asks for the whole screen by itself still has a title bar.
        if (fills(window) && window.noBorder) return
        window.noBorder = true
        window.setMaximize(true, true)
        return
    }
    // A game may start with a small picture of a fixed size. Nobody has a mouse for its title bar.
    if (!window.transient && !window.dialog && !window.noBorder) window.noBorder = true
    const x = Math.round(area.x + (area.width - is.width) / 2), y = Math.round(Math.max(area.y, area.y + (area.height - is.height) / 2))
    if (!near(is.x, x) || !near(is.y, y)) window.frameGeometry = { x: x, y: y, width: is.width, height: is.height }
}

// To KWin, the notes and the volume that lie over everything are windows like others.
function counts(window) { return window.normalWindow && !/^crumpet-/.test(window.resourceClass.toString()) }

function overHome(window) {
    const under = workspace.stackingOrder.filter(one => one !== window && !isSmall(one) && counts(one) && !one.minimized)
    return under.length > 0 && under[under.length - 1].resourceClass.toString() === "io.github.oncrumpet.home"
}

function added(window) {
    below(window)
    // Not menus, panels, the pictures that programs show while they start, or the home screen. What that
    // lays over an app, like the volume, goes by a name of its own and belongs at the edge.
    if (!(window.normalWindow || window.dialog) || window.popupWindow || /^(io\.github\.oncrumpet\.home$|crumpet-)/.test(window.resourceClass.toString())) return
    // A program may size its window again, as a player does for each film. One that insists wins:
    // two that keep correcting each other would never end.
    let times = 0, round = turn
    window.frameGeometryChanged.connect(() => {
        if (round !== turn) { round = turn; times = 0 }
        if (times < 30) { times++; arrange(window) }
    })
    // Not for ever either, should two keep correcting each other.
    window.minimizedChanged.connect(() => { if (isSmall(window) && times < 30) { times++; arrange(window) } })
    window.fullScreenChanged.connect(() => { if (!isSmall(window)) times = 0; else if (times++ > 30) return; arrange(window) })
    arrange(window)
    // A program that is busy loading takes its size only when it is done, and is a small black window with
    // a title bar until then. The opening page is under it, and says more. Not for ever, in case it insists,
    // and not over another app, which would seem to hang.
    if (window.transient || window.dialog || !window.maximizable || fills(window) || !overHome(window)) return
    window.opacity = 0
    const wait = new QTimer()
    const show = () => { wait.stop(); if (!window.deleted) window.opacity = 1 }
    wait.singleShot = true
    wait.interval = 15000
    wait.timeout.connect(show)
    wait.start()
    window.frameGeometryChanged.connect(() => { if (wait.active && fills(window)) show() })
    window.closed.connect(() => wait.stop())
}


function told(answer) {
    const now = JSON.parse(answer), all = workspace.windowList(), before = small.window
    // What one sees large. What follows changes who is above whom.
    const seen = workspace.stackingOrder.filter(one => counts(one) && !isSmall(one) && !one.minimized).pop()
    const find = id => all.find(window => window.internalId.toString() === id)
    turn++
    if (before && before !== now.window) {
        const old = find(before)
        small = { window: "", spot: "" }
        if (old && !old.deleted) {
            old.keepAbove = false
            if (old.fullScreen) old.frameGeometry = workspace.clientArea(KWin.FullScreenArea, old)
            else arrange(old)
            if (coming && coming.window === old) {
                // Unless it was opened meanwhile.
                if (coming.woken && workspace.activeWindow !== old) old.minimized = true
                old.opacity = 1
            }
        }
    }
    if (before !== now.window) coming = null
    small = now
    const window = find(now.window)
    // One that has gone in the meantime has no place, and the others need none below it.
    if (!window) small = { window: "", spot: "" }
    all.forEach(below)
    if (!window) return
    // Some took themselves off the screen when they lost it, and draw again only once they have had the keys.
    // The home screen gives those back at once to whom they belong. Nobody needs to see it large meanwhile.
    // Nor one that was behind another: it is above all others from now on, and as large as they are until it has drawn.
    if (before === now.window) { arrange(window); return }
    const wake = window.minimized, large = window.frameGeometry
    const mine = coming = { window: window, woken: wake }
    if (seen !== window) window.opacity = 0
    arrange(window)
    if (wake) workspace.activeWindow = window
    // A program draws itself smaller when it gets to it. One that was away for long, on a slow device, took more
    // than four seconds. Only one that says so, or that did become smaller but not enough, cannot do it.
    const say = how => callDBus("io.github.oncrumpet.home", "/io/github/oncrumpet/home/corner", "io.github.oncrumpet.home.corner", "Placed", now.window, how)
    const look = new QTimer()
    let looks = 0
    const area = workspace.clientArea(KWin.MaximizeArea, window)
    const cannot = () => window.minSize.width > area.width / 2 || window.minSize.height > area.height / 2
    look.interval = 100
    look.timeout.connect(() => {
        // Somebody wanted something else in the meantime, and told() has put it back.
        if (window.deleted || coming !== mine) { look.stop(); return }
        const done = isTucked(window), active = workspace.activeWindow
        // Some say a smallest size, and take less when they are asked to.
        if (!done && ++looks <= (cannot() ? 15 : 120)) {
            // Whoever is not waiting for it, but went home or to another app, wants to see that.
            if (active && active !== window && active !== seen && counts(active)) window.opacity = 0
            // It may have had the keys and lost them again before it got to drawing. But not in the middle of
            // something that was opened since.
            if (wake && looks % 40 === 0 && looks < 120 && active === seen) workspace.activeWindow = window
            return
        }
        look.stop()
        // One that did not get there is put back once the home screen has heard so: see told().
        if (done) { coming = null; window.opacity = 1; tuck(window) }
        const is = window.frameGeometry
        say(done ? "small" : cannot() || !near(is.width, large.width) || !near(is.height, large.height) ? "cannot" : "late")
    })
    look.start()
}
// The home screen presses this. It has no key.
registerShortcut("crumpet-corner", "The small second picture of the TV", "", () =>
    callDBus("io.github.oncrumpet.home", "/io/github/oncrumpet/home/corner", "io.github.oncrumpet.home.corner", "Place", told))

workspace.windowAdded.connect(added)
workspace.windowList().forEach(added)
