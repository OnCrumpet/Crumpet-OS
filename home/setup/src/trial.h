// A few notes out of one output, so that somebody hears where the sound comes from. They are made
// here, as the alarm of the weather app is, and need no file.
#pragma once
#include <QByteArray>
#include <QThread>
#include <atomic>

class Trial : public QThread
{
    Q_OBJECT
public:
    ~Trial() override { stop(); wait(2000); }
    /// `output` is the sound server's name for it.
    Q_INVOKABLE void play(const QString &output);
    Q_INVOKABLE void stop() { m_on = false; }
    static constexpr int rate = 48000;
    /// In 16 bits and one channel, which the sound server plays on both sides.
    static QByteArray notes();

protected:
    void run() override;

private:
    QByteArray m_output;
    std::atomic_bool m_on = false;
};
