// The keyboard on the screen, with a remote: names in every language, without a device.
import QtQuick
import QtTest
import "../../ui"
import "../../ui/letters.mjs" as Letters

Item {
    id: top
    width: 1920; height: 1080
    QtObject {
        id: here
        property string language: "de"
        property string keyboard: "de"
        function wholeWords(sound) { return sound === "zhangwei" ? "张伟" : sound === "wei" ? "伟" : "" }
        function isSounds(letters) { return /^(zhang|wei|we)+$/.test(letters) }
        function signsFor(sound) {
            const all = (letters, signs) => ({ letters: signs.map(() => letters), signs: signs })
            return sound === "zhongguoren" ? { letters: [11, 8, 5], signs: ["中国人", "中国", "中"] } : sound === "ren" ? all(3, ["人"]) : sound.startsWith("zhang") ? all(5, [..."张章彰漳掌涨杖丈帐账仗"]) : sound.startsWith("wei") ? all(3, ["伟"]) : all(0, [])
        }
    }
    Keyboard { id: board; knows: here }
    property string typed

    TestCase {
        name: "Letters"
        when: windowShown
        function ask(language, keyboard, more) {
            here.language = language; here.keyboard = keyboard; typed = ""
            board.ask(Object.assign({ title: "Name", least: 1, capital: true, done: text => typed = text }, more))
        }
        function go(what) {
            for (let r = 0; r < board.keys.length; r++) {
                const c = board.keys[r].findIndex(key => key.types === what || key.picks === what || key.does === what)
                if (c >= 0) { board.row = r; board.column = c; return }
            }
            fail("no key " + what + " in " + JSON.stringify(board.keys))
        }
        function press(...keys) { for (const key of keys) { go(key); keyClick(Qt.Key_Return) } }
        function hold(what) { go(what); keyPress(Qt.Key_Return); tryVerify(() => board.held); keyRelease(Qt.Key_Return) }
        function done(expected) { press("done"); compare(typed, expected); compare(board.visible, false) }

        function test_german() { ask("de", "de"); press("J", "ö", "r", "g"); done("Jörg") }
        function test_wordsToChange() {
            ask("en", "us", { about: "More about it", text: "jaz" })
            compare(board.upper, false)
            compare(board.spokenTitle, ["Name", "More about it"])
            press("z")
            done("jazz")
            ask("en", "us")
            compare(board.whole + board.about, "")
            compare(board.upper, true)
        }
        // Whoever types on a real keyboard, or a phone, ends with Enter. On the TV's own keys the remote stays where it is.
        function test_enterEndsWhatWasTyped() {
            ask("en", "us", { leads: true })
            for (const letter of "jazz") keyClick(letter)
            keyClick(Qt.Key_Return)
            compare(typed, "jazz")
            ask("en", "us", { leads: true, text: "jazzz" }) // only the last letter goes
            keyClick(Qt.Key_Backspace)
            keyClick(Qt.Key_Return)
            compare(typed, "jazz")
            ask("en", "us", { leads: true })
            press("J")
            compare(board.keys[board.row][board.column].types, "j")
            ask("en", "us")
            keyClick("j")
            compare(board.keys[board.row][board.column].does, undefined)
            ask("zh", "us", { leads: true })
            for (const letter of "wei") keyClick(letter)
            keyClick(" ")
            keyClick(Qt.Key_Return)
            compare(typed, "伟")
            // Enter shows the words, and Enter again takes them. What is no Chinese goes at once.
            ask("zh", "us", { leads: true })
            for (const letter of "wei") keyClick(letter)
            keyClick(Qt.Key_Return)
            compare(board.whole, "伟"); compare(typed, "")
            keyClick(Qt.Key_Return)
            compare(typed, "伟")
            ask("zh", "us", { leads: true })
            for (const letter of "nba") keyClick(letter)
            keyClick(Qt.Key_Return)
            compare(typed, "nba")
        }
        function test_spanishByHolding() {
            ask("es", "es")
            press("J", "o", "s")
            hold("e")
            compare(board.row, 0)
            press("é")
            // Back on the letter that was held.
            compare(board.keys[board.row][board.column].types, "e")
            done("José")
        }
        function test_aCapitalByHolding() { ask("fr", "fr"); hold("E"); press("É", "l"); done("Él") }
        function test_backOnlyClosesTheLetters() { ask("en", "us"); hold("A"); keyClick(Qt.Key_Escape); compare(board.visible, true); compare(board.held, false); done("A") }
        function test_noOthers() { ask("en", "us"); go("Q"); keyPress(Qt.Key_Return); wait(700); keyRelease(Qt.Key_Return); compare(board.held, false); done("Q") }
        function test_russian() { ask("ru", "us,ru"); press("А", "н", "я"); done("Аня") }
        function test_otherPageAndBack() { ask("ru", "us,ru"); press("page", "A", "page", "н"); done("Aн") }
        function test_arabic() { ask("ar", "us,ara"); hold("ا"); press("أ", "ح", "م", "د"); done("أحمد") }
        function test_hindi() { ask("hi", "us,in"); press("shift", "अ", "म", "ि", "त"); done("अमित") }
        function test_japanese() { ask("ja", "jp"); press("は", "な"); hold("こ"); press("ご"); press("shift", "ア"); done("はなごア") }
        function test_korean() { ask("ko", "kr"); press("ㅁ", "ㅣ", "ㄴ", "ㅈ", "ㅜ", "ㄴ"); done("민준") }
        function test_koreanParts() {
            const type = letters => [...letters].reduce(Letters.join, "")
            compare(type("ㄱㅏㅂㅅㅣ"), "갑시")
            compare(type("ㄱㅏㅂㅅ"), "값")
            compare(type("ㅇㅗㅏㅇ"), "왕")
            compare(type("ㅏㅏ"), "ㅏㅏ")
            compare(Letters.rub("값"), "갑")
            compare(Letters.rub("왕"), "와")
            compare(Letters.rub("와"), "오")
            compare(Letters.rub("오"), "ㅇ")
            compare(Letters.rub("ㅇ"), "")
            compare(Letters.rub("ab"), "a")
        }
        function test_chinese() {
            ask("zh", "us")
            press(..."zhangwei")
            compare(board.whole, "zhangwei")
            press("张")
            compare(board.whole, "张wei")
            press("伟")
            done("张伟")
        }
        function test_aSearchIsInOnesOwnLetters() { ask("ru", "us,ru", { capital: false, own: true }); press("м", "и", "р"); done("мир") }
        function test_spaceTakesTheFirst() { ask("zh", "us"); press(..."zhang", " "); done("张") }
        function test_chineseWords() {
            ask("zh", "us")
            press(..."zhongguoren", "中国人")
            compare(board.whole, "中国人")
            // Part of it, and the rest goes on.
            press(..."zhongguoren", "中国")
            compare(board.whole, "中国人中国ren")
            press("人")
            done("中国人中国人")
        }
        /// Long words need room, and none is left out.
        function test_longWordsFitAndAllComeUp() {
            ask("zh", "us")
            const words = ["一二三四五六", "一二三四五", "一二三四", "一二三", "一二", "一", "二", "三", "四", "五", "六七八九十一", "七"]
            board.offer(words, false)
            const seen = []
            for (let turn = 0; turn < 4; turn++) {
                const row = board.keys[0], wide = row.reduce((sum, key) => sum + key.wide, 0)
                verify(wide <= 10.01, wide)
                // Each sign is 32 wide, on a key of 104 with 12 to the next.
                for (const key of row) if (key.picks) verify(key.wide * 104 - 12 >= key.picks.length * 32 + 10, key.picks)
                seen.push(...row.filter(key => key.picks).map(key => key.picks))
                if (board.choicesFrom + row.length - 1 >= words.length) break
                go("more"); keyClick(Qt.Key_Return)
            }
            compare(seen, words)
            go("more"); keyClick(Qt.Key_Return)
            compare(board.choicesFrom, 0)
            board.leave()
        }
        function test_moreChineseSigns() { ask("zh", "us"); press(..."zhang"); press("more", "账"); done("账") }
        /// First they are shown, as it may have been a name in Latin letters.
        function test_doneShowsTheWordsAndThenTakesThem() {
            ask("zh", "us"); press(..."zhangwei", "done")
            compare(board.whole, "张伟"); compare(board.visible, true); compare(typed, "")
            done("张伟")
        }
        function test_deleteBringsTheLettersBack() {
            ask("zh", "us"); press(..."zhangwei", "done", "delete")
            compare(board.whole, "zhangwei")
            verify(board.choices.length)
            done("zhangwei")
            // Also with another word behind them.
            ask("zh", "us"); press(..."zhangwei", "done", "delete", " ")
            compare(board.whole, "zhangwei "); board.leave()
            // Typed on, it can be words again.
            ask("zh", "us"); press(..."wei", "done", "delete", "delete", "i", "done")
            compare(board.whole, "伟")
            done("伟")
        }
        function test_lettersStayWhereTheyAreMeant() {
            ask("zh", "us"); press(..."zhangx"); done("zhangx")
            ask("zh", "us", { address: true }); press("page"); board.page = 0; press(..."wei"); done("wei")
            ask("zh", "us"); press(..."wei"); board.secret = true; done("wei")
            // The end of an address, or of a name with a capital.
            ask("zh", "us", { text: "sina." }); press(..."wei"); done("sina.wei")
            ask("zh", "us", { text: "2026" }); press(..."wei", "done"); done("2026伟")
            ask("zh", "us", { text: "H" }); press(..."wei"); done("Hwei")
        }
        function test_anOldSearchCanBeChanged() {
            ask("zh", "us", { text: "人wei" })
            press("delete")
            compare(board.sound, "we")
            press("i", "伟")
            done("人伟")
            ask("zh", "us", { text: "zhangwe" }); press("i", "张"); compare(board.whole, "张wei"); press("伟"); done("张伟")
            // No Chinese, or typed just now in Latin letters: only the new letters are a sound.
            for (const text of ["disney", "Hwei"]) { ask("zh", "us", { text: text }); press(..."wei"); compare(board.sound, "wei"); board.leave() }
            ask("zh", "us"); board.text = ""; board.page = 1; press(..."wei"); board.page = 0; press(..."wei")
            compare(board.whole, "weiwei"); compare(board.sound, "wei")
            press("伟"); done("wei伟")
            for (const more of [{ secret: true }, { address: true }]) { ask("zh", "us", Object.assign({ text: "wei" }, more)); board.page = 0; press("delete"); compare(board.sound, ""); board.leave() }
        }
        function test_chineseLeftInLatin() { ask("zh", "us"); press("w", "e", "i", "delete", "delete"); done("w") }
        /// What is read aloud: letters that wait for a sign count, a password is never said.
        function test_whatIsSaid() {
            ask("zh", "us"); press("w", "e")
            compare(board.spokenState[0], "we")
            ask("zh", "us", { secret: true, least: 4 }); press("w", "e")
            verify(board.spokenState[0].includes("2") && !board.spokenState[0].includes("we"))
            board.finish()
            compare(board.spokenState[1], board.atLeast)
            press("i")
            compare(board.spokenState[1], "")
        }
        function test_aPasswordStartsLatin() { ask("ru", "us,ru", { capital: false, secret: true, least: 8 }); press(..."abcdefgh"); done("abcdefgh") }
        function test_everySignIsThere() {
            const all = Letters.signs.join("")
            for (let code = 33; code < 127; code++) {
                const sign = String.fromCharCode(code)
                verify(/[a-zA-Z]/.test(sign) || all.includes(sign), sign)
            }
        }
        function test_noRowIsTooLong() {
            for (const keyboard of "us,de,fr,es,ch,ca,it,pt,br,se,fi,no,dk,tr,hu,cz,sk,ru,ua,by,bg,rs,mk,gr,il,ara,ir,in,jp,kr".split(","))
                for (const page of Letters.pages("en", keyboard)) for (const up of [false, true]) for (const row of Letters.rowsOf(page, up, keyboard)) {
                    verify(row.length <= 13, keyboard + " " + row.join(""))
                    compare(new Set(row).size, row.length, keyboard + " " + row.join(""))
                }
        }
        // A key that stays down comes again and again, which the test's own keys do not.
        function test_deletingGoesOnWhileHeld() {
            ask("en", "us"); press("A", "b", "c"); go("delete")
            const down = again => board.keyDown({ key: Qt.Key_Return, isAutoRepeat: again, accepted: false, text: "" })
            down(false); down(true)
            compare(board.whole, "A")
            // It takes a letter once only.
            go("b"); down(false); down(true)
            compare(board.whole, "Ab")
            board.hide()
        }
        function test_aShortPressOffersNothing() { ask("en", "us"); go("A"); keyClick(Qt.Key_Return); wait(700); compare(board.held, false); done("A") }
        function test_downClosesTheLetters() { ask("es", "es"); hold("E"); keyClick(Qt.Key_Down); compare(board.held, false); compare(board.keys[board.row][board.column].types, "e"); done("E") }
        function test_spaceTakesTheFirstSign() { ask("zh", "us"); press(..."wei", " "); compare(board.whole, "伟"); done("伟") }
        function test_largeAgainAfterDeleting() { ask("de", "de"); press("K", "delete"); press("J"); done("J") }
        function test_theRemoteStaysOnTheKeyOfAPage() {
            ask("ru", "us,ru")
            for (const does of ["page", "marks", "marks", "page"]) { press(does); compare(board.keys[board.row][board.column].does, does) }
            board.hide()
        }
        function test_afterASignAtTheFirst() { ask("zh", "us"); press(..."zhangzhang"); press("彰"); compare(board.row, 0); compare(board.column, 0); board.hide() }
        function test_aRowThatGetsShorter() {
            ask("zh", "us"); press(..."weizhang")
            board.sound = "zhang"; board.look(); press("张"); board.sound = "zhangw"; board.look()
            go("帐"); board.sound = "weiz"; board.look()
            compare(board.column, 0)
            keyClick(Qt.Key_Down)
            compare(board.row, 1)
            board.hide()
        }
        function test_aRealKeyboardInTheMiddle() {
            ask("zh", "us"); press("w", "e"); keyClick("i")
            compare(board.whole, "wei"); compare(board.choices.length, 1)
            keyClick(Qt.Key_Space, Qt.NoModifier); compare(board.whole, "伟"); done("伟")
        }
        function test_anotherPageInTheMiddleOfASound() {
            ask("zh", "us"); press(..."wei", "page"); compare(board.choices.length, 0)
            press("page"); compare(board.choices.length, 1); press("伟"); done("伟")
        }
        /// Whole words after a few letters, in place of the digits.
        function test_wordsThatMayBeMeant() {
            const list = ["snooker", "snow", "sñack", "a long name that no row of keys on any TV has room for"].map(one => one.normalize("NFC"))
            const likely = typed => { const end = typed.split(" ").pop().toLowerCase(); return end.length < 2 ? [] : list.filter(one => one.startsWith(end) && one !== end).map(one => ({ label: one, text: typed.slice(0, typed.length - end.length) + one })) }
            const shown = () => board.keys[0].map(key => key.picks || key.types || key.does)
            ask("en", "us", { likely: likely })
            press("S")
            compare(shown()[0], "1")
            press("n")
            compare(shown(), ["snooker", "snow"])
            // The remote stays on its letter, and the digits come back when nothing fits.
            compare(board.keys[board.row][board.column].types, "n")
            press("z")
            compare(shown()[0], "1")
            press("delete")
            compare(shown(), ["snooker", "snow"])
            press("snooker")
            compare(board.text, "snooker")
            compare(board.keys[board.row][board.column].does, "done")
            compare(shown()[0], "1")
            keyClick(Qt.Key_Return)
            compare(typed, "snooker")
            // Behind other words, and beside the letters that a held one brings.
            ask("en", "us", { likely: likely })
            press(..."Some", " ", "s", "n")
            hold("o")
            verify(!shown().includes("snooker"))
            press("ö", "delete", "delete")
            hold("n")
            press("ñ")
            compare(shown(), ["sñack"])
            press("delete", "n", "o")
            compare(shown(), ["snooker", "snow"])
            press("marks")
            compare(board.into.length, 0)
            press("marks", "snow")
            done("Some snow")
            // One that is wider than the screen is still a key.
            ask("en", "us", { likely: likely })
            press("A", " ", "l", "o")
            board.offer([list[3]], false, [list[3]])
            compare(shown(), [list[3]])
            // An apostrophe is no Chinese sign.
            compare(board.broad("l’anglais", true), board.broad("l'anglais", true))
            board.hide()
            // Hindi has letters in the first row, and a password is nobody's guess.
            ask("hi", "in", { likely: () => [{ label: "x", text: "x" }] })
            const first = shown()
            press("क")
            compare(board.text, "क")
            compare(board.into.length, 0)
            compare(shown(), first)
            board.hide()
            ask("en", "us")
            press("S", "n")
            compare(shown()[0], "1")
            board.hide()
        }
        function test_aPageWithFewerRows() {
            ask("ja", "jp"); go("done"); const rows = board.keys.length
            board.page = 1
            verify(board.keys.length < rows)
            compare(board.row, board.keys.length - 1)
            board.hide()
        }
        function test_signsInTheMiddleOfASound() {
            ask("zh", "us"); press(..."wei"); press("marks"); compare(board.choices.length, 0)
            press("delete"); compare(board.choices.length, 0); press("marks", "i"); compare(board.choices.length, 1)
            press("伟"); done("伟")
        }
    }
}
