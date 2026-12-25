// Which keys the keyboard on the screen has, for the language and the keyboard chosen in Settings,
// and how the letters of some languages are put together. Nothing in here draws anything.

export const signs = ["1234567890", "!\"#$%&'()*+,", "-./:;<=>?@[\\", "]^_`{|}~€£¿¡"]

// The rows of a keyboard with Latin letters, by its name in the system. What a language uses every
// day has a key; the rest comes from holding a letter.
const usual = ["qwertyuiop", "asdfghjkl-", "zxcvbnm._@"]
const german = ["qwertzuiopü", "asdfghjklöä", "yxcvbnmß-._@"]
const spanish = ["qwertyuiop", "asdfghjklñ", "zxcvbnm-._@"]
const french = ["azertyuiopéè", "qsdfghjklmàç", "wxcvbnù-._@"]
const latin = {
    de: german, at: german, fr: french, be: french, es: spanish, latam: spanish,
    ch: ["qwertzuiopüé", "asdfghjklöäè", "yxcvbnmà-._@"],
    ca: ["qwertyuiopéè", "asdfghjklàç", "zxcvbnmù-._@"],
    it: ["qwertyuiopè", "asdfghjklòà", "zxcvbnmù-._@"],
    pt: ["qwertyuiopé", "asdfghjklçãõ", "zxcvbnm-._@"],
    br: ["qwertyuiopé", "asdfghjklçãõ", "zxcvbnm-._@"],
    se: ["qwertyuiopå", "asdfghjklöä", "zxcvbnm-._@"],
    fi: ["qwertyuiopå", "asdfghjklöä", "zxcvbnm-._@"],
    no: ["qwertyuiopå", "asdfghjkløæ", "zxcvbnm-._@"],
    dk: ["qwertyuiopå", "asdfghjklæø", "zxcvbnm-._@"],
    tr: ["qwertyuıopğü", "asdfghjklşi", "zxcvbnmöç._@"],
    hu: ["qwertzuiopőú", "asdfghjkléáű", "yxcvbnmöüó-."],
    cz: ["qwertzuiop", "asdfghjkl-", "yxcvbnm._@"],
    sk: ["qwertzuiop", "asdfghjkl-", "yxcvbnm._@"]
}

// Other alphabets. `up` has what the key with the arrow brings, where that is not a capital, and
// `sticks` says that it stays until it is pressed again.
const others = {
    ru: { name: "абв", rows: ["1234567890", "йцукенгшщзхъ", "фывапролджэё", "ячсмитьбю-._"], shift: true },
    ua: { name: "абв", rows: ["1234567890", "йцукенгшщзхї", "фівапролджєґ", "ячсмитьбю'-."], shift: true },
    by: { name: "абв", rows: ["1234567890", "йцукенгшўзх'", "фывапролджэё", "ячсмітьбю-._"], shift: true },
    bg: { name: "абв", rows: ["1234567890", "явертъуиопшщ", "асдфгхйключ", "зьцжбнм-._"], shift: true },
    rs: { name: "абв", rows: ["1234567890", "љњертзуиопшђ", "асдфгхјклчћж", "ѕџцвбнм-._"], shift: true },
    mk: { name: "абв", rows: ["1234567890", "љњертѕуиопшѓ", "асдфгхјклчќж", "зџцвбнм-._"], shift: true },
    gr: { name: "αβγ", rows: ["1234567890", "ςερτυθιοπ", "ασδφγηξκλ", "ζχψωβνμ-._"], shift: true },
    il: { name: "אבג", rows: ["1234567890", "קראטוןםפ'-", "שדגכעיחלךף", "זסבהנמצתץ."] },
    ara: { name: "ابج", rows: ["1234567890", "ضصثقفغعهخحجد", "شسيبلاتنمكطذ", "ئءؤرىةوزظ-."] },
    ir: { name: "ابج", rows: ["1234567890", "ضصثقفغعهخحجچ", "شسیبلاتنمکگ", "ظطزژرذدپو-."] },
    in: { name: "कख", rows: ["ािीुूृेैोौं्", "कखगघङचछजझञ", "टठडढणतथदधन", "पफबभमयरलवशषसह"],
        up: ["अआइईउऊऋएऐओऔ", "कखगघङचछजझञ", "टठडढणतथदधन", "पफबभमयरलवशषसह"], shift: true, upName: "अआ" },
    jp: { name: "あ", rows: ["あかさたなはまやらわ", "いきしちにひみ-りを", "うくすつぬふむゆるん", "えけせてねへめ・れー", "おこそとのほもよろ。"], shift: true, upName: "ア", sticks: true },
    kr: { name: "한", rows: ["1234567890", "ㅂㅈㄷㄱㅅㅛㅕㅑㅐㅔ", "ㅁㄴㅇㄹㅎㅗㅓㅏㅣ-", "ㅋㅌㅊㅍㅠㅜㅡ._@"],
        up: ["1234567890", "ㅃㅉㄸㄲㅆㅛㅕㅑㅒㅖ", "ㅁㄴㅇㄹㅎㅗㅓㅏㅣ-", "ㅋㅌㅊㅍㅠㅜㅡ._@"], shift: true, joins: true }
}
const ofLanguage = { ru: "ru", ar: "ara", hi: "in", ja: "jp", ko: "kr" }

