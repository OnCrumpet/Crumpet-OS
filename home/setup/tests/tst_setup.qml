// The whole setup, with stand-ins for what only a real device has. That each part is wired to the
// keys shows only here.
import QtQuick
import QtTest
import ".."

Item {
    id: top
    width: 1280; height: 720
    Bluetooth { id: bluetooth }
    QtObject {
        id: setup
        property var languages: ["en", "de"].map(id => ({ id: id, name: id, title: id, help: "Pair it", proof: "Press these" }))
        property string language: "en"
        property string country: ""
        property string zone: ""
        property string keyboard: "us"
        property bool rightToLeft: false
        property string edition: "tv"
        property bool finished: false
        signal changed
        signal isProtected
        signal couldNot(string why)
        function setLanguage(id) { language = id }
        function countries(all) { return [{ id: "CA", name: "Canada" }] }
        function setCountry(id) { country = id }
        function zones() { return [{ id: "America/Toronto", name: "Toronto", time: "7:10" }] }
        function setZone(id) { zone = id }
        function keyboards(all) { return [{ id: "us", name: "English" }] }
        function setKeyboard(id) { keyboard = id }
        function canProtect(page) { return false }
        function finish() { finished = true }
    }
    QtObject {
        id: network
        property string kind: "cable"
        property string name: ""
        property bool hasWifi: false
        property bool wifiOn: false
        property var networks: []
        property string joining: ""
        signal changed
        signal couldNotJoin(string name, string why, bool wrongPassword)
        function look() {}
    }
    QtObject { id: things; property var plugged: []; property bool keyboard: false; property bool tvRemote: false }
    QtObject { id: pads; signal homeButton(bool down); signal homeButtonGone }
    Component { id: whole; Setup { visibility: Window.Windowed; width: 1280; height: 720 } }

    TestCase {
        name: "Setup"
        when: windowShown
        property var window
        property var remote
        property var practice
        function find(name) { return Array.from(window.data).find(one => String(one).startsWith(name)) }
        function init() {
            bluetooth.reset()
            setup.language = "en"
            setup.finished = false
            window = createTemporaryObject(whole, top)
            remote = find("FirstRemote")
            practice = find("Practice")
            verify(remote && practice)
            // Keys go to whichever window is active.
            tryVerify(() => window.active)
        }
        function send(key) { keyClick(key); wait(1) }
        function list(item) { return item.itemAtIndex ? item : Array.from(item.children).map(list).find(one => one) }
        function click(line) { mouseClick(list(window.contentItem).itemAtIndex(line)); wait(1) }
        function ask() {
            remote.wait.interval = 10
            tryVerify(() => remote.helping)
            const one = { id: "r", name: "A Remote", sign: "remote", paired: false, trusted: false, connected: false }
            bluetooth.see([one])
            bluetooth.busy = ""
            bluetooth.see([Object.assign({}, one, { paired: true, connected: true })])
            verify(remote.asking)
        }

        function test_theFirstKeyEndsTheHelp() {
            verify(!remote.touched)
            send(Qt.Key_Down)
            verify(remote.touched)
        }
        function test_nothingGetsPastTheArrows() {
            ask()
            send(Qt.Key_Return)
            const wrong = remote.order[0] === Qt.Key_Down ? Qt.Key_Up : Qt.Key_Down
            send(wrong)
            compare(remote.wrong, 1)
            send(Qt.Key_Return)
            compare(window.page, "language")
            compare(setup.language, "en")
            click(1)
            compare(window.page, "language")
            compare(setup.language, "en")
            verify(!remote.touched)
            // With something that works, the same goes on.
            remote.touched = true
            remote.grace.interval = 1
            bluetooth.gone()
            tryVerify(() => !remote.locked)
            click(1)
            compare(setup.language, "de")
        }
        function test_theArrowsAreShown() {
            ask()
            const signs = [], words = []
            const look = item => {
                if (item.visible && item.modelData !== undefined && remote.order.includes(item.modelData)) signs.push(item.children[0].rotation)
                if (item.visible && item.text) words.push(item.text)
                Array.from(item.children).forEach(look)
            }
            look(window.contentItem)
            // The sign points down.
            const turned = { [Qt.Key_Down]: 0, [Qt.Key_Left]: 90, [Qt.Key_Up]: 180, [Qt.Key_Right]: -90 }
            compare(signs, remote.order.map(key => turned[key]))
            verify(words.includes("A Remote") && words.includes("Press these"))
        }
        function test_backRefuses() {
            ask()
            send(Qt.Key_Escape)
            compare(bluetooth.forgotten, ["r"])
            compare(window.page, "language")
        }
        function test_onlyOnATvWithNothingPluggedIn() {
            things.plugged = [{ kind: "mouse", name: "" }]
            verify(remote.plugged)
            things.plugged = []
            verify(!remote.plugged && remote.on)
            setup.edition = "desk"
            verify(!remote.on)
            setup.edition = "tv"
        }
        function test_theArrowsAreHeard() {
            ask()
            while (remote.asking) send(remote.order[remote.right])
            compare(remote.found, "A Remote")
            compare(window.page, "language")
            send(Qt.Key_Down)
            send(Qt.Key_Return)
            compare(setup.language, "de")
            verify(window.page !== "language")
        }
        function test_homeIsPractisedWithARemoteAndAController() {
            send(Qt.Key_Down)
            window.open("ready")
            keyPress(Qt.Key_HomePage)
            keyRelease(Qt.Key_HomePage)
            verify(practice.pressed && !practice.held)
            pads.homeButton(true)
            tryVerify(() => practice.held)
            pads.homeButton(false)
            pads.homeButton(true)
            pads.homeButtonGone()
            verify(!practice.home.running)
            send(Qt.Key_Return)
            verify(setup.finished)
        }
    }
}
