// What a sentence is taken for, in all the languages of the home screen, with the names that our apps really have.
#include "../src/ask.h"
#include "../radio/src/stations.h"
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QTest>
#include <QUrl>
#include <memory>

using namespace Qt::StringLiterals;

static const QStringList languages{"ar", "de", "en", "es", "fr", "hi", "it", "ja", "ko", "pt", "ru", "zh"};

class AskTest : public QObject
{
    Q_OBJECT
    const QDir home{HOME_DIR};
    QHash<QString, std::shared_ptr<Ask>> m_asks;
    QHash<QString, QVariantList> m_apps, m_places;
    /// Our apps by the names in their entries, and a few that somebody added.
    QVariantList apps(const QString &language)
    {
        QVariantList &all = m_apps[language];
        if (!all.isEmpty())
            return all;
        for (const char *app : {"radio", "films", "live", "weather", "photos", "files", "help", "backup", "../cast", "../remote", "../movein"}) {
            const QString id = u"io.github.oncrumpet."_s + QString(app).section(u'/', -1);
            QFile file(home.filePath(QString(app) + u"/session/"_s + id + u".desktop"_s));
            if (!file.open(QIODevice::ReadOnly))
                qFatal() << "Cannot read" << file.fileName();
            QString name;
            const QStringList lines = QString::fromUtf8(file.readAll()).split(u'\n');
            for (const QString &line : lines)
                if (line.startsWith("Name="_L1) || line.startsWith(u"Name["_s + language + u"]="_s))
                    name = line.section(u'=', 1);
            all << QVariantMap{{"id", id}, {"name", name}};
        }
        for (const auto &[id, name] : QList<std::pair<QString, QString>>{{"io.github.oncrumpet.market", "Crumpet Market"}, {"io.github.oncrumpet.browser", "Crumpet Browser"},
                 {"org.videolan.VLC", "VLC"}, {"net.supertuxkart.SuperTuxKart", "SuperTuxKart"}, {"com.example.YTM", "YouTube Music"}, {"com.jgraph.drawio", "draw.io"}})
            all << QVariantMap{{"id", id}, {"name", name}};
        return all;
    }
    const QVariantList places{QVariantMap{{"id", "network"}, {"name", "Network"}}, QVariantMap{{"id", "bluetooth"}, {"name", "Bluetooth"}},
        QVariantMap{{"id", "sound"}, {"name", "Sound"}}, QVariantMap{{"id", "tv"}, {"name", "TV and its remote"}}, QVariantMap{{"id", "picture"}, {"name", "Picture"}}, QVariantMap{{"id", "place"}, {"name", "Language and country"}},
        QVariantMap{{"id", "time"}, {"name", "Date and time"}}, QVariantMap{{"id", "system"}, {"name", "Updates and system"}}, QVariantMap{{"id", "privacy"}, {"name", "Privacy"}}, QVariantMap{{"id", "children"}, {"name", "Children"}}, QVariantMap{{"id", "home"}, {"name", "Home screen"}}, QVariantMap{{"id", "help"}, {"name", "Help"}}, QVariantMap{{"id", ""}, {"name", "Settings"}}};
    /// The answers in one line: "radio:jazz! video:some jazz web:some jazz". With "!" it is done at once.
    /// `own`: the settings' pages have their names in that language.
    QString told(const QString &language, const QString &sentence, bool bare = false, bool own = false)
    {
        QVariantList places = this->places;
        if (own && m_places.contains(language))
            places = m_places[language];
        else if (own) {
            QFile file(home.filePath(u"words/"_s + language + u".json"_s));
            const QJsonObject words = file.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(file.readAll()).object() : QJsonObject();
            for (QVariant &one : places) {
                QVariantMap place = one.toMap();
                const QString name = place["name"].toString();
                place["name"] = words[name].toString(name);
                one = place;
            }
            m_places[language] = places;
        }
        auto &kept = m_asks[language]; // Reading the words takes longer than all the rest.
        if (!kept) {
            kept = std::make_shared<Ask>(home.filePath("ask"));
            kept->setLanguage(language);
        }
        const Ask &ask = *kept;
        QStringList out;
        const QVariantList answers = ask.answers(sentence, bare ? QVariantList{} : apps(language), places);
        for (const QVariant &one : answers) {
            const QVariantMap is = one.toMap();
            // Whatever is typed: words leave the TV only after somebody has seen them.
            if (is["sure"].toBool() && !is["words"].toString().isEmpty())
                return u"goes out by itself: "_s + is["words"].toString();
            out << is["does"].toString() + u':' + is["id"].toString().section(u'.', -1) + is["words"].toString() + (is["sure"].toBool() ? "!" : "");
        }
        return out.join(u" | "_s);
    }