/// The pages of letters: always a Latin one, as addresses and passwords need it, and first the one of
/// the language where it has its own.
export function pages(language, keyboard) {
    const ids = (keyboard || "").split(",")
    const rows = latin[ids.find(id => latin[id])] || usual
    const abc = { name: "abc", rows: ["1234567890", ...rows], shift: true, latin: true }
    const own = ids.find(id => others[id]) || ofLanguage[language]
    if (language === "zh") return [{ name: "拼", rows: ["1234567890", "qwertyuiop", "asdfghjkl'", "zxcvbnm"], sounds: true }, abc]
    return own ? [others[own], abc] : [abc]
}

export function capital(letter, keyboard) {
    if (letter === "i" && (keyboard || "").split(",").includes("tr")) return "İ"
    const large = letter.toUpperCase()
    return large.length === letter.length ? large : letter
}

const katakana = letter => letter >= "ぁ" && letter <= "ゖ" ? String.fromCharCode(letter.charCodeAt(0) + 96) : letter

/// The rows to show: as they are, or after the key with the arrow.
export function rowsOf(page, up, keyboard) {
    if (!up || !page.shift) return page.rows.map(row => [...row])
    if (page.up) return page.up.map(row => [...row])
    return page.rows.map(row => [...row].map(letter => page.sticks ? katakana(letter) : capital(letter, keyboard)))
}

const alike = {
    a: "áàâäãåāăąæ", c: "çćčċ", d: "ďđð", e: "éèêëēėęě", g: "ğġģ", h: "ħ", i: "íìîïīįı", k: "ķ", l: "łľļĺ", n: "ñńňņ",
    o: "óòôöõøōőœ", r: "řŕ", s: "ßšśşș", t: "ťțţþ", u: "úùûüūůűų", w: "ŵ", y: "ýÿŷ", z: "žźż",
    "ı": "i", "?": "¿", "!": "¡", "-": "_–", ".": ",…:", "'": "’",
    "е": "ё", "ь": "ъ", "и": "іїй", "і": "їи", "г": "ґѓ", "у": "ў", "к": "ќ",
    "α": "ά", "ε": "έ", "η": "ή", "ι": "ίϊΐ", "ο": "ό", "υ": "ύϋΰ", "ω": "ώ",
    "ا": "أإآٱ", "ي": "ىئ", "ی": "ئي", "و": "ؤ", "ه": "ةۀ", "ك": "کگ", "ب": "پ", "ف": "ڤ", "ج": "چ", "ز": "ژ",
    "ं": "ँः", "ृ": "ॄॅॉ", "ा": "ॉ", "े": "ॅ", "ओ": "ऑ", "ए": "ऍ", "।": "॥",
    "あ": "ぁ", "い": "ぃ", "う": "ぅゔ", "え": "ぇ", "お": "ぉ", "や": "ゃ", "ゆ": "ゅ", "よ": "ょ", "つ": "っづ", "わ": "ゎ", "。": "、「」！？"
}
const softer = "かきくけこさしすせそたちてとはひふへほ", harder = "はひふへほ", dotted = "कखगजडढफय"

