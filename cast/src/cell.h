// A way to the screen for a program that is locked in. KWin sees by it that the program is not one
// of ours: it may show a window, and neither press keys nor look at other windows.
#pragma once
#include <QObject>
#include <QString>

class Cell : public QObject
{
    Q_OBJECT
public:
    explicit Cell(QObject *parent = nullptr);
    ~Cell() override;
    /// The socket to give to the program. Empty if KWin offers no such thing.
    QString place() const { return m_place; }

private:
    QString m_place;
    int m_door = -1, m_ends[2] = {-1, -1};
};
