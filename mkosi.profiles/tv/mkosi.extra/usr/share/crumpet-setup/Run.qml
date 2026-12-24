// Runs a command and hands over how it ended. A name that came from outside is never put into one
// without quoted(): networks and sound outputs can be called anything.
import QtQuick
import org.kde.plasma.plasma5support as Support

Support.DataSource {
    engine: "executable"
    property var waiting: ({})
    property int count: 0

    function run(command, then) {
        const own = command + " #" + ++count // Two that are the same would count as one.
        waiting[own] = then
        connectSource(own)
    }
    function quoted(text) { return "'" + String(text).replace(/'/g, "'\\''") + "'" }

    onNewData: (source, data) => {
        disconnectSource(source)
        const then = waiting[source]
        delete waiting[source]
        if (then) then(data["exit code"], data["stdout"] || "")
    }
}
