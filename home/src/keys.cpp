#include "keys.h"
#include <KGlobalAccel>
#include <QAction>
#include <QEvent>
#include <QKeyEvent>

using namespace Qt::StringLiterals;

Keys::Keys(QObject *parent)
    : QObject(parent)
{
    m_clock.start();
    m_still.setInterval(30);
    connect(&m_still, &QTimer::timeout, this, [this] { say(m_button.still(m_clock.elapsed())); });

    // A remote's Home. On a keyboard the key with the logo does the same, but nothing can tell
    // how long that one is held, as it also starts combinations: so the menu has its own there.
    add(u"home"_s, tr("Home screen"), {QKeySequence(Qt::Key_HomePage)}, [this](bool down) { homeButton(down); });
    add(u"home-keyboard"_s, tr("Home screen, from a keyboard"), {QKeySequence(Qt::META)}, [this](bool down) {
        if (down)
            say(decide::HomeButton::Pressed);
    });
    add(u"menu"_s, tr("Quick menu"), {QKeySequence(Qt::META | Qt::Key_Space), QKeySequence(Qt::Key_ApplicationLeft)}, [this](bool down) {
        if (down)
            say(decide::HomeButton::Held);
    });
    const auto step = [this](int by) { return [this, by](bool down) { if (down) Q_EMIT volume(by); }; };
    add(u"louder"_s, tr("Louder"), {QKeySequence(Qt::Key_VolumeUp)}, step(5));
    add(u"quieter"_s, tr("Quieter"), {QKeySequence(Qt::Key_VolumeDown)}, step(-5));
    add(u"mute"_s, tr("Sound off and on"), {QKeySequence(Qt::Key_VolumeMute)}, [this](bool down) {
        if (down)
            Q_EMIT mute();
    });
    // Held only while the menu is open. The app under it keeps the keyboard and so does not know:
    // many pause, or Crumpet Browser even leaves the screen, when another window gets the keys.
    QList<std::pair<QString, Qt::Key>> borrowed{{u"up"_s, Qt::Key_Up}, {u"down"_s, Qt::Key_Down}, {u"left"_s, Qt::Key_Left}, {u"right"_s, Qt::Key_Right},
                                                {u"return"_s, Qt::Key_Return}, {u"enter"_s, Qt::Key_Enter}, {u"select"_s, Qt::Key_Select}, {u"escape"_s, Qt::Key_Escape},
                                                {u"back"_s, Qt::Key_Back}, {u"backspace"_s, Qt::Key_Backspace}};
    for (int digit = 0; digit < 10; digit++)
        borrowed.append({QString::number(digit), Qt::Key(Qt::Key_0 + digit)});
    for (const auto &[name, key] : std::as_const(borrowed)) {
        auto *action = new QAction(tr("Over an app: %1").arg(QKeySequence(key).toString()), this);
        action->setObjectName(u"menu-"_s + name);
        action->setProperty("key", key);
        action->setProperty("does", QVariant::fromValue(std::function<void(bool)>([this, key](bool down) { Q_EMIT pressed(key, down); })));
        m_takes << action;
        // The last run may have stopped with the menu open. KWin would go on keeping these keys
        // from every app, and only lets go of what was asked for in this run.
        KGlobalAccel::self()->setShortcut(action, {}, KGlobalAccel::NoAutoloading);
        KGlobalAccel::self()->removeAllShortcuts(action);
    }
    m_back = new QAction(tr("Home screen, from a game that has no use for Back"), this);
    m_back->setObjectName(u"back-leaves"_s);
    m_back->setProperty("does", QVariant::fromValue(std::function<void(bool)>([this](bool down) {
        if (!down)
            return;
        if (m_backLeaves)
            say(decide::HomeButton::Pressed);
        else if (!wake())
            Q_EMIT back();
    })));
    KGlobalAccel::self()->setShortcut(m_back, {}, KGlobalAccel::NoAutoloading);
    KGlobalAccel::self()->removeAllShortcuts(m_back);
    connect(KGlobalAccel::self(), &KGlobalAccel::globalShortcutActiveChanged, this, [](QAction *action, bool down) {
        if (const auto does = action->property("does"); does.isValid())
            does.value<std::function<void(bool)>>()(down);
    });
}

