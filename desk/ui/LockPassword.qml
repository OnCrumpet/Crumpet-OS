// Whether the lock screen asks for a password, and which. The system keeps it, this only hands it on.
import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kcmutils as KCM
import org.kde.kirigami as Kirigami

KCM.SimpleKCM {
    id: page
    readonly property var lock: kcm.lock
    property bool waiting: false
    /// What is to be said when it worked.
    property string worked: ""
    readonly property bool enough: fresh.text.trim().length >= 4
    readonly property bool same: fresh.text === again.text

    function send(password, said) {
        answer.visible = false
        waiting = true
        worked = said
        lock.choose(password, lock.on ? old.text : "")
    }
    /// The page for a PIN never hears this one.
    function inWords(trouble) { return trouble === "A password needs 4 to 64 characters that can be typed." ? qsTr("A password needs 4 to 64 characters that can be typed.") : trouble }
    function change() {
        if (!set.enabled) return
        send(fresh.text, lock.on ? qsTr("The password was changed.") : qsTr("The lock screen now asks for this password."))
    }

    // It can be switched off elsewhere, in a terminal or on the repair screen.
    Connections { target: Qt.application; function onStateChanged() { if (Qt.application.state === Qt.ApplicationActive && !page.waiting) page.lock.look() } }
    Connections {
        target: page.lock
        function onChosen(trouble, wrong) {
            page.waiting = false
            answer.type = trouble ? Kirigami.MessageType.Error : Kirigami.MessageType.Positive
            answer.text = page.inWords(trouble) || page.worked
            answer.visible = true
            if (wrong) { old.clear(); old.forceActiveFocus() }
            if (!trouble) for (const field of [old, fresh, again]) field.clear()
        }
    }

    header: Kirigami.InlineMessage {
        id: answer
        objectName: "answer"
        position: Kirigami.InlineMessage.Position.Header
        showCloseButton: true
    }

    ColumnLayout {
        spacing: Kirigami.Units.largeSpacing

        QQC2.Label {
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            text: !page.lock.can ? qsTr("This system cannot keep a password for the lock screen.")
                : page.lock.on ? qsTr("The lock screen asks for your password, also when the computer starts or wakes up.")
                : qsTr("The lock screen opens without a password. Whoever sits down at the computer can use it.")
        }

        Kirigami.FormLayout {
            id: form
            enabled: page.lock.can && !page.waiting
            Kirigami.PasswordField {
                id: old
                visible: page.lock.on
                objectName: "old"
                Kirigami.FormData.label: qsTr("Password now:")
                // After a wrong one the others are still filled in.
                onAccepted: set.enabled ? page.change() : fresh.forceActiveFocus()
            }
            Kirigami.PasswordField {
                id: fresh
                objectName: "fresh"
                maximumLength: 64
                Kirigami.FormData.label: qsTr("New password:")
                onAccepted: again.forceActiveFocus()
            }
            Kirigami.PasswordField {
                id: again
                objectName: "again"
                maximumLength: 64
                Kirigami.FormData.label: qsTr("Once more:")
                onAccepted: page.change()
            }
            QQC2.Label {
                // Only once someone has typed that much, and not with each letter.
                text: fresh.text && !page.enough && !fresh.activeFocus ? qsTr("It needs at least 4 characters.")
                    : again.text && !page.same && again.text.length >= fresh.text.length ? qsTr("These two are not the same.") : " "
                color: Kirigami.Theme.negativeTextColor
            }
            RowLayout {
                QQC2.Button {
                    id: set
                    text: page.lock.on ? qsTr("Change the password") : qsTr("Ask for this password")
                    icon.name: "lock"
                    enabled: page.enough && page.same && (!page.lock.on || old.text)
                    onClicked: page.change()
                }
                QQC2.Button {
                    objectName: "no"
                    text: qsTr("Don't ask any more")
                    icon.name: "unlock"
                    visible: page.lock.on
                    enabled: old.text
                    onClicked: page.send("", qsTr("The lock screen opens without a password now."))
                }
            }
        }

        QQC2.Label {
            Layout.fillWidth: true
            Layout.topMargin: Kirigami.Units.largeSpacing
            wrapMode: Text.Wrap
            opacity: 0.8
            text: qsTr("If you forget it, the repair screen can switch it off. That takes an hour, in which anyone at the computer can cancel it, and your files stay.")
                + "\n\n" + qsTr("It keeps others out while you are away for a moment. It does not protect the files of a computer that was taken away.")
        }
        QQC2.Button {
            text: qsTr("When the screen locks")
            icon.name: "preferences-desktop-screensaver"
            onClicked: KCM.KCMLauncher.openSystemSettings("kcm_screenlocker")
        }
    }
}