    /// "video:Frozen" is not how "video:Frozen please" begins.
    static bool begins(const QString &is, const QString &answer) { return (is + u" | "_s).startsWith(answer) && (answer.endsWith(u' ') || answer.endsWith(u':') || is.size() == answer.size() || is.mid(answer.size()).startsWith(u" | "_s)); }

private Q_SLOTS:
    void wholeWordsForAFewLetters()
    {
        const auto of = [](const QString &typed, const QStringList &words) {
            QStringList all;
            const QVariantList found = Ask::likely(typed, words);
            for (const QVariant &one : found)
                all << one.toMap()["label"].toString() + u'|' + one.toMap()["text"].toString();
            return all;
        };
        const QStringList some{"snooker", "old films", "films", "Élevage", "축구", "트로트", "أخبار", "Films", "2048"};
        QCOMPARE(of("s", some), QStringList());
        QCOMPARE(of("Sn", some), QStringList{"Snooker|Snooker"});
        QCOMPARE(of("snooker", some), QStringList());
        QCOMPARE(of("sn ", some), QStringList());
        QCOMPARE(of("play  sn", some), QStringList{"snooker|play  snooker"});
        // All of it before its end, and nothing twice.
        QCOMPARE(of("old fi", some), QStringList{"old films|old films"});
        QCOMPARE(of("the old fi", some), QStringList{"old films|the old films"});
        QCOMPARE(of("ele", some), QStringList{"Élevage|Élevage"});
        QCOMPARE(of("추", some), QStringList{"축구|축구"});
        for (const char *typed : {"트", "틀", "트로", "트롵"}) // As it is typed, letter by letter.
            QCOMPARE(of(QString::fromUtf8(typed), some), QStringList{"트로트|트로트"});
        QCOMPARE(of("20", some), QStringList());
        QCOMPARE(of("old ", some), QStringList());
        QCOMPARE(of("اخ", some), QStringList{"أخبار|أخبار"});
        // The real lists: "snooker" took somebody 35 presses.
        for (const QString &language : languages) {
            QFile file(home.filePath(u"ask/likely/"_s + language + u".txt"_s));
            if (!file.open(QIODevice::ReadOnly)) {
                // They have other keyboards, and get the English ones on that of Latin letters.
                QVERIFY2((QStringList{"hi", "ja", "zh"}).contains(language), qPrintable(language));
                continue;
            }
            const QStringList words = QString::fromUtf8(file.readAll()).trimmed().replace(u'\n', u", "_s).split(u", "_s);
            QVERIFY(words.size() > 150);
            for (const QString &word : words) {
                QVERIFY2(!word.isEmpty() && word == word.trimmed() && word.size() < 45 && !word.contains(u','), qPrintable(language + word));
                QVERIFY2(words.count(word) == 1, qPrintable(language + word));
            }
        }
        const Ask here(home.filePath("ask"));
        const auto first = [](const Ask &ask, const QString &typed, const QVariantList &apps = {}) { return ask.likely(typed, apps).value(0).toMap()["text"].toString(); };
        QCOMPARE(first(here, "sn"), QStringLiteral("snooker"));
        QCOMPARE(first(here, "co", {QVariantMap{{"name", "Copies"}}}), QStringLiteral("Copies"));
        QCOMPARE(first(here, "vlc p", {QVariantMap{{"name", "VLC Player"}}}), QStringLiteral("VLC Player"));
        Ask french(home.filePath("ask"));
        french.setLanguage("fr");
        QCOMPARE(first(french, "peti"), QStringLiteral("petit déjeuner"));
    }
    void inEnglish_data()
    {
        QTest::addColumn<QString>("sentence");
        QTest::addColumn<QString>("answer"); // how it begins
        const std::pair<const char *, const char *> all[] = {
            // What the members of the audience said they would say.
            {"a cooking show", "video:a cooking show | web:a cooking show | market:cooking show"},
            {"a detective", "video:a detective | web:"},
            {"a recipe for carbonara", "web:a recipe for carbonara | video:a recipe for carbonara"},
            {"play some jazz", "radio:jazz!"},
            {"Play some jazz, please.", "radio:jazz!"},
            {"the news", "video:the news | radio:news | web:the news"},
            {"open the radio", "app:radio!"},
            {"kind of blue", "video:kind of blue | web:kind of blue"},
            // Kinds of radio
            {"jazz", "radio:jazz | video:jazz"},
            {"I feel like a cooking show", "video:a cooking show | web:"},
            {"listen to the news", "radio:news | video:the news | "},
            {"watch the news", "video:the news | radio:news"},
            {"christmas music", "radio:christmas!"},
            {"put on a classical music station", "radio:classical!"},
            {"play rock and roll", "radio:rock!"},
            {"play jazz on YouTube", "video:jazz"},
            {"watch a jazz concert", "video:a jazz concert"},
            {"play kind of blue", "video:kind of blue | web:kind of blue"},
            // Apps and pages of the settings
            {"youtube", "video:!"},
            {"open YouTube", "video:!"},
            {"radio", "app:radio | video:radio"},
            {"music", "app:radio | app:YTM | video:music"},
            {"weather", "app:weather | "},
            {"open weather", "app:weather!"},
            {"Live TV", "app:live!"},
            {"tv", "app:live | place:tv | "},
            {"start vlc", "app:VLC!"},
            {"play supertuxkart", "app:SuperTuxKart!"},
            {"show me my photos", "app:photos!"},
            {"a film", "app:films | video:a film"},
            {"bluetooth", "place:bluetooth | "},
            {"open bluetooth", "place:bluetooth!"},
            {"sound", "place:sound | "},
            // Anything else
            {"play chess", "video:chess | web:chess | market:chess"},
            {"a chess game", "video:a chess game | market:chess"},
            {"how do I boil an egg", "web:how do I boil an egg | video:"},
            {"what's the capital of Peru?", "web:what's the capital of Peru? | video:"},
            {"The Voice", "video:The Voice | web:The Voice"},
            {"some like it hot", "video:some like it hot"},
            {"watch The Sound of Music", "video:The Sound of Music"},
            {"play", "video:play"},
            {"what to watch", "web:what to watch"},
            {"cbc.ca", "site:https://cbc.ca"},
            {"HTTPS://Example.org/A?b=c", "site:HTTPS://Example.org/A?b=c"},
            {"  watch   Amélie ", "video:Amélie"},
            // Titles that go on with words of an order
            {"watch Apocalypse Now", "video:Apocalypse Now | "},
            {"watch Now You See Me", "video:Now You See Me | "},
            {"can you please play Play Misty for Me", "video:Play Misty for Me | web:Play Misty for Me"},
            {"play Hello by Adele, please", "video:Hello by Adele | "},
            {"I want to watch Some Like It Hot", "video:Some Like It Hot | "},
            {"find Play Misty for Me", "video:Play Misty for Me | web:Play Misty for Me"},
            {"play Hello by Adele on YouTube", "video:Hello by Adele"},
            {"play some jazz now", "radio:jazz!"},
            {"play Thank You", "video:Thank You | "},
            {"watch Thank You, please", "video:Thank You | "},
            {"I need to watch Frozen", "video:Frozen | "},
            {"show us Frozen", "video:Frozen | "},
            {"find some racing games", "market:racing | "},
            {"get me some games for kids now", "market:games | "},
            {"open YouTube now", "video:!"},
            {"hey YouTube", "video:!"},
            {"play something on YouTube", "video: | video:something"},
            {"play Hello on YouTube", "video: | video:Hello"},
            {"open the YouTube app", "video:!"},
            {"watch YouTube", "video:!"},
            {"show me YouTube", "video:!"},
            {"find Hello on YouTube", "video: | video:Hello"},
            {"youtube.com", "site:https://youtube.com"},
            {"go to youtube.com/tv", "site:https://youtube.com/tv | "},
            {"show me youtube.com, please", "site:https://youtube.com | "},
            {"open Mr.Robot", "site:https://Mr.Robot | video:Mr.Robot | "},
            {"open draw.io", "app:drawio!"},
            {"watch YouTube please", "video:!"},
            {"I want YouTube now", "video:!"},
            {"watch See on YouTube", "video: | video:See"},
            {"I need Run Lola Run", "video:Run Lola Run"},
            {"open the YouTube for me", "video:!"},
            {"play Frozen please on YouTube", "video:Frozen"},
            {"play Frozen on YouTube please", "video:Frozen"},
            {"play Hello on YouTube by Adele", "video:Hello by Adele"},
            {"open YouTube Music", "app:YTM!"},
            {"youtube music", "app:YTM!"},
            // Two orders, words around a name, and what is on the TV itself
            {"go to jazz.radio", "site:https://jazz.radio | video:jazz.radio | "},
            {"go to radio.music", "site:https://radio.music | video:radio.music | "},
            {"play Hello YouTube", "video: | video:Hello"},
            {"play Open on YouTube", "video: | video:Open"},
            {"Hello on YouTube", "video: | video:Hello"},
            {"watch on YouTube", "video:!"},
            {"go to play.google.com", "site:https://play.google.com | video:play.google.com | "},
            {"go to example.org/now", "site:https://example.org/now | video:example.org/now | "},
            {"please turn the radio on", "app:radio! | video:the radio | "},
            {"turn the TV on", "app:live | video:the TV | place:tv | web:the TV | market:TV"},
            {"put the news on, please", "video:the news | app:live | radio:news | "},
            {"Put Your Records On", "video:Put Your Records On | web:Put Your Records On"},
            {"open youtube and play jazz", "video:jazz"},
            {"go to YouTube and search for cats", "video:cats"},
            {"open the radio and play jazz", "radio:jazz! | video:jazz | "},
            {"open Romeo and Juliet", "market:Romeo and Juliet | web:Romeo and Juliet | "},
            {"show me my pictures", "app:photos! | video:my pictures | "},
            {"what's the weather tomorrow", "app:weather | web:what's the weather tomorrow | "},
            {"will it rain today", "app:weather | video:will it rain today | "},
            {"set a timer for ten minutes", "app:weather | video:set a timer for ten minutes | "},
            {"open Netflix", "market:Netflix | web:Netflix | "},
            {"open the settings", "place:! | "},
            {"install minecraft", "market:minecraft | video:minecraft | "},
            {"play a game of chess", "market:chess | video:chess | "},
            {"open Radio and music", "app:radio!"},
            {"download the radio", "app:radio | market:radio | "},
            {"install Angry Birds Star Wars Two", "market:Angry Birds Star Wars Two | "},
            {"play Hello by Adele", "video:Hello by Adele | web:Hello by Adele | market:Hello by Adele"},
            {"put on ON", "video:ON | "},
            {"install a game", "market:games | video:a game | "},
            {"watch cats on YouTube and play jazz", "video:cats and play jazz"},
            {"open the YouTube Music", "app:YTM!"},
            {"play Set Fire to the Rain", "video:Set Fire to the Rain | "},
            {"hey Google, play jazz", "radio:jazz!"},
            {"open the music app", "app:radio!"},
            {"please please me", "video:please please me | "},
            {"play \"Watch Dogs\"", "video:Watch Dogs | web:Watch Dogs | market:Watch Dogs | video:play \"Watch Dogs\""},
            {"the-rock.com", "site:https://the-rock.com"},
            {"go to en.wikipedia.org/wiki/Squid_Game", "site:https://en.wikipedia.org/wiki/Squid_Game | "},
            {"open the settings app", "place:! | "},
            {"install VLC", "app:VLC | "},
            {"play The Pictures", "video:The Pictures | "},
            {"watch a movie", "app:films | video:a movie | web:a movie | market:movie"},
        };
        for (const auto &[sentence, answer] : all)
            QTest::newRow(sentence) << QString::fromUtf8(sentence) << QString::fromUtf8(answer);
    }
    void inEnglish()
    {
        QFETCH(QString, sentence);
        QFETCH(QString, answer);
        const QString is = told(u"en"_s, sentence);
        QVERIFY2(begins(is, answer), qPrintable(is));
    }

