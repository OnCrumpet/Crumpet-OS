#include "cell.h"
#include <QDir>
#include <QFile>
#include <QProcess>
#include <csignal>
#include <sys/prctl.h>
#include <sys/stat.h>

using namespace Qt::StringLiterals;

namespace cell {

QStringList around(const QStringList &folders, bool net, const QString &sound)
{
    // The same as in ../../../cast/src/player.cpp, without a screen.
    QStringList line{u"bwrap"_s, u"--unshare-all"_s, u"--die-with-parent"_s, u"--new-session"_s, u"--clearenv"_s,
        u"--ro-bind"_s, u"/usr"_s, u"/usr"_s, u"--symlink"_s, u"usr/bin"_s, u"/bin"_s, u"--symlink"_s, u"usr/lib"_s, u"/lib"_s,
        u"--symlink"_s, u"usr/lib"_s, u"/lib64"_s, u"--proc"_s, u"/proc"_s, u"--dev"_s, u"/dev"_s, u"--tmpfs"_s, u"/tmp"_s,
        u"--ro-bind-try"_s, u"/etc/ld.so.cache"_s, u"/etc/ld.so.cache"_s,
        u"--setenv"_s, u"PATH"_s, u"/usr/bin"_s, u"--setenv"_s, u"HOME"_s, u"/tmp"_s, u"--setenv"_s, u"LANG"_s, u"C.UTF-8"_s};
    if (net) {
        line << u"--share-net"_s;
        // Names on the network, and certificates.
        for (const auto *known : {"/etc/resolv.conf", "/etc/hosts", "/etc/nsswitch.conf", "/etc/ssl", "/etc/ca-certificates"})
            line << u"--ro-bind-try"_s << QLatin1StringView(known) << QLatin1StringView(known);
    }
    if (!sound.isEmpty())
        line << u"--ro-bind"_s << sound << u"/run/sound"_s << u"--setenv"_s << u"PULSE_SERVER"_s << u"unix:/run/sound/native"_s;
    for (const QString &folder : folders)
        line << u"--ro-bind-try"_s << folder << folder;
    return line << u"--"_s;
}

Sound::~Sound()
{
    if (m_process) {
        m_process->kill();
        m_process->waitForFinished(1000);
    }
}

QString Sound::open()
{
    const QString folder = qEnvironmentVariable("XDG_RUNTIME_DIR") + u"/crumpet-radio-sound"_s, socket = folder + u"/native"_s;
    if (m_process && m_process->state() != QProcess::NotRunning)
        return folder;
    if (!QFile::exists(m_settings) || (::mkdir(QFile::encodeName(folder).constData(), 0700) && errno != EEXIST))
        return {};
    QFile::remove(socket);
    delete m_process;
    m_process = new QProcess(this);
    m_process->setProcessChannelMode(QProcess::ForwardedChannels);
    auto with = QProcessEnvironment::systemEnvironment();
    with.insert(u"PULSE_RUNTIME_PATH"_s, folder);
    m_process->setProcessEnvironment(with);
    m_process->setChildProcessModifier([] { ::prctl(PR_SET_PDEATHSIG, SIGKILL); });
    m_process->start(u"pipewire-pulse"_s, {u"-c"_s, m_settings});
    // Some hundredths of a second, once each time the app runs.
    for (int i = 0; i < 100 && !QFile::exists(socket); ++i)
        if (m_process->waitForFinished(10) || m_process->state() == QProcess::NotRunning)
            return {};
    return QFile::exists(socket) ? folder : QString();
}

}
