import QtQuick

Text {
    color: Look.text
    font.family: Look.font
    font.pixelSize: 26 * Look.u
    textFormat: Text.PlainText
    elide: Text.ElideRight
    // In a mirrored page "left" is where lines begin, on the right, also for an English name.
    horizontalAlignment: LayoutMirroring.enabled ? Text.AlignLeft : undefined
}
