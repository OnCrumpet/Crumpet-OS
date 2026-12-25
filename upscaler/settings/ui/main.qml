// SPDX-License-Identifier: GPL-3.0-only
import QtQuick
import QtQuick.Layouts
import QtQuick.Controls as QQC2
import org.kde.kirigami as Kirigami
import org.kde.bigscreen as Bigscreen

Bigscreen.ScrollablePage {
    id: root

    title: kcm.l("Sharper video")
    background: null
    leftPadding: Kirigami.Units.smallSpacing
    topPadding: Kirigami.Units.smallSpacing
    rightPadding: Kirigami.Units.smallSpacing
    bottomPadding: Kirigami.Units.smallSpacing

    onActiveFocusChanged: if (activeFocus) onSwitch.forceActiveFocus()

    readonly property var filters: ({
        fsrcnnx: kcm.l("Last video: the best filter (AI)."),
        anime4k: kcm.l("Last video: a lighter filter (AI)."),
        lanczos: kcm.l("Last video: the lightest filter (no AI).")
    })

    function said() {
        const s = kcm.state;
        if (kcm.full) {
            return kcm.l("This could not be kept. The storage may be full.");
        }
        if (!kcm.on) {
            return "";
        }
        if (s.video === undefined || s.broken) {
            return kcm.l("This does not work with the graphics chip in this device. Video plays as it always did.");
        }
        if (s.tooSlow) {
            return kcm.l("The graphics chip was too slow for the last video, so it played as it always did.");
        }
        if (!s.filter) {
            return kcm.l("Play a video full screen in Crumpet Browser, then come back here to see how it did.");
        }
        return (filters[s.filter] ?? "") + (s.milliseconds ? " " + Math.round(s.milliseconds) + " ms" : "");
    }

    ColumnLayout {
        KeyNavigation.left: root.KeyNavigation.left
        spacing: 0

        Bigscreen.SwitchDelegate {
            id: onSwitch
            text: kcm.l("Sharper video")
            description: kcm.l("Improves 1080p video in the browser on a 4K screen. The graphics chip works harder, so the device can get warmer.")
            checked: kcm.on
            onClicked: {
                kcm.on = checked;
                checked = Qt.binding(() => kcm.on);
            }
            KeyNavigation.down: compareSwitch
        }

        Bigscreen.SwitchDelegate {
            id: compareSwitch
            text: kcm.l("Show before and after")
            description: kcm.l("Left half as it was, right half sharper.")
            enabled: kcm.on
            checked: kcm.sideBySide
            onClicked: {
                kcm.sideBySide = checked;
                checked = Qt.binding(() => kcm.sideBySide);
            }
        }

        QQC2.Label {
            Layout.fillWidth: true
            Layout.margins: Kirigami.Units.gridUnit
            wrapMode: Text.WordWrap
            font.pixelSize: Bigscreen.Units.defaultFontPixelSize
            text: root.said()
        }
    }
}
