import QtQuick

/// Somebody gives the remote away, and the service has not written it down yet. The question "Who is
/// watching?" does not wait for that: on a slow device it is seconds, with nothing marked and no word.
QtObject {
    id: over
    property bool waits: false
    /// Somebody is behind a PIN or a child's picture: asked now, it would take back what they were just given.
    property bool busy: false
    signal trouble(string why)

    function begin() { waits = true; unanswered = false; ask() }
    /// Somebody said who is there.
    function end() { waits = false }

    // Only an answer ends it. Without one, or with a refusal, the last thing known is still "a grown-up", and a
    // child who has the remote by now would get their home screen. So the question stays, and the service is
    // asked again.
    property bool unanswered: false
    function ask() {
        family.ask({ do: "be", who: null }, (why, answer) => {
            if (!waits) return
            // Without a refusal "a grown-up" is right: the last child was just removed.
            if (answer && answer.who !== undefined && !(why && answer.who === "grown")) waits = false
            else { again.restart(); if (unanswered) return; unanswered = true }
            if (why) trouble(why)
        })
    }
    readonly property Timer again: Timer { interval: 3000; onTriggered: {
        if (!over.waits) return
        if (over.busy) restart(); else over.ask()
    } }
}
