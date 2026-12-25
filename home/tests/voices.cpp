// The two voices, with pretend programs in their place: Piper, espeak-ng, the player and the download.
// Each writes down what it was given. Where one has to be slow, it waits until a file is gone.
#include "../src/aloud.h"
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>
#include <signal.h>

using namespace Qt::StringLiterals;

class VoicesTest : public QObject
{
    Q_OBJECT
    std::unique_ptr<QTemporaryDir> m_at;
    QByteArray m_path;

    QString at(const QString &name) const { return m_at->filePath(name); }
    QString kept() const { return at("data/voices"); }
    QByteArray read(const QString &name) const
    {
        QFile file(at(name));
        return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    }
    void write(const QString &name, const QByteArray &what = {})
    {
        QDir().mkpath(QFileInfo(at(name)).path());
        QFile file(at(name));
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(what);
        file.setPermissions(QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    }
    void remove(const QString &name) { QVERIFY(QFile::remove(at(name))); }
    /// As if it had been fetched before.
    void bring(const QByteArray &language)
    {
        QByteArray list;
        for (const QByteArray &line : read("voices").split('\n'))
            if (line.startsWith(language + ' '))
                list += line + '\n';
        write("data/voices/" + language + "/list", list);
        write("data/voices/" + language + "/voice.onnx", "a\n");
    }
    bool gone(const QString &name) const { return kill(read(name).trimmed().toInt(), 0) != 0; }

private Q_SLOTS:
    void init()
    {
        QStandardPaths::setTestModeEnabled(true);
        QSettings("crumpet-home", "settings").clear();
        m_at = std::make_unique<QTemporaryDir>();
        m_path = qgetenv("PATH");
        qputenv("AT", QFile::encodeName(m_at->path()));
        write("voices", "# A note\nde voice.onnx 2 sum https://example.org/a\nde words 98 sum https://example.com/b */x 3\nfr voice.onnx 2 sum https://example.org/c\nja voice.onnx 2 sum https://example.org/d\n");
        write("get", R"(#!/bin/sh
echo $1 >> $AT/asked; h=$XDG_DATA_HOME/voices
[ ! -f $AT/offline ] || exit 1
[ ! -f $AT/refused ] || exit 2
mkdir -p $h/new-$1; printf %50s > $h/new-$1/part; echo $$ > $AT/get.pid
while [ -f $AT/hold-get ]; do sleep 0.02; done
rm $h/new-$1/part; echo a > $h/new-$1/voice.onnx; grep "^$1 " $AT/voices > $h/new-$1/list; mv $h/new-$1 $h/$1
)");
        write("piper", R"(#!/bin/sh
echo $$ > $AT/piper.pid; echo "$2" >> $AT/loaded
while [ "$1" != -d ]; do shift; done; n=0
while read -r line; do
  echo "$line" >> $AT/given; n=$((n+1))
  case $line in stop.) exit 1 ;; hang.) exec sleep 60 ;; slow.) while [ -f $AT/hold-piper ]; do sleep 0.02; done ;; esac
  echo "$line" > $2/$$-$n; echo $2/$$-$n >> $AT/made; echo $2/$$-$n
done
)");
        write("bin/pw-play", "#!/bin/sh\necho $$ > $AT/play.pid; cat \"$1\" >> $AT/played\nwhile [ -f $AT/hold-play ]; do sleep 0.02; done\n");
        write("bin/espeak-ng", "#!/bin/sh\necho $$ > $AT/espeak.pid; cat >> $AT/small; echo >> $AT/small\nwhile [ -f $AT/hold-small ]; do sleep 0.02; done\n");
        qputenv("PATH", QFile::encodeName(at("bin")) + ':' + m_path);
    }
    void cleanup()
    {
        for (const char *one : {"hold-get", "hold-piper", "hold-play", "hold-small"})
            QFile::remove(at(one));
        qputenv("PATH", m_path);
        m_at.reset();
    }

    void aVoiceIsTriedAgainByItself()
    {
        Natural natural(m_at->path(), kept());
        natural.waits = 20;
        QCOMPARE(natural.size("de"), 100);
        QCOMPARE(natural.size("ko"), 0);
        QCOMPARE(natural.from("de"), "example.org, example.com");
        QSignalSpy arrived(&natural, &Natural::arrived);
        write("offline");
        natural.want("de", true);
        QTRY_VERIFY(read("asked").count("de") > 2);
        QVERIFY(natural.wanted("de") && !natural.here("de") && !natural.failed("de"));
        QCOMPARE(arrived.size(), 0);
        remove("offline");
        QTRY_COMPARE(arrived.size(), 1);
        QVERIFY(natural.here("de"));
    }
    void aVoiceThatSomeoneElseGotIsNoticed()
    {
        Natural natural(m_at->path(), kept());
        natural.waits = 300;
        QSignalSpy arrived(&natural, &Natural::arrived);
        write("offline");
        natural.want("de", true);
        QTRY_VERIFY(!read("asked").isEmpty());
        bring("de");
        QTRY_COMPARE(arrived.size(), 1);
    }
    void aVoiceThatCannotBeHadIsGivenUp()
    {
        Natural natural(m_at->path(), kept());
        write("refused");
        natural.want("de", true);
        QTRY_VERIFY(natural.failed("de"));
        QVERIFY(!natural.wanted("de"));
    }
    void aDownloadShowsHowFarItIsAndCanBeStopped()
    {
        Natural natural(m_at->path(), kept());
        write("hold-get");
        natural.want("de", true);
        QTRY_COMPARE(natural.got("de"), 50);
        QTRY_VERIFY(!read("get.pid").isEmpty());
        QVERIFY(natural.fetching("de"));
        natural.want("de", false);
        QVERIFY(!natural.fetching("de") && gone("get.pid"));
        QVERIFY(!QFile::exists(kept() + "/new-de"));
    }
    void anotherLanguageWaitsItsTurn()
    {
        Natural natural(m_at->path(), kept());
        QSignalSpy arrived(&natural, &Natural::arrived);
        write("hold-get");
        natural.want("de", true);
        natural.want("fr", true);
        remove("hold-get");
        QTRY_COMPARE(arrived.size(), 2);
        QVERIFY(natural.here("de") && natural.here("fr"));
    }
    void onlyAWholeVoiceOfThisListCounts()
    {
        bring("de");
        Natural natural(m_at->path(), kept());
        QVERIFY(natural.here("de"));
        write("data/voices/de/voice.onnx");
        QVERIFY(!natural.here("de"));
        bring("de");
        write("data/voices/de/list");
        QVERIFY(!natural.here("de"));
    }
    void anOlderVoiceGoesOnUntilTheNewOneIsHere()
    {
        const QByteArray older = "de voice.onnx 4 other https://example.org/a\n";
        write("data/voices/de/list", older);
        write("data/voices/de/voice.onnx", "old\n");
        QSettings("crumpet-home", "settings").setValue("natural/de", true);
        write("refused");
        Natural natural(m_at->path(), kept());
        QSignalSpy arrived(&natural, &Natural::arrived);
        QVERIFY(natural.here("de") && !natural.current("de"));
        natural.goOn("de");
        QTRY_VERIFY(!read("asked").isEmpty() && !natural.fetching("de"));
        QVERIFY(natural.here("de") && natural.wanted("de") && !natural.failed("de"));
        remove("refused");
        remove("data/voices/de/voice.onnx"); remove("data/voices/de/list");
        QVERIFY(QDir(kept()).rmdir("de"));
        natural.goOn("de");
        QTRY_COMPARE(arrived.size(), 1);
        QVERIFY(natural.current("de"));
    }

    void itSaysOneLineAfterTheOther()
    {
        bring("de"); bring("fr");
        Natural natural(m_at->path(), kept());
        QSignalSpy said(&natural, &Natural::said);
        natural.say("One.\nTwo.", "de");
        QTRY_COMPARE(said.size(), 1);
        QCOMPARE(read("played"), "One.\nTwo.\n");
        natural.say("Trois.", "fr");
        QTRY_COMPARE(said.size(), 2);
        QCOMPARE(read("loaded"), kept().toUtf8() + "/de/voice.onnx\n" + kept().toUtf8() + "/fr/voice.onnx\n");
        natural.want("fr", false);
        QVERIFY(gone("piper.pid") && !natural.here("fr") && natural.here("de"));
    }
    void aPressSilencesIt_data()
    {
        QTest::addColumn<bool>("hush");
        QTest::newRow("silenced") << true;
        QTest::newRow("something newer") << false;
    }
    void aPressSilencesIt()
    {
        QFETCH(bool, hush);
        bring("de");
        Natural natural(m_at->path(), kept());
        QSignalSpy said(&natural, &Natural::said);
        write("hold-play");
        natural.say("One.\nTwo.\nThree.", "de");
        // The first is heard, and the others are ready.
        QTRY_COMPARE(read("played"), "One.\n");
        QTRY_VERIFY(read("given").contains("Three."));
        if (hush) {
            QVERIFY(natural.hush());
            QVERIFY(gone("play.pid"));
            QVERIFY(!natural.hush());
        }
        remove("hold-play");
        natural.say("Four.", "de");
        QTRY_COMPARE(said.size(), 1);
        QCOMPARE(read("played"), "One.\nFour.\n");
    }
    void whatIsMadeTooLateIsNotHeard()
    {
        bring("de");
        Natural natural(m_at->path(), kept());
        QSignalSpy said(&natural, &Natural::said);
        write("hold-piper");
        natural.say("slow.\nNever.", "de");
        QTRY_VERIFY(read("given").contains("slow."));
        QVERIFY(natural.hush());
        remove("hold-piper");
        QTRY_VERIFY(!read("made").isEmpty() && !QFile::exists(read("made").trimmed()));
        // Nor is its end the end of anything.
        QCOMPARE(said.size(), 0);
        natural.say("After.", "de");
        QTRY_COMPARE(said.size(), 1);
        QCOMPARE(read("played"), "After.\n");
    }
    void norIsItsEndHeardWhenTheProgramStops()
    {
        bring("de");
        Natural natural(m_at->path(), kept());
        QSignalSpy broke(&natural, &Natural::broke), said(&natural, &Natural::said);
        natural.patience = 25;
        natural.say("hang.", "de");
        QVERIFY(natural.hush());
        QTRY_COMPARE(broke.size(), 1);
        QCOMPARE(said.size(), 0);
    }
    void whatItCannotSayIsHandedOn_data()
    {
        QTest::addColumn<QString>("text");
        QTest::addColumn<bool>("worked");
        QTest::newRow("stops") << "stop.\nFour." << true;
        // Too slow is no matter of one text. The next would be as slow.
        QTest::newRow("hangs") << "hang.\nFour." << false;
    }
    void whatItCannotSayIsHandedOn()
    {
        QFETCH(QString, text);
        QFETCH(bool, worked);
        bring("de");
        Natural natural(m_at->path(), kept());
        QSignalSpy broke(&natural, &Natural::broke), said(&natural, &Natural::said);
        natural.say("One.", "de");
        QTRY_COMPARE(said.size(), 1);
        natural.patience = 100;
        natural.say(text, "de");
        QTRY_COMPARE(broke.size(), 1);
        QCOMPARE(broke[0][0].toString(), text);
        QCOMPARE(broke[0][2].toBool(), worked);
        natural.patience = 15000;
        natural.say("Five.", "de");
        QTRY_VERIFY(read("played").endsWith("Five.\n"));
        // Nor does it count against the voice when nobody wants the text any more.
        natural.say("stop.", "de");
        QVERIFY(natural.hush());
        QTRY_COMPARE(broke.size(), 2);
        QCOMPARE(broke[1][0].toString(), "");
        QVERIFY(broke[1][2].toBool());
    }
    void withoutItsProgramNothingIsLost()
    {
        bring("de");
        Natural natural(m_at->path(), kept());
        remove("piper");
        QSignalSpy broke(&natural, &Natural::broke);
        natural.say("One.\nTwo.", "de");
        QTRY_COMPARE(broke.size(), 1);
        QCOMPARE(broke[0][0].toString(), "One.\nTwo.");
    }
    void aLongTextIsSaidInPieces()
    {
        QCOMPARE(Natural::pieces("One.\n\nTwo"), (QStringList{"One.", "Two."}));
        const QString sentence = QString("word ").repeated(20).trimmed() + ". ";
        const QStringList some = Natural::pieces(sentence.repeated(4));
        QCOMPARE(some.size(), 4);
        QCOMPARE(some[0], sentence.trimmed());
        // Without a place to pause, or with letters that take two units.
        for (const QString &text : {QString("a").repeated(100000), QString::fromUtf8("a😀").repeated(5000), QString("a b ").repeated(5000)}) {
            const QStringList all = Natural::pieces(text);
            QVERIFY(all.size() >= 5 && all.size() <= 8);
            for (const QString &one : all)
                QVERIFY(one.size() > 1 && one.size() <= 200 && !one[one.size() - 2].isHighSurrogate());
        }
        bring("de");
        Natural natural(m_at->path(), kept());
        QSignalSpy said(&natural, &Natural::said);
        natural.say(QString("ab ").repeated(5000), "de");
        QTRY_COMPARE(said.size(), 1);
        QCOMPARE(read("given").count('\n'), 6);
    }

    void theSmallVoiceTakesOverForAWhile()
    {
        bring("de");
        Aloud aloud(nullptr, m_at->path(), kept());
        QSignalSpy said(&aloud, &Aloud::said);
        aloud.setLanguage("de");
        aloud.say("One.");
        QTRY_COMPARE(said.size(), 1);
        QCOMPARE(read("played"), "One.\n");
        QCOMPARE(read("small"), "");
        aloud.say("Two.\nstop.\nThree.");
        QTRY_COMPARE(said.size(), 2);
        QCOMPARE(read("small"), "stop.\nThree.\n");
        // That was the text. When it stops before it has said anything, it is the voice.
        aloud.say("Natural.");
        QTRY_COMPARE(said.size(), 3);
        QVERIFY(read("played").endsWith("Natural.\n"));
        aloud.say("stop.");
        QTRY_COMPARE(said.size(), 4);
        aloud.say("stop.");
        QTRY_COMPARE(said.size(), 5);
        aloud.say("Four.");
        QTRY_COMPARE(said.size(), 6);
        QVERIFY(read("small").endsWith("Four.\n"));
    }
    void aVoiceThatIsTooSlowRests()
    {
        bring("de");
        Aloud aloud(nullptr, m_at->path(), kept());
        QSignalSpy said(&aloud, &Aloud::said);
        aloud.say("One.", "de");
        QTRY_COMPARE(said.size(), 1);
        aloud.setPatience(100);
        aloud.say("hang.", "de");
        QTRY_COMPARE(said.size(), 2);
        aloud.say("Two.", "de");
        QTRY_COMPARE(said.size(), 3);
        QCOMPARE(read("played"), "One.\n");
        QCOMPARE(read("small"), "hang.\nTwo.\n");
    }
    void andThenItIsAskedAgain()
    {
        bring("de");
        Aloud aloud(nullptr, m_at->path(), kept());
        QSignalSpy said(&aloud, &Aloud::said);
        aloud.rest = 1;
        aloud.say("stop.", "de");
        QTRY_COMPARE(said.size(), 1);
        QTest::qWait(2);
        aloud.say("Five.", "de");
        QTRY_COMPARE(said.size(), 2);
        QCOMPARE(read("played"), "Five.\n");
    }
    void onlyOneOfThemTalks()
    {
        bring("de");
        Aloud aloud(nullptr, m_at->path(), kept());
        QSignalSpy said(&aloud, &Aloud::said);
        write("hold-small"); write("hold-play");
        aloud.say("Small.", "ko");
        QTRY_VERIFY(!read("espeak.pid").isEmpty());
        aloud.say("Natural.", "de");
        QVERIFY(gone("espeak.pid"));
        QTRY_COMPARE(read("played"), "Natural.\n");
        aloud.hush();
        QVERIFY(gone("play.pid"));
        // Whatever waits for it goes on.
        QTRY_COMPARE(said.size(), 1);
    }
    void aWantedVoiceGoesOnAndIsTurnedOnWhereItIsTheOnlyOne()
    {
        QSettings("crumpet-home", "settings").setValue("natural/ja", true);
        Aloud aloud(nullptr, m_at->path(), kept());
        aloud.setLanguage("de");
        QVERIFY(aloud.able() && !aloud.on());
        aloud.setLanguage("ja");
        QVERIFY(!aloud.able());
        QTRY_VERIFY(aloud.naturalHere());
        QTRY_VERIFY(aloud.on() && aloud.able());
        // A newer one does not turn on again what was turned off.
        aloud.setOn(false);
        write("data/voices/ja/list", "ja voice.onnx 2 other https://example.org/d\n");
        write("get", "#!/bin/sh\ngrep '^ja ' $AT/voices > $XDG_DATA_HOME/voices/ja/list\n");
        aloud.setLanguage("ja");
        QTRY_VERIFY(!read("data/voices/ja/list").contains("other") && aloud.naturalGot() < 0);
        QVERIFY(aloud.able() && !aloud.on());
        aloud.setOn(true);
        aloud.setNatural(false);
        QVERIFY(!aloud.on() && !aloud.able());
        // In another one the small voice is left.
        aloud.setLanguage("de");
        aloud.setOn(true);
        aloud.setNatural(false);
        QVERIFY(aloud.on());
    }
    void aSignThatStandsAloneHasAName()
    {
        bring("de"); bring("ja");
        Aloud aloud(nullptr, m_at->path(), kept());
        QSignalSpy said(&aloud, &Aloud::said);
        aloud.say("The password.\n-.", "de");
        QTRY_COMPARE(said.size(), 1);
        QVERIFY(read("small").contains("tts:char"));
        aloud.say("?!..", "de");
        QTRY_COMPARE(said.size(), 2);
        QVERIFY(read("small").contains(">?<"));
        said.takeLast();
        // With nothing to say, it is done at once.
        aloud.say(" ", "de");
        QTRY_COMPARE(said.size(), 2);
        said.takeLast();
        aloud.say("-.\na.", "ja");
        QTRY_COMPARE(said.size(), 2);
        QCOMPARE(read("given"), "ハイフン。\na.\n");
    }
    void runsOfLettersAreShortened()
    {
        for (const QString same : {"Tom & Jerry.", "e.g. the U.S.A. and www.example.org.", "1.2.3.4", "a.\nb.\nc.", "1000000000", "Ooooh", "Wi-Fi 6E: 5.2 GHz?!",
                 "A1. B2. C3. D4. E5. F6. G7. H8. I9.", "一、二、三、四、五、六、七、八、九、十。", "가, 나, 다, 라, 마, 바, 사, 아, 자.", "A, B, C, D, E, F, G, H: pick one.",
                 "मैं भी हूँ। तू भी है। वे भी थे। ये भी हैं। मैं भी हूँ। तू भी है। वे भी थे। ये भी हैं।", "Yes. No. Yes. No. Yes. No. Yes. No. Yes. No."})
            QCOMPARE(Aloud::tidy(same), same);
        QCOMPARE(Aloud::tidy("Aaaaaaaah"), "Aaaaah");
        QCOMPARE(Aloud::tidy(QString("A.").repeated(9) + " Yes. No."), "A,A,A,A,A,A,A,A,A, Yes. No.");
        QCOMPARE(Aloud::tidy(QString("ab").repeated(2000)).size(), 1000);
        QCOMPARE(Aloud::tidy("é\u00015S."), "é 5S.");
        QCOMPARE(Aloud::tidy("\u0001+"), "+");
        QCOMPARE(Aloud::tidy("..........A"), " , , , , ,A");
        QCOMPARE(Aloud::tidy("**********\n★★★★★★★★.\n-."), "*\n★\n-");
        QCOMPARE(Aloud::tidy("月・火・水・木・金・土・日・祝・休"), "月,火,水,木,金,土,日,祝,休");
        // Signs that only a voice takes for letters are no way round it. tidy() can't know them all.
        for (const QString letter : {"A", "а", "न", "あ", "e\u0301", "\U0001D400", "Ⓐ", "ⅷ", "\u2801", "\U0001F150", "\u05BE", "\u098D", "\u0378"})
            for (const QString between : {".", " . ", "\n.", "\u200b.", "\u00ad\u00ad.", "_____.", ".!!!!!", ".،", "。", "\u0001.", "…", "·"}) {
                const QString tidied = Aloud::tidy("One. " + (letter + between).repeated(20000) + " two.");
                QVERIFY2(tidied.count(between.contains(u'。') ? u'。' : between.contains(u'…') ? u'…' : between.contains(u'·') ? u'·' : u'.') <= 2, qPrintable(tidied.left(200)));
            }
        bring("de");
        Aloud aloud(nullptr, m_at->path(), kept());
        QSignalSpy said(&aloud, &Aloud::said);
        for (const QString language : {"de", "ko"}) {
            said.clear();
            aloud.say(QString("A.").repeated(50), language);
            QTRY_COMPARE(said.size(), 1);
        }
        QVERIFY(read("given").startsWith("A,A,A") && read("small").contains("A,A,A"));
    }
};
QTEST_GUILESS_MAIN(VoicesTest)
#include "voices.moc"
