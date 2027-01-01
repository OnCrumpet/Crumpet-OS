// The window of "Restart into another system" on the desk. It gets what crumpet-os-switch lists, "gone", "failed" or
// "refused", and ends with 10 for the first system, 11 for the second. Anything else is no choice.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ApplicationWindow {
    id: window
    readonly property string told: Qt.application.arguments[Qt.application.arguments.length - 1]
    readonly property bool trouble: ["gone", "failed", "refused"].includes(told)
    readonly property var others: trouble ? [] : JSON.parse(told)
    readonly property var words: all[Qt.locale().name.split("_")[0]] || all.en
    readonly property var all: ({
        en: {"into": "Restart into %1", "title": "Restart into another system", "once": "Only this time. After that, this device starts as usual.", "save": "Save what is open first.", "none": "No other system was found on this device.", "gone": "This system is not there any more.", "failed": "This device does not let another system be chosen from here. Its own start menu can: the key is often F12, F11, F8 or Esc, right after switching on.", "refused": "This device could not be restarted from here. Perhaps somebody else is signed in, or a program is keeping it on."},
        de: {"into": "Mit %1 neu starten", "title": "Mit einem anderen System neu starten", "once": "Nur dieses Mal. Danach startet dieses Gerät wie gewohnt.", "save": "Speichere vorher, was offen ist.", "none": "Auf diesem Gerät wurde kein anderes System gefunden.", "gone": "Dieses System ist nicht mehr da.", "failed": "Auf diesem Gerät lässt sich von hier aus kein anderes System wählen. Das geht im Startmenü des Geräts: Die Taste dafür ist oft F12, F11, F8 oder Esc, gleich nach dem Einschalten.", "refused": "Dieses Gerät ließ sich von hier aus nicht neu starten. Vielleicht ist noch jemand angemeldet, oder ein Programm verhindert es."},
        es: {"into": "Reiniciar con %1", "title": "Reiniciar con otro sistema", "once": "Solo esta vez. Después, este dispositivo se inicia como siempre.", "save": "Guarda antes lo que tengas abierto.", "none": "No se encontró otro sistema en este dispositivo.", "gone": "Este sistema ya no está.", "failed": "Este dispositivo no permite elegir otro sistema desde aquí. Se puede en su propio menú de inicio: la tecla suele ser F12, F11, F8 o Esc, justo después de encenderlo.", "refused": "No se pudo reiniciar este dispositivo desde aquí. Quizá haya otra persona con la sesión iniciada o un programa lo mantenga encendido."},
        fr: {"into": "Redémarrer avec %1", "title": "Redémarrer avec un autre système", "once": "Seulement cette fois. Ensuite, cet appareil démarre comme d'habitude.", "save": "Enregistrez d'abord ce qui est ouvert.", "none": "Aucun autre système n'a été trouvé sur cet appareil.", "gone": "Ce système n'est plus là.", "failed": "Cet appareil ne permet pas de choisir un autre système d'ici. Son propre menu de démarrage le permet : la touche est souvent F12, F11, F8 ou Échap, juste après l'allumage.", "refused": "Cet appareil n'a pas pu être redémarré d'ici. Quelqu'un d'autre a peut-être une session ouverte, ou un programme le garde allumé."},
        it: {"into": "Riavvia con %1", "title": "Riavvia con un altro sistema", "once": "Solo questa volta. Dopo, questo dispositivo si avvia come al solito.", "save": "Prima salva quello che è aperto.", "none": "Su questo dispositivo non è stato trovato nessun altro sistema.", "gone": "Questo sistema non c'è più.", "failed": "Questo dispositivo non permette di scegliere un altro sistema da qui. Si può fare nel suo menu di avvio: il tasto è spesso F12, F11, F8 o Esc, subito dopo l'accensione.", "refused": "Non è stato possibile riavviare questo dispositivo da qui. Forse un'altra persona ha una sessione aperta o un programma lo tiene acceso."},
        pt: {"into": "Reiniciar no %1", "title": "Reiniciar em outro sistema", "once": "Só desta vez. Depois, este aparelho inicia como sempre.", "save": "Salve antes o que estiver aberto.", "none": "Nenhum outro sistema foi encontrado neste aparelho.", "gone": "Este sistema não está mais aqui.", "failed": "Este aparelho não permite escolher outro sistema daqui. O menu de inicialização dele permite: a tecla costuma ser F12, F11, F8 ou Esc, logo depois de ligar.", "refused": "Não foi possível reiniciar este aparelho daqui. Talvez outra pessoa esteja com a sessão aberta ou um programa o mantenha ligado."},
        ru: {"into": "Перезагрузить и запустить %1", "title": "Перезагрузить и запустить другую систему", "once": "Только в этот раз. Потом это устройство запускается как обычно.", "save": "Сначала сохраните всё, что открыто.", "none": "На этом устройстве не найдено другой системы.", "gone": "Этой системы здесь больше нет.", "failed": "На этом устройстве нельзя выбрать другую систему отсюда. Это можно сделать в его собственном меню загрузки: чаще всего клавиша F12, F11, F8 или Esc, сразу после включения.", "refused": "Не удалось перезагрузить это устройство отсюда. Возможно, в системе работает кто-то ещё или какая-то программа не даёт его выключить."},
        ja: {"into": "再起動して %1 を起動", "title": "再起動して別のシステムを起動", "once": "今回だけです。その次からは、このデバイスはいつもどおりに起動します。", "save": "開いているものを先に保存してください。", "none": "このデバイスに別のシステムは見つかりませんでした。", "gone": "このシステムはもうありません。", "failed": "このデバイスでは、ここから別のシステムを選べません。デバイス自体の起動メニューで選べます。電源を入れた直後に押すキーは、多くの場合 F12、F11、F8、Esc のいずれかです。", "refused": "ここからこのデバイスを再起動できませんでした。ほかの人がサインインしているか、プログラムが電源を切らないようにしている可能性があります。"},
        ko: {"into": "다시 시작하여 %1 실행", "title": "다시 시작하여 다른 시스템 실행", "once": "이번 한 번만입니다. 그다음부터 이 기기는 평소처럼 시작됩니다.", "save": "열려 있는 것을 먼저 저장하세요.", "none": "이 기기에서 다른 시스템을 찾지 못했습니다.", "gone": "이 시스템은 더 이상 없습니다.", "failed": "이 기기에서는 여기서 다른 시스템을 선택할 수 없습니다. 기기 자체의 시작 메뉴에서는 선택할 수 있습니다. 켠 직후에 누르는 키는 보통 F12, F11, F8 또는 Esc입니다.", "refused": "여기서 이 기기를 다시 시작할 수 없었습니다. 다른 사람이 로그인해 있거나 프로그램이 기기를 켜 두고 있을 수 있습니다."},
        zh: {"into": "重新启动到 %1", "title": "重新启动到其他系统", "once": "仅此一次。之后此设备照常启动。", "save": "请先保存已打开的内容。", "none": "在此设备上没有找到其他系统。", "gone": "这个系统已经不在了。", "failed": "此设备不允许在这里选择其他系统。可以在设备自己的启动菜单中选择：按键通常是 F12、F11、F8 或 Esc，开机后立即按下。", "refused": "无法从这里重新启动此设备。可能有其他人已登录，或者有程序让它保持开机。"},
        hi: {"into": "रीस्टार्ट करके %1 चलाएँ", "title": "रीस्टार्ट करके दूसरा सिस्टम चलाएँ", "once": "सिर्फ़ इस बार। उसके बाद यह डिवाइस हमेशा की तरह शुरू होगा।", "save": "पहले जो खुला है उसे सेव कर लें।", "none": "इस डिवाइस पर कोई दूसरा सिस्टम नहीं मिला।", "gone": "यह सिस्टम अब यहाँ नहीं है।", "failed": "इस डिवाइस पर यहाँ से दूसरा सिस्टम नहीं चुना जा सकता। डिवाइस के अपने स्टार्ट मेन्यू से चुन सकते हैं: चालू करने के तुरंत बाद दबाने वाला बटन अक्सर F12, F11, F8 या Esc होता है।", "refused": "इस डिवाइस को यहाँ से रीस्टार्ट नहीं किया जा सका। हो सकता है कि कोई और साइन इन हो, या कोई प्रोग्राम इसे चालू रख रहा हो।"},
        ar: {"into": "إعادة التشغيل إلى %1", "title": "إعادة التشغيل إلى نظام آخر", "once": "هذه المرة فقط. بعد ذلك يبدأ هذا الجهاز كالمعتاد.", "save": "احفظ أولًا ما هو مفتوح.", "none": "لم يُعثر على نظام آخر على هذا الجهاز.", "gone": "لم يعد هذا النظام موجودًا.", "failed": "لا يسمح هذا الجهاز باختيار نظام آخر من هنا. يمكن ذلك من قائمة بدء التشغيل الخاصة بالجهاز: غالبًا ما يكون المفتاح F12 أو F11 أو F8 أو Esc، بعد التشغيل مباشرة.", "refused": "تعذّرت إعادة تشغيل هذا الجهاز من هنا. ربما سجّل شخص آخر الدخول، أو يُبقيه برنامج ما قيد التشغيل."}
    })
    LayoutMirroring.enabled: Qt.locale().textDirection === Qt.RightToLeft
    LayoutMirroring.childrenInherit: true
    title: words.title
    visible: true
    width: 480
    height: tall
    readonly property int tall: inside.implicitHeight + 48
    minimumWidth: 480; maximumWidth: 480
    minimumHeight: tall; maximumHeight: tall
    Shortcut { sequences: [StandardKey.Cancel]; onActivated: Qt.exit(0) }
    ColumnLayout {
        id: inside
        anchors { left: parent.left; right: parent.right; top: parent.top; margins: 24 }
        spacing: 12
        Label {
            Layout.fillWidth: true
            Layout.bottomMargin: 6
            wrapMode: Text.Wrap
            textFormat: Text.PlainText
            text: window.trouble ? window.words[window.told] : window.others.length ? window.words.once + " " + window.words.save : window.words.none
        }
        Repeater {
            model: window.others
            Button {
                required property var modelData
                required property int index
                Layout.fillWidth: true
                // Not ready to be pressed: the restart comes at once. An "&" would underline a letter.
                text: (window.words.into.arg(modelData.name) + (window.others.length > 1 && modelData.disk ? " (" + modelData.disk + ")" : "")).replace(/&/g, "&&")
                icon.name: "system-reboot"
                onClicked: Qt.exit(10 + index)
            }
        }
    }
}
