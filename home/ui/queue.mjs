// What is said for a moment over everything, one after the other (Notes.qml). `now` is in milliseconds.
//
// With a topic a note takes the place of what was said about that before. One that `stays` is about
// something that is still going on. It makes room for others and comes back after them. One that `waits` is
// for somebody who first looks around in an app that is new to them. It comes back too, for the rest of its
// time, and is not read aloud again. One with `calm` has time: it is kept while somebody answers a question,
// types or uses an app, and said once they are done.
export const none = { note: null, waiting: [], since: 0, kept: [] }

const yields = one => one.stays || one.waits
const about = (one, topic) => !!topic && one.topic === topic

/// So long it is read.
export function time(one) {
    return one.stays ? 60000 : one.waits ? one.rest || 25000 : one.urgent ? 12000 : one.text ? 9000 : 6000
}

function aside(state, now) {
    const one = state.note
    const seen = Math.max(0, now - state.since) // The clock may have been set back.
    return one.waits ? Object.assign({}, one, { again: true, rest: Math.max(5000, time(one) - seen) }) : one
}

export function say(state, what, now, calm) {
    const kept = state.kept.filter(one => !about(one, what.topic))
    if (what.calm && !calm) return Object.assign({}, state, { kept: [...kept, what].slice(-5) })
    return Object.assign(put(state, what, now), { kept: kept })
}

/// Nobody is disturbed any more.
export function calm(state, now) {
    return state.kept.reduce((so, one) => say(so, one, now, true), Object.assign({}, state, { kept: [] }))
}

function put(state, what, now) {
    const others = state.waiting.filter(one => !about(one, what.topic))
    const front = state.note
    if (!front || about(front, what.topic)) return { note: what, waiting: others, since: now }
    if (yields(front)) return { note: what, waiting: [...others, aside(state, now)], since: now }
    return { note: front, since: state.since, waiting: [...others.filter(one => !yields(one)), what].slice(-5).concat(others.filter(yields)) }
}

export function next(state, now) {
    return { note: state.waiting[0] || null, waiting: state.waiting.slice(1), since: now, kept: state.kept }
}

/// Without those that `is` says yes to.
export function drop(state, is, now) {
    const left = Object.assign({}, state, { waiting: state.waiting.filter(one => !is(one)), kept: state.kept.filter(one => !is(one)) })
    return state.note && is(state.note) ? next(left, now) : left
}