    void inOtherLanguages_data()
    {
        QTest::addColumn<QString>("language");
        QTest::addColumn<QString>("sentence");
        QTest::addColumn<QString>("answer");
        const std::tuple<const char *, const char *, const char *> all[] = {
            {"de", "Spiel etwas Jazz", "radio:jazz!"}, {"de", "öffne das Radio", "app:radio!"}, {"de", "Mach das Radio an", "app:radio!"}, {"de", "eine Kochsendung", "video:eine Kochsendung | web:"},
            {"de", "Ich möchte einen Krimi sehen", "video:einen Krimi"}, {"de", "Rezept für Carbonara", "web:Rezept für Carbonara"}, {"de", "die Nachrichten", "video:die Nachrichten | radio:news"},
            {"de", "play some jazz", "radio:jazz!"}, {"de", "Wetter", "app:weather"}, {"de", "Filme", "app:films!"}, {"de", "Straße der Lieder", "video:Straße der Lieder"},
            {"fr", "mets du jazz", "radio:jazz!"}, {"fr", "ouvre la radio", "app:radio!"}, {"fr", "une émission de cuisine", "video:une émission de cuisine"}, {"fr", "j’ai envie d’une émission de cuisine", "video:une émission de cuisine"},
            {"fr", "recette de carbonara", "web:recette de carbonara"}, {"fr", "regarder l'opéra de Paris", "video:l'opéra de Paris"}, {"fr", "l'actualité", "video:l'actualité | radio:news"}, {"fr", "les infos", "video:les infos | radio:news"}, {"fr", "ouvre la météo", "app:weather!"}, {"fr", "je veux regarder Moi, moche et méchant", "video:Moi, moche et méchant"},
            {"es", "pon jazz", "radio:jazz!"}, {"es", "abre la radio", "app:radio!"}, {"es", "un programa de cocina", "video:un programa de cocina"}, {"es", "quiero ver las noticias", "video:las noticias | radio:news"},
            {"es", "receta de carbonara", "web:receta de carbonara"}, {"es", "pon jazz en YouTube", "video:jazz"},
            {"it", "metti un po' di jazz", "radio:jazz!"}, {"it", "apri la radio", "app:radio!"}, {"it", "un programma di cucina", "video:un programma di cucina"}, {"it", "ricetta della carbonara", "web:ricetta della carbonara"},
            {"it", "le notizie", "video:le notizie | radio:news"},
            {"pt", "toca um pouco de jazz", "radio:jazz!"}, {"pt", "abre o rádio", "app:radio!"}, {"pt", "um programa de culinária", "video:um programa de culinária"}, {"pt", "receita de carbonara", "web:receita de carbonara"},
            {"pt", "as notícias", "video:as notícias | radio:news"},
            {"ru", "включи джаз", "radio:jazz!"}, {"ru", "открой радио", "app:radio!"}, {"ru", "кулинарное шоу", "video:кулинарное шоу"}, {"ru", "покажи мне новости", "video:новости | radio:news"},
            {"ru", "рецепт карбонары", "web:рецепт карбонары"}, {"ru", "найди мой любимый фильм", "video:мой любимый фильм"},
            {"ar", "شغل الجاز", "radio:jazz!"}, {"ar", "افتح الراديو", "app:radio!"}, {"ar", "برنامج طبخ", "video:برنامج طبخ"}, {"ar", "وصفة كاربونارا", "web:وصفة كاربونارا"}, {"ar", "الأخبار", "video:الأخبار | radio:news"},
            {"hi", "जैज़ बजाओ", "radio:jazz!"}, {"hi", "रेडियो खोलो", "app:radio!"}, {"hi", "खाना पकाने का शो", "video:खाना पकाने का शो"}, {"hi", "कार्बोनारा की रेसिपी", "web:कार्बोनारा की रेसिपी"}, {"hi", "समाचार दिखाओ", "video:समाचार | radio:news"},
            {"ja", "ジャズを流して", "radio:jazz!"}, {"ja", "ラジオを開いて", "app:radio!"}, {"ja", "料理番組が見たい", "video:料理番組"}, {"ja", "カルボナーラのレシピ", "web:カルボナーラのレシピ"}, {"ja", "ニュース", "video:ニュース | radio:news"},
            {"ja", "天気", "app:weather"}, {"ja", "じゃずをながして", "radio:jazz!"}, {"ja", "らじお", "app:radio"}, {"ja", "play some jazz", "radio:jazz!"},
            {"ko", "재즈 틀어 줘", "radio:jazz!"}, {"ko", "라디오를 열어줘", "app:radio!"}, {"ko", "요리 프로그램 보여줘", "video:요리 프로그램"}, {"ko", "카르보나라 레시피", "web:카르보나라 레시피"}, {"ko", "뉴스", "video:뉴스 | radio:news"},
            {"zh", "播放爵士乐", "radio:jazz!"}, {"zh", "打开收音机", "app:radio!"}, {"zh", "我想看烹饪节目", "video:烹饪节目"}, {"zh", "培根蛋面食谱", "web:培根蛋面食谱"}, {"de", "öffne jetzt YouTube", "video:!"}, {"de", "zeig mir mal Frozen", "video:Frozen | "}, {"de", "spiel Danke", "video:Danke | "}, {"de", "Was Frauen wollen ansehen", "video:Was Frauen wollen | "},
            {"es", "me apetece ver Coco", "video:Coco | "}, {"es", "abre YouTube ahora", "video:!"}, {"fr", "j'ai envie de regarder Amélie", "video:Amélie | "}, {"fr", "trouve-moi un jeu maintenant", "market:jeux | "},
            {"it", "ho voglia di vedere Coco", "video:Coco | "}, {"pt", "estou com vontade de assistir Coco", "video:Coco | "}, {"pt", "abre o YouTube agora", "video:!"},
            {"ru", "мне хочется посмотреть Холоп", "video:Холоп | "}, {"ru", "включи мне Холоп", "video:Холоп | "}, {"ar", "شغل لي فيروز", "video:فيروز | "},
            {"ko", "겨울왕국 좀 보여줘", "video:겨울왕국 | "}, {"ko", "나는 솔로 보여줘", "video:나는 솔로 | "}, {"hi", "शोले अभी दिखाओ", "video:शोले | "}, {"hi", "मुझे शोले देखना है", "video:शोले | "},
            {"ja", "今、会いにゆきますが見たい", "video:今、会いにゆきます | "},
            {"zh", "播放谢谢", "video:谢谢 | "}, {"zh", "打开YouTube吧", "video:!"}, {"zh", "给我播放卧虎藏龙", "video:卧虎藏龙 | "}, {"zh", "看我不是药神", "video:我不是药神"}, {"zh", "新闻", "video:新闻 | radio:news"},
            {"zh", "在YouTube上播放爵士乐", "video:爵士乐"}, {"zh", "我想在YouTube上看卧虎藏龙", "video:卧虎藏龙"},
            {"de", "kannst du mir Frozen auf YouTube zeigen", "video:Frozen"}, {"de", "könntest du bitte Das Boot abspielen", "video:Das Boot | "}, {"de", "wir wollen Das Boot ansehen", "video:Das Boot | "}, {"de", "Hier und jetzt hören", "video:Hier und jetzt | "},
            {"hi", "YouTube पर जैज़ बजाओ", "video:जैज़"}, {"hi", "मैं हूं ना दिखाओ", "video:मैं हूं ना | "}, {"ko", "유튜브 열어줘", "video:!"}, {"ko", "고양이 보여줘", "video:고양이 | "}, {"ko", "라디오가 듣고 싶어", "app:radio!"}, {"ko", "유튜브 가족 영화 보여줘", "video:가족 영화"}, {"ko", "요가 틀어줘", "video:요가 | web:요가 | market:요가"},
            {"ja", "youtube.comを開いて", "site:https://youtube.com | "}, {"zh", "打开youtube.com", "site:https://youtube.com | "}, {"zh", "去cbc.ca", "site:https://cbc.ca | "}, {"es", "quiero ver YouTube por favor", "video:!"},
            {"ko", "재즈가 듣고 싶어", "radio:jazz!"}, {"ko", "유튜브 틀어줘", "video:!"},
            {"es", "abre radio.de", "site:https://radio.de | video:radio.de | "}, {"es", "abre musica.de", "site:https://musica.de | video:musica.de | "}, {"es", "enciende la radio", "app:radio! | video:la radio | "}, {"es", "abre YouTube y busca gatos", "video:gatos"}, {"es", "quiero jugar a un juego", "market:juegos | video:un juego | "}, {"es", "el tiempo entre costuras", "video:el tiempo entre costuras | web:el tiempo entre costuras | market:el tiempo entre costuras"},
            {"de", "auf YouTube schauen", "video:!"}, {"de", "geh auf YouTube", "video:!"}, {"de", "geh auf YouTube und suche nach Katzen", "video:Katzen"}, {"de", "Romeo und Julia", "video:Romeo und Julia | web:Romeo und Julia | market:Romeo und Julia"}, {"de", "zeig mir meine Bilder", "app:photos! | video:meine Bilder | "}, {"de", "lade Minecraft herunter", "market:Minecraft | video:Minecraft | "},
            {"fr", "va sur YouTube", "video:!"}, {"fr", "j'ai envie de regarder Amélie sur YouTube", "video:Amélie"}, {"fr", "j'aimerais voir Amélie sur YouTube", "video:Amélie"}, {"fr", "allume la télé", "app:live | video:la télé | web:la télé | market:télé"}, {"fr", "joue à Minecraft", "market:Minecraft | video:Minecraft | "}, {"fr", "quel temps fait-il demain", "app:weather | web:quel temps fait-il demain | "},
            {"it", "vai su YouTube", "video:!"}, {"it", "che tempo fa domani", "app:weather | web:che tempo fa domani | "},
            {"pt", "como está o tempo amanhã", "app:weather | web:como está o tempo amanhã | "}, {"pt", "quero jogar um jogo", "market:jogos | video:um jogo | "},
            {"ru", "зайди на ютуб", "video:!"}, {"ru", "покажи мои фотографии", "app:photos! | video:мои фотографии | "}, {"ru", "война и мир", "video:война и мир | web:война и мир | market:война и мир"}, {"ru", "открой ютуб и найди котов", "video:котов"},
            {"ar", "أرني صوري", "app:photos! | video:صوري | "}, {"ar", "افتح يوتيوب وشغل فيروز", "video:فيروز"}, {"ar", "حمل ماينكرافت", "market:ماينكرافت | video:ماينكرافت | "},
            {"hi", "मैं क्रिकेट देखना चाहता हूँ", "video:क्रिकेट | app:live | web:क्रिकेट | market:क्रिकेट"}, {"hi", "मेरी तस्वीरें दिखाओ", "app:photos! | video:मेरी तस्वीरें | "}, {"hi", "मुझे फिल्म देखनी है", "app:films | video:फिल्म | web:फिल्म | market:फिल्म"}, {"hi", "यूट्यूब खोलो और गाने बजाओ", "video:गाने"},
            {"ja", "YouTubeで見たい", "video:!"}, {"ja", "YouTubeを開いて猫の動画を見せて", "video:猫の動画"}, {"ja", "日本語.jp", "site:https://日本語.jp"}, {"ja", "今日のニュースを見せて", "video:今日のニュース | radio:news | web:今日のニュース | app:live | "}, {"ja", "明日の天気は", "app:weather | video:明日の天気は | web:明日の天気は | market:明日の天気は"}, {"ja", "ゲームがしたい", "market:ゲーム | video:ゲーム | "}, {"ja", "君の名はが見たい", "video:君の名は | web:君の名は | market:君の名は"},
            {"ko", "유튜브가 보고 싶어", "video:!"}, {"ko", "YouTube Music이 듣고 싶어", "app:YTM! | video:YouTube Music | "}, {"ko", "jazz가 듣고 싶어", "radio:jazz! | video:jazz | "}, {"ko", "rock이 듣고 싶어", "radio:rock! | video:rock | "}, {"ko", "날씨가 보고 싶어", "app:weather | video:날씨 | web:날씨 | market:날씨"}, {"ko", "축구가 보고 싶어", "video:축구 | app:live | web:축구 | market:축구"}, {"ko", "호랑이가 보고 싶어", "video:호랑이 | web:호랑이 | market:호랑이"}, {"ko", "어린이 보여줘", "video:어린이 | web:어린이 | market:어린이"}, {"ko", "소설가 보고 싶어", "video:소설가 | web:소설가 | market:소설가"}, {"ko", "음악가 보고 싶어", "video:음악가 | web:음악가 | market:음악가"}, {"ko", "게임이 필요해", "market:게임 | video:게임이 | "}, {"ko", "마인크래프트가 필요해", "video:마인크래프트 | web:마인크래프트 | market:마인크래프트"}, {"ko", "유튜브에서 보여줘", "video:!"}, {"ko", "유튜브로 음악 듣고 싶어", "video:음악"}, {"ko", "유튜브 열고 고양이 영상 보여줘", "video:고양이 영상"}, {"ko", "파일이 필요해", "app:files! | "}, {"ko", "내일 날씨 어때", "app:weather | web:내일 날씨 어때 | "}, {"ko", "네이버.한국", "site:https://네이버.한국"}, {"ko", "마인크래프트 설치해줘", "market:마인크래프트 | video:마인크래프트 | "},
            {"zh", "例子.中国", "site:https://例子.中国"}, {"zh", "去年的照片", "app:photos | video:去年的照片 | web:去年的照片 | "}, {"zh", "去年的电影", "video:去年的电影 | web:去年的电影 | market:去年的电影"}, {"zh", "去哪儿", "web:去哪儿 | video:去哪儿"}, {"zh", "去年天气怎么样", "app:weather | web:去年天气怎么样 | "}, {"zh", "去YouTube", "video:!"}, {"zh", "我想看玩具总动员", "video:玩具总动员 | web:玩具总动员 | market:玩具总动员"}, {"zh", "想见你", "video:想见你 | web:想见你 | market:想见你"}, {"zh", "听风者", "video:听风者 | web:听风者 | market:听风者"}, {"zh", "放松音乐", "radio:calm! | video:放松音乐 | "}, {"zh", "看我的照片", "app:photos! | video:我的照片 | "}, {"zh", "下载我的世界", "market:我的世界 | video:我的世界 | "}, {"zh", "打开YouTube看猫的视频", "video:猫的视频"},
            {"de", "turn the radio on", "app:radio!"}, {"de", "open youtube and play jazz", "video:jazz"}, {"zh", "去照片", "app:photos!"}, {"zh", "播放手机里的视频", "app:cast | video:手机里的视频 | "}, {"zh", "正能量视频", "video:正能量视频 | "}, {"zh", "打开网络", "place:network! | "}, {"es", "pon los 80", "radio:oldies!"}, {"de", "mach den Fernseher aus", "app:live | "}, {"de", "mach YouTube aus", "video: | "}, {"de", "play Watch Dogs", "video:Watch Dogs | "}, {"ko", "방송이 듣고 싶어", "video:방송이 | app:live | "}, {"ko", "유튜브가", "video:!"}, {"ko", "비가 보고 싶어", "video:비가 | "}, {"de", "zeig mir YouTube", "video:!"}, {"de", "ich möchte YouTube schauen", "video:!"}, {"es", "quiero ver YouTube", "video:!"}, {"ja", "YouTubeが見たい", "video:!"}, {"zh", "看YouTube", "video:!"}, {"ar", "افتح تطبيق اليوتيوب", "video:!"}, {"ja", "ユーチューブを開いて", "video:!"}, {"ru", "открой ютуб", "video:!"},
        };
        for (const auto &[language, sentence, answer] : all)
            QTest::addRow("%s %s", language, sentence) << QString(language) << QString::fromUtf8(sentence) << QString::fromUtf8(answer);
    }
    void inOtherLanguages()
    {
        QFETCH(QString, language);
        QFETCH(QString, sentence);
        QFETCH(QString, answer);
        const QString is = told(language, sentence);
        QVERIFY2(begins(is, answer), qPrintable(is));
    }

