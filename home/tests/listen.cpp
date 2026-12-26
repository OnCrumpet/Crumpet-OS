// Hearing where a sentence ends, and all the ways in which recording, reading or fetching can fail. The programs
// are stand-ins: scripts that do as the test says.
#include "../src/listen.h"
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QRandomGenerator>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QtMath>

using namespace Qt::StringLiterals;

/// Milliseconds of sound: a tone that is so loud, over so much hiss.
static QByteArray sound(int ms, double loud, double hiss = 0.001, int offset = 0)
{
    QRandomGenerator some(7);
    QByteArray all;
    for (int i = 0; i < ms * Ear::rate / 1000; ++i) {
        const double value = loud * std::sin(i * 2 * M_PI * 220 / Ear::rate) + hiss * (some.generateDouble() * 2 - 1);
        const qint16 one = qint16(qBound(-32768.0, value * 32767 + offset, 32767.0));
        all.append(reinterpret_cast<const char *>(&one), 2);
    }
    return all;
}

class ListenTest : public QObject
{
    Q_OBJECT
    std::unique_ptr<QTemporaryDir> dir;
    QByteArray path;
    void program(const QString &name, const QByteArray &does)
    {
        QFile file(dir->filePath(u"bin/"_s + name));
        QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
        file.write("#!/bin/bash\ncd '" + dir->path().toUtf8() + "'\n" + does + "\n");
        file.close();
        file.setPermissions(file.permissions() | QFile::ExeOwner);
    }
    void write(const QString &name, const QByteArray &what)
    {
        QFile file(dir->filePath(name));
        QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
        file.write(what);
    }
    QByteArray read(const QString &name)
    {
        QFile file(dir->filePath(name));
        return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    }
    std::unique_ptr<Listen> listen(bool here = true)
    {
        if (here) {
            write(u"kept/small.bin"_s, "model");
            QSettings(u"crumpet-home"_s, u"settings"_s).setValue("speech/tried", u"small.bin"_s);
        }
        return std::make_unique<Listen>(dir->filePath("speech"), dir->filePath("kept"));
    }

private Q_SLOTS:
    void init()
    {
        dir = std::make_unique<QTemporaryDir>();
        for (const char *one : {"bin", "speech", "kept", "run", "config"})
            QVERIFY(QDir(dir->path()).mkpath(QString::fromLatin1(one)));
        QFile::setPermissions(dir->filePath("run"), QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
        path = qgetenv("PATH");
        qputenv("PATH", dir->filePath("bin").toUtf8() + ':' + path);
        qputenv("XDG_RUNTIME_DIR", dir->filePath("run").toUtf8());
        qputenv("XDG_CONFIG_HOME", dir->filePath("config").toUtf8());
        QSettings(u"crumpet-home"_s, u"settings"_s).clear(); // Qt goes on using the folder of the first test.
        // "model" and its sum
        write(u"speech/models"_s, "# a list\nsmall.bin 5 9372c470eeadd5ecd9c3c74c2b3cb633f8e2f2fad799250a0f70d652b6b825e4 https://example.org/small.bin\n");
        write(u"said"_s, sound(600, 0) + sound(1200, 0.2) + sound(1500, 0));
        program(u"pw-record"_s, "echo \"$@\" > asked; cat said; exec sleep 60");
        program(u"whisper-cli"_s, "echo \"$@\" > read; for f in \"$@\"; do :; done; [ \"$f\" = - ] && cat > was.wav; ulimit -c > dumps; [[ $* = *--output-txt* ]] && echo ' Play some jazz.'");
    }
    void cleanup() { qputenv("PATH", path); }

    void earWaitsForTheEnd()
    {
        Ear ear;
        QCOMPARE(ear.hear(sound(1000, 0)), Ear::Waits);
        QVERIFY(ear.wav().isEmpty());
        QCOMPARE(ear.hear(sound(700, 0.2)), Ear::Hears);
        QVERIFY(ear.level() > 0.5);
        QCOMPARE(ear.hear(sound(500, 0)), Ear::Hears); // between two words
        QCOMPARE(ear.hear(sound(700, 0.1)), Ear::Hears);
        QCOMPARE(ear.hear(sound(1200, 0)), Ear::Done);
        const QByteArray wav = ear.wav();
        QVERIFY(wav.startsWith("RIFF"));
        // From a little before the first word to one second after the last.
        const double seconds = (wav.size() - 44) / 2.0 / Ear::rate;
        QVERIFY2(seconds > 2.9 && seconds < 3.6, qPrintable(QString::number(seconds)));
    }
    void earIsNotFooled()
    {
        Ear click;
        QCOMPARE(click.hear(sound(500, 0) + sound(60, 0.5) + sound(1000, 0)), Ear::Waits);
        Ear nobody;
        QCOMPARE(nobody.hear(sound(9500, 0)), Ear::Waits);
        QCOMPARE(nobody.hear(sound(1000, 0)), Ear::Nothing);
        Ear soon; // In a quiet room, or with a microphone that leaves out what is not speech, somebody speaks at once.
        QCOMPARE(soon.hear(sound(300, 0, 0.0001) + sound(700, 0.1, 0.0001)), Ear::Hears);
        Ear fan; // It hums all the time, and somebody speaks over it.
        QCOMPARE(fan.hear(sound(2000, 0, 0.05)), Ear::Waits);
        QCOMPARE(fan.hear(sound(800, 0.3, 0.05)), Ear::Hears);
        QCOMPARE(fan.hear(sound(1200, 0, 0.05)), Ear::Done);
        Ear leans; // A cheap microphone whose sound is not around zero.
        QCOMPARE(leans.hear(sound(2000, 0, 0.001, 3000)), Ear::Waits);
        QCOMPARE(leans.hear(sound(500, 0.05, 0.001, 3000)), Ear::Hears);
        Ear endless;
        QCOMPARE(endless.hear(sound(300, 0) + sound(6000, 0.2)), Ear::Hears);
        QCOMPARE(endless.hear(sound(3000, 0.2)), Ear::Done);
        Ear whole, parts; // However it is cut
        const QByteArray said = sound(600, 0) + sound(900, 0.2) + sound(1500, 0);
        whole.hear(said);
        for (qsizetype i = 0; i < said.size(); i += 777)
            parts.hear(said.mid(i, 777));
        QCOMPARE(parts.wav(), whole.wav());
    }

    void understands()
    {
        const auto it = listen();
        it->setLanguage(u"pt_BR"_s);
        rlimit before{};
        QCOMPARE(::getrlimit(RLIMIT_CORE, &before), 0);
        before.rlim_cur = qMin<rlim_t>(4096, before.rlim_max);
        QCOMPARE(::setrlimit(RLIMIT_CORE, &before), 0);
        QVERIFY(it->able() && it->ready());
        QSignalSpy heard(it.get(), &Listen::heard);
        it->begin(u"play  jazz; $(touch bad)"_s);
        QCOMPARE(it->does(), u"hears"_s);
        QVERIFY(heard.wait());
        QCOMPARE(heard[0][0].toString(), u"Play some jazz"_s);
        QCOMPARE(it->does(), QString());
        QVERIFY(read(u"asked"_s).contains("--rate 16000 --channels 1"));
        const QByteArray how = read(u"read"_s);
        QVERIFY2(how.contains("-l pt ") && how.contains("--prompt play jazz; $(touch bad) --output-txt -f"), how);
        QVERIFY(read(u"was.wav"_s).startsWith("RIFF"));
        // The voice is in no file and in no crash report.
        QVERIFY(QDir(dir->filePath("run")).isEmpty());
        QCOMPARE(read(u"dumps"_s).trimmed(), "0");
        rlimit after{};
        QCOMPARE(::getrlimit(RLIMIT_CORE, &after), 0);
        QCOMPARE(after.rlim_cur, before.rlim_cur);
    }
    void saysWhatWentWrong_data()
    {
        QTest::addColumn<QByteArray>("recorder");
        QTest::addColumn<QByteArray>("reader");
        QTest::addColumn<QString>("why"); // "-" is heard, but nothing
        QTest::newRow("no microphone") << QByteArray("exit 1") << QByteArray() << u"deaf"_s;
        QTest::newRow("silent microphone") << QByteArray("exec sleep 60") << QByteArray() << u"deaf"_s;
        QTest::newRow("unplugged") << QByteArray("head -c 64000 said; exec sleep 60") << QByteArray() << u"deaf"_s;
        QTest::newRow("no words") << QByteArray("head -c 352000 /dev/zero; exec sleep 60") << QByteArray() << u"quiet"_s;
        QTest::newRow("it breaks") << QByteArray() << QByteArray("exit 3") << u"broken"_s;
        QTest::newRow("it hangs") << QByteArray() << QByteArray("exec sleep 60") << u"slow"_s;
        QTest::newRow("only sounds") << QByteArray() << QByteArray("echo ' [BLANK_AUDIO] (wind blowing) *sighs*'") << u"-"_s;
    }
    void saysWhatWentWrong()
    {
        QFETCH(QByteArray, recorder);
        QFETCH(QByteArray, reader);
        QFETCH(QString, why);
        if (!recorder.isEmpty())
            program(u"pw-record"_s, recorder);
        if (!reader.isEmpty())
            program(u"whisper-cli"_s, reader);
        const auto it = listen();
        it->patience = 300;
        if (recorder.contains("exec sleep 60") && why == "deaf"_L1)
            it->deaf = 300;
        QSignalSpy heard(it.get(), &Listen::heard), failed(it.get(), &Listen::failed);
        QElapsedTimer since;
        since.start();
        it->begin({});
        QTRY_COMPARE(heard.size() + failed.size(), 1);
        QVERIFY(since.elapsed() < 2500); // not only when no more sound is awaited
        QCOMPARE(failed.isEmpty() ? heard[0][0].toString() + u'-' : failed[0][0].toString(), why);
        QCOMPARE(it->does(), QString());
    }
    /// Whoever leaves is not heard any more: the recorder ends, and no answer comes later.
    void stopsAtOnce()
    {
        program(u"pw-record"_s, "echo $$ > pid; exec sleep 60");
        const auto it = listen();
        QSignalSpy heard(it.get(), &Listen::heard), failed(it.get(), &Listen::failed);
        it->begin({});
        QTRY_VERIFY(!read(u"pid"_s).isEmpty());
        const QString proc = u"/proc/"_s + QString::fromLatin1(read(u"pid"_s).trimmed());
        QVERIFY(QFile::exists(proc));
        it->cancel();
        QVERIFY(!QFile::exists(proc));
        it->begin({});
        it->finish(); // before a word
        QCOMPARE(heard.size(), 0);
        QCOMPARE(failed.size(), 1);
        QCOMPARE(failed[0][0].toString(), u"quiet"_s);
    }
    /// The microphone gives sound bit by bit, for longer than its silence would be borne.
    void hearsALongSentence()
    {
        write(u"said"_s, sound(500, 0) + sound(2500, 0.2) + sound(1500, 0));
        program(u"pw-record"_s, "for i in $(seq 0 14); do tail -c +$((i * 9600 + 1)) said | head -c 9600; sleep 0.1; done; exec sleep 60");
        const auto it = listen();
        it->deaf = 1000;
        QSignalSpy heard(it.get(), &Listen::heard), failed(it.get(), &Listen::failed);
        it->begin({});
        QVERIFY(heard.wait());
        QCOMPARE(heard[0][0].toString(), u"Play some jazz"_s);
        QCOMPARE(failed.size(), 0);
    }
    void okEndsTheSentence()
    {
        write(u"said"_s, sound(600, 0) + sound(1000, 0.2));
        program(u"pw-record"_s, "echo $$ > pid; cat said; exec sleep 60");
        program(u"whisper-cli"_s, "cat > was.wav; [ -e /proc/$(cat pid) ] && echo The microphone is still on || echo Jazz");
        const auto it = listen();
        QSignalSpy heard(it.get(), &Listen::heard);
        it->begin({});
        QTRY_VERIFY(it->level() > 0.5);
        it->finish();
        QCOMPARE(it->does(), u"thinks"_s);
        QVERIFY(heard.wait());
        QCOMPARE(heard[0][0].toString(), u"Jazz"_s);
    }
    void needsAll()
    {
        QVERIFY(!listen(false)->ready());
        write(u"kept/small.bin"_s, "mod"); // half of it, as after a power cut
        const Listen half(dir->filePath("speech"), dir->filePath("kept"));
        QVERIFY(half.able() && !half.ready());
        const Listen none(dir->filePath("nowhere"), dir->filePath("kept"));
        QVERIFY(!none.able() && !none.ready());
    }

    /// The real script, with a stand-in for curl.
    void fetches_data()
    {
        QTest::addColumn<QByteArray>("curl");
        QTest::addColumn<QByteArray>("part");
        QTest::addColumn<int>("code");
        const QByteArray to = "echo \"$@\" > how; for a; do [ \"$b\" = -o ] && o=$a; b=$a; done; ";
        QTest::newRow("all") << QByteArray(to + "printf model > \"$o\"") << QByteArray() << 0;
        QTest::newRow("goes on") << QByteArray(to + "printf el >> \"$o\"") << QByteArray("mod") << 0;
        QTest::newRow("whole already") << QByteArray("exit 9") << QByteArray("model") << 0;
        QTest::newRow("damaged part") << QByteArray(to + "if [ -s \"$o\" ]; then printf el >> \"$o\"; else printf model > \"$o\"; fi") << QByteArray("xxx") << 0;
        QTest::newRow("something else") << QByteArray(to + "printf wrong > \"$o\"") << QByteArray() << 3;
        QTest::newRow("no internet") << QByteArray("exit 6") << QByteArray("mo") << 1;
        QTest::newRow("no going on there") << QByteArray("exit 33") << QByteArray("mo") << 4;
        QTest::newRow("too much") << QByteArray(to + "[ ! -e \"$o\" ] && printf model > \"$o\"") << QByteArray("models") << 0;
        QTest::newRow("no room") << QByteArray("exit 23") << QByteArray("mo") << 2;
    }
    void fetches()
    {
        QFETCH(QByteArray, curl);
        QFETCH(QByteArray, part);
        QFETCH(int, code);
        program(u"curl"_s, curl);
        if (!part.isEmpty())
            write(u"kept/small.bin.part"_s, part);
        write(u"kept/older.bin"_s, "of another version");
        QProcess get;
        QProcessEnvironment about = QProcessEnvironment::systemEnvironment();
        about.insert(u"CRUMPET_MODELS"_s, dir->filePath("speech/models"));
        get.setProcessEnvironment(about);
        get.start(QStringLiteral(SPEECH_DIR "/get"), {u"small.bin"_s, dir->filePath("kept")});
        QVERIFY(get.waitForFinished());
        const bool anew = code == 4; // Tried again, but from the start.
        if (anew)
            code = 1;
        QCOMPARE(get.exitCode(), code);
        if (const QByteArray how = read(u"how"_s); !how.isEmpty())
            for (const char *one : {"-fsSL", "--proto =https", "--max-filesize 5", "--speed-limit", "-C -"})
                QVERIFY2(how.contains(one), one);
        QCOMPARE(read(u"kept/small.bin"_s), code ? QByteArray() : QByteArray("model"));
        QCOMPARE(QFile::exists(dir->filePath("kept/older.bin")), code != 0);
        // What was begun is kept only where going on with it can help.
        QCOMPARE(QFile::exists(dir->filePath("kept/small.bin.part")), code == 1 && !anew);
    }
    void fetchesNotInVain()
    {
        const auto get = [this](const QByteArray &before) {
            return QProcess::execute(u"bash"_s, {u"-c"_s, QString::fromUtf8(before + " CRUMPET_MODELS='" + dir->filePath("speech/models").toUtf8() + "' exec '" SPEECH_DIR "/get' small.bin '" + dir->filePath("kept").toUtf8() + "'")});
        };
        program(u"curl"_s, "touch curl");
        // While another one is at it
        QCOMPARE(get("exec 8> '" + dir->filePath("kept/lock").toUtf8() + "'; flock 8;"), 1);
        write(u"kept/small.bin.part"_s, "mo");
        program(u"df"_s, "echo Avail; echo 200000002");
        QCOMPARE(get({}), 2);
        QVERIFY(!QFile::exists(dir->filePath("kept/small.bin.part")));
        QVERIFY(!QFile::exists(dir->filePath("curl")));
    }
    void getsAndForgets()
    {
        QVERIFY(QFile::copy(QStringLiteral(SPEECH_DIR "/get"), dir->filePath("speech/get")));
        program(u"curl"_s, "for a; do [ \"$b\" = -o ] && o=$a; b=$a; done; printf model > \"$o\"");
        auto it = listen(false);
        QCOMPARE(it->got(), -1);
        QSignalSpy came(it.get(), &Listen::came);
        QVERIFY(!it->offered());
        it->get();
        QVERIFY(it->offered());
        it->setLanguage(u"hi_IN"_s);
        QVERIFY(it->got() >= 0);
        QTRY_VERIFY(it->ready());
        QCOMPARE(it->got(), -1);
        QCOMPARE(came.size(), 1);
        QVERIFY(read(u"read"_s).contains("-l en ") && read(u"read"_s).contains("--output-txt -f -")); // It was tried, the same way in every language,
        const QByteArray tone = read(u"was.wav"_s); // with sound in it.
        QVERIFY(tone.startsWith("RIFF") && tone.size() > Ear::rate * 2 && tone.count('\x10') > Ear::rate / 3);
        QVERIFY(!it->begun());
        it->forget();
        QVERIFY(!it->ready() && !QFile::exists(dir->filePath("kept")));
        // Stopped on the way, it says nothing of a failure.
        program(u"curl"_s, "echo $$ > curl; printf mo > kept/small.bin.part; exec sleep 60");
        QSignalSpy failed(it.get(), &Listen::failed);
        it->get();
        QTRY_COMPARE(read(u"kept/small.bin.part"_s), "mo");
        QVERIFY(!it->begun());
        const QString curl = u"/proc/"_s + QString::fromLatin1(read(u"curl"_s).trimmed()) + u"/exe"_s; // Also gone when only nobody asked how it ended.
        QVERIFY(QFile::exists(curl));
        it->forget();
        QTRY_VERIFY(!QFile::exists(curl));
        QVERIFY(!it->begun());
        QCOMPARE(it->got(), -1);
        QCOMPARE(failed.size(), 0);
        program(u"curl"_s, "exit 6");
        it->get();
        QVERIFY(failed.wait());
        QCOMPARE(failed[0][0].toString(), u"lost"_s);
        QVERIFY(!it->begun()); // It was said, so it does not begin by itself again.
        program(u"curl"_s, "exit 23");
        it->get();
        QVERIFY(failed.wait());
        QCOMPARE(failed[1][0].toString(), u"full"_s);
        write(u"speech/get"_s, "#!/bin/bash\nkill -9 $$\n");
        it->get();
        QVERIFY(failed.wait());
        QCOMPARE(failed[2][0].toString(), u"lost"_s);
        write(u"speech/get"_s, "#!/bin/bash\nexec sleep 60\n");
        // Turned off on the way
        program(u"curl"_s, "exec sleep 60");
        it->get();
        QVERIFY(!it->begun());
        it.reset();
        it = listen(false);
        QVERIFY(it->begun());
        it->forget();
        QVERIFY(!it->begun());
    }
    /// What came is tried. Too slow, it stays for another try. Where it cannot run at all, nothing is kept.
    void triesItOut_data()
    {
        QTest::addColumn<QByteArray>("reader");
        QTest::addColumn<QString>("why");
        QTest::newRow("too slow") << QByteArray("exec sleep 60") << u"weak"_s;
        QTest::newRow("too slow both times") << QByteArray("exec sleep 0.6") << u"weak"_s;
        QTest::newRow("cannot run") << QByteArray("kill -ILL $$") << u"unable"_s;
        QTest::newRow("ends badly") << QByteArray("exit 3") << u"unable"_s;
    }
    void triesItOut()
    {
        QFETCH(QByteArray, reader);
        QFETCH(QString, why);
        write(u"speech/get"_s, "#!/bin/bash\nmkdir -p \"$2\"; printf model > \"$2/$1\"\n");
        QFile::setPermissions(dir->filePath("speech/get"), QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
        const QByteArray works = read(u"bin/whisper-cli"_s);
        program(u"whisper-cli"_s, reader);
        const auto it = listen(false);
        it->bearable = 300;
        it->setOffered(why == "weak"_L1);
        QSignalSpy failed(it.get(), &Listen::failed), came(it.get(), &Listen::came);
        it->get();
        QVERIFY(failed.wait());
        QCOMPARE(failed.size(), 1);
        QCOMPARE(failed[0][0].toString(), why);
        const bool weak = why == "weak"_L1;
        QCOMPARE(it->weak(), weak);
        QCOMPARE(it->offered(), !weak); // It is told once more on the page.
        QVERIFY(!it->ready() && !it->begun());
        QCOMPARE(it->got(), -1);
        QCOMPARE(QFile::exists(dir->filePath("kept/small.bin")), weak);
        if (weak) {
            // With an update that brings another one, nothing of this counts.
            const QByteArray list = read(u"speech/models"_s);
            write(u"speech/models"_s, QByteArray(list).replace("small.bin 5", "newer.bin 5"));
            QVERIFY(!listen(false)->weak());
            write(u"speech/models"_s, list);
            write(u"speech/get"_s, "#!/bin/bash\nexit 1\n"); // Nothing is fetched again.
        }
        // Somebody wants to try it once more, perhaps after an update.
        write(u"bin/whisper-cli"_s, works);
        it->get();
        QVERIFY(!it->weak());
        QVERIFY(came.wait());
        QVERIFY(it->ready() && !it->weak());
        QCOMPARE(failed.size(), 1);
    }
    /// The first run also brings the download from the disk, so only the second one counts.
    void slowOnlyAtFirst_data()
    {
        QTest::addColumn<QByteArray>("first");
        QTest::addColumn<int>("runs");
        QTest::newRow("quick") << QByteArray() << 1;
        QTest::newRow("slow") << QByteArray("sleep 0.8;") << 2;
        QTest::newRow("endless") << QByteArray("exec sleep 60;") << 2;
    }
    void slowOnlyAtFirst()
    {
        QFETCH(QByteArray, first);
        QFETCH(int, runs);
        write(u"kept/small.bin"_s, "model");
        program(u"whisper-cli"_s, "echo >> runs; [ $(wc -l < runs) = 1 ] && { :;" + first + " }; exit 0");
        const auto it = listen(false);
        it->bearable = 500;
        QSignalSpy failed(it.get(), &Listen::failed), came(it.get(), &Listen::came);
        it->get();
        QVERIFY(came.wait());
        QCOMPARE(int(read(u"runs"_s).size()), runs);
        QVERIFY(failed.isEmpty() && it->ready() && !it->weak());
        QTest::qWait(600);
        QCOMPARE(came.size(), 1);
    }
    /// Turned off between the download and the try: nothing is fetched again, and it cannot listen before that.
    void triesWhatWasHere()
    {
        write(u"kept/small.bin"_s, "model");
        const auto it = listen(false);
        QVERIFY(!it->ready());
        QSignalSpy came(it.get(), &Listen::came);
        it->get(); // There is no speech/get here.
        QCOMPARE(it->got(), 100);
        QVERIFY(it->begun() == false && !it->ready());
        QVERIFY(came.wait());
        QVERIFY(it->ready());
        // Taken away while it is tried, nothing is said and nothing comes back.
        it->forget();
        QDir().mkpath(dir->filePath("kept"));
        write(u"kept/small.bin"_s, "model");
        program(u"whisper-cli"_s, "exec sleep 60");
        it->bearable = 300;
        QSignalSpy failed(it.get(), &Listen::failed);
        it->get();
        QCOMPARE(it->got(), 100);
        it->forget();
        QCOMPARE(it->got(), -1);
        QTest::qWait(400);
        QVERIFY(failed.isEmpty() && came.size() == 1);
        QVERIFY(!it->ready() && !it->weak() && !it->begun());
    }
    /// The real list: two models, whole lines, and only over https from a fixed state.
    void theList()
    {
        QFile list(QStringLiteral(SPEECH_DIR "/models"));
        QVERIFY(list.open(QIODevice::ReadOnly));
        static const QRegularExpression line(u"^\\S+\\.bin \\d{8,9} [0-9a-f]{64} https://huggingface\\.co/\\S+/resolve/[0-9a-f]{40}/\\S+$"_s);
        int all = 0;
        while (!list.atEnd()) {
            const QString one = QString::fromUtf8(list.readLine()).trimmed();
            if (one.startsWith(u'#'))
                continue;
            QVERIFY2(line.match(one).hasMatch(), qPrintable(one));
            ++all;
        }
        QCOMPARE(all, 2);
    }
};
QTEST_GUILESS_MAIN(ListenTest)
#include "listen.moc"
