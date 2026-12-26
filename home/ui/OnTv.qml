// What there is to watch in a country without an account. The home screen shows it and the first setup asks for it.
import QtQuick

QtObject {
    required property string country
    required property string language
    // Where Pluto TV shows its channels: the regions on pluto.tv/sitemap (December 2026) with the 17 countries it named
    // for Latin America, Canada, where it was seen, and Spain, from the press. Elsewhere it would open on an apology.
    // The name says what is inside, as nobody knows what a "free channel" has. No news: that page shows none at first, and who came for it was disappointed.
    readonly property bool films: "US CA BR DE AT CH FR IT ES DK NO SE AR BO CL CO CR DO EC GT HN MX NI PA PE PY SV UY VE".split(" ").includes(country)
    // What its page in the United States has channels for (tvchannellists.com, December 2026). Elsewhere it differs. Who chose it for a soap found nothing that said so.
    readonly property string filmsHave: country === "US" ? qsTr("Films, series, soaps and game shows on Pluto TV. Free, with adverts.") : ""
    /// Its name on a tile. What is inside, as nobody knows what is on Pluto TV, and with soaps and quiz shows where it has them, in the length of a tile:
    /// who came for those never opened "films and series".
    readonly property string filmsName: country === "US" ? qsTr("TV: films, soaps, quiz") : qsTr("TV: films and series")
    // A broadcaster's own page in YouTube for TVs, which keeps its address when the broadcast gets a new one. The remote is on
    // its live broadcast there, and OK fills the screen. Public broadcasters first, where they had one on 26 December 2026; then
    // the Euronews of the language, which many countries know, or what most know there.
    // Not ABC News in the United States: its broadcast there was a film when somebody wanted the news.
    // Only in the language of the TV: who set up a Chinese one got news in English, and nobody there could follow it.
    // In China YouTube does not open. A TV in Chinese gets a search outside Taiwan (`inChinese`), and one in Russian no tile: none was found that suits everybody.
    /// Its name and the number of its page.
    readonly property var news: {
        if (country === "CN") return null
        const sky = ["Sky News", "UCoMdktPbSTixAyNGwb-UYkQ"]
        const own = { CAen: ["CBC News", "UCuFFtHWoLl5fauMMD5Ww2jA"], USen: ["NBC News", "UCeY0bbntWzzVIaj2z3QigXg"], AUen: ["ABC News (Australia)", "UCVgO39Bk5sMo66-6o6Spn6Q"],
            GBen: sky, IEen: sky, FRfr: ["franceinfo", "UCO6K_kkdP-lnSCiO3tPx7WA"], ESes: ["RTVE Noticias", "UC7QZIf0dta-XPXsp9Hv4dTw"],
            BRpt: ["CNN Brasil", "UCvdwhh_fDyWccR42-rReZLw"], TWzh: ["華視新聞", "UCDCJyLpbfgeVE9iZiEam-Kg"] }
        // Made for people in other countries, or the one that most know who speak it.
        const everywhere = { en: ["DW News", "UCknLrEdhRCp1aegoMqRaCZg"], de: ["euronews", "UCACdxU3VrJIJc7ujxtHWs1w"], fr: ["FRANCE 24", "UCCCPCZNChQdGa9EkATeye4g"], es: ["DW Español", "UCT4Jg8h03dD0iN3Pb5L0PMA"],
            it: ["euronews", "UC1mX9vuLOYf8fhaXS_KcDRg"], pt: ["euronews", "UCUmEPYxmnyQDeRUcFkslmQw"], ja: ["ANN News", "UCGCZAYq5Xxojl_tSXcVJhiQ"], ko: ["YTN", "UChlgI3UHCOnwUGzWzbJ3H5w"],
            hi: ["DD News", "UCKwucPzHZ7zCUIf7If-Wo1g"], ar: ["DW عربية", "UC30ditU5JI16o5NbFsHde_Q"] }
        return own[country + language] || everywhere[language] || null
    }
    /// What a TV in Chinese offers besides, where YouTube opens: Pluto TV has nothing in Chinese. Each is a search there, so that people choose the
    /// broadcaster themselves, and for series one that finds the makers' own channels (seen on 26 December 2026). Only such a TV shows these
    /// words, so they are in no list of translations. They are in simplified signs like the rest of it, and it searches in those of the place.
    readonly property var inChinese: {
        if (language !== "zh" || country === "" || country === "CN") return []
        const own = ["TW", "HK", "MO"].includes(country), cantonese = ["HK", "MO"].includes(country)
        const found = [{ id: "zhseries", name: "电视剧", words: own ? "電視劇 官方頻道" : "电视剧 官方频道", about: "在 YouTube 上搜索剧集的官方频道，由您挑选。", sign: "screen", colour: "#2f6b5e" },
            { id: "zhopera", name: cantonese ? "粤剧" : "戏曲", words: cantonese ? "粵劇" : own ? "戲曲" : "戏曲", about: cantonese ? "在 YouTube 上搜索粤剧，由您挑选。" : "在 YouTube 上搜索戏曲，由您挑选。", sign: "music", colour: "#584a86" }]
        if (!news) found.unshift({ id: "tvnews", name: qsTr("News on TV"), words: own ? "中文新聞 直播" : "中文新闻 直播", about: "在 YouTube 上搜索中文新闻直播，电视台由您挑选。", sign: "news", colour: "#6b2f3a" })
        // "+" for a space comes through KDE's launcher, "%20" does not.
        return found.map(one => Object.assign(one, { web: "https://www.youtube.com/tv#/search?q=" + one.words.replace(" ", "+") }))
    }
}
