// What there is to watch in a country without an account. The home screen shows it and the first setup asks for it.
import QtQuick

QtObject {
    required property string country
    // Where Pluto TV shows its channels: the regions on pluto.tv/sitemap (December 2026) with the 17 countries it named
    // for Latin America, Canada, where it was seen, and Spain, from the press. Elsewhere it would open on an apology.
    // The name says what is inside, as nobody knows what a "free channel" has. No news: that page shows none at first, and who came for it was disappointed.
    readonly property bool films: "US CA BR DE AT CH FR IT ES DK NO SE AR BO CL CO CR DO EC GT HN MX NI PA PE PY SV UY VE".split(" ").includes(country)
    // A broadcaster's own page in YouTube for TVs, which keeps its address when the broadcast gets a new one. The remote is on
    // its live broadcast there, and OK fills the screen. Public broadcasters first, where they had one on 26 December 2026; then
    // the Euronews of the language, which many countries know, or what most know there. Elsewhere there is no tile.
    /// Its name and the number of its page.
    readonly property var news: {
        const list = { CA: ["CBC News", "UCuFFtHWoLl5fauMMD5Ww2jA"], US: ["ABC News", "UCBi2mrWuNuyYy4gbM6fU18Q"], AU: ["ABC News (Australia)", "UCVgO39Bk5sMo66-6o6Spn6Q"],
            GB: ["Sky News", "UCoMdktPbSTixAyNGwb-UYkQ"], FR: ["franceinfo", "UCO6K_kkdP-lnSCiO3tPx7WA"], ES: ["RTVE Noticias", "UC7QZIf0dta-XPXsp9Hv4dTw"],
            IT: ["euronews", "UC1mX9vuLOYf8fhaXS_KcDRg"], PT: ["euronews", "UCUmEPYxmnyQDeRUcFkslmQw"], BR: ["CNN Brasil", "UCvdwhh_fDyWccR42-rReZLw"],
            JP: ["ANN News", "UCGCZAYq5Xxojl_tSXcVJhiQ"], KR: ["YTN", "UChlgI3UHCOnwUGzWzbJ3H5w"], IN: ["DD News", "UCKwucPzHZ7zCUIf7If-Wo1g"], TR: ["TRT Haber", "UCBgTP2LOFVPmq15W-RH-WXA"] }
        list.IE = list.GB
        for (const country of ["DE", "AT"]) list[country] = ["euronews", "UCACdxU3VrJIJc7ujxtHWs1w"]
        for (const country of "MX AR BO CL CO CR DO EC GT HN NI PA PE PY SV UY VE".split(" ")) list[country] = ["DW Español", "UCT4Jg8h03dD0iN3Pb5L0PMA"]
        return list[country] || null
    }
}
