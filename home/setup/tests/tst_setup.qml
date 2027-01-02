// The whole setup, with stand-ins for what only a real device has. That each part is wired to the
// keys shows only here.
import QtQuick
import QtTest
import ".."

Item {
    id: top
    width: 1280; height: 720
    Bluetooth { id: bluetooth }
    QtObject {
        id: setup
        property var languages: ["en", "de"].map(id => ({ id: id, name: id, title: id, help: "Pair it", offer: "Offer", how: "How" }))
        property string language: "en"
        property string country: ""
        property string zone: ""
        property string keyboard: "us"
        property bool rightToLeft: false
        property string edition: "tv"
        property bool languageKnown: false
        property bool finished: false
        signal changed
        signal isProtected
        signal recoveryKey(string key)
        signal couldNot(string why)
        signal couldNotProtect(string why)
        function setLanguage(id) { language = id }
        // Twelve under each letter, more than there is room for.
        function many(names) { return [].concat(...names.map(name => Array.from({ length: 12 }, (_, i) => ({ id: name + i, name: i ? name + i : name, letter: name[0] })))) }
        property int spokenIn: 1
        property int largest: 5
        function countries(all) { return all ? many(["Canada", "Denmark"]) : spokenIn > 1 ? many(["Canada"]).map((one, i) => Object.assign(one, { large: i < largest })) : [{ id: "CA", name: "Canada" }] }
        function setCountry(id) { country = id }
        function zones() { return [{ id: "America/Toronto", name: "Toronto", time: "7:10" }] }
        function setZone(id) { zone = id }
        function keyboards(all) { return all ? many(["English", "French"]) : [{ id: "us", name: "English" }] }
        function setKeyboard(id) { keyboard = id }
        property bool protects: false
        property var answers: []
        function canProtect(page) { return protects }
        function protect(page, mode, pin) { answers = [...answers, page + " " + mode + pin] }
        property string next: ""
        function finish(what) { finished = true; next = what }
    }
    QtObject {
        id: network
        property string kind: "cable"
        property string name: ""
        property bool hasWifi: false
        property bool wifiOn: false
        property var networks: []
        property string joining: ""
        signal changed
        signal couldNotJoin(string name, string why, bool wrongPassword)
        function look() {}
    }
    QtObject { id: casting; property bool able: true; property bool on: false; property bool keeps: true; property var asked: []; function choose(yes) { asked = [...asked, yes]; if (keeps) on = yes; return keeps } }
    QtObject { id: things; property var plugged: []; property bool keyboard: false; property bool tvRemote: false }
    QtObject { id: pads; property var buttons: ({}); signal homeButton(bool down); signal homeButtonGone }
    QtObject {
        id: speakers
        property var outputs: []
        property string asked: ""
        signal moved(string output)
        function has(...names) { outputs = names.map((name, at) => ({ id: name, name: name, used: at === 0 })) }
        function use(id) { asked = id }
        // As the sound server says it, some time after it was asked.
        function done() { outputs = outputs.map(one => Object.assign({}, one, { used: one.id === asked })); moved("server's " + asked) }
    }
    QtObject {
        id: trialSound
        property var played: []
        property int stopped: 0
        function play(output) { played = [...played, output] }
        function stop() { stopped++ }
    }
    QtObject {
        id: aloud
        property bool on: false
        property bool able: true
        property bool offered: false
        property var heard: []
        signal said
        function speaks(language) { return true }
        function say(text, language) { heard = [...heard, language + ": " + text] }
        function hush() {}
    }
    Component { id: whole; Setup { visibility: Window.Windowed; width: 1280; height: 720 } }

    TestCase {
        name: "Setup"
        when: windowShown
        property var window
        property var remote
        property var practice
        function find(name) { return Array.from(window.data).find(one => String(one).startsWith(name)) }
        function init() {
            bluetooth.reset()
            setup.language = "en"
            setup.edition = "tv"
            device.size = 1
            device.ownHome = true
            setup.finished = setup.protects = false
            setup.answers = []
            casting.able = casting.keeps = true; casting.on = false; casting.asked = []
            network.kind = "cable"
            speakers.outputs = []; speakers.asked = ""
            trialSound.played = []; trialSound.stopped = 0
            aloud.on = aloud.offered = false; aloud.able = true; aloud.heard = []
            window = createTemporaryObject(whole, top)
            remote = find("FirstRemote")
            practice = find("Practice")
            verify(remote && practice)
            // Keys go to whichever window is active.
            tryVerify(() => window.active && window.activeFocusItem)
        }
        function within(item, fits) { return Array.from(item.children).map(one => fits(one) ? one : within(one, fits)).find(one => one) }
        function lines() { return within(window.contentItem, one => one.lettered) }
        function words() { return within(window.contentItem, one => one.objectName === "words") }
        function button() { return within(window.contentItem, one => one.objectName === "back") }
        function send(key) { keyClick(key); wait(1) }
        function test_theHelpIsShownUntilTheFirstKey() {
            remote.wait.interval = 10
            tryCompare(window, "about", "Pair it")
            things.plugged = [{ kind: "mouse", name: "" }]
            verify(window.about !== "Pair it")
            things.plugged = []
            compare(window.about, "Pair it")
            send(Qt.Key_Down)
            verify(remote.touched && window.about !== "Pair it")
        }
        function test_theInstallerAskedForTheLanguage() {
            setup.languageKnown = true
            window = createTemporaryObject(whole, top)
            setup.languageKnown = false
            verify(window.page !== "language")
            // Whoever reads another one still gets there.
            window.back()
            compare(window.page, "language")
        }
        function test_threeTimesBackReadsAloud() {
            for (let at = 0; at < 3; at++) send(Qt.Key_Escape)
            verify(aloud.on)
            compare(window.page, "language")
            tryVerify(() => aloud.heard.length === 1)
            verify(aloud.heard[0].startsWith("en: en.\nHow"))
            send(Qt.Key_Down)
            tryVerify(() => aloud.heard.length === 2)
            verify(aloud.heard[1].startsWith("de: de"))
            // The same on the next page.
            window.open("country")
            tryVerify(() => aloud.heard.length === 3)
            aloud.able = false
            window.open("zone")
            tryVerify(() => aloud.heard.length === 4)
            window.open("language")
            tryVerify(() => aloud.heard.length === 5)
            // A language without a voice: it still can be left, and switched off.
            send(Qt.Key_Down)
            tryVerify(() => aloud.heard.length === 6)
            for (let at = 0; at < 3; at++) send(Qt.Key_Escape)
            verify(!aloud.on)
        }
        function test_anotherCountryIsNotBehindThirty() {
            const at = () => window.linesNow().findIndex(one => one.label === "Another country")
            window.open("country")
            compare(at(), 1)
            setup.spokenIn = 12
            window.open("country")
            compare(at(), 5)
            compare(window.linesNow().length, 13)
            // In Arabic none is put first, and in the middle of the alphabet nobody would look for it.
            setup.largest = 0
            compare(at(), 12)
            setup.largest = 5
            setup.spokenIn = 1
        }
        function test_aPageStaysUnderWhoIsOnIt() {
            window.open("looks")
            // Switching the voice off takes back the home screen that this page is for.
            device.ownHome = false
            verify(window.pages.includes("looks"))
            window.go(1)
            verify(window.page !== "looks" && window.page !== "language")
            device.ownHome = true
        }
        function test_itOffersToReadAfterAWhile() {
            const offer = find("Offer")
            verify(offer.wait.running && offer.wait.interval === 20000)
            offer.wait.interval = 10
            tryCompare(aloud, "heard", ["en: Offer"])
            // The press that silences it is not lost.
            send(Qt.Key_Down)
            verify(aloud.offered && !offer.talking)
            send(Qt.Key_Return)
            compare(setup.language, "de")
            verify(window.page !== "language")
        }
        function test_whoCannotSeeGetsBackToTheVoice() {
            const offer = find("Offer")
            offer.wait.interval = 10
            tryCompare(aloud, "heard", ["en: Offer"])
            send(Qt.Key_Return)
            verify(window.page !== "language" && !offer.talking)
            // As it said. The first one leads to the page before.
            for (let at = 0; at < 3; at++) send(Qt.Key_Escape)
            compare(window.page, "language")
            verify(aloud.on)
        }
        function test_goingBackFarIsNoCallForTheVoice() {
            window.open("keyboard")
            for (let at = 0; at < 12 && window.page !== "language"; at++) send(Qt.Key_Escape)
            compare(window.page, "language")
            send(Qt.Key_Escape)
            verify(!aloud.on)
        }
        function test_phonesFindItOnlyAfterAYes() {
            const at = () => lines().list[lines().currentIndex].label
            window.open("phones")
            // Whoever only presses OK leaves it as it was.
            verify(at().startsWith("Only while"))
            hears()
            send(Qt.Key_Return)
            compare(casting.asked, [false])
            compare(window.page, "watch")
            window.open("phones")
            hears()
            send(Qt.Key_Up)
            send(Qt.Key_Return)
            compare(casting.asked, [false, true])
            compare(window.page, "watch")
            // Who comes back finds what they chose.
            window.open("phones")
            compare(at(), "Yes, always")
            // It stays until it is kept.
            casting.on = casting.keeps = false
            window.open("phones")
            hears()
            send(Qt.Key_Up)
            send(Qt.Key_Return)
            compare(window.page, "phones")
            verify(window.trouble !== "" && window.deaf)
        }
        function test_whoeverCastsNowAndThenIsToldHow() {
            const told = () => window.linesNow().some(line => line.label === "To cast from a phone")
            window.open("ready")
            verify(told())
            casting.on = true
            verify(!told())
            // It was never asked.
            casting.on = false
            network.kind = "none"
            verify(!told())
            network.kind = "cable"
            casting.able = false
            verify(!told())
        }
        function test_phonesAreAskedAboutWhereTheyCanFindIt() {
            const next = from => { window.open(from); window.go(1); return window.page }
            compare(next("keyboard"), "phones")
            network.kind = "wifi"
            compare(next("network"), "phones")
            network.kind = "none"
            compare(next("network"), "watch")
            network.kind = "cable"
            casting.able = false
            verify(!window.pages.includes("phones"))
            compare(next("keyboard"), "watch")
            casting.able = true
            setup.edition = "desk"
            verify(!window.pages.includes("phones"))
            setup.edition = "tv"
            // The app is there with Bigscreen too.
            device.ownHome = false
            verify(window.pages.includes("phones"))
        }
        function test_itAsksWhatOneLikesToWatch() {
            const before = setup.country
            setup.country = "CA"
            window.open("watch")
            const names = () => window.linesNow().filter(line => line.kind === "switch").map(line => line.label)
            compare(names(), ["News on TV", "YouTube", "TV: films and series", "Listen", "News on the radio", "Games"])
            compare(lines().list[lines().currentIndex].label, "Continue")
            // In a language they can follow.
            setup.language = "zh"
            compare(names(), ["News on TV", "电视剧", "戏曲", "YouTube", "TV: films and series", "Listen", "News on the radio", "Games"])
            setup.country = "CN"
            compare(names(), ["News on TV", "电视剧", "戏曲", "Listen", "News on the radio", "Games"])
            setup.country = "US"
            verify(names().includes("Game shows, soaps"))
            setup.country = "CA"
            setup.language = "en"
            // As with a remote: on, off again, and one that stays.
            const on = () => window.linesNow().filter(line => line.value).map(line => line.label)
            tryVerify(() => !lines().deaf)
            send(Qt.Key_Down); send(Qt.Key_Return)
            compare(device.liked, ["tvnews"])
            compare(on(), ["News on TV"])
            send(Qt.Key_Return)
            compare(device.liked, [])
            send(Qt.Key_Down); send(Qt.Key_Return)
            compare(device.liked, ["youtube"])
            compare(lines().list[lines().currentIndex].label, "YouTube")
            device.liked = []
            setup.country = "CN"
            compare(names(), ["News on TV", "Listen", "News on the radio", "Games"])
            // One line, two games, and both go again.
            device.liked = []
            const games = () => window.linesNow().find(line => line.label === "Games")
            games().run()
            compare(device.liked, ["com.valvesoftware.Steam", "net.supertuxkart.SuperTuxKart"])
            verify(games().value)
            games().run()
            compare(device.liked, [])
            // One was taken off the home screen since.
            device.liked = ["net.supertuxkart.SuperTuxKart"]
            verify(games().value)
            games().run()
            compare(device.liked, [])
            setup.country = "CA"
            verify(!names().includes("Game shows, soaps"))
            setup.country = before
            // Bigscreen has no such row.
            device.ownHome = false
            window.open("language")
            verify(!window.pages.includes("watch"))
            device.ownHome = true
        }
        function test_aKeyLeadsToItsCountry() {
            window.open("country")
            window.all = true
            window.turn()
            tryCompare(lines(), "contentY", lines().originY)
            compare(lines().currentIndex, 1)
            send(Qt.Key_D)
            // With the letter over it.
            const above = lines().itemAtIndex(lines().currentIndex - 1)
            compare(above.modelData.label, "D")
            verify(above.y >= lines().contentY && lines().currentItem.y + lines().currentItem.height <= lines().contentY + lines().height)
            compare(lines().list[lines().currentIndex].label, "Denmark")
            verify(window.about.includes("next letter"))
            setup.edition = "phone"
            verify(!window.about.includes("next letter"))
        }
        function test_theKeyboardsHaveLettersToo() {
            window.open("keyboard")
            window.all = true
            window.turn()
            send(Qt.Key_Right)
            compare(lines().list[lines().currentIndex].label, "French")
        }
        function test_goingBackLeavesTheVoiceAsItIs() {
            // Closing the long list is one of the three.
            window.open(window.pages[1])
            window.all = true
            for (let at = 0; at < 3; at++) send(Qt.Key_Escape)
            verify(!aloud.on)
            find("Offer").backs = 0
            aloud.on = true
            window.open(window.pages[1])
            for (let at = 0; at < 3; at++) send(Qt.Key_Escape)
            verify(aloud.on)
        }
        function test_largeLettersStayOffTheButton() {
            device.size = 1.6
            window.open("protection")
            window.trouble = "Something went wrong here, and this says at some length what it was."
            wait(1)
            verify(words().y + words().height < button().y)
        }
        function label(text) { return within(lines(), one => one.text === text && one.font) }
        function test_theSizeCanBeReadBeforeItIsChosen() {
            const first = words().children[1].font.pixelSize
            window.open("looks")
            tryVerify(() => label("Largest"))
            // The page for the languages is larger than what comes after it.
            fuzzyCompare(first / words().children[1].font.pixelSize, 1.3, 0.05)
            const normal = label("Normal").font.pixelSize
            fuzzyCompare(label("Largest").font.pixelSize / normal, 1.6, 0.05)
            // And as large as they say also after one was chosen.
            const size = () => words().children[1].font.pixelSize, plain = size()
            device.size = 1.6
            tryVerify(() => label("Largest"))
            fuzzyCompare(label("Largest").font.pixelSize / normal, 1.6, 0.05)
            // The heading grows less, or in some languages it needs the room of the button "Back".
            verify(size() > plain && size() < plain * 1.4)
            // The first page is neither larger still nor smaller than was chosen.
            window.open("language")
            verify(size() > plain * 1.2 && size() < plain * 1.4)
        }
        // Someone who reads only 中文 does not look for it below the edge.
        function test_everyLanguageIsInView() {
            const two = setup.languages
            setup.languages = ["Deutsch", "English", "Español", "Français", "Italiano", "Português", "Русский", "العربية", "हिन्दी", "日本語", "한국어", "中文"]
                .map(name => Object.assign({}, two[0], { id: name, name: name }))
            window.open("language")
            tryCompare(lines(), "count", 12)
            tryVerify(() => lines().contentHeight <= lines().height + 1)
            verify(lines().itemAtIndex(8).height >= label("हिन्दी").height)
            hears()
            compare(lines().currentIndex, 0)
            send(Qt.Key_Up)
            compare(lines().currentIndex, 11)
            send(Qt.Key_Down)
            compare(lines().currentIndex, 0)
            // Whoever holds the key comes to rest at the end.
            verify(!lines().step(-1, true))
            compare(lines().currentIndex, 0)
            // Also for someone who comes back with the largest letters.
            device.size = 1.6
            tryVerify(() => lines().contentHeight <= lines().height + 1)
            device.size = 1
            // A finger would touch the line beside it.
            setup.edition = "phone"
            tryVerify(() => lines().itemAtIndex(0).height > label("Deutsch").height * 2)
            setup.edition = "tv"
            // Other lists end where they end.
            window.open("looks")
            hears()
            send(Qt.Key_Up)
            compare(lines().currentIndex, 0)
            setup.languages = two
        }
        function test_whoChoseAtTheEndGoesOnFromThere() {
            window.open("looks")
            hears()
            for (let at = 0; at < 20; at++) send(Qt.Key_Down)
            send(Qt.Key_Return)
            verify(window.page !== "looks")
        }
        function test_aParentReadsOfTheChildren() {
            setup.protects = true
            window.open("protection")
            const told = () => lines().list.some(line => line.kind === "says" && line.label.includes("Children"))
            verify(told())
            // It changes nothing of what is chosen.
            hears()
            send(Qt.Key_Down)
            send(Qt.Key_Return)
            compare(setup.answers, ["protection open"])
            setup.edition = "phone"
            verify(!told())
            setup.edition = "tv"
            // Bigscreen has no home screens for children.
            device.ownHome = false
            verify(!told())
        }
        function test_theLastPageNamesTheButtonsInHand() {
            window.open("ready")
            const said = () => lines().list.map(line => line.label)
            verify(said().includes("Press Home") && said().includes("Hold OK on an app"))
            verify(window.about.includes("press OK to start"))
            pads.buttons = { ok: "A", back: "B", more: "☰", home: false }
            verify(said().includes("Press the middle button") && said().includes("Hold the middle button") && said().includes("Press ☰ on an app"))
            verify(window.about.includes("press A to start"))
            // Nintendo's has a button with a house on it.
            pads.buttons = { ok: "A", back: "B", more: "+", home: true }
            verify(said().includes("Press Home") && said().includes("Hold Home") && said().includes("Press + on an app"))
            pads.buttons = ({})
            verify(said().includes("Hold OK on an app"))
        }
        function test_aParentCanGoOnWithTheChildren() {
            window.open("ready")
            hears()
            send(Qt.Key_Down)
            send(Qt.Key_Return)
            verify(setup.finished)
            compare(setup.next, "children")
            window.open("ready")
            hears()
            send(Qt.Key_Return)
            compare(setup.next, "")
            // Bigscreen has no such settings.
            device.ownHome = false
            verify(!lines().list.some(line => line.sign === "people"))
        }
        function test_onlyWhereARemoteCanBePaired() {
            verify(remote.on)
            setup.edition = "desk"
            verify(!remote.on)
            setup.edition = "tv"
            bluetooth.able = false
            verify(!remote.on)
        }
        // How long the page waits is not what is tested, so it is long or nothing.
        function hears() { window.unread = 0; tryVerify(() => !window.deaf); window.unread = 60000 }
        // OK twice where one would do: nobody has seen the page that the second one meets.
        function test_twoQuickPressesAnswerOnePage() {
            compare(window.unread, 500)
            window.unread = 60000
            setup.protects = true
            network.kind = "none"
            window.open("network")
            hears()
            send(Qt.Key_Return)
            compare(window.page, "watch")
            send(Qt.Key_Return)
            compare(window.page, "watch")
            hears()
            send(Qt.Key_Return)
            compare(window.page, "protection")
            send(Qt.Key_Return)
            compare(setup.answers, [])
            // While the answer is being saved, another press would be a second one.
            hears()
            send(Qt.Key_Return)
            send(Qt.Key_Return)
            compare(setup.answers, ["protection open"])
            setup.isProtected()
            compare(window.page, "ready")
            send(Qt.Key_Return)
            verify(!setup.finished)
            hears()
            send(Qt.Key_Return)
            verify(setup.finished)
        }
        function test_nobodyAnswersAQuestionThatJustCame() {
            window.open("devices")
            hears()
            bluetooth.asks("same", "A phone", "123456")
            verify(window.question)
            send(Qt.Key_Return)
            verify(window.question)
            hears()
            send(Qt.Key_Return)
            compare(bluetooth.answers, ["yes"])
            verify(!window.question)
            // Nor goes on, with the one that is connecting.
            send(Qt.Key_Return)
            compare(window.page, "devices")
        }
        function test_aQuestionThatIsTakenBack() {
            window.open("devices")
            bluetooth.asks("same", "A phone", "123456")
            hears()
            bluetooth.asks("", "", "")
            verify(!window.question)
            // The press was for the question.
            send(Qt.Key_Return)
            compare(window.page, "devices")
        }
        function test_theLongListIsReadFirst() {
            window.open("country")
            hears()
            send(Qt.Key_Down)
            send(Qt.Key_Return)
            verify(window.all)
            send(Qt.Key_Return)
            compare(window.page, "country")
        }
        function test_aPinIsTypedTwice() {
            const pin = () => { for (let at = 0; at < 4; at++) send(Qt.Key_5); send(Qt.Key_Return) }
            setup.protects = true
            window.open("protection")
            hears()
            send(Qt.Key_Up)
            send(Qt.Key_Return)
            pin()
            for (let at = 0; at < 4; at++) send(Qt.Key_6)
            send(Qt.Key_Return)
            verify(window.trouble !== "")
            // What went wrong stays to be read.
            send(Qt.Key_Return)
            verify(window.trouble !== "")
            hears()
            send(Qt.Key_Return)
            pin()
            pin()
            compare(setup.answers, ["protection ask5555"])
            verify(window.answering)
        }
        function test_aComputerIsLockedWithAPassword() {
            const type = () => { for (const letter of "abcd") keyClick(letter); send(Qt.Key_Return) }
            setup.edition = "desk"
            setup.protects = true
            window.open("lock")
            compare(window.page, "lock")
            hears()
            send(Qt.Key_Return)
            type()
            type()
            compare(setup.answers, ["lock askabcd"])
            setup.isProtected()
            compare(window.page, "protection")
            // The next one is a PIN again.
            verify(!window.letters)
            setup.edition = "tv"
            verify(!window.pages.includes("lock"))
        }
        function test_aPhoneAsksForAStartCode() {
            const type = digits => { for (const digit of digits) keyClick(digit); send(Qt.Key_Return) }
            setup.edition = "phone"
            setup.protects = true
            window.open("lock")
            hears()
            send(Qt.Key_Return)
            type("2580")
            type("2580")
            compare(setup.answers, ["lock ask2580"])
            setup.isProtected()
            compare(window.page, "files")
            hears()
            send(Qt.Key_Return)
            type("407193826") // One too few.
            keyClick("5")
            send(Qt.Key_Return)
            type("4071938265")
            compare(setup.answers[1], "files ask4071938265")
            verify(window.answering)
            setup.recoveryKey("123456789012345678901234567890")
            setup.isProtected()
            // Nobody gets past it without having seen it.
            compare(window.page, "recovery")
            verify(lines().list[0].label.includes("12345 67890 12345 67890 12345 67890"))
            hears()
            send(Qt.Key_Return)
            compare(window.page, "protection")
        }
        function test_aPhoneThatNobodyLocksNeedsNone() {
            setup.edition = "phone"
            setup.protects = true
            window.open("lock")
            hears()
            send(Qt.Key_Down)
            send(Qt.Key_Return)
            compare(setup.answers, ["lock open"])
            setup.isProtected()
            compare(window.page, "protection")
        }
        function test_anAnswerThatWasNotSavedCanBeGivenAgain() {
            setup.protects = true
            window.open("protection")
            hears()
            send(Qt.Key_Return)
            verify(window.deaf)
            // This one is about something else, and saving goes on. So does the page.
            setup.couldNot("no language")
            send(Qt.Key_Escape)
            verify(window.deaf)
            compare(window.page, "protection")
            setup.couldNotProtect("no")
            // Which is read first.
            verify(!window.answering && window.trouble !== "")
            send(Qt.Key_Return)
            compare(setup.answers.length, 1)
            hears()
            send(Qt.Key_Return)
            compare(setup.answers.length, 2)
        }
        function test_theSoundIsHeardWhereItWasChosen() {
            speakers.has("Speakers", "TV")
            window.open("sound")
            hears()
            // Between two ways to go on, the first of which has the remote.
            compare(lines().list.map(line => line.label), ["Continue", "Speakers", "TV", "Continue"])
            send(Qt.Key_Down)
            send(Qt.Key_Down)
            send(Qt.Key_Return)
            compare(speakers.asked, "TV")
            // Not before it is there: it would come out of the other one.
            wait(50)
            compare(trialSound.played, [])
            speakers.done()
            tryCompare(trialSound, "played", ["server's TV"])
            compare(window.page, "sound")
            compare(lines().list[lines().currentIndex].label, "TV")
            verify(lines().list[lines().currentIndex].value)
            // And as often as wanted.
            send(Qt.Key_Return)
            speakers.done()
            tryVerify(() => trialSound.played.length === 2)
            const before = trialSound.stopped
            send(Qt.Key_Down)
            send(Qt.Key_Return)
            verify(window.page !== "sound")
            verify(trialSound.stopped > before)
            // One that comes too late for the page stays silent.
            speakers.done()
            wait(50)
            compare(trialSound.played.length, 2)
        }
        function test_theNotesWaitForTheVoice() {
            const reader = find("Reader")
            speakers.has("Speakers", "TV")
            aloud.on = true
            window.open("sound")
            tryVerify(() => reader.talking)
            speakers.use("TV")
            speakers.done()
            const until = Date.now() + 600
            tryVerify(() => Date.now() > until)
            compare(trialSound.played, [])
            verify(reader.talking)
            aloud.said()
            tryCompare(trialSound, "played", ["server's TV"])
            // Whoever goes on hears what comes next, and not the rest of the notes.
            const before = trialSound.stopped
            send(Qt.Key_Down)
            tryVerify(() => trialSound.stopped > before)
        }
        function test_oneWayOutIsNoQuestion() {
            const next = () => { window.open("devices"); window.go(1); return window.page }
            speakers.has("TV")
            verify(next() !== "sound")
            speakers.has("TV", "Headphones")
            compare(next(), "sound")
            // It stays under whoever is on it when a plug is pulled.
            speakers.has("TV")
            compare(window.page, "sound")
            window.open("keyboard")
            window.go(-1)
            verify(window.page !== "sound")
        }
        function test_homeIsPractisedWithARemoteAndAController() {
            send(Qt.Key_Down)
            window.open("ready")
            keyPress(Qt.Key_HomePage)
            keyRelease(Qt.Key_HomePage)
            verify(practice.pressed && !practice.held)
            pads.homeButton(true)
            tryVerify(() => practice.held)
            pads.homeButton(false)
            pads.homeButton(true)
            pads.homeButtonGone()
            verify(!practice.home.running)
            tryVerify(() => !window.deaf)
            send(Qt.Key_Return)
            verify(setup.finished)
        }
    }
}
