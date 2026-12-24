// Words of one line that are as high in every script. Arabic and Hindi letters come from fonts
// whose lines are much higher, and would push each other out of a card.
import QtQuick
import "../ui"

Words {
    lineHeightMode: Text.FixedHeight
    lineHeight: Math.round(font.pixelSize * 1.25)
}