/// What comes when a letter is held: others like it.
export function like(letter, keyboard) {
    const kana = letter >= "ァ" && letter <= "ヶ", small = kana ? String.fromCharCode(letter.charCodeAt(0) - 96) : letter.toLowerCase()
    let found = [...(alike[small] || "")]
    if (softer.includes(small)) found.push((small + "\u3099").normalize("NFC"))
    if (harder.includes(small)) found.push((small + "\u309a").normalize("NFC"))
    if (dotted.includes(small)) found.push(small + "\u093c")
    if (kana) return found.map(katakana)
    return small === letter ? found : found.map(one => capital(one, keyboard)).filter((one, at, all) => one !== one.toLowerCase() && all.indexOf(one) === at)
}

/// Marks that sit on another letter are shown on a circle, or nobody could tell them apart.
export function shown(letter) { return /^\p{M}/u.test(letter) ? "◌" + letter : letter }

// Korean: three or fewer letters make one sign.
const first = [..."ㄱㄲㄴㄷㄸㄹㅁㅂㅃㅅㅆㅇㅈㅉㅊㅋㅌㅍㅎ"], middle = [..."ㅏㅐㅑㅒㅓㅔㅕㅖㅗㅘㅙㅚㅛㅜㅝㅞㅟㅠㅡㅢㅣ"]
const last = ["", ..."ㄱㄲㄳㄴㄵㄶㄷㄹㄺㄻㄼㄽㄾㄿㅀㅁㅂㅄㅅㅆㅇㅈㅊㅋㅌㅍㅎ"]
const two = { "ㅗㅏ": "ㅘ", "ㅗㅐ": "ㅙ", "ㅗㅣ": "ㅚ", "ㅜㅓ": "ㅝ", "ㅜㅔ": "ㅞ", "ㅜㅣ": "ㅟ", "ㅡㅣ": "ㅢ", "ㄱㅅ": "ㄳ", "ㄴㅈ": "ㄵ", "ㄴㅎ": "ㄶ",
    "ㄹㄱ": "ㄺ", "ㄹㅁ": "ㄻ", "ㄹㅂ": "ㄼ", "ㄹㅅ": "ㄽ", "ㄹㅌ": "ㄾ", "ㄹㅍ": "ㄿ", "ㄹㅎ": "ㅀ", "ㅂㅅ": "ㅄ" }
const parts = letter => { const pair = Object.keys(two).find(key => two[key] === letter); return pair ? [...pair] : [letter] }

function apart(sign) {
    const code = sign.charCodeAt(0) - 0xac00
    if (code >= 0 && code < 11172) return [first[Math.floor(code / 588)], middle[Math.floor(code % 588 / 28)], last[code % 28]]
    return first.includes(sign) ? [sign, "", ""] : middle.includes(sign) ? ["", sign, ""] : null
}
function together([a, b, c]) {
    return a && b ? String.fromCharCode(0xac00 + first.indexOf(a) * 588 + middle.indexOf(b) * 28 + last.indexOf(c)) : a || b
}

/// The text with one more Korean letter.
export function join(text, letter) {
    const end = text.slice(-1), before = text.slice(0, -1), [a, b, c] = (end && apart(end)) || ["", "", ""]
    if (middle.includes(letter)) {
        if (c) { // The last letter belongs to the next sign after all.
            const pair = parts(c), moves = pair.pop()
            return before + together([a, b, pair[0] || ""]) + together([moves, letter, ""])
        }
        if (b && two[b + letter]) return before + together([a, two[b + letter], ""])
        if (a && !b) return before + together([a, letter, ""])
    } else if (a && b) {
        if (!c && last.includes(letter)) return before + together([a, b, letter])
        if (c && two[c + letter]) return before + together([a, b, two[c + letter]])
    }
    return text + letter
}

/// The text without its last letter. From a Korean sign that is only a part.
export function rub(text) {
    const end = [...text].pop() || "", before = text.slice(0, text.length - end.length), sign = apart(end)
    if (!sign) return before
    const at = sign[2] ? 2 : sign[1] ? 1 : 0, less = parts(sign[at])
    less.pop()
    sign[at] = less[0] || ""
    return before + together(sign)
}