    // What readers of all languages tried. Here the settings have the names that they have on the TV.
    void sentences()
    {
        QFile file(home.filePath("tests/sentences.txt"));
        QVERIFY(file.open(QIODevice::ReadOnly));
        QStringList wrong, seen;
        const QStringList lines = QString::fromUtf8(file.readAll()).split(u'\n', Qt::SkipEmptyParts);
        for (const QString &line : lines) {
            if (line.startsWith(u'#'))
                continue;
            const QString language = line.section(u'|', 0, 0), is = told(language, line.section(u'|', 1, 1), false, true);
            const QStringList wanted = line.section(u'|', 2).split(u'|', Qt::SkipEmptyParts);
            seen << language;
            // An answer is wanted as it stands: "web:Netflix" is not "web:Netflix install".
            const QString answers = u"| "_s + is + u" |"_s;
            if (std::none_of(wanted.cbegin(), wanted.cend(), [&](const QString &one) {
                    const QString all = u"| "_s + QString(one.startsWith(u'^') ? one.mid(1) : one).replace(" > "_L1, " | "_L1);
                    const auto holds = [&](const QString &these) { return one.startsWith(u'^') ? answers.startsWith(these) : answers.contains(these); };
                    return holds(all + u" |"_s); // with its "!", or without: then the TV has to ask first
                })
                || is.count(u" | "_s) > 4) // The page has room for five.
                wrong << line + u" → "_s + is;
        }
        seen.removeDuplicates();
        seen.sort();
        QCOMPARE(seen, languages);
        QVERIFY2(wrong.isEmpty(), qPrintable(wrong.join(u'\n')));
    }

