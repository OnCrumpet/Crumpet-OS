// Free games that children can wish for although they are not on this device yet. Each was started
// and played with only the arrows and OK of a remote, and is free of violence by its own rating.
// `deaf` ones do nothing on Back, which then leads to the home screen. DuckRun uses it.
// `pad` is what somebody with a controller should know.
// The names are those on Flathub. For another one, draw a picture and try it that way first.
pragma Singleton
import QtQuick

QtObject {
    // A test puts another in its place.
    property var here: typeof apps === "undefined" ? null : apps
    readonly property var all: [
        { id: "net.sourceforge.ExtremeTuxRacer", name: "Extreme Tux Racer", about: qsTr("A penguin slides down snowy hills and catches fish."), sign: "game-slide", colour: "#2f5f93", deaf: true,
          pad: qsTr("Its menus need the remote. A controller works in the race.") },
        { id: "de.informationsanarchistik.teapot.megamichi.duckrun", name: "DuckRun", about: qsTr("A duck runs, and OK lets it jump."), sign: "game-duck", colour: "#2f7f9a" },
        { id: "org.gottcode.CuteMaze", name: "CuteMaze", about: qsTr("Help the mouse through the maze."), sign: "game-maze", colour: "#4d7a3a", deaf: true },
        { id: "net.hhoney.rota", name: "ROTA", about: qsTr("Puzzles in small worlds that one can walk all around."), sign: "game-turn", colour: "#6a4fb0", deaf: true },
        { id: "org.gnome.TwentyFortyEight", name: "2048", about: qsTr("Push tiles together until they make 2048."), sign: "game-tiles", colour: "#9a5a2a", deaf: true }
    ]
    // Websites that open alone, see session/one-site. Each was gone through with only the arrows, OK and Back,
    // from a parent's questions to a video. The entry there says the name and the address.
    readonly property var sites: [
        { id: "io.github.oncrumpet.home.only.youtubekids", sign: "only-cartoons", colour: "#8a3f6b", site: true,
          about: qsTr("Cartoons, songs and other videos for children, from Google, with some advertising. It leads to no other website but Google's sign-in. The first time, it asks a parent some questions. No account is needed: choose “Skip” there.") }
    ]
    /// Those that could still come. `held` only says when to look again.
    function missing(held) { return here.canAdd ? all.filter(game => !here.has(game.id)).map(game => Object.assign({ game: true }, game)) : [] }
    function deaf(id) { const game = find(id); return !!game && game.deaf === true }
    /// Drawn as in the list of wishes also once it is here: a child knows it by that picture.
    function drawn(app) {
        const game = find(app.id)
        return game ? Object.assign({}, app, { game: true, sign: game.sign, colour: game.colour }) : site(app)
    }
    /// With the words and the picture of a website for children, if it is one.
    function site(app) { return Object.assign({}, app, sites.find(one => one.id === app.id)) }
    function find(id) { return all.find(game => game.id === id) || null }
}
