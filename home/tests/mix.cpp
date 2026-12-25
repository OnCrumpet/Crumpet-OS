// The layers of the home screen's music, gone through as if it played.
#include "../src/mix.h"
#include <QFile>
#include <QTest>
#include <QtEndian>

using namespace Qt::StringLiterals;

class MixTest : public QObject
{
    Q_OBJECT
    Beats m_beats;
    Changes m_changes;
    static constexpr int block = 960; // A fiftieth of a second.
    static QList<int> heard(const Mix &mix)
    {
        QList<int> all;
        for (int i = 0; i < Mix::Layers; ++i)
            if (mix.gain(Mix::Layer(i), 0) > 0)
                all << i;
        return all;
    }
    /// The music is going, and all of the moment's players have come in.
    Mix going(Mix::Scene scene, int percent = -1) const
    {
        Mix mix(m_beats, m_changes);
        mix.moment(scene, percent);
        mix.begin(false);
        pass(mix, 20);
        return mix;
    }
    static QList<Mix::Sound> played(const Mix &mix)
    {
        QList<Mix::Sound> all;
        for (const auto &one : mix.once())
            all << one.sound;
        return all;
    }
    static void pass(Mix &mix, double seconds)
    {
        for (int i = 0; i < seconds * Mix::rate / block; ++i)
            mix.advance(block);
    }
    /// How far a place in the loop is from the nearest beat, or the nearest start of a bar.
    qint64 off(qint64 place, bool bar) const
    {
        qint64 least = m_beats.length;
        for (size_t i = 0; i < m_beats.at.size(); i += bar ? size_t(m_beats.inBar) : 1)
            least = qMin(least, qAbs(m_beats.at[i] - place));
        return least;
    }
    /// How many samples a file of ours has. None when it isn't there, or isn't Opus.
    static qint64 samples(const QString &name)
    {
        QFile file(QStringLiteral(HOME_DIR "/") + name);
        if (!file.open(QFile::ReadOnly))
            return 0;
        const QByteArray all = file.readAll();
        // Opus says how many samples to skip at the start, and Ogg where the last page ends.
        const auto head = all.indexOf("OpusHead"), last = all.lastIndexOf("OggS");
        if (head <= 0 || last <= head || all.size() <= last + 14)
            return 0;
        return qFromLittleEndian<qint64>(all.constData() + last + 6) - qFromLittleEndian<quint16>(all.constData() + head + 10);
    }
private Q_SLOTS:
    void initTestCase()
    {
        QFile file(QStringLiteral(HOME_DIR "/music/layers/beats.json"));
        QVERIFY(file.open(QFile::ReadOnly));
        m_beats = Beats::read(file.readAll());
        QVERIFY(m_beats.good());
        QCOMPARE(m_beats.at.size() % size_t(m_beats.inBar), size_t(0));
        QFile between(QStringLiteral(HOME_DIR "/music/changes/changes.json"));
        QVERIFY(between.open(QFile::ReadOnly));
        m_changes = Changes::read(between.readAll(), m_beats);
        QVERIFY(m_changes.good());
    }
    void damagedTimesAreNone()
    {
        QVERIFY(!Beats::read("").good());
        QVERIFY(!Beats::read(R"({"seconds": 4})").good());
        QVERIFY(!Beats::read(R"({"seconds": 4, "beats": [0, 2, 1]})").good());
        QVERIFY(!Beats::read(R"({"seconds": 4, "beats": [0, 5]})").good());
        QVERIFY(Beats::read(R"({"seconds": 4, "beats": [0, 1]})").good());
    }
    void damagedChangesAreNone()
    {
        QFile between(QStringLiteral(HOME_DIR "/music/changes/changes.json"));
        QVERIFY(between.open(QFile::ReadOnly));
        const QByteArray good = between.readAll();
        QVERIFY(!Changes::read("", m_beats).good());
        QVERIFY(!Changes::read(good, Beats()).good());
        QVERIFY(!Changes::read(good, Beats::read(R"({"seconds": 4, "beats": [0, 1, 2, 3]})")).good());
        // A bar with a note that the harp's file does not have.
        QVERIFY(!Changes::read(QByteArray(good).replace("[58,59,", "[58,60,"), m_beats).good());
    }
    void eachMomentHasItsLayers()
    {
        const QList<std::pair<Mix::Scene, QList<int>>> scenes{
            {Mix::Home, {Mix::Bass, Mix::Guitar, Mix::Vibraphone, Mix::Harp, Mix::Brushes, Mix::Ambience}},
            {Mix::Settings, {Mix::Bass, Mix::Workshop, Mix::Ambience}},
            {Mix::Child, {Mix::Bass, Mix::Guitar, Mix::Vibraphone, Mix::Harp, Mix::Brushes, Mix::Kalimba, Mix::Ambience}},
            {Mix::Alone, {Mix::Harp, Mix::Solo, Mix::Ambience}},
            {Mix::Typing, {Mix::Ambience}},
            {Mix::Settings, {Mix::Bass, Mix::Workshop, Mix::Ambience}},
            {Mix::Alone, {Mix::Harp, Mix::Solo, Mix::Ambience}},
            {Mix::Left, {Mix::Ambience, Mix::AmbienceAlone}},
            {Mix::Home, {Mix::Bass, Mix::Guitar, Mix::Vibraphone, Mix::Harp, Mix::Brushes, Mix::Ambience}},
            {Mix::Left, {Mix::Ambience, Mix::AmbienceAlone}},
            {Mix::Child, {Mix::Bass, Mix::Guitar, Mix::Vibraphone, Mix::Harp, Mix::Brushes, Mix::Kalimba, Mix::Ambience}},
        };
        Mix mix(m_beats, m_changes);
        QCOMPARE(heard(mix), QList<int>());
        mix.begin(false);
        for (const auto &[scene, layers] : scenes) {
            mix.moment(scene, -1);
            pass(mix, 20);
            QCOMPARE(heard(mix), layers);
            QVERIFY(mix.once().empty());
            QCOMPARE(mix.behindWall(0), scene == Mix::Left ? 1.f : 0.f);
        }
    }
    /// It lies under every moment and makes room for the bells like the others.
    void theAmbienceStaysBehind()
    {
        for (const auto scene : {Mix::Home, Mix::Settings, Mix::Child, Mix::Alone, Mix::Typing, Mix::Left}) {
            Mix mix = going(scene);
            const float usual = mix.gain(Mix::Ambience, 0);
            QVERIFY(usual > 0);
            mix.moment(scene, 10);
            pass(mix, 13);
            QVERIFY(mix.gain(Mix::Ambience, 0) > 0 && mix.gain(Mix::Ambience, 0) < usual);
        }
    }
    /// Eight bars in which nobody else plays, and then all of them from the first bar on.
    void theOpeningLeadsIntoTheFirstBar()
    {
        for (const auto scene : {Mix::Home, Mix::Child}) {
            Mix mix(m_beats, m_changes);
            pass(mix, 33);
            mix.moment(scene, -1);
            mix.begin(true);
            QCOMPARE(played(mix), QList<Mix::Sound>{Mix::Opening});
            QCOMPARE(mix.place(), m_beats.at[32 * 4] - m_changes.before);
            double took = 0;
            for (; mix.gain(Mix::Guitar, 0) == 0; took += 0.001) {
                QVERIFY(took < 22);
                QCOMPARE(played(mix), QList<Mix::Sound>{Mix::Opening});
                mix.advance(48);
            }
            QVERIFY(took > 21 && (mix.place() < Mix::rate / 10 || mix.place() > m_beats.length - Mix::rate / 10));
            pass(mix, 5);
            QVERIFY(mix.once().empty());
        }
        // Beside other things there is none.
        for (const auto scene : {Mix::Settings, Mix::Alone, Mix::Typing, Mix::Left}) {
            Mix mix(m_beats, m_changes);
            mix.moment(scene, -1);
            mix.begin(true);
            QVERIFY(!played(mix).contains(Mix::Opening));
        }
    }
    void theOpeningGivesWay()
    {
        for (const auto scene : {Mix::Child, Mix::Settings, Mix::Typing}) {
            Mix mix(m_beats, m_changes);
            mix.begin(true);
            pass(mix, 7);
            mix.moment(scene, -1);
            pass(mix, 6.5);
            QCOMPARE(played(mix).contains(Mix::Opening), scene == Mix::Child);
            pass(mix, 25);
            QCOMPARE(heard(mix), heard(going(scene)));
        }
    }
    /// After a film: never everybody at once.
    void theyComeBackOneByOne()
    {
        for (double wait = 0.1; wait < 110; wait += 3.1) {
            Mix mix(m_beats, m_changes);
            mix.begin(false);
            pass(mix, wait);
            mix.rest();
            QCOMPARE(heard(mix), QList<int>());
            mix.begin(false);
            const auto harp = played(mix);
            QVERIFY(harp.size() >= 2 && harp.count(Mix::HarpNotes) == harp.size());
            std::array<double, Mix::Layers> came{};
            for (double at = 0; at < 14; at += 0.01, mix.advance(480))
                for (int i = 0; i < Mix::Layers; ++i)
                    if (came[size_t(i)] == 0 && mix.gain(Mix::Layer(i), 0) > 0)
                        came[size_t(i)] = at + 0.01;
            QVERIFY(came[Mix::Ambience] < 0.1);
            QVERIFY(came[Mix::Guitar] > 0.4 && came[Mix::Guitar] < 5.5);
            QVERIFY(came[Mix::Bass] > came[Mix::Guitar] + 2.5 && came[Mix::Brushes] == came[Mix::Bass]);
            QVERIFY(came[Mix::Vibraphone] > came[Mix::Bass] + 2.5 && came[Mix::Harp] == came[Mix::Vibraphone]);
        }
    }
    /// The harp answers within half a beat, and who leaves ends the sentence from the next bar on.
    void whoLeavesSaysGoodbye()
    {
        // From many places, the join of the loop among them.
        for (double wait = 0.3; wait < 115; wait += 1.3) {
            Mix mix = going(Mix::Home);
            pass(mix, wait);
            mix.moment(Mix::Typing, -1);
            QList<Mix::Sound> ends;
            for (const auto &one : mix.once()) {
                if (one.sound == Mix::HarpNotes) {
                    QVERIFY(one.from % m_changes.noteEach == 0 && one.from / m_changes.noteEach < m_changes.notes);
                    continue;
                }
                ends << one.sound;
                int ahead = 0;
                qint64 place = 0;
                QVERIFY(mix.part(one, 4 * Mix::rate, &ahead, &place) > 0);
                // Its first beat is on the first beat of a bar, and it is the one for that bar.
                const qint64 beat = mix.place() + ahead + m_changes.before - place % m_changes.each;
                QCOMPARE(off(beat % m_beats.length, true), qint64(0));
                const auto bar = std::lower_bound(m_beats.at.begin(), m_beats.at.end(), beat % m_beats.length) - m_beats.at.begin();
                QCOMPARE(place / m_changes.each, qint64(m_changes.ending[size_t(bar) / 4]));
                // Nobody stops before it begins.
                for (const auto layer : {Mix::Guitar, Mix::Bass, Mix::Brushes})
                    QVERIFY(mix.gain(layer, ahead) == 1);
                for (const auto layer : {Mix::Guitar, Mix::Bass, Mix::Brushes, Mix::Vibraphone, Mix::Harp})
                    QCOMPARE(mix.gain(layer, ahead + int(m_changes.before)), 0.f);
            }
            QCOMPARE(ends, QList<Mix::Sound>({Mix::EndTune, Mix::EndGuitar, Mix::EndBass, Mix::EndBrushes}));
        }
    }
    void theHarpAnswersAtOnce()
    {
        int without = 0;
        for (double wait = 0.3; wait < 115; wait += 1.3) {
            Mix mix = going(Mix::Settings);
            pass(mix, wait);
            mix.moment(Mix::Home, -1); // Led in.
            const auto &first = mix.once().front();
            int ahead = 0;
            qint64 place = 0;
            QCOMPARE(first.sound, Mix::HarpNotes);
            QVERIFY(mix.part(first, Mix::rate, &ahead, &place) > 0);
            QVERIFY(ahead <= 0.37 * Mix::rate);
            // On a beat, or right between two.
            const qint64 at = mix.place() + ahead + m_changes.noteBefore, half = m_beats.length / qint64(m_beats.at.size()) / 2;
            QVERIFY(qMin(off(at % m_beats.length, false), off((at + half) % m_beats.length, false)) < 48);
            pass(mix, 20);
            mix.moment(Mix::Settings, -1);
            without += mix.once().front().sound != Mix::HarpNotes;
        }
        // Only just before a bar there is no room for an answer: the ending is one.
        QVERIFY2(without < 20, qPrintable(QString::number(without)));
    }
    /// Who plays on is not disturbed by a last chord that rings into the next one.
    void lastChordsMakeRoom()
    {
        Mix mix = going(Mix::Home);
        mix.moment(Mix::Settings, -1);
        // The double bass plays on in the settings: nobody plays an ending beside themselves.
        QVERIFY(played(mix).contains(Mix::EndBrushes) && !played(mix).contains(Mix::EndBass));
        const double bar = double(m_beats.length) / m_beats.bars() / Mix::rate;
        pass(mix, 3 * bar + 0.7);
        QVERIFY(mix.once().empty());
        // With nobody left it rings to its end.
        mix.moment(Mix::Typing, -1);
        pass(mix, 2 * bar + 1);
        QCOMPARE(played(mix).count(Mix::EndBass), 1);
    }
    /// One guitarist: the part changes, and nobody says goodbye.
    void theGuitaristStays()
    {
        Mix mix = going(Mix::Home);
        mix.moment(Mix::Alone, -1);
        QVERIFY(!played(mix).contains(Mix::EndGuitar));
        double silent = 0;
        for (int i = 0; i < 600; ++i, mix.advance(480))
            silent += mix.gain(Mix::Guitar, 0) == 0 && mix.gain(Mix::Solo, 0) == 0 ? 0.01 : 0;
        QVERIFY(silent < 0.05);
        QVERIFY(mix.gain(Mix::Solo, 0) > 0);
        pass(mix, 15);
        mix.moment(Mix::Left, -1);
        QVERIFY(played(mix).contains(Mix::EndGuitar));
    }
    /// Somebody who goes in and out quickly does not leave the harp or an ending behind.
    void aHurryLeavesNothingBehind()
    {
        for (int wait = 0; wait < 400; ++wait) { // Twice in one go, also where an ending begins.
            Mix mix = going(Mix::Home);
            pass(mix, wait * 0.02);
            for (const auto scene : {Mix::Typing, Mix::Home, Mix::Typing})
                mix.moment(scene, -1);
            QCOMPARE(played(mix).count(Mix::EndTune), 1);
        }
        for (double pause = 0.02; pause < 4; pause += 0.13) {
            Mix mix = going(Mix::Home);
            for (int i = 0; i < 40; ++i) {
                mix.moment(Mix::Scene(i % 6), -1);
                pass(mix, pause);
                const auto now = played(mix);
                QVERIFY(now.count(Mix::HarpNotes) <= 20 && now.count(Mix::EndTune) <= 2 && now.count(Mix::EndGuitar) <= 3);
            }
            mix.moment(Mix::Home, -1);
            pass(mix, 20);
            QVERIFY(mix.once().empty());
            QCOMPARE(heard(mix), heard(going(Mix::Home)));
        }
    }
    void nothingJumps()
    {
        Mix mix(m_beats, m_changes);
        mix.begin(true);
        std::array<float, Mix::Layers> last{};
        for (int i = 0; i < Mix::Layers; ++i)
            last[size_t(i)] = mix.gain(Mix::Layer(i), 0);
        // Someone in a hurry, with an update that ends in between.
        for (int step = 0; step < 4000; ++step) {
            if (step % 37 == 0)
                mix.moment(Mix::Scene(step / 37 % 6), step % 1000 > 200 ? step % 100 : -1);
            if (step % 1000 == 900)
                mix.over(step % 2000 == 900);
            for (int j = 0; j < block; j += 48)
                for (int i = 0; i < Mix::Layers; ++i) {
                    const float now = mix.gain(Mix::Layer(i), j);
                    QVERIFY2(qAbs(now - last[size_t(i)]) < 0.02f, Mix::names[size_t(i)]);
                    QVERIFY(now == 0 || mix.sounds(Mix::Layer(i), block));
                    last[size_t(i)] = now;
                }
            mix.advance(block);
        }
    }
    void theFilesBetweenAreLongEnough()
    {
        for (int i = 0; i < Mix::Sounds; ++i) {
            const char *name = Mix::soundNames[size_t(i)];
            QVERIFY2(samples(u"music/changes/%1.ogg"_s.arg(QLatin1String(name))) >= m_changes.needs(i), name);
        }
    }
    /// One of another length would silence all of them.
    void theLayersAreAsLongAsTheBeatsSay()
    {
        for (const char *name : Mix::names) {
            QCOMPARE(samples(u"music/layers/%1.ogg"_s.arg(QLatin1String(name))), m_beats.length);
        }
    }
    /// The program leaves out one that is missing, or longer than this, and the button is silent.
    void theSmallSoundsAreThere()
    {
        for (const char *name : {"move-1", "move-2", "move-3", "ok", "back", "edge"}) {
            const qint64 length = samples(u"clicks/%1.ogg"_s.arg(QLatin1String(name)));
            QVERIFY2(length > 0 && length <= 2 * Mix::rate, name);
        }
        for (const char *name : {"finished", "failed"}) {
            const qint64 length = samples(u"music/layers/chime-%1.ogg"_s.arg(QLatin1String(name)));
            QVERIFY2(length > 0 && length <= 10 * Mix::rate, name);
        }
    }
    void bellsMakeRoomForTheChime()
    {
        for (double wait = 5; wait < 118; wait += 2.3) {
            Mix mix = going(Mix::Settings, 10);
            pass(mix, wait);
            QVERIFY(heard(mix).contains(Mix::BellsOnBeats) && heard(mix).contains(Mix::BellsBetween) && !heard(mix).contains(Mix::BellsHigh));
            const float softer = mix.gain(Mix::Bass, 0);
            mix.moment(Mix::Settings, 80);
            pass(mix, 5);
            QVERIFY(heard(mix).contains(Mix::BellsHigh));
            const bool well = int(wait * 10) % 2 == 0;
            mix.over(well);
            int ahead = 0, blocks = 0;
            while (mix.chime(block, &ahead) == Mix::None) {
                mix.advance(block);
                QVERIFY(++blocks < 100);
            }
            QCOMPARE(mix.chime(block, &ahead), well ? Mix::Finished : Mix::Failed);
            QVERIFY(off((mix.place() + ahead) % m_beats.length, false) == 0);
            for (const auto bell : {Mix::BellsOnBeats, Mix::BellsBetween, Mix::BellsHigh})
                QCOMPARE(mix.gain(bell, ahead), 0.f);
            pass(mix, 6);
            QCOMPARE(mix.chime(block, &ahead), Mix::None);
            QVERIFY(mix.gain(Mix::Bass, 0) > softer);
            QCOMPARE(heard(mix), QList<int>({Mix::Bass, Mix::Workshop, Mix::Ambience}));
        }
    }
    void whatEndedUnheardStaysUnheard()
    {
        // A film begins while the players say goodbye. After it nobody finishes that sentence.
        Mix film = going(Mix::Home);
        film.moment(Mix::Typing, -1);
        pass(film, 3);
        QVERIFY(played(film).contains(Mix::EndTune));
        film.rest();
        QVERIFY(film.once().empty());
        Mix mix = going(Mix::Settings, 99);
        mix.over(true);
        mix.rest();
        mix.begin(false);
        int ahead = 0;
        QCOMPARE(mix.chime(10 * Mix::rate, &ahead), Mix::None);
        pass(mix, 20);
        QCOMPARE(heard(mix), QList<int>({Mix::Bass, Mix::Workshop, Mix::Ambience}));
    }
};
QTEST_GUILESS_MAIN(MixTest)
#include "mix.moc"
