// Where the camera looks through the screen: a hole or a notch. Nothing that somebody has to read or touch may lie there.
//
// Linux does not say where it is, so each phone needs a file about it. These have the form that Phosh's gmobile uses, so that
// one can serve both. What there is and how to add one: docs/PHONE-SCREENS.md.
#pragma once
#include <QList>
#include <QObject>
#include <QRectF>
#include <QSize>
#include <QVariantList>

class QScreen;

class Cutout : public QObject
{
    Q_OBJECT
    /// How far what is cut out reaches in from each edge of the screen as it stands now, in the units of a window. 0 where there
    /// is nothing. Not for the lower edge: the strip is there, and a phone is upside down only for a moment.
    Q_PROPERTY(qreal top READ top NOTIFY changed)
    Q_PROPERTY(qreal left READ left NOTIFY changed)
    Q_PROPERTY(qreal right READ right NOTIFY changed)
    /// Those at the upper edge, as rectangles.
    Q_PROPERTY(QVariantList holes READ holes NOTIFY changed)
public:
    struct Panel {
        QSize size;          ///< as it was built in, in pixels
        QList<QRectF> holes; ///< the same
    };
    /// What such a file says. Without holes if it cannot be right.
    static Panel read(const QByteArray &json);
    /// The same holes on a screen of this size that is turned by so many quarters, counted as Wayland does.
    static QList<QRectF> on(const Panel &panel, QSizeF screen, int turned);
    /// The file about this phone: the one of whoever owns it, or ours for one of the names that the kernel has for it. "" if there is none.
    static QString file(const QString &own = ownFile(), const QString &ours = QStringLiteral(SCREENS_DIR),
                        const QString &names = QStringLiteral("/sys/firmware/devicetree/base/compatible"));

    /// ~/.config/crumpet-phone/screen.json, as /etc is part of the read-only system.
    static QString ownFile();

    explicit Cutout(const QString &file = Cutout::file(), QObject *parent = nullptr);
    void follow(const QScreen *screen);
    void setTurned(int turned);
    void set(QSizeF screen, int turned);

    qreal top() const { return m_top; }
    qreal left() const { return m_left; }
    qreal right() const { return m_right; }
    QVariantList holes() const { return m_holes; }
    /// How high the bar at the top is: 30 of the phone's units, or as much as keeps the hole inside it. Bar.qml asks this too.
    Q_INVOKABLE int bar(qreal unit) const;
Q_SIGNALS:
    void changed();

private:
    Panel m_panel;
    QSizeF m_screen;
    int m_turned = 0;
    qreal m_top = 0, m_left = 0, m_right = 0;
    QVariantList m_holes;
};
