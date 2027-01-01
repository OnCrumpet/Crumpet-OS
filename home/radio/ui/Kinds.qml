// What the kinds of radio and of podcasts are called on the screen.
import QtQuick

QtObject {
    readonly property var names: ({
        news: qsTr("News and talk"), pop: qsTr("Pop and hits"), oldies: qsTr("Oldies"), rock: qsTr("Rock"), jazz: qsTr("Jazz and blues"),
        classical: qsTr("Classical"), country: qsTr("Country and folk"), dance: qsTr("Dance"), calm: qsTr("Calm"), christmas: qsTr("Christmas")
    })
    /// By the letters of the list (podcasts.kinds).
    readonly property var shows: ({
        n: qsTr("The news"), c: qsTr("Comedy"), t: qsTr("True crime"), s: qsTr("Society"), h: qsTr("History"), i: qsTr("Science"), w: qsTr("Technology"), b: qsTr("Business"),
        l: qsTr("Health"), e: qsTr("Education"), a: qsTr("Arts"), f: qsTr("Stories"), p: qsTr("Sports"), m: qsTr("Music"), v: qsTr("Movies and TV"), g: qsTr("Hobbies and games"),
        k: qsTr("Children"), r: qsTr("Religion"), o: qsTr("Government")
    })
    /// "Berlin · Jazz and blues"
    function about(item) { return [item.about, ...(item.kinds || []).slice(0, 2).map(kind => names[kind])].filter(one => one).join(" · ") }
}
