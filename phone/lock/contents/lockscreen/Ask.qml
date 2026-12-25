// Asks the system whether the PIN is right. The system (PAM) leads: it asks, gets one answer, and
// ends with yes or no. "authenticator" is what KDE's screen locker gives us to talk with it.
import QtQuick

Item {
    id: ask
    property bool open: false                      // it is unlocked, all that is left is to leave
    property bool checking: false                  // an answer is on its way
    property bool wanted: false                    // it has asked and waits for an answer
    property string trouble                        // why it did not work, when that is not a wrong PIN
    property int wait: 0                           // minutes to wait, after too many wrong ones
    signal wrong

    property bool running: false
    property bool answered: false
    property bool queued: false
    property string answer
    property var said: []
    property double until: 0
    property int pause: 0

    // Not before someone wants in: a question left open when the phone goes to sleep is cancelled,
    // and the system may count that as a wrong PIN.
    function begin() {
        if (running || open || wait > 0 || rest.running) return
        said = []
        answered = false
        running = true
        authenticator.startAuthenticating()
    }
    function give(text) {
        answer = text
        queued = true
        checking = true
        trouble = ""
        if (wanted) send()
        else begin()
    }
    function send() {
        const text = answer
        answer = ""
        queued = false
        wanted = false
        answered = true
        authenticator.respond(text)
    }
    function forget() { answer = ""; queued = false; checking = false }
    function drop() { if (queued) forget(); trouble = "" }
    function prompted() {
        wanted = true
        // Told to wait: this round is lost whatever the answer is. Without one it would stay lost
        // when the time is over, so it gets an empty one, and a new round begins then.
        if (said.length) {
            const minutes = said.map(line => /^\((\d+) /.exec(line)).find(found => found)
            if (minutes) {
                wait = Number(minutes[1])
                until = Date.now() + wait * 60000
                trouble = ""
                forget()
                send()
                return
            }
            trouble = said.join(" ")
        }
        if (queued) send()
    }

    // crumpet-os-protect counts wrong PINs, and says how long to wait.
    function refused(why) {
        const minutes = /(\d+) minutes?/.exec(why)
        if (!minutes) return
        wait = Number(minutes[1])
        until = Date.now() + wait * 60000
        trouble = ""
        forget()
    }

    Connections {
        target: authenticator
        function onPromptForSecretChanged() { ask.prompted() }
        function onPromptChanged() { ask.prompted() }
        function onInfoMessageChanged() {
            // After an answer: why it was not taken. Before one: what the next prompt is about.
            if (authenticator.infoMessage) ask.answered ? ask.refused(authenticator.infoMessage) : ask.said.push(authenticator.infoMessage)
        }
        function onErrorMessageChanged() { if (authenticator.errorMessage) ask.trouble = authenticator.errorMessage }
        function onSucceeded() { ask.checking = false; ask.wanted = false; ask.open = true }
        function onLoginFailedDelayStarted(what, who, microseconds) { if (Number(what) === 0) ask.pause = Math.ceil(microseconds / 1000) }
        function onFailed(what) {
            if (Number(what) !== 0) return
            ask.running = false
            ask.wanted = false
            rest.interval = Math.max(300, ask.pause + 100)
            rest.start()
            if (ask.wait > 0) return
            ask.checking = ask.queued
            if (ask.answered) ask.wrong()
            // Not one question came: the system cannot check anything, or the phone went to sleep.
            else if (!authenticator.hadPrompt) { ask.trouble = ask.trouble || Say.it("The PIN cannot be checked now. Try again."); ask.forget() }
        }
    }
    // The system makes one wait a moment after a wrong PIN. Then it is asked again at once, since
    // only that tells whether there were too many.
    Timer { id: rest; onTriggered: { ask.pause = 0; if (ask.answered || ask.queued) ask.begin() } }
    Timer {
        interval: 5000; repeat: true
        running: ask.wait > 0
        onTriggered: ask.wait = Math.max(0, Math.ceil((ask.until - Date.now()) / 60000))
    }
}
