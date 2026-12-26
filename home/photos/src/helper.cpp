// crumpet-photos-open: opens what needs a library under the GPL, in a process of its own.
//   photo FILE WIDTH HEIGHT cover|fit   writes the photo to standard output, as pictures.cpp reads it
//   video FILE TITLE TURN [START [APP [AROUND]]]
//                                       plays it, and says what happened as film.cpp reads it
#include "../../src/pads.h"
#include "../../src/pictures.h"
#include "looks.h"
#include "pictures.h"
#include "player.h"
#include "words.h"
#include <QGuiApplication>
#include <QImageReader>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickWindow>
#include <QSocketNotifier>
#include <cstdio>
#include <sys/resource.h>
#include <unistd.h>

using namespace Qt::StringLiterals;

static int openPhoto(const QStringList &words)
{
    // A small file can say that it is a huge photo. 200 million pixels are the most a phone takes.
    QImageReader::setAllocationLimit(800);
    const rlimit most{3'000'000'000, 3'000'000'000};
    setrlimit(RLIMIT_AS, &most);
    const QImage image = photo::open(words[2], {words[3].toInt(), words[4].toInt()}, words[5] == "cover"_L1, true);
    if (image.isNull())
        return 1;
    const qint32 size[3] = {image.width(), image.height(), image.format()};
    std::fwrite(size, sizeof size, 1, stdout);
    for (int y = 0; y < image.height(); ++y)
        std::fwrite(image.constScanLine(y), 4, image.width(), stdout);
    return std::fflush(stdout) ? 1 : 0;
}

int main(int argc, char **argv)
{
    const bool photo = argc == 6 && qstrcmp(argv[1], "photo") == 0;
    if (!photo && !(argc >= 5 && argc <= 8 && qstrcmp(argv[1], "video") == 0)) {
        std::fputs("This is a part of Crumpet Photos and is started by it.\n", stderr);
        return 2;
    }
    if (photo) {
        QCoreApplication app(argc, argv);
        return openPhoto(app.arguments());
    }

    // Qt does not see them: a film can have the name of one of its options.
    const QString file = QString::fromLocal8Bit(argv[2]), title = QString::fromLocal8Bit(argv[3]);
    const int turn = atoi(argv[4]);
    const qint64 start = argc > 5 ? atoll(argv[5]) : 0;
    const QString id = argc > 6 && *argv[6] ? QString::fromLocal8Bit(argv[6]) : u"io.github.oncrumpet.photos"_s;
    const QByteArray around = argc > 7 ? argv[7] : "both";
    argc = 1;
    QGuiApplication app(argc, argv);
    app.setApplicationName(u"crumpet-photos"_s);
    app.setDesktopFileName(id);
    app.setQuitOnLastWindowClosed(false);
    // The app that started this one is gone, or has no more use for it.
    QSocketNotifier told(STDIN_FILENO, QSocketNotifier::Read);
    QObject::connect(&told, &QSocketNotifier::activated, &app, [&] {
        char some[64];
        if (::read(STDIN_FILENO, some, sizeof some) <= 0)
            QCoreApplication::exit();
    });
    const Words words(QStringLiteral(SHARE_DIR "/photos/words"));
    Looks looks;
    Pads pads(false);
    Player player(file, title, turn, start, around);
    QQmlApplicationEngine engine;
    Pictures::provideTo(&engine, QStringLiteral(SHARE_DIR "/ui"));
    engine.rootContext()->setContextProperty(u"device"_s, &looks);
    engine.rootContext()->setContextProperty(u"player"_s, &player);
    engine.load(QUrl::fromLocalFile(QStringLiteral(SHARE_DIR "/photos/Video.qml")));
    if (engine.rootObjects().isEmpty())
        return 1;
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
    QObject::connect(window, &QQuickWindow::frameSwapped, &player, [&] { player.say(u"shown"_s); }, Qt::ConnectionType(Qt::QueuedConnection | Qt::SingleShotConnection));
    return app.exec();
}
