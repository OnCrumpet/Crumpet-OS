// crumpet-clock: keeps the timers and the alarms while the app is closed. See keeper.h.
#include "keeper.h"
#include <QCoreApplication>

int main(int argc, char **argv)
{
    // So that the sound server knows it from music.
    qputenv("PULSE_PROP_media.role", "alarm");
    QCoreApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("crumpet-clock"));
    Keeper keeper;
    if (!keeper.serve()) {
        qWarning("It runs already");
        return 1;
    }
    return app.exec();
}
