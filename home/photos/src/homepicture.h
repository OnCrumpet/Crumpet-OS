// Puts a photo behind the home screen: a copy of its own, so that it stays when the stick is pulled out or the photo is deleted.
#pragma once
#include <QObject>
#include <functional>

class HomePicture : public QObject
{
    Q_OBJECT
public:
    using QObject::QObject;
    /// `turn` is how often it was turned to the right. The answer comes with `done`.
    Q_INVOKABLE void use(const QString &path, int turn);
Q_SIGNALS:
    void done(bool well);
private:
    bool m_busy = false;
    std::function<void()> m_next; ///< what was asked for meanwhile: only the last counts
};
