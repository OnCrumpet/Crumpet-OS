// After the start, and whenever the remote changes hands: who is there? Children press their
// picture, grown-ups enter the PIN.
import QtQuick

FocusScope {
    id: page
    signal grown
    signal power
    signal chosen                      // it is written down who has it now
    signal trouble(string why)
    readonly property var spokenTitle: [qsTr("Who is watching?"), closes.text]
    property bool choosing: false      // the service was asked, and has not answered
    function choose(who) { choosing = true; family.ask({ do: "be", who: who }, why => { choosing = false; if (why) trouble(why); else chosen() }) }
    property string before: ""         // who had it last
    readonly property var children: family.children
    // Small enough that everyone fits, in two rows if there are many.
    readonly property int most: children.length + 1 > 6 ? Math.ceil((children.length + 1) / 2) : children.length + 1
    readonly property real size: Math.min(260 * Look.u, (width - 2 * Look.side) / most / 1.36, (height - 420 * Look.u) / (children.length + 1 > 6 ? 2 : 1) - 90 * Look.u)
    readonly property var all: [
        ...children.map(child => ({ sign: "face-" + child.picture, label: child.name, colours: true, run: () => page.choose(child.id) })),
        { sign: "lock", label: qsTr("Grown-ups"), run: () => page.grown() }
    ]
    function toStart() { bottom.at = 0; top.at = 0; top.forceActiveFocus() }

    Words {
        anchors { horizontalCenter: parent.horizontalCenter; top: parent.top; topMargin: 130 * Look.u }
        text: qsTr("Who is watching?")
        id: question
        font { pixelSize: 68 * Look.u; weight: Font.Bold; letterSpacing: -1 * Look.u }
    }
    Words {
        id: closes
        readonly property var child: page.children.find(c => c.id === page.before)
        anchors.horizontalCenter: parent.horizontalCenter
        // Beside the button: with large letters or many children there is no room under the question.
        y: page.height - 70 * Look.u - height / 2
        width: Math.min(implicitWidth, page.width - 2 * Look.side - 400 * Look.u)
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.Wrap
        maximumLineCount: 3
        lineHeight: 0.9
        text: !windows.open.length ? "" : page.before === "grown" ? qsTr("What is open now closes when a child goes on.")
            : child && page.children.length > 1 ? qsTr("What %1 had open closes when another child goes on.").arg(child.name) + " " + qsTr("What was saved in it stays.") : ""
        color: Look.dim
        font.pixelSize: 30 * Look.u
    }
    Words { anchors { left: parent.left; leftMargin: Look.side } y: 48 * Look.u; text: device.time; font { pixelSize: 44 * Look.u; weight: Font.DemiBold } }
    Column {
        anchors { centerIn: parent; verticalCenterOffset: 40 * Look.u }
        spacing: 50 * Look.u
        ButtonRow {
            id: top
            focus: true
            anchors.horizontalCenter: parent.horizontalCenter
            size: page.size
            list: page.all.slice(0, page.most)
            Keys.onDownPressed: (bottom.visible ? bottom : off).forceActiveFocus()
        }
        ButtonRow {
            id: bottom
            anchors.horizontalCenter: parent.horizontalCenter
            size: page.size
            list: page.all.slice(page.most)
            visible: list.length > 0
            onUp: top.forceActiveFocus()
            Keys.onDownPressed: off.forceActiveFocus()
        }
    }
    BigButton {
        id: off
        anchors { right: parent.right; rightMargin: Look.side; bottom: parent.bottom; bottomMargin: 40 * Look.u }
        size: 84 * Look.u
        room: 110 * Look.u
        sign: "power"
        label: qsTr("Power")
        onPressed: page.power()
        Keys.onUpPressed: leave()
        function leave() { (bottom.visible ? bottom : top).forceActiveFocus() }
        Keys.onLeftPressed: if (!place.rightToLeft) leave()
        Keys.onRightPressed: if (place.rightToLeft) leave()
    }
}
