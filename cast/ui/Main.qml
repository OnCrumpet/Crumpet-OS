// What the TV shows: how to cast to it, and the question whether someone may. It is steered with a
// remote.
import QtQuick

Window {
    id: window
    title: qsTr("Cast to this TV")
    LayoutMirroring.enabled: Application.layoutDirection === Qt.RightToLeft
    LayoutMirroring.childrenInherit: true
    // Not full screen: KWin would raise that over the film.
    flags: Qt.FramelessWindowHint
    color: ground
    width: 1920
    height: 1080

    // The colours and sizes of the home screen: home/ui/Look.qml.
    readonly property color ground: contrast ? "#000000" : "#0b0d12"
    readonly property color surface: contrast ? "#000000" : "#1a1f2b"
    readonly property color ink: contrast ? "#ffffff" : "#f3f4f8"
    readonly property color dim: contrast ? "#ffffff" : "#aab2c3"
    // Chosen in the home screen's settings. main.cpp sets these each time the page is opened.
    property bool contrast: false
    property string colour: "orange"
    readonly property color accent: ({ gold: "#eec25a", green: "#7fd39a", blue: "#7fbdf5", violet: "#b9a2f7", pink: "#f59ac0" })[colour] || "#f0a070"
    readonly property color onLight: "#0e1014"
    // The questions have room for not quite the largest. The list of ways moves instead.
    property real size: 1
    readonly property real u: Math.min(height, width * 9 / 16) / 1080 * (asked || loading || offers ? Math.min(size, 1.4) : size)
    component Words: Text { color: window.ink; font.family: "Inter"; font.pixelSize: 30 * window.u; textFormat: Text.PlainText; wrapMode: Text.Wrap; horizontalAlignment: Text.AlignLeft }
    component Choice: Rectangle {
        id: choice
        property string text
        property string state
        property bool chosen
        signal picked()
        height: Math.max(76 * window.u, label.height + 30 * window.u)
        radius: 16 * window.u
        color: chosen ? window.ink : window.contrast ? "#000000" : "#14ffffff"
        border { width: window.contrast ? 2 * window.u : 0; color: "#c8ffffff" }
        Accessible.role: Accessible.Button
        Accessible.name: state ? text + ", " + state : text
        Accessible.focused: chosen
        TapHandler { onTapped: choice.picked() }
        Words {
            id: label
            anchors { left: parent.left; leftMargin: 28 * window.u; right: on.left; rightMargin: 20 * window.u; verticalCenter: parent.verticalCenter }
            text: choice.text
            color: choice.chosen ? window.onLight : window.ink
            font.weight: Font.Medium
        }
        Words {
            id: on
            anchors { right: parent.right; rightMargin: 28 * window.u; verticalCenter: parent.verticalCenter }
            text: choice.state
            color: choice.chosen ? (window.contrast ? window.onLight : "#474e5e") : window.dim
            font.weight: Font.DemiBold
        }
    }

    // Someone said yes to this address, and is asked whether phones may always find the TV before the film
    // comes. Afterwards most leave with Home, and would never see that question.
    property string allowing: ""
    readonly property string askingFrom: guests.askingFrom
    onAskingFromChanged: allowing = ""
    onAllowingChanged: guests.stay(allowing !== "")
    readonly property bool asked: guests.asking !== "" && allowing === ""
    property bool yes: true
    // Someone may be pressing OK just as the question comes up.
    property bool early: false
    onAskedChanged: if (asked) comesUp()
    // Let in, and on its way.
    readonly property bool loading: !asked && stage.loading
    onLoadingChanged: if (loading) closing = false
    // One who may already was faster. Then the question about the other starts again.
    readonly property bool comes: stage.loading
    onComesChanged: if (comes) allowing = ""
    // Or when they close the page after something was sent all the same. Who only had a look is not asked:
    // the page itself has a switch for it.
    property bool closing: false
    readonly property bool offers: (closing || allowing !== "") && !asked && !loading
    onOffersChanged: if (offers) comesUp()
    function comesUp() { row = 0; yes = true; early = true; thinks.restart() }
    // Back on the page itself. The OK that was meant for what was there before must not turn the switch.
    readonly property bool plain: !asked && !offers && !stage.busy
    onPlainChanged: if (plain) { show(); early = true; thinks.restart() }
    Timer { id: thinks; interval: 1200; onTriggered: window.early = false }
    property int row: 0
    // With large words the ways and the switches are longer than the screen, and Down and Up move them. A
    // switch can only be chosen, and turned, where it can be seen.
    readonly property real most: Math.max(0, (switches.visible ? switches.place + switches.height : page.height) - view.height)
    property real moved: 0
    readonly property bool reached: loading || moved >= most || (row === 0 && switches.visible && switches.place + first.height - moved <= view.height + 12 * u)
    onMostChanged: show()
    // Who chose the second switch while something loaded finds it chosen afterwards, and in sight: somebody who
    // sends again and again must not keep it out of reach.
    function show() { moved = plain && row > 0 ? most : Math.min(moved, most) }
    function move(by) {
        moved = Math.max(0, Math.min(most, moved + by))
        if (!reached) row = 0 // The second switch went out of sight, and the first may still be there.
    }
    function go(down) {
        if (down && moved < most && !loading) move(view.height / 2)
        else if (!down && row === 0 && !loading) move(-view.height / 2)
        else row = Math.max(0, Math.min(rows - 1, row + (down ? 1 : -1)))
    }
    // A grown-up lets one phone show something while a child has the TV. The page is the child's then:
    // it says how, and changes nothing.
    readonly property bool lent: guests.lent
    // Until it is known who is there, and once a child's time is over, there is nothing to change either.
    readonly property bool grown: guests.grown && always.looked
    // The service may have been busy.
    Timer { running: window.visible && !window.grown && !window.lent; interval: 5000; repeat: true; onTriggered: always.look() }
    readonly property int rows: !grown ? 0 : guests.allowed > 0 ? 2 : 1
    onRowsChanged: row = Math.max(0, Math.min(row, rows - 1))
    onVisibleChanged: { row = 0; moved = 0; closing = false; allowing = ""; if (visible) { always.look(); stage.readTrouble() } if (asked) comesUp() }

    function pick() {
        // Never put off: who sends again and again brings up something new every moment.
        if (!asked && !offers && grown && row === 1 && reached) return guests.forget()
        if (early || (plain && !reached)) return
        if (asked) {
            // While something else is on its way, a question of ours would be hidden by it.
            if (!yes || !always.open || stage.busy) return guests.answer(yes)
            allowing = askingFrom
        } else if (offers && allowing !== "") {
            closing = false
            always.on = yes
            // It stays until the yes has reached the film. Another OK meanwhile means nothing.
            early = true
            thinks.restart()
            guests.answer(true)
        }
        else if (offers) { always.on = yes; close() }
        else if (!loading && grown) always.on = !always.on
    }

    Item {
        anchors { fill: parent; leftMargin: 96 * window.u; rightMargin: 96 * window.u; topMargin: 72 * window.u; bottomMargin: 60 * window.u }
        focus: true
        Keys.onPressed: event => {
            const key = event.key
            if ([Qt.Key_Escape, Qt.Key_Back, Qt.Key_Backspace].includes(key)) {
                event.accepted = true
                if (event.isAutoRepeat) return
                if (window.asked) guests.answer(false)
                else if (window.loading) stage.end()
                else if (window.allowing !== "") window.allowing = "" // To the question before.
                else if (window.offers) {
                    // Whoever presses Back twice at once has not read it, and is asked another time.
                    if (!window.early) always.on = false
                    window.close()
                } else if (always.open && guests.allowed > 0) window.closing = true
                else window.close()
            } else if ([Qt.Key_Up, Qt.Key_Down, Qt.Key_Left, Qt.Key_Right].includes(key)) {
                event.accepted = true
                if (!window.asked && !window.offers) { if (key === Qt.Key_Down || key === Qt.Key_Up) window.go(key === Qt.Key_Down) }
                else if (key === Qt.Key_Left || key === Qt.Key_Right) window.yes = (key === Qt.Key_Left) !== window.LayoutMirroring.enabled
            } else if ([Qt.Key_Return, Qt.Key_Enter, Qt.Key_Select, Qt.Key_Space].includes(key)) {
                event.accepted = true
                if (!event.isAutoRepeat) window.pick()
            }
        }

        Item {
            id: view
            visible: !window.asked && !window.loading && !window.offers
            width: parent.width
            height: parent.height
            clip: window.most > 0
            // For a mouse or a finger.
            WheelHandler { acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad; onWheel: event => window.move(-event.angleDelta.y * window.u) }
            DragHandler {
                property real from: 0
                target: null
                onActiveChanged: from = window.moved
                onActiveTranslationChanged: if (active) window.move(from - activeTranslation.y - window.moved)
            }
            Column {
                id: page
                y: -window.moved
                width: parent.width
                // Tight, so that the longest languages end above the switches: page.cpp measures it.
                spacing: 16 * window.u
                Words { width: parent.width; text: qsTr("Cast to this TV"); font { pixelSize: 60 * window.u; weight: Font.Bold; letterSpacing: -1 * window.u } }
                // From the small screen to the large one, for a child who hardly reads.
                Row {
                    visible: window.lent
                    anchors.left: parent.left
                    height: 260 * window.u
                    spacing: 36 * window.u
                    Rectangle {
                        anchors.verticalCenter: parent.verticalCenter
                        width: 116 * window.u; height: 204 * window.u; radius: 20 * window.u
                        color: window.ink
                        Rectangle { anchors { fill: parent; margins: 12 * window.u; bottomMargin: 26 * window.u } radius: 8 * window.u; color: window.accent }
                    }
                    Repeater {
                        model: 3
                        Rectangle { required property int index; anchors.verticalCenter: parent.verticalCenter; width: (14 + 8 * index) * window.u; height: width; radius: width / 2; color: window.accent }
                    }
                    Item {
                        anchors.verticalCenter: parent.verticalCenter
                        width: 380 * window.u; height: 240 * window.u
                        Rectangle {
                            width: parent.width; height: 214 * window.u; radius: 18 * window.u; color: window.ink
                            Rectangle { anchors { fill: parent; margins: 12 * window.u } radius: 8 * window.u; color: window.accent }
                        }
                        Rectangle { anchors { bottom: parent.bottom; horizontalCenter: parent.horizontalCenter } width: 170 * window.u; height: 14 * window.u; radius: height / 2; color: window.ink }
                    }
                }
                Words {
                    width: parent.width
                    color: door.address ? window.accent : window.dim
                    font { pixelSize: (window.lent ? 44 : 32) * window.u; weight: Font.DemiBold }
                    lineHeightMode: Text.FixedHeight
                    lineHeight: (window.lent ? 58 : 42) * window.u
                    text: stage.trouble ? stage.trouble
                        : !door.address ? qsTr("This device is not on a network yet. Connect it to the Wi-Fi or cable that your phone or computer uses, under Settings on the home screen.")
                        : window.lent ? qsTr("Open the film on the phone or tablet, press the sign for casting there and choose “%1”.").arg(door.name)
                        : qsTr("Ready. This TV is called “%1”. You will be asked here before anything is shown.").arg(door.name)
                }
                Words {
                    width: parent.width
                    visible: window.lent && !stage.trouble && door.address !== ""
                    text: guests.only || guests.taken ? qsTr("What it sends comes by itself.") : qsTr("The first time, a grown-up is asked here whether it may.")
                }
                Repeater {
                    model: window.lent ? [
                        { who: qsTr("For a grown-up"), how: guests.only ? qsTr("If their own is refused now, it can have joined the network anew. Press “A film from a phone” again: with the PIN, you can allow it once more, or another one.") : guests.taken ? qsTr("One phone, tablet or computer was allowed already, and any other is refused. To allow another one, press “A film from a phone” again.") : qsTr("Stay until the film runs. The first phone, tablet or computer that you allow here can show anything on it. Any other is refused.") },
                        { who: qsTr("What can do it"), how: qsTr("On Android, the apps CastLab or BubbleUPnP for films of your own, and Grayjay for videos from the web. On Windows, the right mouse button and “Cast to Device”. An iPhone or iPad cannot do this here.") }
                    ] : [
                        { who: qsTr("iPhone and iPad"), how: qsTr("Open “Phone as remote” on the home screen. It sends photos, films and sound recordings from any phone, without an app. AirPlay does not work with this TV.") },
                        { who: qsTr("Android phone"), how: qsTr("The cast button in the app Grayjay sends videos from the web, and the one in CastLab your own photos, films and recordings. “Phone as remote” sends those too, without an app.") },
                        { who: qsTr("Windows"), how: qsTr("Click a film, song or photo with the right mouse button and choose “Cast to Device”.") },
                        { who: qsTr("Mac and Linux"), how: qsTr("Get Go2TV, a free program. Open a film, song or photo in it and choose this TV there.") },
                        { who: qsTr("The whole screen of a computer"), how: qsTr("Get FCast Sender, a free program for Windows, Mac and Linux. A Mac needs it too: AirPlay does not work here.") },
                        { who: qsTr("Other apps, such as Netflix or the weather"), how: qsTr("They only cast to devices that they or Google have approved. Open them on this TV instead, or their website in Crumpet Browser.") }
                    ]
                    Grid {
                        id: way
                        required property var modelData
                        width: page.width
                        anchors.left: parent.left
                        // Beside each other, large words leave hardly any for a line.
                        readonly property bool narrow: window.size > 1.2
                        columns: narrow ? 1 : 2
                        columnSpacing: 32 * window.u
                        Words { width: way.narrow ? parent.width : 400 * window.u; text: way.modelData.who; font.weight: Font.DemiBold; lineHeightMode: Text.FixedHeight; lineHeight: 38 * window.u }
                        Words { width: parent.width - (way.narrow ? 0 : 432 * window.u); text: way.modelData.how; color: window.dim; lineHeightMode: Text.FixedHeight; lineHeight: 38 * window.u }
                    }
                }
            }
            Column {
                id: switches
                visible: window.grown
                // At the bottom, or after the ways where these are longer.
                readonly property real place: Math.max(view.height - height, page.height + 15 * window.u)
                y: place - window.moved
                width: parent.width
                spacing: 12 * window.u
                Choice {
                    id: first
                    width: parent.width
                    text: qsTr("Also be ready when this page is closed")
                    state: always.on ? qsTr("On") : qsTr("Off")
                    chosen: window.reached && window.row === 0
                    onPicked: { window.moved = window.most; window.row = 0; window.pick() }
                }
                Choice {
                    width: parent.width
                    visible: guests.allowed > 0
                    text: qsTr("Ask again about everyone who was allowed")
                    chosen: window.reached && window.row === 1
                    onPicked: { window.moved = window.most; window.row = 1; window.pick() }
                }
            }
        }
        // How much there is, and where one is in it.
        Rectangle {
            visible: view.visible && window.most > 0
            x: window.LayoutMirroring.enabled ? -36 * window.u : parent.width + 28 * window.u
            y: view.height * window.moved / (view.height + window.most)
            width: 8 * window.u
            height: view.height * view.height / (view.height + window.most)
            radius: width / 2
            color: window.dim
        }

        Column {
            visible: window.loading
            anchors.verticalCenter: parent.verticalCenter
            width: parent.width
            spacing: 32 * window.u
            Words { width: parent.width; text: stage.whose ? qsTr("Loading what %1 sent…").arg(stage.whose) : qsTr("Loading what was sent…"); font { pixelSize: 60 * window.u; weight: Font.Bold; letterSpacing: -1 * window.u } Accessible.role: Accessible.AlertMessage; Accessible.name: text }
            Words { width: parent.width; color: window.dim; text: qsTr("This can take a moment. Back stops it.") }
            // One who was let in can send again and again, and must not keep this out of reach. It is not
            // chosen at first: people press OK to hurry the film.
            Choice {
                width: parent.width
                visible: window.grown
                text: qsTr("Ask again about everyone who was allowed")
                chosen: window.row === 1
                onPicked: { window.row = 1; window.pick() }
            }
        }
        // Two questions that look alike: whether someone may, and whether the TV is always ready.
        Column {
            visible: window.asked || window.offers
            anchors.verticalCenter: parent.verticalCenter
            width: parent.width
            spacing: 32 * window.u
            Words {
                width: parent.width
                text: window.asked ? qsTr("%1 wants to show something on this TV").arg(guests.asking) : qsTr("Should phones and computers always find this TV?")
                font { pixelSize: 60 * window.u; weight: Font.Bold; letterSpacing: -1 * window.u }
                Accessible.role: Accessible.AlertMessage
                Accessible.name: text
            }
            Words {
                width: parent.width
                color: window.dim
                lineHeight: 1.25
                text: window.asked && window.lent && guests.keeps ? qsTr("Its address on your network is %1. If you allow it, it can show things and change the volume whenever this child has the TV, without the PIN and also on other days. Say no if it is not the child’s own.").arg(guests.askingFrom)
                    : window.asked && window.lent ? qsTr("Its address on your network is %1. If you allow it, it can show things and change the volume until somebody else uses this TV, for four hours at most. After this one, no other is let in. Say no if you did not expect this.").arg(guests.askingFrom)
                    : window.asked ? qsTr("Its address on your network is %1. If you allow it, it can show things and change the volume until it was not used for two hours. Say no if you did not expect this.").arg(guests.askingFrom)
                    : qsTr("If not, they only find it while “Cast to this TV” is open. Either way you are asked here before anything is shown, and you can change this on that page.")
            }
            Row {
                anchors.left: parent.left
                spacing: 24 * window.u
                opacity: window.early ? 0.5 : 1
                Choice { width: 480 * window.u; text: window.asked ? qsTr("Allow") : qsTr("Yes, always"); chosen: window.yes; onPicked: { window.yes = true; window.pick() } }
                Choice { width: 480 * window.u; text: window.asked ? qsTr("Do not allow") : qsTr("No, only then"); chosen: !window.yes; onPicked: { window.yes = false; window.pick() } }
            }
        }
    }
}
