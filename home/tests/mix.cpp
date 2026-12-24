// The layers of the home screen's music, gone through as if it played.
#include "../src/mix.h"
#include <QFile>
#include <QTest>
#include <QtEndian>

class MixTest : public QObject
{
    Q_OBJECT
    Beats m_beats;
    static constexpr int block = 960; // A fiftieth of a second.
    static QList<int> heard(const Mix &mix)
    {
        QList<int> all;
        for (int i = 0; i < Mix::Layers; ++i)
            if (mix.gain(Mix::Layer(i), 0) > 0)
                all << i;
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
private Q_SLOTS:
    void initTestCase()
    {
        QFile file(QStringLiteral(HOME_DIR "/music/layers/beats.json"));
        QVERIFY(file.open(QFile::ReadOnly));
        m_beats = Beats::read(file.readAll());
        QVERIFY(m_beats.good());
        QCOMPARE(m_beats.at.size() % size_t(m_beats.inBar), size_t(0));
    }
    void damagedTimesAreNone()
    {
        QVERIFY(!Beats::read("").good());
        QVERIFY(!Beats::read(R"({"seconds": 4})").good());
        QVERIFY(!Beats::read(R"({"seconds": 4, "beats": [0, 2, 1]})").good());
        QVERIFY(!Beats::read(R"({"seconds": 4, "beats": [0, 5]})").good());
        QVERIFY(Beats::read(R"({"seconds": 4, "beats": [0, 1]})").good());
    }
    void eachMomentHasItsLayers()
    {
        Mix mix(m_beats);
        QCOMPARE(heard(mix), QList<int>({Mix::Bass, Mix::Guitar, Mix::Vibraphone, Mix::Harp, Mix::Brushes}));
        const QList<std::pair<Mix::Scene, QList<int>>> scenes{
            {Mix::Settings, {Mix::Bass, Mix::Guitar, Mix::Brushes}},
            {Mix::Child, {Mix::Bass, Mix::Guitar, Mix::Harp, Mix::Brushes, Mix::Kalimba}},
            {Mix::Alone, {Mix::Guitar, Mix::Harp}},
            {Mix::Home, {Mix::Bass, Mix::Guitar, Mix::Vibraphone, Mix::Harp, Mix::Brushes}},
        };
        for (const auto &[scene, layers] : scenes) {
            mix.moment(scene, -1, true);
            pass(mix, 13);
            QCOMPARE(heard(mix), layers);
        }
    }
    void layersComeWithABarAndLeaveWithABeat()
    {
        // From many places, the join of the loop among them.
        for (double wait = 0.3; wait < 115; wait += 1.7) {
            Mix mix(m_beats);
            mix.moment(Mix::Settings, -1, false);
            pass(mix, wait);
            const auto change = [&](Mix::Scene scene, bool bar) {
                const float before = mix.gain(Mix::Harp, 0);
                mix.moment(scene, -1, true);
                for (int i = 0; i < 3 * Mix::rate; ++i, mix.advance(1))
                    if (mix.gain(Mix::Harp, 1) != before)
                        return off(mix.place(), bar) < Mix::rate / 100;
                return false;
            };
            QVERIFY(change(Mix::Home, true));
            pass(mix, 4);
            QVERIFY(change(Mix::Settings, false));
        }
    }
    void nothingJumps()
    {
        Mix mix(m_beats);
        std::array<float, Mix::Layers> last{};
        for (int i = 0; i < Mix::Layers; ++i)
            last[size_t(i)] = mix.gain(Mix::Layer(i), 0);
        // Someone in a hurry, with an update that ends in between.
        for (int step = 0; step < 4000; ++step) {
            if (step % 37 == 0)
                mix.moment(Mix::Scene(step / 37 % 4), step % 1000 > 200 ? step % 100 : -1, true);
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
    /// One of another length would silence all of them.
    void theLayersAreAsLongAsTheBeatsSay()
    {
        for (const char *name : Mix::names) {
            QFile file(QStringLiteral(HOME_DIR "/music/layers/%1.ogg").arg(QLatin1String(name)));
            QVERIFY2(file.open(QFile::ReadOnly), name);
            const QByteArray all = file.readAll();
            // Opus says how many samples to skip at the start, and Ogg where the last page ends.
            const auto head = all.indexOf("OpusHead"), last = all.lastIndexOf("OggS");
            QVERIFY2(head > 0 && last > head && all.size() > last + 14, name);
            const auto skipped = qFromLittleEndian<quint16>(all.constData() + head + 10);
            QCOMPARE(qFromLittleEndian<qint64>(all.constData() + last + 6) - skipped, m_beats.length);
        }
    }
    void bellsMakeRoomForTheChime()
    {
        for (double wait = 5; wait < 118; wait += 2.3) {
            Mix mix(m_beats);
            mix.moment(Mix::Settings, 10, true);
            pass(mix, wait);
            QVERIFY(heard(mix).contains(Mix::BellsOnBeats) && heard(mix).contains(Mix::BellsBetween) && !heard(mix).contains(Mix::BellsHigh));
            const float softer = mix.gain(Mix::Guitar, 0);
            mix.moment(Mix::Settings, 80, true);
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
            QVERIFY(mix.gain(Mix::Guitar, 0) > softer);
            QCOMPARE(heard(mix), QList<int>({Mix::Bass, Mix::Guitar, Mix::Brushes}));
        }
    }
    void whatEndedUnheardStaysUnheard()
    {
        Mix mix(m_beats);
        mix.moment(Mix::Settings, 99, true);
        pass(mix, 5);
        mix.over(true);
        mix.rest();
        int ahead = 0;
        QCOMPARE(mix.chime(10 * Mix::rate, &ahead), Mix::None);
        QCOMPARE(heard(mix), QList<int>({Mix::Bass, Mix::Guitar, Mix::Brushes}));
    }
};
QTEST_GUILESS_MAIN(MixTest)
#include "mix.moc"
