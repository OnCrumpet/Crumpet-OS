// What the kinds of radio are called on the screen.
import QtQuick

QtObject {
    readonly property var names: ({
        news: qsTr("News and talk"), pop: qsTr("Pop and hits"), oldies: qsTr("Oldies"), rock: qsTr("Rock"), jazz: qsTr("Jazz and blues"),
        classical: qsTr("Classical"), country: qsTr("Country and folk"), dance: qsTr("Dance"), calm: qsTr("Calm"), christmas: qsTr("Christmas")
    })
    /// "Berlin · Jazz and blues"
    function about(item) { return [item.about, ...(item.kinds || []).slice(0, 2).map(kind => names[kind])].filter(one => one).join(" · ") }
}
