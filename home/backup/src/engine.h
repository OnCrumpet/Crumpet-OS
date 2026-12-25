// What the pages in ui/ ask and are told. The work is done by a program of its own,
// home/backup/engine, which goes on when this one is closed.
#pragma once
#include <QJSValue>
#include <QObject>
#include <QPointer>
#include <QProcess>
#include <QTimer>
#include <QVariantMap>
#include <functional>

class Engine : public QObject
{
    Q_OBJECT
    /// What "status" answers: what is set up, and what is going on. Empty until the first answer.
    Q_PROPERTY(QVariantMap state READ state NOTIFY changed)
    /// The drives that are plugged in.
    Q_PROPERTY(QVariantList places READ places NOTIFY placesChanged)
    /// Whether to look for drives, which is only of use while they are on the screen.
    Q_PROPERTY(bool looking MEMBER m_looking NOTIFY lookingChanged)
    /// "tv", "phone" or "desk"
    Q_PROPERTY(QString edition MEMBER m_edition CONSTANT)
public:
    explicit Engine(const QString &program, QObject *parent = nullptr);
    QVariantMap state() const { return m_state; }
    QVariantList places() const { return m_places; }
    /// Runs one command, hands it INPUT, and then calls DONE with its answer.
    Q_INVOKABLE void ask(const QStringList &command, const QString &input, const QJSValue &done);
    Q_INVOKABLE void look();
    /// Ends the command that was asked last, when nobody waits for its answer any more.
    Q_INVOKABLE void leave();
Q_SIGNALS:
    void changed();
    void placesChanged();
    void lookingChanged();

private:
    QProcess *run(const QStringList &command, const QString &input, const std::function<void(const QVariantMap &)> &done);
    QPointer<QProcess> m_asked;
    const QString m_program;
    QString m_edition;
    QVariantMap m_state;
    QVariantList m_places;
    bool m_looking = false, m_asking = false, m_askingPlaces = false;
    QTimer m_often;
};
