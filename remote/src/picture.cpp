#include "picture.h"
#include <QPainter>
#include <cmath>
#include <qrencode.h>

Picture::Picture(QQuickItem *parent)
    : QQuickPaintedItem(parent)
{
    connect(this, &Picture::textChanged, this, [this] { update(); });
}

void Picture::paint(QPainter *painter)
{
    QRcode *code = m_text.isEmpty() ? nullptr : QRcode_encodeString(m_text.toUtf8().constData(), 0, QR_ECLEVEL_M, QR_MODE_8, 1);
    if (!code)
        return;
    // Whole dots, with the empty edge of four of them that cameras need.
    const int dots = code->width + 8, dot = std::max(1, int(std::min(width(), height()) / dots));
    const int left = (int(width()) - dot * dots) / 2, top = (int(height()) - dot * dots) / 2;
    for (int y = 0; y < code->width; ++y)
        for (int x = 0; x < code->width; ++x)
            if (code->data[y * code->width + x] & 1)
                painter->fillRect(left + (x + 4) * dot, top + (y + 4) * dot, dot, dot, Qt::black);
    QRcode_free(code);
}