    // Every app is found by its own name, in every language.
    void byName()
    {
        for (const QString &language : languages) {
            Ask ask(home.filePath("ask"));
            ask.setLanguage(language);
            const QVariantList all = apps(language);
            for (const QVariant &app : all) {
                const QVariantMap first = ask.answers(app.toMap()["name"].toString(), all, places).value(0).toMap();
                QVERIFY2(first["id"] == app.toMap()["id"] && first["sure"].toBool(), qPrintable(language + u": "_s + app.toMap()["name"].toString()));
            }
        }
    }

    // Only what is there is offered, and only the first one can be done at once.
    void nothingThatIsNotThere()
    {
        QCOMPARE(told(u"en"_s, u"play some jazz"_s, true), QString());
        QCOMPARE(told(u"en"_s, u"open bluetooth"_s, true), u"place:bluetooth!"_s);
        // Of an address on its own nothing else is offered, in no language.
        for (const auto &[language, address] : QList<std::pair<QString, QString>>{{"en", "cbc.ca"}, {"zh", "例子.中国"}, {"ja", "日本語.jp"}, {"ko", "네이버.한국"}, {"en", "play.google.com"}})
            QCOMPARE(told(language, address), u"site:https://"_s + address);
        for (const char *empty : {"", "   ", "?!", "\u0301"})
            QCOMPARE(told(u"en"_s, QString::fromUtf8(empty)), QString());
        const QString nothing = told(u"xx"_s, u"a cooking show"_s); // no such file
        QVERIFY2(nothing.startsWith("video:a cooking show"_L1), qPrintable(nothing));
        for (const char *sentence : {"open tv", "open crumpet", "play music", "the"}) {
            const QString is = told(u"en"_s, QString::fromUtf8(sentence));
            QVERIFY2(!is.isEmpty() && is.count(u'!') <= 1 && is.count(u'|') <= 4 && (!is.contains(u'!') || is.section(u" | "_s, 0, 0).endsWith(u'!')), qPrintable(is));
        }
        // Two apps have that in their name.
        QVERIFY(!told(u"en"_s, u"open crumpet"_s).contains(u'!'));
    }

