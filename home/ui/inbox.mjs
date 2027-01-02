// What apps said, to read later (Inbox.qml). The newest is first, and nothing of it is written on the disk.
export const most = 50

/// Whether this one is shown at once. `when` is as in Device: "film", "always" or "never".
export function shows(what, when, film) {
    return !!(what.urgent || what.rings) || when === "always" || (when !== "never" && !film)
}

/// `missed`: nobody saw it, and it is said once the film is over.
export function add(list, what, now, missed) {
    if (what.brief) return list
    const before = list.find(one => one.id === what.id)
    // An app that only says how far it is. Otherwise the list would jump each second under the remote.
    if (before && before.title === what.title) return list.map(one => one === before ? Object.assign({}, one, { text: what.text, icon: what.icon, when: now }) : one)
    return [Object.assign({}, what, { when: now, seen: false, missed: missed }), ...list.filter(one => one !== before)].slice(0, most)
}

export function without(list, id) { return list.filter(one => one.id !== id) }

export function seen(list) { return list.map(one => Object.assign({}, one, { seen: true, missed: false })) }

/// It was said that they came.
export function told(list) { return list.map(one => one.missed ? Object.assign({}, one, { missed: false }) : one) }
