// A wall around the programs that open what strangers made: stations on the internet and songs on a stick. In
// there they find the system's programs, and what they are given. Not the person's files, nor other programs.
#pragma once
#include <QObject>
#include <QStringList>

class QProcess;

namespace cell {

/// What to put before a program. FOLDERS can be read. NET: it may use the internet. SOUND: the folder of sound() or "".
QStringList around(const QStringList &folders, bool net, const QString &sound);

/// A way to the loudspeakers that leads nowhere else: the session's own would let a program record, too.
class Sound : public QObject
{
    Q_OBJECT
public:
    /// SETTINGS says what it allows.
    explicit Sound(const QString &settings, QObject *parent = nullptr) : QObject(parent), m_settings(settings) {}
    ~Sound() override;
    /// The folder to give to the program, or "" when there is no sound.
    QString open();
private:
    const QString m_settings;
    QProcess *m_process = nullptr;
};

}