    // An app that somebody added goes before another name of ours, and before a word that only looks like it.
    void addedApps()
    {
        const auto first = [&](const QString &language, const QString &sentence, const QStringList &names) {
            QVariantList all{QVariantMap{{"id", "io.github.oncrumpet.films"}, {"name", "Films"}}};
            for (const QString &name : names)
                all << QVariantMap{{"id", name}, {"name", name}};
            Ask ask(home.filePath("ask"));
            ask.setLanguage(language);
            return ask.answers(sentence, all, {}).value(0).toMap()["id"].toString();
        };
        QCOMPARE(first(u"en"_s, u"open movies"_s, {}), u"io.github.oncrumpet.films"_s);
        QCOMPARE(first(u"en"_s, u"open movies"_s, {u"Movies"_s}), u"Movies"_s);
        QCOMPARE(first(u"ko"_s, u"고양이 열어줘"_s, {u"고양"_s, u"고양이"_s}), u"고양이"_s);
        // Also one whose name is kept whole as a title in the lists, and one that is a word of an order.
        QCOMPARE(first(u"en"_s, u"open google photos"_s, {u"Google Photos"_s}), u"Google Photos"_s);
        QCOMPARE(first(u"en"_s, u"watch dogs"_s, {u"Watch Dogs"_s}), u"Watch Dogs"_s);
        QCOMPARE(first(u"zh"_s, u"打开百度地图"_s, {u"百度地图"_s}), u"百度地图"_s);
        QCOMPARE(first(u"ko"_s, u"크롬이 필요해"_s, {u"크롬 브라우저"_s}), u"크롬 브라우저"_s);
    }

