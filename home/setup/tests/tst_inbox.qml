// What apps say is kept, and waits while a film plays.
import QtQuick
import QtTest
import "../../ui"

Item {
    id: top
    width: 1920; height: 1080
    Inbox { id: inbox }
    readonly property var plain: ({ id: 1, title: "Backup", text: "Plug in the drive", icon: "", urgent: false, rings: false, brief: false })
    function one(id, more) { return Object.assign({}, plain, { id: id }, more || {}) }

    TestCase {
        name: "Inbox"
        function init() { inbox.clear(); inbox.when = "film"; inbox.film = false }
        function test_shownAndKept() {
            verify(inbox.take(one(1)))
            compare(inbox.unseen, 1)
            compare(inbox.missed.length, 0) // It was on the screen, and is not said again.
            inbox.see()
            compare(inbox.unseen, 0)
            compare(inbox.list.length, 1)
        }
        function test_notDuringAFilm() {
            inbox.film = true
            verify(!inbox.take(one(1)))
            compare(inbox.missed.length, 1)
            // What cannot wait.
            verify(inbox.take(one(2, { urgent: true })))
            verify(inbox.take(one(3, { rings: true })))
            compare(inbox.missed.length, 1)
            inbox.tell()
            compare(inbox.missed.length, 0)
            compare(inbox.unseen, 3)
        }
        function test_asSomebodyWantsIt() {
            inbox.film = true
            inbox.when = "always"
            verify(inbox.take(one(1)))
            inbox.film = false
            inbox.when = "never"
            verify(!inbox.take(one(2)))
            compare(inbox.missed.length, 0) // Nor is it said later.
            compare(inbox.unseen, 2)
            verify(inbox.take(one(3, { urgent: true })))
        }
        function test_whatIsOver() {
            inbox.take(one(1)); inbox.take(one(2))
            inbox.withdraw(1)
            compare(inbox.list.map(it => it.id), [2])
            // Nobody has to read that later.
            inbox.take(one(3, { brief: true }))
            compare(inbox.list.length, 1)
        }
        function test_howFarItIs() {
            inbox.take(one(1, { title: "Copying", text: "10%" }))
            inbox.take(one(2))
            inbox.see()
            inbox.take(one(1, { title: "Copying", text: "20%" }))
            compare(inbox.list.map(it => it.id), [2, 1])
            compare(inbox.list[1].text, "20%")
            compare(inbox.unseen, 0)
            // That is news.
            inbox.take(one(1, { title: "Copied", text: "" }))
            compare(inbox.list.map(it => it.id), [1, 2])
            compare(inbox.unseen, 1)
        }
        function test_theNextThingInAChat() {
            inbox.take(one(1, { title: "Lena", text: "Hello" }))
            inbox.see()
            inbox.film = true
            verify(!inbox.take(one(1, { title: "Lena", text: "Dinner is ready" })))
            compare(inbox.unseen, 1)
            compare(inbox.missed.length, 1)
            inbox.see()
            inbox.when = "never"
            inbox.take(one(1, { title: "Lena", text: "Are you there?" }))
            compare(inbox.unseen, 1)
            compare(inbox.missed.length, 0)
        }
        function test_aFilmBeginsMeanwhile() {
            const all = [one(1), one(2, { urgent: true }), { topic: "own", title: "Of the home screen itself" }]
            inbox.take(all[0]); inbox.take(all[1])
            compare(inbox.hold(all).length, 0) // No film.
            inbox.film = true
            compare(inbox.hold(all).map(it => it.id), [1])
            compare(inbox.missed.map(it => it.id), [1])
            inbox.when = "always"
            compare(inbox.hold(all).length, 0)
            // Somebody read what a chat said, and the next thing was just coming.
            inbox.when = "film"; inbox.film = false
            inbox.see()
            const next = one(1, { text: "Dinner is ready" })
            verify(inbox.take(next))
            inbox.film = true
            inbox.hold([next])
            compare(inbox.missed.map(it => it.id), [1])
            compare(inbox.unseen, 1)
        }
        function test_thereIsAnEnd() {
            for (let i = 1; i < 80; ++i) inbox.take(one(i))
            compare(inbox.list.length, 50)
            compare(inbox.list[0].id, 79)
        }
    }
}
