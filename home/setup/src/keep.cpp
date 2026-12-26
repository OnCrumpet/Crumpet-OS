// keep PICTURE: keeps the setup's last page on the screen while nothing else draws, from the end
// of the setup until the KWin of the home screen or desktop starts. From there on
// cover.cpp does it. Else the screen is black for seconds, and
// that looks as if the device had turned itself off.
//
// It draws where the kernel draws its console. That is on the screen only while no other program
// has it, so this can never be in the way of one.
#include "leaving.h"
#include <QDebug>
#include <QElapsedTimer>
#include <csignal>
#include <linux/fb.h>
#include <linux/kd.h>
#include <sys/ioctl.h>

/// Draws the picture, or black without one.
static bool draw(int screen, const fb_var_screeninfo &now, const fb_fix_screeninfo &fixed, const QImage &picture)
{
    const QByteArray black(now.xres * 4, '\0');
    for (unsigned y = 0; y < now.yres; ++y) {
        const void *line = picture.isNull() ? static_cast<const void *>(black.constData()) : picture.constScanLine(y);
        if (pwrite(screen, line, now.xres * 4, off_t(now.yoffset + y) * fixed.line_length + now.xoffset * 4) < 0) {
            qWarning("Could not draw on the screen.");
            return false;
        }
    }
    return true;
}

/// Whether a program has said that it draws on this console, so the kernel leaves it alone.
static bool taken()
{
    // This name means the console that is shown now, so it is opened each time.
    const int console = open("/dev/tty0", O_RDONLY | O_NOCTTY | O_CLOEXEC);
    int mode = KD_TEXT;
    const bool known = console >= 0 && ioctl(console, KDGETMODE, &mode) == 0;
    if (console >= 0)
        close(console);
    return known && mode == KD_GRAPHICS;
}

/// Waits, and says whether this program shall end.
static bool ends(int milliseconds)
{
    sigset_t end;
    sigemptyset(&end);
    sigaddset(&end, SIGTERM);
    const timespec wait{milliseconds / 1000, milliseconds % 1000 * 1'000'000L};
    return sigtimedwait(&end, nullptr, &wait) == SIGTERM;
}

int main(int argc, char **argv)
{
    // Before the first thread, as each takes this over: ends() hears it instead.
    sigset_t end;
    sigemptyset(&end);
    sigaddset(&end, SIGTERM);
    sigprocmask(SIG_BLOCK, &end, nullptr);
    const QImage picture = argc == 2 ? leaving::load(QString::fromLocal8Bit(argv[1])) : QImage();
    if (picture.isNull()) {
        qWarning("There is no picture to show.");
        return 1;
    }
    const int screen = open("/dev/fb0", O_RDWR | O_CLOEXEC);
    fb_var_screeninfo now{};
    fb_fix_screeninfo fixed{};
    if (screen < 0 || ioctl(screen, FBIOGET_VSCREENINFO, &now) || ioctl(screen, FBIOGET_FSCREENINFO, &fixed)
        || now.bits_per_pixel != 32 || now.red.offset != 16) {
        // Some graphics drivers have none. Then the screen is black, as it was before this.
        qWarning("The kernel has no screen here that this can draw on.");
        return 0;
    }
    QImage fitting = picture.scaled(now.xres, now.yres, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation)
                               .copy(0, 0, now.xres, now.yres).convertToFormat(QImage::Format_RGB32);

    if (fitting.isNull()) {
        qWarning("The picture could not be made to fit.");
        return 0;
    }

    // The console clears the screen when it changes to another one, so this draws again and again.
    QElapsedTimer since;
    since.start();
    bool last = false;
    while (!last && !since.hasExpired(60'000)) {
        // Once more after that: from then on it stays, as the console no longer draws.
        last = taken();
        if (!draw(screen, now, fixed, fitting))
            return 0;
        if (!last && ends(100))
            return 0;
    }
    qInfo("The last page stayed for %.1f seconds%s.", since.elapsed() / 1000.0, last ? "" : ", and nothing took over");
    fitting = {};
    // What is drawn here is seen again when KWin goes: whoever turned the device off or restarted it that day read once
    // more that the first start takes longer. By then KWin should draw, and cover.cpp shows the page; on a very slow device
    // it is black for the rest.
    // Who turns it off sooner may still see it: this program is ended only after the home screen. While the console
    // draws, this waits.
    for (int tries = 0; tries < 180; ++tries) {
        const bool off = ends(20'000);
        if (taken()) {
            if (draw(screen, now, fixed, {}))
                qInfo("The last page is wiped.");
            return 0;
        }
        if (off)
            return 0;
    }
}