    // Whatever somebody types, nobody waits for it.
    void longOnes()
    {
        const QString is = told(u"en"_s, u"play some a the "_s.repeated(2000));
        QVERIFY(is.size() < 2000);
        told(u"ja"_s, u"のを"_s.repeated(2000));
        // "Turn … on" around the same words again and again
        for (const QString &language : languages)
            told(language, u"turn x"_s + u" on"_s.repeated(60));
        told(u"en"_s, u"open YouTube and play "_s.repeated(200));
    }

    void addresses()
    {
        QTemporaryDir folder;
        Ask ask(home.filePath("ask"), folder.path());
        const auto chosen = [&](const QByteArray &config) {
            QFile file(folder.filePath("config.json"));
            QVERIFY(file.open(QIODevice::WriteOnly));
            file.write(config);
        };
        const QString hard = u"R&B #1 100% é?"_s, google = u"https://www.google.com/search?q=R%26B+%231+100%25+%C3%A9%3F"_s;
        QCOMPARE(ask.webAddress(hard), google);
        QCOMPARE(ask.webHost(), u"google.com"_s);
        chosen("{\"search\": \"https://duckduckgo.com/?q=%s\"}");
        QCOMPARE(ask.webAddress(hard), u"https://duckduckgo.com/?q=R%26B+%231+100%25+%C3%A9%3F"_s);
        QCOMPARE(ask.webHost(), u"duckduckgo.com"_s);
        for (const char *bad : {"{\"search\": \"http://example.org/?q=%s\"}", "{\"search\": \"https://example.org/\"}", "{\"search\": \"https://%s/%s\"}", "{\"search\": 3}", "{", ""}) {
            chosen(bad);
            QCOMPARE(ask.webAddress(hard), google);
        }
        static const QRegularExpression search(u"^https://www\\.youtube\\.com/tv\\?a=\\d+#/search\\?q=R%26B\\+%231\\+100%25\\+%C3%A9%3F$"_s);
        QVERIFY2(search.match(ask.videoAddress(hard)).hasMatch(), qPrintable(ask.videoAddress(hard)));
        // The same search again is another page too, so that it loads when YouTube is open already.
        QVERIFY(ask.videoAddress(hard) != ask.videoAddress(hard));
        QCOMPARE(ask.videoAddress({}), u"https://www.youtube.com/tv"_s);
        // As KDE hands it to the browser, which refuses an address with spaces and writes the rest as it was.
        for (const QString &address : {ask.videoAddress(hard + u" a+b"_s), ask.webAddress(hard + u" a+b"_s)}) {
            const QString handed = QUrl(address).toString();
            QVERIFY2(!handed.contains(u' '), qPrintable(handed));
            QCOMPARE(QUrl(handed).toString(QUrl::FullyEncoded), address);
            QVERIFY(address.endsWith("+a%2Bb"_L1));
        }
    }

