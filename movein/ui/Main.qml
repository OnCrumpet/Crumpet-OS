// What the new device shows: first how to open the page on the old one, then what is coming over.
// Installed beside the home screen's own files, which are in ../ui.
import QtQuick
import "../ui"
import Crumpet.Movein

Window {
    id: window
    title: qsTr("Move in")
    visible: true
    // On a desk it is a window among others: someone may want to go on working.
    visibility: device.edition === "desk" ? Window.AutomaticVisibility : Window.FullScreen
    color: Look.ground
    width: device.edition === "phone" ? 540 : 1280
    height: device.edition === "phone" ? 1100 : 720
    readonly property bool upright: height > width
    // Upright, letters are as large as a phone shows them.
    Binding { target: Look; property: "lines"; value: window.upright ? window.width * 1.5 : Math.min(window.height, window.width * 9 / 16) }
    onClosing: Qt.quit()

    /// "" while something can be chosen below the words, the list of what can't come: "limits", or
    /// the square to scan alone, where there was no room for it: "square"
    property string page: ""
    readonly property string state: door.guest === "" ? "waiting" : door.resting ? "done" : door.here ? "coming" : "away"
    readonly property bool showsCode: (page === "" || page === "square") && (state === "waiting" || state === "away")
    onStateChanged: { if (state === "coming") { page = ""; if (sheet.visible) sheet.hide() } lines.toFirst() }
    function count(n) { return Number(n).toLocaleString(Qt.locale(), "f", 0) }

    /// The names that the old device can have. Written out, so that each is translated.
    readonly property var names: ({
        "Windows computer": qsTr("Windows computer"), "Linux computer": qsTr("Linux computer"), "Android phone": qsTr("Android phone"),
        "Old device": qsTr("Old device") })
    readonly property string guest: names[door.guest] || door.guest

    readonly property string heading: page === "limits" ? qsTr("What can't come along") : page === "square" ? qsTr("Scan with a phone") : ({
        waiting: qsTr("Bring your things here"),
        away: qsTr("The connection is gone"),
        coming: door.files > 0 ? qsTr("Your things are on their way") : qsTr("Connected"),
        done: qsTr("Everything is here") })[state]
    readonly property string about: page !== "" ? "" : ({
        waiting: !door.address ? qsTr("This device is not on a network yet. Connect it to the Wi-Fi or cable that the old device uses, in the settings.")
            : qsTr("On your old computer or phone, open the address shown here in the browser and type the code. A phone can scan the square instead. Both have to be on the same network."),
        away: qsTr("What came over is safe. If the page on the old device is still open, it goes on by itself. If not, open it again with this code."),
        coming: door.files > 0 ? qsTr("Leave this open until it is done.") : qsTr("Choose on the old device what to bring."),
        done: qsTr("You can choose more on the old device, or close this. The old device still has everything too.") })[state]

    function linesNow() {
        const back = { label: qsTr("Back"), sign: device.rightToLeft ? "right" : "left", run: () => window.turn("") }
        if (page === "limits") return [
            back,
            { kind: "says", sign: "lock", label: qsTr("Passwords"), about: qsTr("Sign in again here. If you use a password manager, set it up here too.") },
            { kind: "says", sign: "market", label: qsTr("Apps and programs"), about: qsTr("They are made for the old system. Crumpet Market has many of the same, or ones that do the same.") },
            { kind: "says", sign: "people", label: qsTr("Chats, text messages and calls"), about: qsTr("Their apps keep them to themselves.") },
            { kind: "says", sign: "controller", label: qsTr("Settings, and what games and apps have saved"), about: qsTr("Many games keep it online and bring it back when you sign in.") },
            { kind: "says", sign: "film", label: qsTr("Films, books and music with copy protection"), about: qsTr("Sign in where you bought them.") }]
        if (page === "square") return [back]
        const list = []
        const limits = { label: qsTr("What can't come along"), sign: "info", kind: "go", run: () => window.turn("limits") }
        const more = { label: qsTr("Bring from another device"), sign: "plus", run: () => door.another() }
        if (showsCode && door.link && !square.fits) list.push({ label: qsTr("Scan with a phone"), sign: "zoom", kind: "go", run: () => window.turn("square") })
        if (state === "waiting") {
            list.push(limits)
            if (others.backup) list.push({ label: qsTr("The old device had Crumpet OS too"), about: qsTr("Then a backup of it can bring files and contacts, too."), sign: "restart", run: () => others.openBackup() })
            list.push({ label: qsTr("Close"), sign: "close", run: () => Qt.quit() })
            return list
        }
        if (state === "done") {
            list.push({ label: qsTr("Done"), sign: "check", run: () => Qt.quit() })
            if (others.photos && (door.what.pictures || door.what.videos)) list.push({ label: qsTr("Look at the photos"), sign: "photos", run: () => others.openPhotos() })
            list.push(more)
        } else if (state === "coming") {
            list.push({ label: door.files > 0 ? qsTr("Stop") : qsTr("Close"), sign: "close", run: () => window.leave() })
            if (!door.files) list.push(limits)
        } else {
            list.push(more, { label: qsTr("Close"), sign: "close", run: () => Qt.quit() })
        }
        const kinds = [["pictures", qsTr("Photos"), "photos", qsTr("In Pictures")], ["videos", qsTr("Videos"), "film", qsTr("In Videos")], ["music", qsTr("Music"), "sound", qsTr("In Music")],
            ["documents", qsTr("Documents"), "open", qsTr("In Documents")], ["downloads", qsTr("Downloads"), "down", qsTr("In Downloads")], ["desktop", qsTr("Desktop"), "screen", device.edition === "desk" ? qsTr("On the desktop") : qsTr("In Documents")],
            ["contacts", qsTr("Contacts"), "people", qsTr("In the address book")]]
        for (const [kind, label, sign, where] of kinds)
            if (door.what[kind]) list.push({ kind: "says", label: label, about: where, sign: sign, says: count(door.what[kind]) })
        if (door.same) list.push({ kind: "says", label: qsTr("Were here already"), sign: "check", says: count(door.same) })
        if (door.leftCount) list.push({ kind: "go", label: qsTr("Stayed on the old device"), sign: "warning", says: count(door.leftCount), run: () => window.showLeft() })
        return list
    }
    function turn(to) { page = to; lines.toFirst(); lines.forceActiveFocus() }
    function leave() {
        if (page) { turn(""); return }
        if (state !== "coming" || !door.files) { Qt.quit(); return }
        sheet.ask({ title: qsTr("Stop bringing things over?"), text: qsTr("What came over stays. If you start again later, only what is missing comes."), choices: [
            { label: qsTr("Go on"), sign: "check" }, { label: qsTr("Stop"), sign: "close", run: () => Qt.quit() }] })
    }
    function showLeft() {
        const whys = { passwords: qsTr("Holds passwords"), unread: qsTr("Could not be read there"), room: qsTr("There was no room for it"), name: qsTr("Has a name that cannot be used"), disk: qsTr("Could not be written down") }
        sheet.ask({ title: qsTr("Stayed on the old device"), choices: [{ label: qsTr("OK"), sign: "check" }].concat(door.left.map(one => ({ kind: "says", label: one.name, about: whys[one.why] || "" }))) })
    }

    Item {
        id: all
        anchors.fill: parent
        LayoutMirroring.enabled: device.rightToLeft
        LayoutMirroring.childrenInherit: true
        Image { anchors.fill: parent; visible: !Look.contrast; source: "image://glow/5b7bb5"; sourceSize.width: 640 }
        // Larger letters need the room more than the edge does.
        readonly property real edge: window.upright ? 48 * Look.u / device.size : Look.side / device.size

        Column {
            id: words
            spacing: 20 * Look.u
            anchors { left: parent.left; top: parent.top; leftMargin: all.edge; topMargin: (window.upright ? 64 : 90) * Look.u / device.size }
            width: window.upright ? parent.width - 2 * all.edge : (parent.width - 3 * all.edge) / 2
            Words {
                width: parent.width; text: window.heading; wrapMode: Text.Wrap; maximumLineCount: 3
                font { pixelSize: 56 * Look.u / Math.sqrt(device.size); weight: Font.Bold; letterSpacing: -1 * Look.u }
                Accessible.role: Accessible.Heading
                Accessible.name: text
            }
            Words {
                width: parent.width; visible: text !== ""; text: window.about; color: Look.dim; wrapMode: Text.Wrap; elide: Text.ElideNone; lineHeight: 1.15
                font.pixelSize: 28 * Look.u / (window.upright ? Math.sqrt(device.size) : 1)
                Accessible.role: Accessible.StaticText
                Accessible.name: text
            }
        }

        // Beside the words, or under them on a phone.
        Item {
            id: side
            anchors { right: parent.right; rightMargin: all.edge; top: window.upright ? words.bottom : parent.top; topMargin: window.upright ? 36 * Look.u : 90 * Look.u / device.size }
            width: words.width
            height: window.showsCode && door.link ? entry.height : window.state === "coming" && door.files && !window.page ? progress.height : 0

            Column {
                id: entry
                visible: window.showsCode && door.link !== ""
                width: parent.width
                spacing: 26 * Look.u
                Words { width: parent.width; visible: window.page === ""; text: qsTr("Address"); color: Look.dim }
                Words {
                    width: parent.width; topPadding: -18 * Look.u; visible: window.page === ""
                    text: door.address
                    font { pixelSize: fit(18); weight: Font.DemiBold; features: { "tnum": 1 } }
                    // The largest that still fits on one line, for who reads it from across the room.
                    function fit(letters) { return Math.min(60 * Look.u, entry.width / letters * 1.6) }
                    Accessible.role: Accessible.StaticText
                    Accessible.name: qsTr("Address") + ": " + text
                }
                Words { width: parent.width; visible: window.page === ""; text: qsTr("Code"); color: Look.dim }
                Words {
                    width: parent.width; topPadding: -18 * Look.u; visible: window.page === ""
                    text: door.code; color: Look.accent
                    font { pixelSize: Math.min(68 * Look.u, entry.width / 9 * 1.2); weight: Font.Bold; letterSpacing: 3 * Look.u; features: { "tnum": 1, "zero": 1 } }
                    Accessible.role: Accessible.StaticText
                    // One by one, or it is read as a word.
                    Accessible.name: qsTr("Code") + ": " + text.split("").join(" ")
                }
                Rectangle {
                    id: square
                    // Under the words, it gets what they and two lines below leave.
                    readonly property real rest: window.upright ? window.height - side.y - y - 200 * Look.u : 0
                    readonly property bool fits: !window.upright || rest > 180
                    visible: fits || window.page === "square"
                    anchors.left: parent.left
                    width: window.upright ? Math.min(300 * Look.u / Math.sqrt(device.size), rest) : Math.min(parent.width, 380 * Look.u / Math.sqrt(device.size)); height: width
                    radius: 24 * Look.u
                    color: "white"
                    Picture {
                        anchors { fill: parent; margins: 8 * Look.u }
                        text: door.link
                        Accessible.role: Accessible.Graphic
                        Accessible.name: qsTr("Scan with a phone")
                    }
                }
            }

            Column {
                id: progress
                visible: window.state === "coming" && door.files > 0 && !window.page
                width: parent.width
                spacing: 22 * Look.u
                Words { width: parent.width; text: window.guest; color: Look.dim }
                Words { text: Math.floor(door.share * 100) + "%"; font { pixelSize: 110 * Look.u / Math.sqrt(device.size); weight: Font.Bold; features: { "tnum": 1 } } }
                Rectangle {
                    width: parent.width; height: 16 * Look.u; radius: height / 2
                    color: Look.contrast ? "#000000" : "#333b4e"
                    border { width: Look.contrast ? 2 * Look.u : 0; color: Look.line }
                    Accessible.role: Accessible.ProgressBar
                    Accessible.name: qsTr("Your things are on their way") + ", " + Math.floor(door.share * 100) + "%"
                    Rectangle {
                        anchors.left: parent.left
                        width: Math.max(parent.height, parent.width * door.share); height: parent.height; radius: height / 2; color: Look.deepAccent
                        Behavior on width { NumberAnimation { duration: Look.smooth } }
                    }
                }
                Words { width: parent.width; wrapMode: Text.Wrap; text: qsTr("%1 of %2 files").arg(window.count(door.filesHere)).arg(window.count(door.files)); font.features: { "tnum": 1 } }
                Words {
                    width: parent.width; wrapMode: Text.Wrap; color: Look.dim
                    text: door.minutes < 0 ? "" : door.minutes < 2 ? qsTr("About a minute left") : door.minutes < 90 ? qsTr("About %1 minutes left").arg(window.count(door.minutes)) : qsTr("About %1 hours left").arg(window.count(Math.round(door.minutes / 60)))
                }
            }
        }

        Lines {
            id: lines
            anchors {
                left: parent.left; leftMargin: all.edge
                top: window.upright && side.height ? side.bottom : words.bottom; topMargin: 36 * Look.u
                bottom: parent.bottom; bottomMargin: 40 * Look.u
            }
            width: words.width
            focus: true
            list: window.linesNow()
            onBack: window.leave()
        }
    }
    Sheet { id: sheet; from: lines; LayoutMirroring.enabled: device.rightToLeft; LayoutMirroring.childrenInherit: true }
    Component.onCompleted: { lines.toFirst(); lines.forceActiveFocus() }
}
