// The answers that fit who is there, and the ways that lead from them to the home screen. They come
// ready for each language from ../make.py. Nothing here uses a network.
#pragma once
#include <QObject>
#include <QVariantList>
#include <QTimer>
#include <QVariantMap>

/// The topics with the answers for this person. What fits what is wrong right now is a topic of its
/// own, before the others, called `first`.
QVariantList answersFor(const QVariantList &topics, bool grown, const QStringList &now, const QString &first);

/// Whether a grown-up is there, when the home screen has said `state`. If Crumpet's own home screen
/// runs and does not answer, it may be a child. Plasma Bigscreen knows nothing of children.
bool isGrown(const QVariantMap &state, const QString &session);

/// What helps somebody who helps: the version, the kind of device, and so on. A name and a value each.
QVariantList aboutDevice();

class Help : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QVariantList topics READ topics NOTIFY changed)
    /// The pages of the settings that can be shown now.
    Q_PROPERTY(QStringList pages READ pages NOTIFY changed)
    Q_PROPERTY(QStringList apps READ apps NOTIFY changed)
    Q_PROPERTY(bool grown READ grown NOTIFY changed)
    /// Another home screen runs than the one the answers are about.
    Q_PROPERTY(bool elsewhere READ elsewhere NOTIFY changed)
    Q_PROPERTY(QVariantList device READ device CONSTANT)
public:
    explicit Help(const QString &folder, QObject *parent = nullptr);
    QVariantList topics() const;
    QStringList pages() const { return m_state.value(QStringLiteral("pages")).toStringList(); }
    QStringList apps() const { return m_state.value(QStringLiteral("apps")).toStringList(); }
    bool grown() const;
    bool elsewhere() const;
    QVariantList device() const { return aboutDevice(); }
    /// Asks the home screen again who is there and what it has.
    void look();
    /// Has the home screen show a page of the settings, or an app.
    Q_INVOKABLE void open(const QString &what);
Q_SIGNALS:
    void changed();
    void couldNotOpen();

private:
    const QString m_session;
    QVariantList m_topics;
    QVariantMap m_state;
    QTimer m_again;
};