void Keys::add(const QString &name, const QString &label, const QList<QKeySequence> &keys, const std::function<void(bool)> &does)
{
    auto *action = new QAction(label, this);
    action->setObjectName(name);
    action->setProperty("does", QVariant::fromValue(does));
    // Bigscreen and KWin have some of these keys too, from the last time they ran.
    for (const QKeySequence &key : keys)
        KGlobalAccel::stealShortcutSystemwide(key);
    KGlobalAccel::self()->setDefaultShortcut(action, keys, KGlobalAccel::NoAutoloading);
    KGlobalAccel::self()->setShortcut(action, keys, KGlobalAccel::NoAutoloading);
}

void Keys::homeButton(bool down)
{
    if (down) {
        m_button.down(m_clock.elapsed());
        m_still.start();
    } else {
        say(m_button.up(m_clock.elapsed()));
        m_still.stop();
    }
}

void Keys::homeButtonGone()
{
    m_button.forget();
    m_still.stop();
}

bool Keys::wake()
{
    Q_EMIT touched();
    if (!m_resting)
        return false;
    m_resting = false;
    Q_EMIT restingChanged();
    return true;
}

void Keys::say(decide::HomeButton::Said said)
{
    if (said == decide::HomeButton::Nothing || wake())
        return;
    if (said == decide::HomeButton::Pressed)
        Q_EMIT home();
    else if (said == decide::HomeButton::Held)
        Q_EMIT menu();
}

bool Keys::eventFilter(QObject *window, QEvent *event)
{
    const auto type = event->type();
    if (type == QEvent::KeyPress && event->spontaneous())
        Q_EMIT typed();
    if (type == QEvent::KeyPress || type == QEvent::KeyRelease) {
        const auto *key = static_cast<QKeyEvent *>(event);
        if (!key->isAutoRepeat() && type == QEvent::KeyPress) {
            m_downKey = key->key();
            m_downAt = key->timestamp();
            m_downFor = -1;
        } else if (!key->isAutoRepeat() && key->key() == m_downKey && m_downAt && key->timestamp() >= m_downAt) {
            m_downFor = int(std::min<quint64>(key->timestamp() - m_downAt, 60000));
        }
    }
    if ((type == QEvent::KeyPress || type == QEvent::MouseMove || type == QEvent::MouseButtonPress || type == QEvent::TouchBegin) && wake())
        return true;
    return QObject::eventFilter(window, event);
}

void Keys::take(QWindow *menu, bool digits)
{
    lend(menu, [digits](int key) { return digits || key < Qt::Key_0 || key > Qt::Key_9; });
}

void Keys::steer(QWindow *hand)
{
    lend(hand, [](int key) {
        return key == Qt::Key_Up || key == Qt::Key_Down || key == Qt::Key_Left || key == Qt::Key_Right
            || key == Qt::Key_Return || key == Qt::Key_Enter || key == Qt::Key_Select;
    });
}

void Keys::setBackLeaves(bool on)
{
    const bool before = m_backLeaves || m_backAsks;
    if (std::exchange(m_backLeaves, on) == on)
        return;
    borrowBack(before);
    Q_EMIT backLeavesChanged();
}

void Keys::setBackAsks(bool on)
{
    const bool before = m_backLeaves || m_backAsks;
    if (std::exchange(m_backAsks, on) == on)
        return;
    borrowBack(before);
    Q_EMIT backAsksChanged();
}

void Keys::borrowBack(bool before)
{
    const bool now = m_backLeaves || m_backAsks;
    if (now == before)
        return;
    // While Back is lent, lend() takes it once that is over.
    if (now && !m_backLent)
        KGlobalAccel::self()->setShortcut(m_back, {QKeySequence(Qt::Key_Back)}, KGlobalAccel::NoAutoloading);
    else if (!now)
        KGlobalAccel::self()->removeAllShortcuts(m_back);
}

void Keys::lend(QWindow *whose, const std::function<bool(int)> &which)
{
    m_whose = whose;
    // A key has one owner. The menu wants Back for itself.
    m_backLent = whose && which(Qt::Key_Back);
    if ((m_backLeaves || m_backAsks) && m_backLent)
        KGlobalAccel::self()->removeAllShortcuts(m_back);
    for (QAction *action : std::as_const(m_takes)) {
        const int key = action->property("key").toInt();
        if (whose && which(key))
            KGlobalAccel::self()->setShortcut(action, {QKeySequence(key)}, KGlobalAccel::NoAutoloading);
        else
            KGlobalAccel::self()->removeAllShortcuts(action);
    }
    if ((m_backLeaves || m_backAsks) && !m_backLent)
        KGlobalAccel::self()->setShortcut(m_back, {QKeySequence(Qt::Key_Back)}, KGlobalAccel::NoAutoloading);
    Q_EMIT taken(whose);
}
