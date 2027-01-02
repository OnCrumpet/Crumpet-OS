// Which drive, for what, and what it is called. Then it asks once more, and says how it went.
import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

QQC2.Pane {
    id: page
    padding: Kirigami.Units.largeSpacing * 2
    /// A device to start with, such as /dev/sdb1.
    property string wanted: ""
    readonly property string title: qsTr("Format a stick or memory card")
    /// choose, sure, working, worked or failed
    property string step: "choose"
    property var list: []
    property bool looked: false
    property bool can: true
    /// The id of one in the list. It is another one once the drive was changed for a different one.
    property string chosen: ""
    readonly property var stick: list.find(one => one.id === chosen) ?? null
    property string trouble: ""
    signal done()

    readonly property var kinds: [
        {id: "exfat", text: qsTr("Everything: Windows, Mac, Linux, newer TVs and cameras"), note: "exFAT"},
        {id: "fat", text: qsTr("Older devices, such as car radios. No file over 4 GB"), note: "FAT32"},
        {id: "ext4", text: qsTr("Only Linux computers"), note: "ext4"}
    ].filter(one => one.id !== "fat" || !stick || stick.size < 2e12)
    readonly property string kind: (kinds[which.currentIndex] ?? kinds[0]).id

    function size(bytes) { return Qt.locale().formattedDataSize(bytes, bytes < 1e10 ? 1 : 0, Locale.DataSizeSIFormat) }
    readonly property bool twin: stick && list.some(one => one !== stick && one.id !== stick.id && called(one) === called(stick) && about(one) === about(stick))
    function part(one) { return one.label || qsTr("Part without a name") }
    function named(one) { return one.parts.some(each => each.label) }
    function called(one) { return named(one) ? one.parts.map(part).join(", ") : one.model || qsTr("Drive without a name") }
    function about(one) {
        return [named(one) ? one.model : "", size(one.size), one.locked ? qsTr("locked, nothing can be written to it") : ""].filter(part => part).join(" · ")
    }
    function back() {
        if (step === "sure" || step === "failed") step = "choose"
        else if (step !== "working") done()
    }
    function begin() {
        if (!stick) return
        const id = stick.id
        step = "working"
        drives.format(id, kind, label.text.trim())
    }
    onStepChanged: if (step === "sure") no.forceActiveFocus()

    Connections {
        target: drives
        function onFound(worked, list) {
            page.looked = true
            page.can = worked
            // It asks every other second, and a list that is made anew loses the keyboard's place.
            if (JSON.stringify(list) !== JSON.stringify(page.list)) page.list = list
            if (page.wanted) {
                page.chosen = list.find(one => one.devices.includes(page.wanted) && !one.locked)?.id ?? ""
                page.wanted = ""
            }
            if (page.step !== "choose" && page.step !== "sure") return
            if (!page.stick) {
                page.step = "choose"
                page.chosen = ""
            }
        }
        function onFormatted(trouble) {
            page.trouble = trouble
            page.step = trouble ? "failed" : "worked"
            page.chosen = ""
        }
    }
    Timer { interval: 2000; repeat: true; triggeredOnStart: true; running: page.step === "choose" || page.step === "sure"; onTriggered: drives.look() }

    contentItem: ColumnLayout {
        spacing: Kirigami.Units.largeSpacing

        // ---- choose
        QQC2.Label {
            visible: page.step === "choose"
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            text: !page.looked ? " " : !page.can ? qsTr("The drives could not be looked up.")
                : page.list.length ? qsTr("Which one? Everything on it will be erased.") : qsTr("Plug in a stick, a memory card or a disk. Disks built into this computer are not shown here.")
        }
        ColumnLayout {
            visible: page.step === "choose" && page.list.length
            spacing: 0
            Repeater {
                model: page.list
                QQC2.RadioDelegate {
                    required property var modelData
                    objectName: "drive " + modelData.id
                    Layout.fillWidth: true
                    enabled: !modelData.locked
                    autoExclusive: false // The line below sees to it.
                    checked: page.chosen === modelData.id
                    onClicked: page.chosen = modelData.id
                    Accessible.name: page.called(modelData) + ", " + page.about(modelData)
                    contentItem: ColumnLayout {
                        spacing: 0
                        QQC2.Label { Layout.fillWidth: true; elide: Text.ElideRight; textFormat: Text.PlainText; text: page.called(modelData) }
                        QQC2.Label { Layout.fillWidth: true; elide: Text.ElideRight; textFormat: Text.PlainText; text: page.about(modelData); opacity: 0.7; font: Kirigami.Theme.smallFont }
                    }
                }
            }
        }
        QQC2.Label { visible: which.visible; Layout.fillWidth: true; wrapMode: Text.Wrap; text: qsTr("What will it be used with?") }
        QQC2.ComboBox {
            id: which
            objectName: "which"
            visible: page.step === "choose" && page.list.length
            Layout.fillWidth: true
            model: page.kinds.map(one => one.text + " (" + one.note + ")")
            // A change of the list puts it back to the first.
            onModelChanged: currentIndex = 0
            Accessible.name: qsTr("What will it be used with?")
        }
        QQC2.Label { visible: which.visible; Layout.fillWidth: true; wrapMode: Text.Wrap; text: qsTr("Its name, if you like:") }
        QQC2.TextField {
            id: label
            objectName: "label"
            visible: which.visible
            Layout.fillWidth: true
            maximumLength: 11
            // What the oldest kind can keep, so that a name does not become wrong when another kind is chosen.
            validator: RegularExpressionValidator { regularExpression: /[A-Za-z0-9 _-]*/ }
            Accessible.name: qsTr("Its name, if you like:")
            onAccepted: if (next.enabled) next.clicked()
        }

        // ---- sure, working, and how it went
        Kirigami.Icon {
            visible: page.step !== "choose" && page.step !== "working"
            Layout.alignment: Qt.AlignHCenter
            Layout.preferredWidth: Kirigami.Units.iconSizes.huge
            Layout.preferredHeight: Kirigami.Units.iconSizes.huge
            source: page.step === "sure" ? "dialog-warning" : page.step === "worked" ? "dialog-positive" : "dialog-error"
        }
        QQC2.BusyIndicator { visible: page.step === "working"; running: visible; Layout.alignment: Qt.AlignHCenter }
        QQC2.Label {
            objectName: "said"
            visible: page.step !== "choose"
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.Wrap
            textFormat: Text.PlainText
            text: {
                switch (page.step) {
                case "sure": return page.stick ? qsTr("Everything on this drive will be erased, and nothing can bring it back:") + "\n\n" + page.called(page.stick) + "\n" + page.about(page.stick)
                    // Somebody may have meant only one of them.
                    + (page.stick.parts.length > 1 ? "\n" + page.stick.parts.map(each => "\n" + page.part(each) + " · " + page.size(each.size)).join("") : "")
                    + (page.twin ? "\n\n" + qsTr("Another drive looks just the same. Unplug it first, so that it can't be the wrong one.") : "") : ""
                case "working": return qsTr("Formatting. Leave it plugged in.")
                case "worked": return qsTr("It is ready. You can use it now, or pull it out.")
                case "failed": break
                default: return ""
                }
                switch (page.trouble) {
                case "gone": return qsTr("It is not there any more. Nothing was erased.")
                case "busy": return qsTr("Something on it is still open. Close it and try again. Nothing was erased.")
                case "locked": return qsTr("It is locked, so nothing was erased. Many memory cards have a small switch at the side.")
                default: return qsTr("It did not work, and what was on it may be gone. Try once more. If it fails again, the drive is probably worn out.")
                }
            }
        }

        Item { Layout.fillHeight: true }
        RowLayout {
            visible: page.step !== "working"
            Item { Layout.fillWidth: true }
            QQC2.Button {
                id: no
                objectName: "no"
                text: page.step === "choose" ? qsTr("Cancel") : page.step === "worked" ? qsTr("Close") : qsTr("Back")
                Keys.onReturnPressed: clicked()
                Keys.onEnterPressed: clicked()
                onClicked: page.back()
            }
            QQC2.Button {
                id: next
                objectName: "next"
                visible: page.step === "choose" && page.list.length
                enabled: page.stick && !page.stick.locked
                text: qsTr("Next")
                onClicked: page.step = "sure"
            }
            QQC2.Button {
                objectName: "erase"
                visible: page.step === "sure"
                enabled: !page.twin
                icon.name: "edit-delete"
                text: qsTr("Erase and format")
                onClicked: page.begin()
            }
        }
    }
}
