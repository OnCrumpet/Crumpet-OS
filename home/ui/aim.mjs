// What the magnifier looks at. All in the units of the screen; a place is { x, y, width, height }.

/// Where the middle of the enlarged part has to be, so that `what` is in it. Where that is too large, its
/// beginning counts: the name of a line stands there.
export function middle(what, screen, zoom, rightToLeft) {
    const part = { width: screen.width / zoom, height: screen.height / zoom }
    // A whole page is no place.
    if (what.width > part.width * 1.5 && what.height > part.height) return within({ x: screen.width / 2, y: screen.height / 2 }, screen, zoom)
    const edge = Math.min(part.width, part.height) * 0.06
    const along = (from, size, room, atEnd) => size + 2 * edge <= room ? from + size / 2 : atEnd ? from + size + edge - room / 2 : from - edge + room / 2
    return within({ x: along(what.x, what.width, part.width, rightToLeft), y: along(what.y, what.height, part.height, false) }, screen, zoom)
}

/// The same, where the enlarged part does not reach past the edge of the screen. KWin keeps to that too.
export function within(point, screen, zoom) {
    const half = { x: screen.width / zoom / 2, y: screen.height / zoom / 2 }
    return { x: Math.max(half.x, Math.min(screen.width - half.x, point.x)), y: Math.max(half.y, Math.min(screen.height - half.y, point.y)) }
}

/// The part of the screen that is seen.
export function part(middle, screen, zoom) {
    return { x: middle.x - screen.width / zoom / 2, y: middle.y - screen.height / zoom / 2, width: screen.width / zoom, height: screen.height / zoom }
}

/// What the remote is on, from what has the focus: itself, or the one in it that says so. Our lists, keys and
/// tiles have a property "chosen" for that.
export function chosen(item) {
    if (!item || item.chosen === true) return item
    const todo = [item]
    for (let i = 0; i < todo.length && i < 3000; i++)
        for (const child of todo[i].children || []) {
            if (!child.visible) continue
            if (child.chosen === true) return child
            todo.push(child)
        }
    return item
}
