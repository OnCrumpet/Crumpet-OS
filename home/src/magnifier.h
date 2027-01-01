// The magnifier: KWin enlarges the whole picture, and shows the part of it where its pointer is (its effect
// "zoom", with MouseTracking=1 in session/kwinrc). KWin takes no number for it, only "one step more" and "one
// step less", so this counts the steps. ui/Magnified.qml decides what to look at.
#pragma once
#include <QObject>
#include <QSettings>

class Magnifier : public QObject
{
    Q_OBJECT
    /// KWin can do it here.
    Q_PROPERTY(bool able MEMBER m_able NOTIFY changed)
    /// Somebody uses it, so the quick menu has it.
    Q_PROPERTY(bool offered READ offered WRITE setOffered NOTIFY changed)
    /// 0 for as it is, up to `most`.
    Q_PROPERTY(int level READ level WRITE setLevel NOTIFY changed)
    Q_PROPERTY(int most MEMBER most CONSTANT)
    /// How much larger that is, 1 to 4.
    Q_PROPERTY(qreal zoom READ zoom NOTIFY changed)
public:
    static constexpr int most = 4;
    /// Each step, so that two of them are twice as large. It is also in session/kwinrc.
    static constexpr double step = 1.4142135623730951;
    explicit Magnifier(QObject *parent = nullptr);
    bool offered() const { return m_able && m_settings.value("magnifier", false).toBool(); }
    void setOffered(bool offered);
    int level() const { return m_able ? m_level : 0; }
    void setLevel(int level);
    qreal zoom() const { return sizeOf(level()); }
    Q_INVOKABLE static qreal sizeOf(int level);
    /// Asks KWin how large it is now: a keyboard can change that too, with the key with the logo and + or -.
    Q_INVOKABLE void look();
    /// The level in what KWin says about its effect, or -1 if it says nothing of that.
    static int levelIn(const QString &says);
Q_SIGNALS:
    void changed();

private:
    void press(const QString &what);
    bool m_able = false;
    int m_level = 0, m_turn = 0;
    QSettings m_settings;
};
