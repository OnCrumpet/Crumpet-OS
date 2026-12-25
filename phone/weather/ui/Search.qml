// Choosing a town. The list is on the device, so nothing that is typed here is sent anywhere.
import QtQuick
import "../ui"
import "../phone" as Phone

Item {
    id: page
    signal done(int index)
    property bool shown: false
    property string typed              // what `towns` was looked for with
    property var towns: []
    visible: shown
    function open() { field.text = ""; look(); shown = true; field.forceActiveFocus() }
    function leave() { shown = false; field.focus = false; Qt.inputMethod.hide() }
    function look() { soon.stop(); typed = field.text.trim(); towns = typed ? weather.find(typed) : weather.largest(""); lines.positionViewAtBeginning() }
    function take(town) { leave(); done(weather.add(town.spot)) }
    // Not at each letter: the list of towns is long.
    Timer { id: soon; interval: 250; onTriggered: page.look() }

    Round { id: back; anchors { left: parent.left; leftMargin: 12 * Look.u } y: 16 * Look.u; sign: place.rightToLeft ? "right" : "left"; label: qsTr("Back"); onPressed: page.leave() }
    Rectangle {
        id: box
        anchors { left: back.right; leftMargin: 8 * Look.u; right: parent.right; rightMargin: 16 * Look.u; verticalCenter: back.verticalCenter }
        height: 48 * Look.u
        radius: height / 2
        color: Look.surface
        border { width: 1; color: field.activeFocus ? Look.accent : Look.line }
        TextInput {
            id: field
            anchors { fill: parent; leftMargin: 20 * Look.u; rightMargin: 20 * Look.u }
            verticalAlignment: TextInput.AlignVCenter
            clip: true
            color: Look.text
            font { family: Look.font; pixelSize: 17 * Look.u }
            inputMethodHints: Qt.ImhNoPredictiveText
            onTextChanged: if (page.shown) soon.restart()
            onAccepted: { page.look(); Qt.inputMethod.hide() }
            Accessible.role: Accessible.EditableText
            Accessible.name: qsTr("Which town?")
            Words { anchors.fill: parent; verticalAlignment: Text.AlignVCenter; visible: !field.text && !field.preeditText; text: qsTr("Which town?"); color: Look.dim; font.pixelSize: 17 * Look.u }
        }
    }
    Phone.Choices {
        id: lines
        anchors { top: box.bottom; topMargin: 16 * Look.u; bottom: parent.bottom; horizontalCenter: parent.horizontalCenter }
        width: Math.min(parent.width - 32 * Look.u, 560 * Look.u)
        onMovementStarted: Qt.inputMethod.hide()
        list: [
            ...(page.typed ? [] : [{ kind: "head", label: qsTr("Large towns in your country") }]),
            ...page.towns.map(town => ({ label: town.name, about: town.about, run: () => page.take(town) })),
            ...(page.typed && !page.towns.length ? [{ kind: "says", label: qsTr("No town called “%1” was found").arg(page.typed), about: qsTr("Very small places are not in the list. The nearest town has almost the same weather.") }] : [])
        ]
    }
}
