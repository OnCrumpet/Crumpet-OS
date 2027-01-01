// The installer, on a stick made with tools/install-stick.sh. Language, install or try, where to, a last look, and
// then it works by itself. Everything about the person is asked later, by the first setup on the device itself.
//
// Nothing is changed before the button on the page "check", and that page says what goes and what stays.
import QtQuick
import "../ui"
import "../setup"

Window {
    id: window
    title: "Crumpet OS Installer"
    visible: true
    visibility: Window.FullScreen
    color: Look.ground
    width: 1920
    height: 1080
    readonly property bool upright: height > width
    readonly property real edge: Look.side / device.size
    Binding {
        target: Look
        property: "lines"
        value: !window.upright ? Math.min(window.height, window.width * 9 / 16) : window.width * 1.5
    }

    readonly property var pages: ["language", "what", "where", "check", "work", "done"]
    property string page: "language"
    /// What was picked: a disk as the installer gives it, and "whole" or "beside".
    property var disk: null
    property string how: ""
    property string trouble: ""
    property var notes: []
    property var failure: null          // { why, detail }, on the page "failed"
    property string leaving: ""         // "try", "restart" or "off"
    /// What only some want, from the page "advanced": as the installer takes it, and nobody has to look there.
    readonly property var usual: ({ remove: [], outside: false, files: 0, passphrase: "", first: true, menu: false, options: "" })
    property var wants: usual
    /// What was chosen when the stick was made. It is where the pages begin, and presses no button.
    property var plan: null
    readonly property var advancedPages: ["advanced", "parts", "room"]
    property int unread: 500
    property int toRead: 6000
    property real began: 0
    property real now: 0

    function open(name) {
        trouble = ""
        page = name
        if (name === "where") { disk = null; look() }
        turn()
    }
    function turn() {
        lines.toFirst()
        const at = lines.list.findIndex(line => line.likely)
        if (at > 0) lines.currentIndex = lines.stay = at
        turned.restart()
        lines.forceActiveFocus()
    }
    function look() { installer.look({ remove: wants.remove, outside: wants.outside }) }
    function want(name, value) { const all = Object.assign({}, wants); all[name] = value; wants = all }
    /// Only what is not as usual.
    function more(how) {
        const all = {}
        for (const name in usual) if (JSON.stringify(wants[name]) !== JSON.stringify(usual[name])) all[name] = wants[name]
        if (all.menu) all.menu = 5
        // With a disk from outside the installer's own answer is another one.
        if (all.outside) all.first = wants.first
        // Marks on another disk are not meant here.
        const gone = how === "beside" ? goneOn(disk).map(part => part.uuid) : []
        if (gone.length) all.remove = gone; else delete all.remove
        return all
    }
    /// Only what can be used is taken from it: it may have been written by anything.
    function follow(made) {
        plan = made
        const all = Object.assign({}, usual), ids = Array.from(made.remove || []).filter(id => typeof id === "string")
        if (ids.length) all.remove = ids.map(id => id.toLowerCase())
        for (const name of ["outside", "first"]) if (typeof made[name] === "boolean") all[name] = made[name]
        if (all.outside && typeof made.first !== "boolean") all.first = false
        if (Number.isInteger(made.files) && made.files >= 8) all.files = made.files
        if (made.menu) all.menu = true
        if (typeof made.options === "string" && plain(made.options)) all.options = made.options.slice(0, 500)
        wants = all
        if (page === "language" && !touched && setup.languages.some(one => one.id === made.language)) { setup.setLanguage(made.language); turn() }
    }
    function planned(one, how) {
        const its = plan ? plan.disk : null
        const is = disk => its.serial ? its.serial === disk.serial : its.size === disk.size && its.name === disk.name
        // With two that are alike, nobody knows which one was meant.
        return !!its && plan.how === how && is(one) && installer.disks.filter(is).length === 1
    }
    /// What every keyboard has, also before the system knows which one it is.
    function plain(text) { return /^[ -~]*$/.test(text) }
    function back() {
        if (leaving) return
        if (page === "advanced") { open("where"); return }
        if (advancedPages.includes(page)) { open("advanced"); return }
        if (page === "language") offer.back()
        // Someone who cannot see may have pressed something first.
        else if (page === "what") { if (!aloud.on) offer.back(); open("language") }
        else if (page === "where") open("what")
        else if (page === "check") open("where")
        else if (page === "failed") open("where")
    }
    // Before trying, there is something to read that can't be read in the dark.
    function leave(how) { leaving = how; if (how === "try") read.start(); else installer.then(how) }

    /// As it is written on the disk's box: in thousands.
    function size(bytes) {
        if (bytes < 1e9) return Number(Math.round(bytes / 1e6)).toLocaleString(Qt.locale(setup.language), "f", 0) + " " + qsTr("MB")
        const gb = bytes / 1e9, whole = gb >= 1000 ? Math.round(gb / 100) / 10 : Math.round(gb)
        return Number(whole).toLocaleString(Qt.locale(setup.language), "f", whole % 1 ? 1 : 0) + " " + (gb >= 1000 ? qsTr("TB") : qsTr("GB"))
    }
    function named(one) { return (one.name || qsTr("A disk without a name")) + ", " + size(one.size) }
    function joined(names) { return names.length < 2 ? names.join("") : qsTr("%1 and %2").arg(names.slice(0, -1).join(", ")).arg(names[names.length - 1]) }
    /// What is on it, for a sentence.
    function onIt(one) { return one.has.length ? joined(one.has) : one.other ? qsTr("other files") : "" }
    readonly property bool careful: disk !== null && (how === "whole" ? onIt(disk) !== "" : goneOn(disk).length > 0)
    function goneOn(one) { return one.parts.filter(part => wants.remove.includes(part.uuid)) }
    /// What is on it without those.
    function leftOn(one) {
        if (!goneOn(one).length) return onIt(one)
        const left = one.parts.filter(part => !wants.remove.includes(part.uuid) && part.what !== "start").map(part => part.what === "other" ? qsTr("other files") : part.what)
        return joined([...new Set(left)])
    }
    /// Whether what starts the others is among what goes. Their files stay, and that is little help.
    function startGoes(one) { return goneOn(one).some(part => part.what === "start") }
    /// What was deleted by now, here or in the terminal, can't stay marked.
    function forgetGone() {
        const there = [].concat(...installer.disks.map(one => one.parts.map(part => part.uuid))), left = wants.remove.filter(id => there.includes(id))
        if (left.length !== wants.remove.length) want("remove", left)
    }
    function partName(part) { return [part.label || (part.what === "start" || part.what === "other" ? "" : part.what), part.files, size(part.size)].filter(one => one).join(", ") }

    readonly property var colours: ({ "Windows": "#4f9be8", "Linux": "#b48cf0", "Crumpet OS": Look.accent, other: "#8a93a6" })
    /// The pieces of a disk as it is now: small ones that belong to starting are part of what they are beside.
    function piecesNow(one) {
        const sums = {}
        for (const part of one.parts) {
            const what = part.what === "start" ? (one.has[0] || "other") : part.what
            sums[what] = (sums[what] || 0) + part.size
        }
        const all = Object.keys(sums).map(what => ({ name: what === "other" ? qsTr("Other files") : what, size: sums[what], colour: colours[what], kind: what }))
        if (!all.length && one.other) return [{ name: qsTr("Other files"), size: one.size, colour: colours.other, kind: "other" }]
        const rest = one.size - all.reduce((sum, part) => sum + part.size, 0)
        return rest > one.size / 100 || !all.length ? [...all, { name: qsTr("Free"), size: Math.max(rest, 1), colour: "", kind: "free" }] : all
    }
    function piecesThen(one, how) {
        // The system takes 14 GB, as the page about the room says.
        const ours = room => {
            const most = wants.files ? Math.min(room.size, (wants.files + 14) * 1e9) : room.size
            return [{ name: "Crumpet OS", size: most, colour: colours["Crumpet OS"], kind: "ours" }, ...(room.size - most > 1e9 ? [Object.assign({}, room, { size: room.size - most })] : [])]
        }
        const free = { name: qsTr("Free"), size: one.size, colour: "", kind: "free" }
        if (how === "whole") return ours(free)
        const left = goneOn(one).length ? Object.assign({}, one, { other: false, parts: one.parts.filter(part => !wants.remove.includes(part.uuid)) }) : one
        return [].concat(...piecesNow(left).map(part => part.kind === "free" ? ours(part) : [part]))
    }

    readonly property string heading: ({
        language: setup.languages[Math.max(0, lines.currentIndex)]?.title ?? "",
        what: leaving === "try" ? qsTr("One moment") : leaving === "off" ? qsTr("Turning off") : qsTr("Welcome to Crumpet OS"),
        where: qsTr("Where should it go?"),
        advanced: qsTr("Advanced"),
        parts: qsTr("Delete partitions"),
        room: qsTr("Space for your files"),
        check: careful ? how === "whole" ? qsTr("Erase this disk?") : qsTr("Delete these partitions?") : qsTr("Ready to install"),
        work: qsTr("Installing Crumpet OS"),
        done: leaving ? qsTr("Take out the stick now") : qsTr("Crumpet OS is installed"),
        failed: qsTr("That did not work") })[page]
    readonly property string about: ({
        language: "",
        what: leaving === "try" ? qsTr("The screen may go dark for a moment.") + "\n\n" + qsTr("If another system starts instead, choose the stick once more in the start menu.") : leaving ? qsTr("The screen may go dark for a moment.") : qsTr("You can install it, or look around first. Nothing on this device changes until you say so."),
        where: installer.looking ? qsTr("Looking at the disks…") : qsTr("Nothing is changed yet. The next page shows what would happen."),
        advanced: qsTr("For people who know why they need it. Without it, everything is set up in a way that suits most devices."),
        parts: installer.looking ? qsTr("Looking at the disks…") : qsTr("Only marked here. They are deleted when you start installing, after one more look."),
        room: qsTr("Files, apps and settings go here. The system itself takes 14 GB more."),
        check: how === "beside" && !careful ? qsTr("Crumpet OS takes the free space. Everything else stays as it is.") : careful ? qsTr("This cannot be undone. Have you saved what you want to keep somewhere else?") : qsTr("The disk is empty, so nothing is lost."),
        work: qsTr("Please leave the stick in and the device switched on.") + (remaining ? "\n\n" + remaining : ""),
        done: leaving ? qsTr("The device starts again by itself.") : qsTr("After the restart, Crumpet OS asks a few questions and is ready.") + "\n\n" + qsTr("Take out the stick when the screen goes dark."),
        failed: failure ? reason(failure.why) : "" })[page]
    function reason(why) {
        return ({
            bad: qsTr("What is on the disk is not what was written. The disk or the memory of this device may be worn out."),
            write: qsTr("The disk could not be written to."),
            changed: qsTr("Something about the disk has changed since you chose it. Nothing was done. Please choose again."),
            stick: qsTr("The stick cannot be read. Try to make it again, or use another one."),
            twice: qsTr("It is already being installed."),
            changing: qsTr("The disks in this device come and go. One may not be plugged in well.") })[why] || qsTr("The installer stopped before it was finished.")
    }
    readonly property string remaining: {
        const gone = (now - began) / 1000
        if (page !== "work" || installer.percent < 8 || gone < 15) return ""
        const minutes = Math.ceil(gone / installer.percent * (100 - installer.percent) / 60)
        return minutes <= 1 ? qsTr("About a minute left") : qsTr("About %1 minutes left").arg(minutes)
    }

    function whyNot(why) {
        return ({
            outside: qsTr("Plugged in from outside. Crumpet OS goes on a disk inside the device."),
            locked: qsTr("This disk can only be read."),
            raid: qsTr("Part of a RAID, where several disks hold the same system. Crumpet OS cannot go there."),
            small: qsTr("Too small. Crumpet OS needs more than %1.").arg(size(20 * 1073741824)),
            used: qsTr("In use right now."),
            elsewhere: qsTr("Crumpet OS is on another disk of this device, and two would get in each other's way.") })[why] || ""
    }
    function whyNotBeside(one) {
        return ({
            room: one.has.includes("Windows") ? qsTr("Not enough free space. In Windows, open Disk Management, shrink the largest volume by at least %1, then come back.").arg(size(33 * 1073741824))
                : qsTr("Not enough free space. At least %1 that belong to no partition are needed.").arg(size(33 * 1073741824)),
            old: qsTr("This disk is set up in an older way that has no room for another system."),
            raid: whyNot("raid"),
            unclear: qsTr("The list of partitions on this disk is damaged."),
            ours: qsTr("Crumpet OS, or a part of it such as its files, is already on this disk, and two would get in each other's way.") })[one.beside]
    }
    /// The easier way, where there is one: docs/OTHER-SYSTEMS.md.
    function restartsInto() {
        return setup.edition === "tv" ? qsTr("In Crumpet OS, hold Home and choose to restart into it. Or without Crumpet OS:") + " "
            : setup.edition === "desk" ? qsTr("In Crumpet OS, open “%1” among the apps. Or without Crumpet OS:").arg(qsTr("Restart into another system")) + " " : ""
    }
    function linesNow() {
        if (leaving) return []
        if (page === "language") return setup.languages.map(one => ({ id: one.id, label: one.name, likely: one.id === setup.language, run: () => { setup.setLanguage(one.id); window.open("what") } }))
        if (page === "what") return [
            { label: qsTr("Install Crumpet OS"), sign: "disk", about: qsTr("On a disk in this device. You choose which one."), run: () => window.open("where") },
            { label: qsTr("Try it first"), sign: "eye", about: qsTr("Starts from the stick and leaves this device as it is. What you do there is not kept, and it is slower."), run: () => window.leave("try") },
            { label: qsTr("Turn off"), sign: "power", run: () => window.leave("off") },
            ...(window.canRead ? [{ kind: "switch", label: qsTr("Read the screen aloud"), sign: "sound", value: aloud.on, run: () => aloud.on = !aloud.on }] : [])]
        if (page === "where") return whereLines()
        if (page === "advanced") return advancedLines()
        if (page === "parts") return partLines()
        if (page === "room") return [0, 32, 64, 128, 256, 512, 1000].map(gb => ({ kind: "choice", label: gb ? qsTr("At most %1").arg(size(gb * 1e9)) : qsTr("All that is free"), about: gb ? qsTr("The rest stays free, for another system for example.") : "",
            value: wants.files === gb, likely: wants.files === gb, run: () => { window.want("files", gb); window.open("advanced") } }))
        if (page === "check") return checkLines()
        if (page === "work") return ["writing", "checking", "starting"].map((step, at, all) => {
            const here = all.indexOf(installer.at)
            return { kind: "says", heard: at === here, sign: at < here ? "check" : at === here ? "right" : "timer", tint: at > here ? Look.dim : Look.accent,
                     label: [qsTr("Writing the system"), qsTr("Checking every part of it"), qsTr("Making it start by itself")][at] }
        })
        if (page === "done") return [
            { label: qsTr("Restart"), sign: "restart", run: () => window.leave("restart") },
            { label: qsTr("Turn off"), sign: "power", run: () => window.leave("off") },
            ...(notes.includes("order") ? [{ kind: "says", sign: "info", label: qsTr("If something else starts"), about: qsTr("This device did not put Crumpet OS first. Choose it in the device's start menu. Its key is often F12, F11, F8 or Esc, right after switching on.") }] : []),
            ...(how === "beside" && leftOn(disk) && !startGoes(disk) ? [{ kind: "says", sign: "info", label: qsTr("To start %1").arg(leftOn(disk)), about: restartsInto() + qsTr("Choose it in the device's start menu. Its key is often F12, F11, F8 or Esc, right after switching on.") }] : [])]
        return [ // failed
            { label: qsTr("Choose a disk again"), sign: "undo", run: () => window.open("where") },
            { label: qsTr("Turn off"), sign: "power", run: () => window.leave("off") },
            ...(failure && failure.detail ? [{ kind: "says", sign: "info", label: qsTr("What the device said"), about: failure.detail }] : [])]
    }
    function whereLines() {
        const again = { label: qsTr("Look again"), sign: "restart", run: () => { window.look(); window.turn() } }
        if (installer.looking) return [{ kind: "says", sign: "search", label: qsTr("One moment") }]
        const list = [], usable = installer.disks.filter(one => !one.why)
        for (const one of usable) {
            const its = onIt(one), left = leftOn(one), nextTo = left ? qsTr("Next to %1").arg(left) : qsTr("Use the free space"), gone = goneOn(one).length
            const before = how => planned(one, how) ? qsTr("You chose this before.") + " " : ""
            list.push({ kind: "head", label: named(one) + (its ? " · " + its : "") })
            const pick = how => () => { window.disk = one; window.how = how; window.open("check") }
            // Next to another one comes first, as nothing is lost by it.
            if (its && !one.beside) list.push({ label: nextTo, sign: gone ? "warning" : "plus", danger: gone > 0, likely: planned(one, "beside"),
                about: before("beside") + (gone ? qsTr("Deletes what you marked, and uses %1.").arg(size(one.free)) : qsTr("Uses the %1 that are free. Nothing is erased.").arg(size(one.free))), run: pick("beside") })
            list.push({ label: its ? qsTr("Use the whole disk") : qsTr("Use this disk"), sign: its ? "warning" : "disk", danger: its !== "", likely: planned(one, "whole"),
                about: before("whole") + (one.has.length ? qsTr("Erases %1 and every file on this disk.").arg(its) : its ? qsTr("Erases every file on this disk.") : qsTr("It is empty.")), run: pick("whole") })
            if (its && whyNotBeside(one)) list.push({ kind: "says", label: nextTo, sign: "info", about: whyNotBeside(one) })
        }
        if (!usable.length) list.push({ kind: "says", sign: "warning", label: qsTr("There is no disk here that Crumpet OS can go on.") }, again)
        // They are shown, so that nobody looks for one that seems to be missing.
        const others = installer.disks.filter(one => one.why)
        if (others.length) list.push({ kind: "head", label: qsTr("Cannot be used") }, ...others.map(one => ({ kind: "says", sign: "disk", label: named(one), about: whyNot(one.why) })))
        const chosen = [...(wants.remove.length ? [qsTr("Delete partitions") + ": " + qsTr("Marked: %1").arg(wants.remove.length)] : []), ...chosenLines()]
        list.push({ kind: "head", label: "" }, { kind: "go", label: qsTr("Advanced"), sign: "settings", about: chosen.length ? chosen.join("\n") : qsTr("Partitions, a passphrase, how it starts, a terminal"), run: () => window.open("advanced") })
        return list
    }
    /// What was changed there, in words.
    function chosenLines() {
        return [...(wants.outside ? [qsTr("Disks plugged in from outside")] : []),
            ...(wants.files ? [qsTr("Space for your files") + ": " + qsTr("At most %1").arg(size(wants.files * 1e9))] : []),
            ...(wants.passphrase ? [qsTr("A passphrase at every start")] : []),
            ...(wants.first ? [] : [qsTr("Does not start by itself")]),
            ...(wants.menu ? [qsTr("Shows the start menu")] : []),
            ...(wants.options ? [qsTr("Options for the kernel") + ": " + wants.options] : [])]
    }
    function advancedLines() {
        const again = page => () => window.open(page), set = name => () => window.want(name, !window.wants[name])
        return [
            { kind: "head", label: qsTr("Disks") },
            { kind: "go", label: qsTr("Delete partitions"), sign: "bin", about: wants.remove.length ? qsTr("Marked: %1").arg(wants.remove.length) : qsTr("Makes room next to what you keep."), run: again("parts") },
            { kind: "switch", label: qsTr("Disks plugged in from outside"), sign: "drive", about: qsTr("To have Crumpet OS on a USB disk, for example."), value: wants.outside, run: () => { const on = !window.wants.outside; window.want("outside", on); window.want("first", !on) } },
            { kind: "go", label: qsTr("Space for your files"), sign: "folder", about: wants.files ? qsTr("At most %1").arg(size(wants.files * 1e9)) : qsTr("All that is free"), run: again("room") },
            { kind: "switch", label: qsTr("A passphrase at every start"), sign: "lock", about: qsTr("Nobody can read your files without it, also not from a stolen device. It needs a keyboard. If you forget it, the files are lost."), value: wants.passphrase !== "", run: () => window.wants.passphrase ? window.want("passphrase", "") : window.askPassphrase("") },
            { kind: "head", label: qsTr("Starting") },
            { kind: "switch", label: qsTr("Start Crumpet OS by itself"), sign: "power", about: qsTr("Without this, choose it in the device's start menu."), value: wants.first, run: set("first") },
            { kind: "switch", label: qsTr("Show the start menu"), sign: "list", about: qsTr("For 5 seconds at every start. Otherwise hold the space bar."), value: wants.menu, run: set("menu") },
            { kind: "go", label: qsTr("Options for the kernel"), sign: "keyboard", about: wants.options || qsTr("Added to those that Crumpet OS has, also after updates."), run: () => window.askOptions() },
            { kind: "head", label: qsTr("By hand") },
            { kind: "go", label: qsTr("Open a terminal"), sign: "computer", about: qsTr("With administrator rights, and a keyboard. What you do there happens at once."), run: () => installer.then("shell") }]
    }
    function partLines() {
        if (installer.looking) return [{ kind: "says", sign: "search", label: qsTr("One moment") }]
        const list = []
        for (const one of installer.disks.filter(one => !one.why && one.beside !== "old" && one.parts.some(part => part.uuid))) {
            list.push({ kind: "head", label: named(one) })
            for (const part of one.parts.filter(part => part.uuid)) {
                const on = wants.remove.includes(part.uuid)
                list.push({ kind: "switch", label: partName(part), about: part.what === "start" ? qsTr("Other systems on this disk start from here.") : part.label && part.what !== "other" ? part.what : "", sign: "bin", tint: on ? Look.bad : undefined, value: on,
                    run: () => window.want("remove", on ? window.wants.remove.filter(id => id !== part.uuid) : [...window.wants.remove, part.uuid]) })
            }
        }
        return list.length ? list : [{ kind: "says", sign: "info", label: qsTr("There are no partitions here that can be deleted.") }]
    }
    function askPassphrase(first) {
        keyboard.from = lines
        keyboard.ask({ title: first ? qsTr("The same passphrase once more") : qsTr("A passphrase, 8 characters or more"), about: first ? "" : qsTr("With letters, digits and signs of an English keyboard: at the start, no other one is known yet."),
            secret: true, least: 8, leads: true, finish: qsTr("Done"), done: text => {
                if (!window.plain(text)) window.trouble = qsTr("Only letters, digits and signs of an English keyboard work there.")
                else if (!first) { window.askPassphrase(text); return }
                else if (first !== text) window.trouble = qsTr("Those were not the same. Try again.")
                else { window.trouble = ""; window.want("passphrase", text) }
                turned.restart()
            } })
    }
    function askOptions() {
        keyboard.from = lines
        keyboard.ask({ title: qsTr("Options for the kernel"), text: wants.options, leads: true, finish: qsTr("Done"), done: text => {
            if (plain(text) && text.length <= 500) { window.trouble = ""; window.want("options", text.trim()) }
            else window.trouble = qsTr("Only letters, digits and signs of an English keyboard work there.")
            turned.restart()
        } })
    }
    function checkLines() {
        const go = { label: careful ? how === "beside" ? qsTr("Delete and install") : qsTr("Erase and install") : qsTr("Install"), sign: careful ? "warning" : "check", danger: careful, run: () => window.install() }
        const other = { label: qsTr("Choose something else"), sign: "undo", run: () => window.open("where") }
        const its = onIt(disk), list = [{ kind: "says", sign: "disk", label: named(disk) }]
        if (how === "beside" && careful) list.push({ kind: "says", sign: "bin", tint: Look.bad, label: qsTr("Will be deleted, with all files there"), about: goneOn(disk).map(partName).join("\n") })
        if (how === "whole" && careful) list.push({ kind: "says", sign: "bin", tint: Look.bad, label: qsTr("Will be erased: %1").arg(its), about: qsTr("With all of its files, apps and settings.") })
        if (how === "beside" && leftOn(disk)) list.push(startGoes(disk)
            ? { kind: "says", sign: "warning", tint: Look.bad, label: qsTr("May no longer start: %1").arg(leftOn(disk)), about: qsTr("Its files stay, but you are deleting what starts it.") }
            : { kind: "says", sign: "check", label: qsTr("Stays as it is: %1").arg(leftOn(disk)) })
        const rest = installer.disks.filter(one => one.id !== disk.id)
        if (rest.length) list.push({ kind: "says", sign: "check", label: qsTr("Other disks stay as they are"), about: rest.map(named).join("\n") })
        if (how === "beside" && disk.locked) list.push({ kind: "says", sign: "lock", label: qsTr("Have your BitLocker key at hand"), about: qsTr("Windows may ask for it once. You find it in your Microsoft account.") })
        const chosen = chosenLines()
        if (chosen.length) list.push({ kind: "says", sign: "settings", label: qsTr("Advanced"), about: chosen.join("\n") })
        // OK pressed once too often must not erase anything.
        return [...list, ...(careful ? [other, go] : [go, other])]
    }
    function install() {
        began = now = Date.now()
        open("work")
        installer.put(disk, how, setup.language, aloud.on, more(how))
    }

    Connections {
        target: installer
        function onLooked() {
            if (installer.looking) return
            if (!window.plan && installer.plan && Object.keys(installer.plan).length) {
                window.follow(installer.plan)
                // Those disks were looked at without it.
                if (window.page === "where") { window.look(); return }
            }
            window.forgetGone()
            if (window.page === "where" || window.page === "parts") window.turn()
        }
        function onBack() { window.look() }
        function onDone(notes) { window.notes = notes; window.open("done") }
        function onFailed(what, why, detail) {
            if (what === "put") { window.failure = { why: why, detail: detail }; window.open("failed") }
            else if (what === "look") window.trouble = window.reason(why)
            else { window.leaving = ""; window.trouble = what === "try" ? qsTr("This device did not take that. Turn it off, and hold the space bar while it starts from the stick: there you can choose to try it.") : window.reason(why); window.turn() }
        }
    }
    // The second of two quick presses would answer a page that nobody has seen.
    Timer { id: turned; interval: window.unread }
    Timer { id: read; interval: window.toRead; onTriggered: installer.then("try") }
    Timer { interval: 1000; repeat: true; running: window.page === "work"; onTriggered: window.now = Date.now() }

    readonly property bool canRead: aloud.able || aloud.on || page === "language"
    property bool touched: false
    Offer {
        id: offer
        on: window.page === "language" && window.canRead
        touched: window.touched
        languages: [...setup.languages.filter(one => one.id === "en"), ...setup.languages.filter(one => one.id !== "en")]
        onWanted: {
            const here = setup.languages[Math.max(0, lines.currentIndex)]
            reader.first = here.title + ".\n" + here.how
            aloud.on = !aloud.on
        }
    }
    Reader {
        id: reader
        window: window.canRead ? window : null
        language: window.page === "language" ? setup.languages[Math.max(0, lines.currentIndex)].id : setup.language
    }

    Item {
        id: everything
        readonly property var spokenTitle: window.page === "language" ? [] : [window.heading, window.about, window.trouble]
        anchors.fill: parent
        LayoutMirroring.enabled: setup.rightToLeft
        LayoutMirroring.childrenInherit: true
        Image { anchors.fill: parent; visible: !Look.contrast; source: "image://glow/d9773e"; sourceSize.width: 640 }

        Column {
            id: words
            objectName: "words"
            spacing: 20 * Look.u
            anchors { left: parent.left; top: parent.top; margins: window.upright ? 48 * Look.u : window.edge }
            anchors.topMargin: window.upright ? 96 * Look.u : Math.max(window.edge, Math.min(300 * Look.u, parent.height * (bars.visible ? 0.16 : 0.28), backButton.y - 32 * Look.u - height))
            width: window.upright ? parent.width - 96 * Look.u : Math.min(660 * Look.u, parent.width * 0.36)
            Row {
                anchors.left: parent.left
                spacing: 12 * Look.u
                Repeater {
                    model: window.pages.length
                    Rectangle {
                        required property int index
                        readonly property bool here: index === window.pages.indexOf(window.advancedPages.includes(window.page) ? "where" : window.page)
                        width: (here ? 44 : 14) * Look.u; height: 14 * Look.u; radius: height / 2
                        color: here ? Look.accent : "#40ffffff"
                        Behavior on width { NumberAnimation { duration: Look.smooth } }
                    }
                }
            }
            Words { width: parent.width; text: window.heading; wrapMode: Text.Wrap; font { pixelSize: 56 * Look.u; weight: Font.Bold } }
            Words { width: parent.width; visible: text !== ""; text: window.about; color: Look.dim; wrapMode: Text.Wrap; font.pixelSize: 28 * Look.u }
            Words { width: parent.width; visible: text !== ""; text: window.trouble; color: Look.bad; wrapMode: Text.Wrap; font.pixelSize: 26 * Look.u }
            Words { width: parent.width; visible: offer.talking; text: qsTr("Press any button to silence the voice."); color: Look.accent; wrapMode: Text.Wrap; font.pixelSize: 28 * Look.u }
            Column {
                id: bars
                visible: window.page === "check" && window.disk !== null
                width: parent.width
                topPadding: 24 * Look.u
                spacing: 32 * Look.u
                DiskBar { width: parent.width; title: qsTr("Now"); pieces: window.disk ? window.piecesNow(window.disk) : [] }
                DiskBar { width: parent.width; title: qsTr("Afterwards"); pieces: window.disk ? window.piecesThen(window.disk, window.how) : [] }
            }
        }
        // How far it is, large enough to be read from the other end of the room.
        Column {
            id: far
            visible: window.page === "work"
            anchors { left: lines.left; right: lines.right; top: words.top }
            spacing: 28 * Look.u
            Words { text: installer.percent.toLocaleString(Qt.locale(setup.language), "f", 0) + " %"; font { pixelSize: 110 * Look.u; weight: Font.Bold; features: { "tnum": 1 } } }
            Rectangle {
                width: parent.width; height: 20 * Look.u; radius: height / 2
                color: "#26ffffff"
                border { width: Look.contrast ? 2 * Look.u : 0; color: Look.line }
                Rectangle {
                    anchors { left: parent.left; top: parent.top; bottom: parent.bottom }
                    width: Math.max(parent.height, parent.width * installer.percent / 100)
                    radius: height / 2
                    color: Look.accent
                    Behavior on width { NumberAnimation { duration: Look.slow } }
                }
            }
        }
        // Only needed by touch and mouse. A remote and a keyboard have a key for it.
        Rectangle {
            id: backButton
            objectName: "back"
            visible: ["what", "where", "check", ...window.advancedPages].includes(window.page) && !window.leaving
            anchors { left: parent.left; leftMargin: words.anchors.leftMargin; bottom: parent.bottom; bottomMargin: 48 * Look.u }
            width: backWords.width + 100 * Look.u; height: 84 * Look.u; radius: height / 2
            color: "#1affffff"
            Accessible.role: Accessible.Button
            Accessible.name: qsTr("Back")
            TapHandler { onTapped: window.back() }
            Row {
                anchors.centerIn: parent
                spacing: 12 * Look.u
                Sign { name: setup.rightToLeft ? "right" : "left"; size: 28 * Look.u; anchors.verticalCenter: parent.verticalCenter }
                Words { id: backWords; text: qsTr("Back") }
            }
        }
        Lines {
            id: lines
            objectName: "lines"
            readonly property real side: window.upright ? 48 * Look.u : window.edge
            anchors { right: parent.right; margins: side }
            y: far.visible ? far.y + far.height + 48 * Look.u : window.upright ? words.y + words.height + 48 * Look.u : window.edge
            height: (window.upright ? backButton.y - 32 * Look.u : parent.height - window.edge) - y
            width: window.upright ? parent.width - 2 * side : parent.width - words.width - 3 * window.edge
            readonly property bool first: window.page === "language"
            readonly property real fits: (height - spacing * (count - 1)) / Math.max(1, count)
            lineHeight: first ? Math.max(36 * Look.u, Math.min(84 * Look.u, fits)) : 84 * Look.u
            snug: first
            round: first && contentHeight <= height + 1
            list: window.linesNow()
            deaf: turned.running
            onBack: window.back()
            Keys.forwardTo: [ears]
        }
    }
    Item { id: ears; Keys.onPressed: event => { window.touched = true; event.accepted = false } }
    HoverHandler {
        // Where the pointer is at the start tells nothing.
        property var from: null
        onPointChanged: { if (!from) from = point.position; else if (Math.hypot(point.position.x - from.x, point.position.y - from.y) > 20) window.touched = true }
    }
    TapHandler { onPressedChanged: window.touched = true }
    Keyboard { id: keyboard; knows: setup }
    // For what was chosen when the stick was made.
    Component.onCompleted: { if (!setup.language) setup.setLanguage("en"); turn(); look() }
}
