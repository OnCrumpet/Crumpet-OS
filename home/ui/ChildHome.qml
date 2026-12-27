// The home screen of a child: the apps a grown-up chose, as large pictures, and nothing else. In the
// same way it shows what they can wish for, and the pictures they can have for themselves.
import QtQuick

FocusScope {
    id: page
    signal other                       // somebody else wants to watch
    signal power
    signal wantsApp
    signal more(var app)
    signal trouble(string why)
    signal wantsPhone                  // a film of their own, from a phone or tablet
    signal wantsSound
    signal mine(bool faces)            // their own picture was pressed. Whether there are others to choose from
    signal wished(var app)
    property string part: ""           // "wishes" or "faces"
    readonly property var child: family.child || ({})
    // As one text, since the children are said anew all the time and a list must stay as it is.
    readonly property string free: Child.pictures.map(p => p[0]).filter(p => p === child.picture || !family.children.some(c => c.picture === p)).join()
    readonly property var list: part === "wishes" ? wishable(apps.allowed) : part === "faces" ? free.split(",").map(p => ({ id: p, name: Child.pictures.find(q => q[0] === p)[1], face: true, sign: "face-" + p }))
        : [...shown.map(Games.drawn), ...onTheirWay, ...fromPhones, { id: "", name: qsTr("Another app"), sign: "plus" }]
    readonly property var away: apps.allowed.filter(app => (child.aside || []).includes(app.id))
    readonly property var shown: apps.allowed.filter(app => !(child.aside || []).includes(app.id))
    property color light: Look.surface
    readonly property var spokenTitle: [title.text, how.text]
    readonly property int columns: Math.max(2, Math.floor((width - 2 * Look.side + 48 * Look.u) / (420 * Look.u)))

    // What a grown-up said yes to and is not here yet. A child sees that something is happening.
    // Not how far it is: a changed list puts other tiles under a press.
    readonly property var onTheirWay: Games.all.filter(game => apps.coming[game.id] && (child.apps || []).includes(game.id)).map(game => Object.assign({ state: apps.coming[game.id] }, game))
    // Casting is off while a child has the TV, until a grown-up lets a phone show something. Not beside
    // the sentence of a page that is still empty.
    readonly property var fromPhones: apps.has(Child.casting) && (shown.length + onTheirWay.length || child.own || family.rules.lent) ? [{ id: Child.casting, name: qsTr("A film from a phone"), sign: "phone", phone: true }] : []
    function wishable(has) {
        // What they put aside is theirs already, and comes back at once.
        const put = away.map(app => Object.assign({}, Games.drawn(app), { aside: true }))
        if (!family.rules.may_wish) return put
        const here = apps.forChildren().filter(app => !has.some(one => one.id === app.id))
        return [...put, ...Child.widestLast([...here.map(Games.drawn), ...Games.missing(has).filter(game => !(child.apps || []).includes(game.id))])]
    }
    function toStart() { part = ""; grid.currentIndex = 0; grid.stay = list[0].id; grid.positionViewAtBeginning(); grid.forceActiveFocus() }
    property string came: ""           // the app the remote was on before
    property bool told: false          // that a wish was heard, since the wishes were opened
    function open(what) { told = false; came = grid.stay; grid.stay = what === "faces" ? child.picture : ""; part = what; grid.forceActiveFocus() }
    function leave() {
        if (!part) return
        const faces = part === "faces"
        grid.stay = faces ? came : "" // "Another app", from where the wishes were opened
        part = ""
        if (faces && face.able) face.forceActiveFocus(); else grid.forceActiveFocus()
    }
    // Not in the tile, which is gone before the answer is there.
    function look(picture) {
        family.ask({ do: "look", who: child.id, picture: picture }, why => { if (why) page.trouble(why) })
        leave()
    }
    /// Out of their sight, with the remote on its neighbour then, or back on their page, with the remote on it.
    function putAside(app, on) {
        const at = shown.findIndex(one => one.id === app.id), beside = shown[at + 1] || shown[at - 1]
        family.ask({ do: "aside", who: child.id, app: app.id, on: on }, why => {
            if (why) { page.trouble(why); return }
            if (part !== (on ? "" : "wishes")) return
            leave()
            grid.stay = on ? beside ? beside.id : "" : app.id
            grid.fill()
        })
    }
    function wish(app) {
        if (app.aside) { putAside(app, false); return }
        const on = !child.wishes.includes(app.id)
        Child.wish(child, app.id, why => {
            if (why) page.trouble(why)
            else if (on && !told) { told = true; page.wished(app) }
        })
    }

    Row {
        id: head
        anchors { left: parent.left; leftMargin: Look.side }
        y: 56 * Look.u
        spacing: 28 * Look.u
        Sign {
            id: face
            readonly property bool more: page.free.includes(",")
            readonly property bool alone: family.children.length < 2
            readonly property bool able: page.part === "" && (more || !alone)
            readonly property string says: alone ? qsTr("Another picture") : page.child.name || ""
            function press() { if (alone) page.open("faces"); else page.mine(more) }
            name: page.part === "wishes" ? "heart" : page.child.picture ? "face-" + page.child.picture : ""
            size: 120 * Look.u
            colour: Look.accent
            Accessible.role: Accessible.Button
            Accessible.name: says
            readonly property var spoken: [says]
            onAbleChanged: if (!able && activeFocus && page.part === "") grid.forceActiveFocus()
            Press { id: facePress; onPressed: face.press() }
            Keys.onPressed: event => { if (facePress.isBack(event.key)) { grid.forceActiveFocus(); event.accepted = true } else facePress.keyDown(event) }
            Keys.onDownPressed: { grid.currentIndex = 0; grid.forceActiveFocus() } // what is under it, wherever they were before
            Keys.onRightPressed: if (!place.rightToLeft) (loud.visible ? loud : others).forceActiveFocus()
            Keys.onLeftPressed: if (place.rightToLeft) (loud.visible ? loud : others).forceActiveFocus()
            TapHandler { enabled: face.able; onTapped: face.press() }
            Rectangle {
                anchors { fill: parent; margins: -9 * Look.u }
                radius: width / 2
                color: "transparent"
                border { width: 6 * Look.u; color: Look.text }
                visible: face.activeFocus
            }
        }
        Column {
            id: words
            anchors.verticalCenter: parent.verticalCenter
            readonly property real room: page.width - 2 * Look.side - 280 * Look.u // beside the picture and the lock
            // A long name and large letters leave no room for the time beside them: it is under the name then.
            readonly property real beside: page.width - 2 * Look.side - face.width - head.spacing - buttons.width - 56 * Look.u
            readonly property bool tight: time.limited && title.implicitWidth + 40 * Look.u + time.width > beside
            Words { id: title; width: page.part ? words.room : Math.min(implicitWidth, words.beside); fontSizeMode: Text.HorizontalFit; minimumPixelSize: 34 * Look.u; text: page.part === "wishes" ? family.rules.may_wish ? qsTr("What do you wish for?") : qsTr("What you put away") : page.part === "faces" ? qsTr("Which picture is yours?") : page.child.name || ""; font { pixelSize: 60 * Look.u; weight: Font.Bold; letterSpacing: -1 * Look.u } }
            Words { id: how; width: words.room; wrapMode: Text.Wrap; maximumLineCount: 2; visible: text !== ""; text: page.part !== "wishes" ? "" : family.rules.may_wish ? qsTr("Press what you like. A grown-up sees it after the PIN and decides.") : qsTr("For another app, a grown-up presses the lock."); color: Look.dim; font.pixelSize: 30 * Look.u }
            Words { objectName: "under"; visible: words.tight; text: Child.lasts(page.child.left); font { pixelSize: 36 * Look.u; weight: Font.DemiBold; features: { "tnum": 1 } } }
        }
    }
    Row {
        id: time
        objectName: "time"
        readonly property bool limited: page.part === "" && page.child.left !== null && page.child.left !== undefined
        anchors { right: buttons.left; rightMargin: 56 * Look.u; verticalCenter: head.verticalCenter }
        spacing: 22 * Look.u
        visible: limited && !words.tight
        TimeLeft { seconds: page.child.left === undefined ? null : page.child.left; anchors.verticalCenter: parent.verticalCenter }
        Words { anchors.verticalCenter: parent.verticalCenter; text: Child.lasts(page.child.left); font { pixelSize: 36 * Look.u; weight: Font.DemiBold; features: { "tnum": 1 } } }
    }
    Row {
        id: buttons
        anchors { right: parent.right; rightMargin: Look.side; verticalCenter: head.verticalCenter }
        spacing: 24 * Look.u
        component Round: Rectangle {
            id: round
            property string sign
            property string label
            signal pressed
            width: 84 * Look.u; height: width; radius: width / 2
            color: activeFocus ? Look.text : Look.contrast ? Look.panel : "#1cffffff"
            border { width: Look.contrast ? 2 * Look.u : 0; color: Look.line }
            Accessible.role: Accessible.Button
            Accessible.name: label
            readonly property var spoken: [label]
            Press { id: press; onPressed: round.pressed() }
            Keys.onPressed: event => { if (page.part !== "" && press.isBack(event.key)) { page.leave(); event.accepted = true } else press.keyDown(event) }
            Keys.onDownPressed: grid.forceActiveFocus()
            TapHandler { onTapped: round.pressed() }
            Sign { anchors.centerIn: parent; name: round.sign; size: 42 * Look.u; colour: round.activeFocus ? Look.onLight : Look.text }
            Words { visible: round.activeFocus; anchors { top: parent.bottom; topMargin: 10 * Look.u; right: parent.right } text: round.label; font { pixelSize: 24 * Look.u; weight: Font.DemiBold } }
        }
        Round { id: grown; visible: page.part === "wishes"; sign: "lock"; label: qsTr("Grown-ups"); onPressed: page.wantsApp() }
        // The quick menu has it too, but nobody tells a child to hold Home.
        Round {
            id: loud
            visible: page.part === "" && sound.works
            sign: sound.muted ? "silent" : "sound"; label: qsTr("Sound"); onPressed: page.wantsSound()
            function side(right) { if (right !== place.rightToLeft) others.forceActiveFocus(); else if (face.able) face.forceActiveFocus() }
            Keys.onRightPressed: side(true)
            Keys.onLeftPressed: side(false)
        }
        Round {
            id: others
            visible: page.part === ""
            sign: "people"; label: qsTr("Somebody else"); onPressed: page.other()
            function side(right) { if (right !== place.rightToLeft) off.forceActiveFocus(); else if (loud.visible) loud.forceActiveFocus(); else if (face.able) face.forceActiveFocus() }
            Keys.onRightPressed: side(true)
            Keys.onLeftPressed: side(false)
        }
        Round { id: off; visible: page.part === ""; sign: "power"; label: qsTr("Power"); onPressed: page.power(); Keys.onLeftPressed: if (!place.rightToLeft) others.forceActiveFocus(); Keys.onRightPressed: if (place.rightToLeft) others.forceActiveFocus() }
    }

    Words {
        visible: page.list.length === 1 && page.part === ""
        // Beside the only tile, where there is room at every size of letters.
        anchors { left: grid.left; leftMargin: grid.cellWidth + 24 * Look.u; right: parent.right; rightMargin: Look.side; top: grid.top; topMargin: 24 * Look.u }
        height: 280 * Look.u
        verticalAlignment: Text.AlignVCenter
        wrapMode: Text.Wrap
        text: page.away.length ? qsTr("You put everything away. Press the plus to get it back.") : qsTr("There is nothing here yet. A grown-up can press the plus.")
        color: Look.dim
        font.pixelSize: 34 * Look.u
    }
    GridView {
        id: grid
        focus: true
        anchors { left: parent.left; leftMargin: Look.side - 24 * Look.u; top: head.bottom; topMargin: 56 * Look.u; bottom: parent.bottom }
        width: page.columns * cellWidth
        cellWidth: Math.floor((page.width - 2 * Look.side + 48 * Look.u) / page.columns)
        cellHeight: 400 * Look.u
        bottomMargin: 40 * Look.u
        clip: true
        highlightMoveDuration: Look.smooth
        // The list is made anew when an app comes or goes. A new model goes to its first by itself.
        property string stay: ""
        property bool filling: false
        property var had: null         // what was on the page
        function fill() {
            filling = true
            // From the plus to what a grown-up just gave. Somebody else's page starts with toStart().
            if (page.part === "") {
                const come = had && stay === "" ? page.list.find(app => !had.includes(app.id)) : null
                if (come) stay = come.id
                had = page.list.map(app => app.id)
            }
            model = page.list
            currentIndex = Math.max(0, page.list.findIndex(app => app.id === stay))
            filling = false
        }
        Component.onCompleted: fill()
        Connections { target: page; function onListChanged() { grid.fill() } }
        // Also when it was opened from a question: they come back to it, and not to the plus.
        Connections { target: apps; function onStartingChanged() { if (!page.part && page.list.some(app => app.id === apps.starting.id)) { grid.stay = apps.starting.id; grid.fill() } } }
        onCurrentIndexChanged: if (activeFocus && !filling && page.list[currentIndex]) stay = page.list[currentIndex].id
        Keys.onPressed: event => {
            if (apps.starting.id) { if (press.isBack(event.key) && !event.isAutoRepeat) { apps.callOff(); if (!windows.atHome) windows.goHome() } event.accepted = true }
            else if (event.key === Qt.Key_Up && currentIndex < page.columns) {
                if (page.part === "wishes") grown.forceActiveFocus()
                else if (page.part === "") (currentIndex === 0 && face.able ? face : others).forceActiveFocus()
                event.accepted = true
            }
            else if (event.key === Qt.Key_Down && currentIndex + page.columns >= count && Math.floor(currentIndex / page.columns) < Math.floor((count - 1) / page.columns)) {
                currentIndex = count - 1  // the last row may be shorter
                event.accepted = true
            } else if (press.isBack(event.key) && page.part !== "") { if (!event.isAutoRepeat) page.leave(); event.accepted = true }
            else if (press.isBack(event.key)) {
                // An app came up while the key was on its way here: Back leads out of it.
                if (!event.isAutoRepeat && !windows.atHome) windows.goHome()
                else if (!event.isAutoRepeat && windows.open.length) windows.goTo(windows.open[0].window)
                event.accepted = true
            }
        }
        Press { id: press }
        delegate: Item {
            id: cell
            required property var modelData
            required property int index
            readonly property bool chosen: GridView.isCurrentItem && grid.activeFocus
            readonly property bool plain: page.part === "" && modelData.id !== "" && !modelData.state && !modelData.phone
            readonly property bool wished: page.part === "wishes" && !!page.child.wishes && page.child.wishes.includes(modelData.id)
            readonly property bool open: (plain || !!modelData.phone) && modelData.id !== "" && windows.open.length > 0 && windows.windowOf(modelData.id) !== ""
            focus: GridView.isCurrentItem
            width: grid.cellWidth; height: grid.cellHeight
            z: chosen ? 1 : 0
            Accessible.role: Accessible.Button
            Accessible.name: modelData.name
            readonly property var spoken: [modelData.name, wished ? qsTr("You wished for this") : state.text]
            function go() {
                grid.currentIndex = index
                if (modelData.phone) { page.wantsPhone(); return }
                if (page.part === "wishes") { page.wish(modelData); return }
                if (page.part === "faces") {
                    page.look(modelData.id)
                    return
                }
                // With nothing to choose from, it is for a grown-up at once.
                if (!modelData.id) { if (page.wishable(apps.allowed).length) page.open("wishes"); else page.wantsApp(); return }
                if (modelData.state) { if (modelData.state === "failed") apps.add(modelData.id); return }
                const there = windows.windowOf(modelData.id)
                if (there) windows.goTo(there); else apps.start(modelData.id)
            }
            Press { id: pressed; holds: cell.plain; onPressed: cell.go(); onHeld: page.more(cell.modelData) }
            Keys.onPressed: event => pressed.keyDown(event)
            Keys.onReleased: event => pressed.keyUp(event)
            onActiveFocusChanged: if (!activeFocus) pressed.letGo()
            TapHandler { onTapped: cell.go() }
            Rectangle {
                id: tile
                x: 24 * Look.u; y: 32 * Look.u  // room for the ring
                width: parent.width - 48 * Look.u; height: 290 * Look.u
                radius: 40 * Look.u
                readonly property color base: cell.modelData.colour || Look.surface
                gradient: Gradient {
                    GradientStop { position: 0; color: Qt.lighter(tile.base, 1.45) }
                    GradientStop { position: 1; color: tile.base }
                }
                border { width: Look.contrast ? 2 * Look.u : 0; color: Look.line }
                scale: cell.chosen ? 1.05 : 1
                Behavior on scale { NumberAnimation { duration: Look.quick; easing.type: Easing.OutCubic } }
                Rectangle {
                    anchors { fill: parent; margins: -10 * Look.u }
                    radius: parent.radius + 10 * Look.u
                    color: "transparent"
                    border { width: 7 * Look.u; color: Look.text }
                    visible: cell.chosen
                }
                Image {
                    visible: !cell.modelData.sign
                    anchors.centerIn: parent
                    width: 170 * Look.u; height: width
                    sourceSize: Qt.size(Math.ceil(width), Math.ceil(width))
                    source: cell.modelData.icon ? Look.icon(cell.modelData.icon) : ""
                    asynchronous: true
                }
                Sign { visible: !!cell.modelData.sign; anchors.centerIn: parent; name: cell.modelData.sign || ""; size: (cell.modelData.face || cell.modelData.game || cell.modelData.site ? 210 : 110) * Look.u; colour: Look.dim; opacity: cell.modelData.state ? 0.45 : 1 }
                Sign { visible: cell.modelData.state === "comes"; anchors.centerIn: parent; name: "down"; size: 110 * Look.u }
                Rectangle {
                    visible: cell.wished
                    anchors { right: parent.right; top: parent.top; margins: 20 * Look.u }
                    width: 84 * Look.u; height: width; radius: width / 2; color: Look.text
                    Sign { anchors.centerIn: parent; name: "heart"; size: 56 * Look.u; colour: "#c2334d" }
                }
                Rectangle {
                    visible: cell.open
                    anchors { right: parent.right; top: parent.top; margins: 26 * Look.u }
                    width: 24 * Look.u; height: width; radius: width / 2; color: Look.accent
                    border { width: 3 * Look.u; color: Look.onLight }
                }
            }
            Rectangle { // Some pictures are white there.
                visible: state.text !== ""
                anchors { fill: state; leftMargin: -16 * Look.u; rightMargin: -16 * Look.u; topMargin: -4 * Look.u; bottomMargin: -4 * Look.u }
                radius: height / 2
                color: "#d0101319"
            }
            Words {
                id: state
                anchors { bottom: tile.bottom; bottomMargin: 14 * Look.u; horizontalCenter: parent.horizontalCenter }
                width: Math.min(implicitWidth, tile.width - 56 * Look.u)
                text: cell.modelData.aside ? qsTr("Get it back") : cell.modelData.phone ? page.child.own ? qsTr("Your own is allowed") : family.rules.lent && family.rules.phone !== "" ? qsTr("Allowed for now") : family.rules.may_wish && page.child.wishes && page.child.wishes.includes(Child.casting) ? qsTr("You wished for this") : "" : cell.modelData.state === "failed" ? qsTr("Press to try again") : cell.modelData.state ? Child.onItsWay(cell.modelData.id) : ""
                font { pixelSize: 26 * Look.u; weight: Font.DemiBold }
            }
            Words {
                anchors { top: tile.bottom; topMargin: 22 * Look.u; horizontalCenter: parent.horizontalCenter }
                width: Math.min(implicitWidth, tile.width)
                text: cell.modelData.name
                color: cell.chosen ? Look.text : Look.dim
                font { pixelSize: 34 * Look.u; weight: Font.DemiBold }
            }
        }
    }
}
