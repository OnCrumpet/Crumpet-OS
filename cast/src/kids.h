// Whether a child has the TV. The service of the children's profiles knows (docs/FAMILY.md).
#pragma once
#include <QObject>
#include <QTimer>
#include <functional>

class Kids : public QObject
{
    Q_OBJECT
public:
    /// `unit` is there on a system that knows children, also while its service is not.
    explicit Kids(const QString &socket, const QString &unit = {}, QObject *parent = nullptr);
    /// Also true when nobody said yet who is there, and when the service does not answer.
    void ask(const std::function<void(bool child)> &then);
    /// Goes on asking by itself for as long as something is shown.
    void watch(bool on);
Q_SIGNALS:
    void came();

private:
    bool known() const;
    const QString m_socket, m_unit;
    QTimer m_again;
};