    // What only looks like it: Help is about this TV, and 雪女 is a tale.
    void notOffered()
    {
        for (const auto &[language, sentence, answer] : QList<std::tuple<QString, QString, QString>>{{"en", "how do I use Excel", "app:help"}, {"zh", "微信怎么用", "app:help"}, {"ja", "雪女", "app:weather"}, {"en", "find us open highlights", "find"}})
            QVERIFY2(!told(language, sentence).contains(answer), qPrintable(language + u' ' + sentence + u" → "_s + told(language, sentence)));
    }

    // "Turn YouTube off" is offered, but nothing opens by itself.
    void offOpensNothing()
    {
        for (const auto &[language, sentence] : QList<std::pair<QString, QString>>{{"de", "mach YouTube aus"}, {"en", "turn YouTube off"}, {"en", "close YouTube"}, {"de", "Radio aus"}, {"en", "turn the radio off"}, {"es", "apaga la radio"}})
            QVERIFY2(!told(language, sentence).contains(u'!'), qPrintable(language + u' ' + sentence + u" → "_s + told(language, sentence)));
    }

    // A misspelt name in a file of words would be left out without a word.
    void theFiles()
    {
        const auto keys = [](const QJsonValue &value) { return value.toObject().keys(); };
        QStringList kinds = stations::kinds();
        kinds.sort();
        QStringList files;
        for (const QString &language : languages)
            files << language + u".json"_s;
        QCOMPARE(QDir(home.filePath("ask")).entryList({"*.json"}, QDir::Files, QDir::Name), files);
        for (const QString &language : languages) {
            QFile file(home.filePath(u"ask/"_s + language + u".json"_s));
            QVERIFY(file.open(QIODevice::ReadOnly));
            QJsonObject all = QJsonDocument::fromJson(file.readAll()).object();
            all.remove("together");
            for (const char *some : {"joinsOrTitle", "wishes", "goTo", "i", "around", "after", "sounds", "offAtEnd", "keeps", "gets", "titlesAlone"})
                all.remove(some);
            QCOMPARE(all.keys(), QStringList({"about", "anyApp", "anyGame", "appWords", "apps", "articles", "asks", "beside", "changes", "channels", "clock", "end", "fillers", "fresh", "fromPhone", "game", "gameNames", "games", "how", "installs", "joins", "kinds", "listens", "little", "live", "match", "media", "mine", "off", "onWeb", "onYoutube", "orders", "phones", "places", "plays", "programs", "recorded", "removes", "searches", "shares", "sky", "start", "stations", "stays", "thens", "timers", "titles", "toPlay", "videos", "weather", "youtube", "youtubeApps", "youtubeMusic"}));
            QJsonObject start = all["start"].toObject();
            start.remove("unless");
            start.remove("nouns");
            QCOMPARE(keys(start), QStringList({"get", "hear", "open", "polite", "see", "want"}));
            // "maybe": politeness that is as often the end of a title.
            QJsonObject end = all["end"].toObject();
            end.remove("unless");
            QCOMPARE(keys(end), QStringList({"get", "hear", "maybe", "open", "polite", "see", "want"}));
            QCOMPARE(keys(all["kinds"]), kinds);
            // A page or an app that is not there would never be offered.
            for (const char *key : {"apps", "places", "about", "orders"})
                for (const QString &one : keys(all[QLatin1String(key)])) {
                    const auto isIt = [&](const QVariant &there) { const QString id = there.toMap()["id"].toString(); return id == one || id == u"io.github.oncrumpet."_s + one; };
                    const QVariantList ours = apps(language) + places;
                    QVERIFY2(std::any_of(ours.cbegin(), ours.cend(), isIt), qPrintable(language + u' ' + QLatin1String(key) + u' ' + one));
                }
            // Titles are read first, so an order that is one, too, would never be understood.
            const QJsonArray titles = all["titles"].toArray();
            for (const QJsonValue &page : all["orders"].toObject())
                for (const QJsonValue &order : page.toArray())
                    QVERIFY2(!titles.contains(order), qPrintable(language + u' ' + order.toString()));
            const QJsonObject words = all["kinds"].toObject();
            for (const QString &kind : kinds)
                QVERIFY2(!words[kind].toArray().isEmpty(), qPrintable(language + u' ' + kind));
        }
    }
};
QTEST_GUILESS_MAIN(AskTest)
#include "ask.moc"
