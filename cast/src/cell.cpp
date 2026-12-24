#include "cell.h"
#include "qwayland-security-context-v1.h"
#include <QFile>
#include <QGuiApplication>
#include <QtWaylandClient/QWaylandClientExtension>
#include <fcntl.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

using namespace Qt::StringLiterals;

namespace {
class Manager : public QWaylandClientExtensionTemplate<Manager>, public QtWayland::wp_security_context_manager_v1
{
public:
    Manager() : QWaylandClientExtensionTemplate(1) { initialize(); }
};
}

Cell::Cell(QObject *parent)
    : QObject(parent)
{
    if (QGuiApplication::platformName() != "wayland"_L1)
        return;
    static Manager manager;
    if (!manager.isActive())
        return;
    const QByteArray place = qgetenv("XDG_RUNTIME_DIR") + "/crumpet-cast-screen";
    sockaddr_un name{};
    name.sun_family = AF_UNIX;
    if (size_t(place.size()) >= sizeof name.sun_path)
        return;
    memcpy(name.sun_path, place.constData(), place.size());
    ::unlink(place.constData());
    m_door = ::socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
    if (m_door < 0 || ::bind(m_door, reinterpret_cast<sockaddr *>(&name), sizeof name) || ::listen(m_door, 8) || ::pipe2(m_ends, O_CLOEXEC))
        return;
    // KWin takes both over. It stops listening when our end of the pipe is closed.
    QtWayland::wp_security_context_v1 context(manager.create_listener(m_door, m_ends[0]));
    context.set_sandbox_engine(u"io.github.oncrumpet"_s);
    context.set_app_id(u"io.github.oncrumpet.cast"_s);
    context.commit();
    context.destroy();
    m_place = QString::fromLocal8Bit(place);
}

Cell::~Cell()
{
    for (const int end : {m_door, m_ends[0], m_ends[1]})
        if (end >= 0)
            ::close(end);
    if (!m_place.isEmpty())
        QFile::remove(m_place);
}
