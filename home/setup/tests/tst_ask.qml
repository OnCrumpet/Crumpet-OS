// "Find something" on the home screen: what is asked, what is offered, and what it opens. What a sentence means is
// tested in tests/ask.cpp.
import QtQuick
import QtTest
import "../../ui"

Item {
    id: top
    width: 1920; height: 1080
    property var did: []
    property var asked: null
    property var spoken: null
    property var offered: null
    property var found: []
    property var looked: null
    property string remote: "Phone as remote"
    QtObject {
        id: apps
        property var home: [{ id: "io.github.oncrumpet.browser", name: "Crumpet Browser" }]
        property var others: [{ id: "org.videolan.VLC", name: "VLC" }]
        property var tools: [{ id: "org.kde.konsole", name: "Konsole" }]
        function about(id) { return id === "io.github.oncrumpet.remote" ? top.remote ? { name: top.remote } : {} : { name: "Name of " + id, about: "What it is" } }
        function start(id) { top.did.push("start " + id) }
        function startWith(id, address, as) { top.did.push("start " + id + " " + address + (as ? " as " + as.name : "")) }
        function seekInMarket(words) { top.did.push("market " + words) }
    }
    QtObject {
        id: windows
        property var there: ({})
        function windowOf(id) { return there[id] || "" }
        function goTo(window) { top.did.push("go to " + window) }
    }
    QtObject { id: device; property bool showTools: false }
    QtObject { id: sound; property bool hears: false }
    QtObject {
        id: listen
        property bool weak: false
        property bool able: true
        property bool ready: false
        property bool offered: false
        property bool begun: false
        property int got: -1
        property int size: 190
        property string from: "huggingface.co"
        function get() { top.did.push("download") }
        function forget() { top.did.push("erase") }
    }
    QtObject {
        id: asker
        function answers(sentence, all, places) { top.looked = { sentence: sentence, apps: all.map(app => app.id), places: places }; return top.found }
        function likely(typed, all) { return [{ label: typed + "!", text: all.length + typed }] }
        function webHost() { return "duckduckgo.com" }
        function webAddress(words) { return "https://duckduckgo.com/?q=" + words }
        function videoAddress(words) { return "https://video/" + words }
    }
    FindSomething {
        id: ask
        places: [{ id: "sound", name: "Sound" }]
        onType: what => top.asked = what
        onSpeak: what => top.spoken = what
        onChoose: what => top.offered = what
        onPlaceWanted: name => top.did.push("settings " + name)
        onTell: title => top.did.push("said " + title)
    }

    TestCase {
        name: "FindSomething"
        function init() { did = []; asked = offered = looked = spoken = null; sound.hears = listen.ready = listen.offered = listen.begun = listen.weak = false; listen.able = true; listen.got = -1; found = []; windows.there = {}; device.showTools = false; remote = "Phone as remote" }
        function test_asks() {
            ask.begin()
            verify(asked.capital, "in the letters of one's own language")
            compare(asked.least, 1)
            compare(asked.text, "")
            compare(asked.likely("sn")[0].label, "sn!")
            verify(asked.about().includes("“Phone as remote”"))
            remote = ""
            ask.write("jaz")
            compare(asked.text, "jaz")
            verify(!asked.about().includes("“"))
        }
        // By voice only where there is a microphone and what understands it.
        function test_listens() {
            sound.hears = listen.ready = true
            ask.begin()
            compare(asked, null)
            verify(spoken.hint.includes("jazz"))
            found = [{ does: "place", id: "sound", words: "", sure: true }]
            spoken.done("open sound")
            compare(looked.sentence, "open sound")
            compare(did, ["settings sound"])
            spoken.types()
            compare(asked.text, "")
            for (const lacks of [() => sound.hears = false, () => listen.able = false]) {
                init(); sound.hears = listen.ready = true; lacks()
                ask.begin()
                compare(spoken, null)
                verify(asked)
            }
        }
        // The download is only made by who chose it, and offered once.
        function test_offersTheDownloadOnce() {
            sound.hears = true
            ask.begin()
            verify(offered.text.includes("190 MB") && offered.text.includes("huggingface.co"))
            compare(did, [])
            compare(asked, null)
            offered.choices[1].run()
            verify(asked)
            compare(did, [])
            offered = asked = null
            ask.begin()
            compare(offered, null)
            verify(asked)
            init(); sound.hears = true
            ask.begin()
            offered.choices[0].run()
            compare(did, ["download"])
            verify(asked)
            // Left without a choice, it is offered again.
            init(); sound.hears = true
            ask.begin()
            offered = null
            ask.begin()
            verify(offered)
            // Not while it comes. Cut off on the way, it goes on.
            init(); sound.hears = true; listen.got = 5
            ask.begin()
            compare(offered, null)
            verify(asked.about().includes("5%"), "it says why it cannot listen yet")
            listen.got = 100
            verify(!asked.about().includes("100"), "tried, not fetched")
            listen.got = -1
            verify(!asked.about().includes("listen"))
            listen.ready = true
            verify(asked.about().includes("can listen now"), "for who looked away from the note")
            listen.got = -1
            ask.write()
            verify(!asked.about().includes("listen"), "but not each time")
            init(); sound.hears = listen.offered = listen.begun = true
            ask.begin()
            compare(did, ["download"])
            verify(asked)
        }
        // Too slow once, it says so the next time, and nothing is fetched or erased without a choice.
        function test_tooSlowIsSaidOnce() {
            for (const [choice, does] of [["Try again", ["download"]], ["Type it", []], ["Erase", ["erase"]]]) {
                init(); sound.hears = listen.weak = true
                ask.begin()
                verify(offered.title.includes("too slow"))
                compare(did, [])
                offered.choices.find(one => one.label.startsWith(choice)).run()
                compare(did, does)
                verify(asked)
                offered = null
                ask.begin()
                compare(offered, null)
            }
        }
        function test_looksAmongWhatIsShown() {
            ask.asked("VLC")
            compare(looked.apps, ["io.github.oncrumpet.browser", "org.videolan.VLC"])
            compare(looked.places.length, 1)
            device.showTools = true
            ask.asked("VLC")
            verify(looked.apps.includes("org.kde.konsole"))
        }
        // Nothing leaves the device before somebody chose where to look.
        function test_nothingGoesOutByItself() {
            found = [{ does: "video", id: "", words: "a cooking show", sure: false }, { does: "web", id: "", words: "a cooking show", sure: false }]
            ask.asked("find me a cooking show") // the title has the words that would go out
            compare(did, [])
            compare(offered.title, "“a cooking show”")
            verify(offered.text)
            compare(offered.choices.length, 3)
            verify(offered.choices[0].about.includes("YouTube"))
            verify(offered.choices[1].about.includes("duckduckgo.com"))
            offered.choices[1].run()
            compare(did, ["start io.github.oncrumpet.browser https://duckduckgo.com/?q=a cooking show as duckduckgo.com"])
            offered.choices[2].run()
            compare(asked.text, "find me a cooking show")
        }
        // "Search love island" is offered with and without "search": whoever chooses sees which words go out.
        function test_otherWordsThanInTheTitleAreShown() {
            found = [{ does: "video", id: "", words: "love island", sure: false }, { does: "web", id: "", words: "search love island", sure: false },
                     { does: "video", id: "", words: "search love island", sure: false }]
            ask.asked("search love island")
            compare(offered.title, "“love island”")
            verify(!offered.choices[0].about.includes("“"))
            verify(offered.choices[1].about.includes("“search love island”"))
            verify(offered.choices[1].about.includes("duckduckgo.com"))
            verify(offered.choices[2].about.includes("“search love island”"))
        }
        // "Play Hello on YouTube": the song, or only YouTube.
        function test_youTubeWithOrWithoutWords() {
            found = [{ does: "video", id: "", words: "", sure: false }, { does: "video", id: "", words: "Hello", sure: false }]
            ask.asked("play Hello on YouTube")
            compare(offered.title, "“Hello”")
            compare(offered.choices[0].label, "Open YouTube")
            verify(!offered.choices[0].about)
            verify(offered.choices[1].about.includes("YouTube"))
        }
        function test_saysNothingOfSendingWhereNothingIsSent() {
            found = [{ does: "place", id: "sound", words: "", sure: false }]
            ask.asked("sound")
            compare(offered.text, "")
            compare(offered.choices[0].label, "Sound")
            offered.choices[0].run()
            compare(did, ["settings sound"])
        }
        function test_doesWhatIsClear_data() {
            const browser = "io.github.oncrumpet.browser", radio = "io.github.oncrumpet.radio", market = "io.github.oncrumpet.market"
            return [
                { tag: "app", does: "app", id: "org.videolan.VLC", did: ["start org.videolan.VLC"] },
                { tag: "open app", does: "app", id: "org.videolan.VLC", there: "org.videolan.VLC", did: ["go to 7"] },
                { tag: "radio", does: "radio", id: "jazz", did: ["start " + radio + " radio://jazz"] },
                { tag: "open radio", does: "radio", id: "jazz", there: radio, did: ["start " + radio + " radio://jazz", "go to 7"] },
                { tag: "market", does: "market", words: "chess", did: ["market chess"] },
                { tag: "open market", does: "market", words: "chess", there: market, did: ["market chess", "go to 7"] },
                { tag: "video", does: "video", words: "jazz", there: browser, did: ["start " + browser + " https://video/jazz as YouTube"] },
                { tag: "site", does: "site", words: "https://cbc.ca", did: ["start " + browser + " https://cbc.ca as cbc.ca"] },
                { tag: "place", does: "place", id: "sound", did: ["settings sound"] },
            ]
        }
        function test_doesWhatIsClear(data) {
            if (data.there) windows.there = { [data.there]: "7" }
            found = [{ does: data.does, id: data.id || "", words: data.words || "", sure: true }]
            ask.asked("something")
            compare(offered, null)
            compare(did, data.did)
        }
        function test_nothing() {
            ask.asked(" ?! ")
            compare(offered, null)
            compare(did.length, 1)
            verify(did[0].includes("“?!”"))
        }
    }
}
