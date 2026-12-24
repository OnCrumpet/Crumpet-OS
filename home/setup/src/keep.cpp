// keep PICTURE: keeps the setup's last page on the screen while nothing else draws, from the end
// of the setup until the KWin of the home screen or desktop starts. From there on
// cover.cpp does it. Else the screen is black for seconds, and
// that looks as if the device had turned itself off.
//
// It draws where the kernel draws its console. That is on the screen only while no other program
// has it, so this can never be in the way of one.
#include <QDebug>
#include <QElapsedTimer>
#include <QImage>
#include <QThread>
#include <fcntl.h>
#include <linux/fb.h>
#include <linux/kd.h>
#include <sys/ioctl.h>
#include <unistd.h>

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

int main(int argc, char **argv)
{
    QImage picture;
    if (argc != 2 || !picture.load(QString::fromLocal8Bit(argv[1]))) {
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
    const QImage fitting = picture.scaled(now.xres, now.yres, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation)
                               .copy(0, 0, now.xres, now.yres).convertToFormat(QImage::Format_RGB32);

    // The console clears the screen when it changes to another one, so this draws again and again.
    QElapsedTimer since;
    since.start();
    bool last = false;
    while (!last && !since.hasExpired(60'000)) {
        // Once more after that: from then on it stays, as the console no longer draws.
        last = taken();
        for (unsigned y = 0; y < now.yres; ++y)
            if (pwrite(screen, fitting.constScanLine(y), now.xres * 4, off_t(now.yoffset + y) * fixed.line_length + now.xoffset * 4) < 0) {
                qWarning("Could not draw on the screen.");
                return 0;
            }
        if (!last)
            QThread::msleep(100);
    }
    qInfo("The last page stayed for %.1f seconds%s.", since.elapsed() / 1000.0, last ? "" : ", and nothing took over");
}
