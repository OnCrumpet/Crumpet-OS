// Where the PIN is typed: keys for digits, or a field for a password with letters in it.
import QtQuick

Item {
    id: pad
    property bool shown: false
    property bool letters: false
    property string typed
    property bool checking: false
    property string trouble
    property int wait: 0
    readonly property bool wide: width > height
    readonly property bool ready: shown && wait === 0
    signal entered(string text)

    // As large as there is room for, and never too small for a thumb.
    readonly property real keySize: Math.max(64 * Look.u, Math.min(76 * Look.u, (height - (wide ? 60 : 330) * Look.u) / 4))
    readonly property bool canChange: Boolean(config && config.letters)
    readonly property real gap: wide ? 8 * Look.u : 14 * Look.u
    readonly property real side: wide && !letters ? width / 2 : width     // lying down, the words are beside the keys

    property bool wasWrong: false
    onTypedChanged: if (typed) wasWrong = false
    onShownChanged: { clear(); wasWrong = false; letters = Boolean(config && config.letters); focusField() }
    onReadyChanged: focusField()

    function clear() { typed = ""; field.text = ""; field.seen = false }
    function type(text) { if (ready) typed += text }
    function rub() { typed = typed.slice(0, -1) }
    function submit() {
        const text = letters ? field.text : typed
        if (!text || !ready || checking) return
        entered(text)
        clear()
    }
    function wrong() { wasWrong = true; shake.restart() }
    function change() { letters = !letters; clear(); wasWrong = false; focusField() }
    // The on-screen keyboard comes with the focus, and goes with it.
    function focusField() { if (ready && letters) field.forceActiveFocus(); else field.focus = false }

    Column {
        id: words
        width: pad.side - 40 * Look.u
        x: (pad.side - width) / 2
        // With letters, above where the keyboard comes, and below the button for emergencies.
        y: pad.wide ? (pad.letters ? 66 * Look.u : pad.height * 0.24) : pad.letters ? pad.height * 0.16 : keys.y - height - 34 * Look.u
        spacing: 22 * Look.u
        Words {
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.Wrap
            maximumLineCount: 3
            font { pixelSize: 18 * Look.u; weight: Font.Medium }
            color: pad.wait || pad.trouble || pad.wasWrong ? Look.bad : pad.checking ? Look.dim : Look.text
            text: pad.wait ? (pad.wait === 1 ? Say.it("Too many wrong tries.\nTry again in a minute.") : Say.it("Too many wrong tries.\nTry again in %1 minutes.").arg(pad.wait))
                : pad.checking ? Say.it("Checking")
                : pad.wasWrong ? (pad.letters ? Say.it("Wrong password") : Say.it("Wrong PIN"))
                : pad.trouble ? pad.trouble
                : pad.letters ? Say.it("Enter your password") : Say.it("Enter your PIN")
            Accessible.role: Accessible.AlertMessage
            Accessible.name: text
        }
        Item {
            id: answer
            width: parent.width
            height: pad.letters ? 56 * Look.u : 16 * Look.u
            transform: Translate { id: moved }
            SequentialAnimation {
                id: shake
                NumberAnimation { target: moved; property: "x"; to: -14 * Look.u; duration: 50 }
                NumberAnimation { target: moved; property: "x"; to: 12 * Look.u; duration: 80 }
                NumberAnimation { target: moved; property: "x"; to: -8 * Look.u; duration: 80 }
                NumberAnimation { target: moved; property: "x"; to: 5 * Look.u; duration: 70 }
                NumberAnimation { target: moved; property: "x"; to: 0; duration: 60 }
            }
            Row {
                id: dots
                visible: !pad.letters
                anchors.centerIn: parent
                readonly property real size: Math.min(14 * Look.u, answer.width / Math.max(1, pad.typed.length) / 2)
                spacing: size
                Accessible.role: Accessible.StaticText
                Accessible.name: Say.it("Typed: %1").arg(pad.typed.length)
                Repeater {
                    model: pad.typed.length
                    Rectangle { width: dots.size; height: width; radius: width / 2; color: Look.text }
                }
            }
            Rectangle {
                visible: pad.letters
                anchors.fill: parent
                radius: 18 * Look.u
                color: Look.surface
                border { width: field.activeFocus ? 1.5 * Look.u : 0; color: Look.accent }
                TextInput {
                    id: field
                    property bool seen: false
                    anchors { left: parent.left; leftMargin: 18 * Look.u; right: look.left; top: parent.top; bottom: parent.bottom }
                    enabled: pad.letters && pad.ready
                    verticalAlignment: TextInput.AlignVCenter
                    clip: true
                    color: Look.text
                    selectionColor: Look.accent
                    font { family: Look.font; pixelSize: 18 * Look.u }
                    echoMode: seen ? TextInput.Normal : TextInput.Password
                    inputMethodHints: Qt.ImhSensitiveData | Qt.ImhNoPredictiveText | Qt.ImhNoAutoUppercase | (seen ? Qt.ImhNone : Qt.ImhHiddenText)
                    onTextEdited: pad.wasWrong = false
                    onAccepted: pad.submit()
                    Accessible.role: Accessible.EditableText
                    Accessible.name: Say.it("Password")
                    Accessible.passwordEdit: true
                }
                Key {
                    id: look
                    anchors { right: go.left; verticalCenter: parent.verticalCenter }
                    width: 48 * Look.u; height: width
                    plain: true
                    sign: "eye"
                    opacity: field.seen ? 1 : 0.6
                    name: Say.it("Show the password")
                    onPressed: field.seen = !field.seen
                }
                Key {
                    id: go
                    anchors { right: parent.right; rightMargin: 4 * Look.u; verticalCenter: parent.verticalCenter }
                    width: 48 * Look.u; height: width; radius: 15 * Look.u
                    strong: true
                    sign: "ok"
                    name: Say.it("OK")
                    enabled: pad.ready && !pad.checking
                    onPressed: pad.submit()
                }
            }
        }
        Key {
            visible: pad.letters
            anchors.horizontalCenter: parent.horizontalCenter
            width: 150 * Look.u; height: 48 * Look.u
            plain: true
            label: Say.it("Use digits")
            onPressed: pad.change()
        }
    }

    Grid {
        id: keys
        visible: !pad.letters
        columns: 3
        spacing: pad.gap
        columnSpacing: 22 * Look.u
        x: (pad.wide ? pad.width * 0.75 : pad.width / 2) - width / 2
        y: pad.wide ? (pad.height - height) / 2 : pad.height - height - (pad.canChange ? 136 : 88) * Look.u
        Repeater {
            model: ["1", "2", "3", "4", "5", "6", "7", "8", "9", "delete", "0", "ok"]
            Key {
                required property string modelData
                readonly property bool digit: modelData.length === 1
                width: pad.keySize; height: width
                enabled: pad.ready && (modelData !== "ok" || !pad.checking)
                label: digit ? modelData : ""
                sign: digit ? "" : modelData
                name: digit ? modelData : modelData === "ok" ? Say.it("OK") : Say.it("Delete")
                plain: modelData === "delete"
                strong: modelData === "ok"
                onPressed: digit ? pad.type(modelData) : modelData === "ok" ? pad.submit() : pad.rub()
                onHeld: if (modelData === "delete") pad.clear()
            }
        }
    }
    Key {
        // The PIN of Crumpet OS has digits only. Who has set letters=true has a password.
        visible: !pad.letters && pad.canChange
        width: 150 * Look.u; height: 48 * Look.u
        x: (pad.wide ? pad.side / 2 : pad.width / 2) - width / 2
        y: pad.wide ? pad.height * 0.66 : keys.y + keys.height + 14 * Look.u
        plain: true
        enabled: pad.ready
        label: Say.it("Use letters")
        onPressed: pad.change()
    }
    // For whoever needs help and does not know the PIN. Below the keys, or above where the keyboard comes.
    Loader {
        source: "Emergency.qml"
        x: (pad.wide && !pad.letters ? pad.side / 2 : pad.width / 2) - width / 2
        y: pad.letters ? Math.max(10 * Look.u, words.y - height - 16 * Look.u) : pad.height - height - (pad.wide ? 20 : 24) * Look.u
        enabled: pad.shown
    }
}
