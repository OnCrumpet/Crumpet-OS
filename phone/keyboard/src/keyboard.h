// The keyboard as the files in ui/ see it. It gives fingers to the board, and what comes out of
// that to the application.
#pragma once
#include "board.h"
#include "panel.h"
#include <QElapsedTimer>
#include <QPointer>
#include <QQuickWindow>
#include <QSettings>
#include <QTimer>

class Keyboard : public QObject
{
    Q_OBJECT
    /// Each with x, y, wide, high, kind, lower and upper.
    Q_PROPERTY(QVariantList keys READ keys NOTIFY keysChanged)
    Q_PROPERTY(QList<int> pressed READ pressed NOTIFY changed)
    Q_PROPERTY(int bubble READ bubble NOTIFY changed)
    Q_PROPERTY(QStringList choices READ choices NOTIFY changed)
    Q_PROPERTY(int chosen READ chosen NOTIFY changed)
    Q_PROPERTY(QRectF choicesPlace READ choicesPlace NOTIFY changed)
    Q_PROPERTY(bool upper READ upper NOTIFY changed)
    Q_PROPERTY(bool locked READ locked NOTIFY changed)
    Q_PROPERTY(bool sliding READ sliding NOTIFY changed)
    /// What Enter does here: "enter" for a new line, "go", or "done".
    Q_PROPERTY(QString enter READ enter NOTIFY changed)
    /// Emoji are shown. Then which page of how many, and which group: as its key says in `page`.
    Q_PROPERTY(bool emoji READ emoji NOTIFY keysChanged)
    Q_PROPERTY(int leaf READ leaf NOTIFY keysChanged)
    Q_PROPERTY(int leaves READ leaves NOTIFY keysChanged)
    Q_PROPERTY(QString group READ group NOTIFY keysChanged)
    Q_PROPERTY(double head READ head CONSTANT)
public:
    Keyboard(const QString &ours, InputMethod *method);
    /// The window whose touches are the keyboard's.
    void setWindow(QQuickWindow *window);
    bool eventFilter(QObject *window, QEvent *event) override;

    QVariantList keys() const;
    QList<int> pressed() const { return m_board.pressed(); }
    int bubble() const { return m_board.bubble(); }
    QStringList choices() const { return m_board.choices().texts; }
    int chosen() const { return m_board.choices().chosen; }
    QRectF choicesPlace() const { return m_board.choices().place; }
    bool upper() const { return m_board.shift() != Board::Off; }
    bool locked() const { return m_board.shift() == Board::Locked; }
    bool sliding() const { return m_board.sliding(); }
    QString enter() const;
    bool emoji() const { return leaves() > 0; }
    int leaf() const { return m_board.leaf().at; }
    int leaves() const { return m_board.leaf().of; }
    QString group() const { return m_board.group(); }
    double head() const { return 58; }
Q_SIGNALS:
    void keysChanged();
    void changed();

private:
    void fieldChanged();
    void setShown(bool shown);
    void size();
    void after();
    Emoji emojiList() const;
    Layout read(const QString &name) const;

    QString m_ours, m_theirs;
    InputMethod *m_method;
    Board m_board;
    QPointer<QQuickWindow> m_window;
    QSettings m_settings;
    QElapsedTimer m_clock;
    QTimer m_tick, m_gone;
    QList<Key> m_shownKeys;
    qint64 m_hidden = -10000;
    bool m_begins = false;
};
