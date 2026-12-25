// Two pages: the topics with their questions, as in the settings, and one answer. Back leads from
// the answer to the questions, and from there out of the app.
import QtQuick
import "../ui"

Window {
    id: window
    title: qsTr("Help")
    visible: true
    visibility: Window.FullScreen
    color: Look.ground
    width: 1920
    height: 1080
    Binding { target: Look; property: "lines"; value: Math.min(window.height, window.width * 9 / 16) }
    property var answer: null

    function show(which) { answer = which; Qt.callLater(which ? page.arrive : questions.forceActiveFocus) }

    Reader { window: window.active ? window : null }
    Connections {
        target: help
        // A child may have the remote by now, for whom this one is not.
        function onChanged() { if (window.answer && !help.grown && !window.answer.child) window.show(null) }
        function onCouldNotOpen() { page.trouble = qsTr("That cannot be opened from here at the moment.") }
    }

    FocusScope {
        id: pages
        anchors.fill: parent
        visible: !window.answer
        enabled: visible
        focus: true
        LayoutMirroring.enabled: device.rightToLeft
        LayoutMirroring.childrenInherit: true
        property int at: 0
        readonly property var topic: help.topics[Math.min(at, help.topics.length - 1)] || { name: "", answers: [] }
        readonly property string spokenTitle: qsTr("Help")

        Words { anchors { left: parent.left; leftMargin: Look.side } y: 76 * Look.u; text: qsTr("Help"); font { pixelSize: 56 * Look.u; weight: Font.Bold; letterSpacing: -1 * Look.u } }
        Lines {
            id: topics
            anchors { left: parent.left; leftMargin: Look.side }
            y: 196 * Look.u
            width: Math.min(480 * Look.u, (parent.width - 2 * Look.side) * 0.38)
            height: parent.height - y - 60 * Look.u
            focus: true
            list: help.topics.map(topic => ({ label: topic.name, sign: topic.sign }))
            onCurrentIndexChanged: if (activeFocus && currentIndex >= 0) { pages.at = currentIndex; questions.toFirst() }
            onListChanged: pages.at = currentIndex
            onBack: Qt.quit()
            Keys.onRightPressed: if (!device.rightToLeft) questions.enter()
            Keys.onLeftPressed: if (device.rightToLeft) questions.enter()
            Keys.onReturnPressed: questions.enter()
            Keys.onEnterPressed: questions.enter()
            Keys.onSelectPressed: questions.enter()
            Keys.onSpacePressed: questions.enter()
            // The topic one is in stays marked while the remote is on the right.
            Rectangle {
                visible: !topics.activeFocus && topics.currentItem !== null
                parent: topics.contentItem
                y: topics.currentItem ? topics.currentItem.y + 14 * Look.u : 0
                width: 5 * Look.u
                height: topics.currentItem ? topics.currentItem.height - 28 * Look.u : 0
                radius: width / 2
                color: Look.accent
            }
        }
        Lines {
            id: questions
            readonly property string spokenTitle: pages.topic.name
            anchors { left: topics.right; leftMargin: 56 * Look.u; right: parent.right; rightMargin: Look.side; top: topics.top; bottom: topics.bottom }
            list: [...parent.topic.answers.map(answer => ({ kind: "go", label: answer.ask, run: () => window.show(answer) })),
                ...(help.elsewhere ? [{ kind: "says", sign: "info", label: qsTr("These answers are about Crumpet's own home screen"), about: qsTr("You are using another one, where some things are different.") }] : [])]
            function enter() { if (list.some(stops)) { toFirst(); forceActiveFocus() } }
            onBack: topics.forceActiveFocus()
            Keys.onLeftPressed: event => { if (device.rightToLeft) event.accepted = false; else back() }
            Keys.onRightPressed: event => { if (device.rightToLeft) back(); else event.accepted = false }
        }
    }

    AnswerPage {
        id: page
        anchors.fill: parent
        answer: window.answer
        visible: !!window.answer
        enabled: visible
        LayoutMirroring.enabled: device.rightToLeft
        LayoutMirroring.childrenInherit: true
        onLeave: window.show(null)
    }
}
