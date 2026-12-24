// The sound of a timer or an alarm. It is made here, out of a few notes, as the small sounds of the
// home screen are, and starts softly.
#pragma once
#include <QByteArray>
#include <QThread>
#include <atomic>

class Chime : public QThread
{
public:
    ~Chime() override { stop(); wait(1000); }
    void start();
    void stop();
    static constexpr int rate = 48000;
    /// The phrase that is played again and again, in 16 bits and one channel.
    static QByteArray phrase();

protected:
    void run() override;

private:
    std::atomic_bool m_on = false;
};
