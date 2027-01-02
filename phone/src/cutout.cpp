#include "cutout.h"
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QScreen>
#include <QStandardPaths>
#include <QSvgRenderer>

using namespace Qt::StringLiterals;

Cutout::Panel Cutout::read(const QByteArray &json)
{
    const QJsonObject said = QJsonDocument::fromJson(json).object();
    Panel panel{{said["x-res"_L1].toInt(), said["y-res"_L1].toInt()}, {}};
    if (panel.size.isEmpty())
        return {};
    for (const QJsonValue &one : said["cutouts"_L1].toArray()) {
        // An outline as SVG draws it. Qt can measure that.
        const QString path = one["path"_L1].toString().toHtmlEscaped();
        const QSvgRenderer drawing(u"<svg xmlns='http://www.w3.org/2000/svg'><path id='hole' d='%1'/></svg>"_s.arg(path).toUtf8());
        const QRectF hole = drawing.boundsOnElement(u"hole"_s) & QRectF({}, panel.size);
        // A wrong file must not take the screen away. The largest notch there is, is far smaller.
        const double deep = std::min({hole.bottom(), panel.size.height() - hole.top(), hole.right(), panel.size.width() - hole.left()});
        if (hole.isEmpty() || deep > panel.size.height() / 8.0)
            return {};
        panel.holes << hole;
    }
    return panel;
}

QList<QRectF> Cutout::on(const Panel &panel, QSizeF screen, int turned)
{
    if (panel.size.isEmpty() || screen.isEmpty())
        return {};
    const QSizeF built = turned % 2 ? screen.transposed() : screen;
    const double x = built.width() / panel.size.width(), y = built.height() / panel.size.height();
    // Another screen than the one that is built in.
    if (std::abs(x / y - 1) > 0.02)
        return {};
    QList<QRectF> holes;
    for (const QRectF &hole : panel.holes) {
        const QRectF r(hole.x() * x, hole.y() * y, hole.width() * x, hole.height() * y);
        switch (turned) {
        case 1: // The picture is turned against the clock, for a phone that was turned with it. Its top is on the right now.
            holes << QRectF(built.height() - r.bottom(), r.x(), r.height(), r.width());
            break;
        case 2:
            holes << QRectF(built.width() - r.right(), built.height() - r.bottom(), r.width(), r.height());
            break;
        case 3:
            holes << QRectF(r.y(), built.width() - r.right(), r.height(), r.width());
            break;
        default:
            holes << r;
        }
    }
    return holes;
}

QString Cutout::ownFile()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + u"/crumpet-phone/screen.json"_s;
}

QString Cutout::file(const QString &own, const QString &ours, const QString &names)
{
    if (QFileInfo::exists(own))
        return own;
    QFile said(names);
    if (!said.open(QIODevice::ReadOnly))
        return {};
    // The exact one first, then what it is made of. Each ends with a zero.
    for (const QByteArray &name : said.readAll().split('\0')) {
        const QString file = ours + u'/' + QString::fromLatin1(name) + u".json"_s;
        if (!name.isEmpty() && !name.contains('/') && QFile::exists(file))
            return file;
    }
    return {};
}

Cutout::Cutout(const QString &file, QObject *parent)
    : QObject(parent)
{
    if (file.isEmpty())
        return;
    // Whatever else lies there, such as a pipe, would keep the page for emergency calls waiting for ever.
    const QFileInfo what(file);
    QFile said(file);
    if (what.isFile() && what.size() <= 65536 && said.open(QIODevice::ReadOnly))
        m_panel = read(said.readAll());
    if (m_panel.size.isEmpty())
        qWarning("%s does not describe a screen", qPrintable(file));
}

void Cutout::follow(const QScreen *screen)
{
    connect(screen, &QScreen::geometryChanged, this, [this](const QRect &now) { set(now.size(), m_turned); });
    set(screen->geometry().size(), m_turned);
}

void Cutout::setTurned(int turned)
{
    set(m_screen, turned);
}

void Cutout::set(QSizeF screen, int turned)
{
    m_screen = screen;
    m_turned = turned;
    double top = 0, left = 0, right = 0;
    QVariantList holes;
    for (const QRectF &hole : on(m_panel, screen, turned)) {
        const double above = hole.bottom(), below = screen.height() - hole.top(), before = hole.right(), after = screen.width() - hole.left();
        // One in a corner is near two edges. It belongs to a short one, as that is where there is room to give away.
        const bool tall = screen.height() > screen.width();
        const double end = std::max(screen.height(), screen.width()) / 8;
        const double first = tall ? above : before, last = tall ? below : after;
        // By name: where a hole is as far from two edges, the distance does not say which one was meant.
        enum { Above, Below, Before, After } edge = Above;
        if (first <= end && first <= last) {
            edge = tall ? Above : Before;
        } else if (last <= end) {
            edge = tall ? Below : After;
        } else {
            const double least = std::min({above, below, before, after});
            edge = least == above ? Above : least == below ? Below : least == before ? Before : After;
        }
        switch (edge) {
        case Above:
            top = std::max(top, above);
            holes << hole;
            break;
        case Before:
            left = std::max(left, before);
            break;
        case After:
            right = std::max(right, after);
            break;
        case Below:
            break;
        }
    }
    if (top == m_top && left == m_left && right == m_right && holes == m_holes)
        return;
    m_top = top;
    m_left = left;
    m_right = right;
    m_holes = holes;
    Q_EMIT changed();
}

int Cutout::bar(qreal unit) const
{
    return qRound(std::max(30 * unit, m_top ? m_top + 4 * unit : 0));
}
