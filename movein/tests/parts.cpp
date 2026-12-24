// Where things go, what is written down, and what the page decides, each without a network.
#include "../src/keeper.h"
#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QJSEngine>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>
#include <csignal>
#include <sys/resource.h>
#include <sys/stat.h>
using namespace place;
using namespace Qt::StringLiterals;

class PartsTest : public QObject
{
    Q_OBJECT
    std::unique_ptr<QTemporaryDir> m_home;
    static inline qint64 s_room = 0;
    static inline bool s_syncs = true, s_contacts = true;
    /// After how many times the disk stops doing what it is asked, or -1.
    static inline int s_breaks = -1;
    /// Files that had their own name already whenever the disk was asked to write.
    static inline QStringList s_early;
    static inline QString s_folder;

    static QString here(const QString &path) { return QStringLiteral(HERE) + u'/' + path; }
    static QByteArray read(const QString &path)
    {
        QFile file(path);
        return file.open(QFile::ReadOnly) ? file.readAll() : QByteArray("(not there)");
    }
    static void write(const QString &path, const QByteArray &what)
    {
        QDir().mkpath(QFileInfo(path).path());
        QFile file(path);
        QVERIFY(file.open(QFile::WriteOnly) && file.write(what) == what.size());
    }
    QString at(const QString &path) const { return m_home->filePath(path); }
    /// All there is at home, without folders.
    QStringList all() const
    {
        QStringList names;
        for (QDirIterator it(m_home->path(), QDir::Files | QDir::Hidden | QDir::System, QDirIterator::Subdirectories); it.hasNext();)
            names << it.next().sliced(m_home->path().size() + 1);
        names.sort();
        return names;
    }
    static void bring(Keeper &keeper, int id, const QString &shelf, const QString &path, const QByteArray &what, qint64 when = 0)
    {
        keeper.begin(id, shelf, path, what.size(), when);
        if (!what.isEmpty())
            keeper.take(what);
    }
private Q_SLOTS:
    void init()
    {
        m_home = std::make_unique<QTemporaryDir>();
        // What arrives must not end up in anyone's own folders.
        qputenv("HOME", m_home->path().toUtf8());
        for (const char *name : {"XDG_CONFIG_HOME", "XDG_DATA_HOME"})
            qunsetenv(name);
        s_room = 100 * Keeper::leaveFree;
        s_syncs = s_contacts = true;
        s_breaks = -1;
        s_early.clear();
        s_folder.clear();
        Keeper::room = [](const QString &) { return s_room; };
        Keeper::sync = [](int) {
            if (!s_folder.isEmpty())
                s_early << QDir(s_folder).entryList(QDir::Files);
            return s_syncs && (s_breaks < 0 || s_breaks-- > 0);
        };
        Keeper::hasContacts = [] { return s_contacts; };
    }

    void aPathCannotLeaveItsFolder()
    {
        QCOMPARE(safePath(u"Trip/Été 🏖.jpg"_s), u"Trip/Été 🏖.jpg"_s);
        for (const QString &bad : {u""_s, u"/etc/passwd"_s, u"../a"_s, u"a/../../b"_s, u"a//b"_s, u"a/"_s, u"."_s, u"a/./b"_s, u" .. /a"_s, u"\u202e..\u202c/a"_s, u"\n../a"_s})
            QVERIFY2(!safePath(bad), qPrintable(bad));
        // A Windows path is one odd name here, not a way anywhere.
        QCOMPARE(safePath(u"..\\..\\a.txt"_s), u"\\..\\a.txt"_s);
        QCOMPARE(safePath(u"photo\u202Egpj.exe"_s), u"photogpj.exe"_s);
        QCOMPARE(safePath(u"a\0b\n.txt"_s), u"ab.txt"_s);
        // The way a Mac writes it.
        QCOMPARE(safePath(u"e\u0301.txt"_s), u"\u00e9.txt"_s);
        const auto longest = safePath(QString(u"🏖"_s).repeated(200) + u".jpg"_s);
        QVERIFY(longest && longest->toUtf8().size() <= 240 && longest->endsWith(u".jpg"_s));
        QCOMPARE(QString::fromUtf8(longest->toUtf8()), *longest);
        QVERIFY(!safePath(QString(u"a/"_s).repeated(60) + u"a"_s));
        QVERIFY(!shelfOf(u"config"_s) && !shelfOf({}));
        QCOMPARE(another(u"a.txt"_s, 1), u"a.txt"_s);
        QCOMPARE(another(u"a.txt"_s, 2), u"a (2).txt"_s);
        QCOMPARE(another(u".bashrc"_s, 2), u".bashrc (2)"_s);
    }
    void nothingGetsToWhereProgramsStartByThemselves()
    {
        // Right in a folder nothing is hidden. Further down it can be: a project has its ".git".
        QCOMPARE(safePath(u".config/autostart/x.desktop"_s), u"config/autostart/x.desktop"_s);
        QCOMPARE(safePath(u". .config/x"_s), u"config/x"_s);
        QCOMPARE(safePath(u"Code/.git/config"_s), u"Code/.git/config"_s);
        QVERIFY(!safePath(u"..."_s));
        // Someone deleted "Music". Since then the whole home folder counts as that.
        write(at(u".config/user-dirs.dirs"_s), "XDG_MUSIC_DIR=\"$HOME/\"\nXDG_VIDEOS_DIR=\"$HOME/films\"\nXDG_PICTURES_DIR=\"$HOME/.config\"\n");
        QCOMPARE(QDir(QStandardPaths::writableLocation(QStandardPaths::MusicLocation)), QDir(m_home->path()));
        QDir().mkpath(at(u"Documents"_s));
        QVERIFY(QFile::link(at(u"Documents"_s), at(u"films"_s)));
        QVERIFY(QFile::link(at(u".config"_s), at(u"Documents/linked"_s)));
        QVERIFY(QFile::link(m_home->path(), at(u"Documents/home"_s)));
        Keeper keeper;
        QSignalSpy kept(&keeper, &Keeper::kept), refused(&keeper, &Keeper::refused);
        bring(keeper, 1, u"music"_s, u"a.mp3"_s, "a");
        bring(keeper, 2, u"pictures"_s, u"a.jpg"_s, "a");
        bring(keeper, 3, u"videos"_s, u"a.mp4"_s, "a");
        bring(keeper, 4, u"documents"_s, u"linked/x"_s, "a");
        bring(keeper, 5, u"documents"_s, u"home/x"_s, "a");
        QTRY_COMPARE(kept.size(), 1);
        QCOMPARE(kept[0][0].toJsonArray(), QJsonArray({1, 2, 3}));
        QCOMPARE(refused.size(), 2);
        QCOMPARE(all(), QStringList({u".config/user-dirs.dirs"_s, u"Documents/a.mp4"_s, u"Music/a.mp3"_s, u"Pictures/a.jpg"_s}));
    }
    void whatComesIsKeptWithItsDate()
    {
        Keeper keeper;
        QSignalSpy kept(&keeper, &Keeper::kept);
        const qint64 when = 1'600'000'000'123;
        bring(keeper, 1, u"pictures"_s, u"Trip/a.jpg"_s, "abc", when);
        bring(keeper, 2, u"documents"_s, u"empty.txt"_s, "", when);
        QCOMPARE(kept.size(), 0); // Not before the disk has it.
        QTRY_COMPARE(kept.size(), 1);
        QCOMPARE(kept[0][0].toJsonArray(), QJsonArray({1, 2}));
        QCOMPARE(kept[0][1].toInt(), 0);
        QCOMPARE(kept[0][2].toJsonObject(), QJsonObject({{u"documents"_s, 1}, {u"pictures"_s, 1}}));
        QCOMPARE(read(at(u"Pictures/Trip/a.jpg"_s)), "abc");
        QCOMPARE(QFileInfo(at(u"Pictures/Trip/a.jpg"_s)).lastModified().toMSecsSinceEpoch(), when);
        QVERIFY(!QFileInfo(at(u"Pictures/Trip/a.jpg"_s)).isExecutable());
        // Nothing else is left behind, not even a folder that is hidden.
        QCOMPARE(all(), QStringList({u"Documents/empty.txt"_s, u"Pictures/Trip/a.jpg"_s}));
        QVERIFY(!QDir(at(u"Pictures/.crumpet-movein"_s)).exists() && !QDir(at(u"Documents/.crumpet-movein"_s)).exists());

        // The next time it is known, by size and date alone.
        QSignalSpy checked(&keeper, &Keeper::checked);
        const auto file = [&](int i, const QString &path, qint64 size, qint64 when) { return QJsonObject{{u"i"_s, i}, {u"shelf"_s, u"pictures"_s}, {u"path"_s, path}, {u"size"_s, size}, {u"when"_s, when}}; };
        keeper.check({file(1, u"Trip/a.jpg"_s, 3, when), file(2, u"Trip/a.jpg"_s, 4, when), file(3, u"Trip/a.jpg"_s, 3, when + 1), file(4, u"Trip/a.jpg"_s, 3, 0), file(5, u"../a"_s, 3, when)});
        QCOMPARE(checked[0][0].toJsonArray(), QJsonArray({2, 3, 4, 5}));
        QCOMPARE(checked[0][1].toJsonArray(), QJsonArray({1}));
        QCOMPARE(checked[0][2].toLongLong(), 99 * Keeper::leaveFree);
        // What was handed over counts only until it is looked at.
        keeper.waiting = 30;
        keeper.check({}, 10);
        keeper.begin(1, u"root"_s, {}, 0, 0, 15);
        keeper.take("abcde", 3);
        keeper.stop(2);
        QCOMPARE(keeper.waiting.load(), 0);
    }
    void nothingIsEverReplaced()
    {
        write(at(u"Documents/a.txt"_s), "mine");
        QDir().mkpath(at(u"Documents/b"_s));
        QVERIFY(QFile::link(at(u"nowhere"_s), at(u"Documents/c"_s)));
        Keeper keeper;
        QSignalSpy kept(&keeper, &Keeper::kept);
        bring(keeper, 1, u"documents"_s, u"a.txt"_s, "theirs");
        bring(keeper, 2, u"documents"_s, u"b"_s, "a file");
        bring(keeper, 3, u"documents"_s, u"c"_s, "a file too");
        bring(keeper, 4, u"documents"_s, u"a.txt"_s, "mine");
        bring(keeper, 5, u"documents"_s, u"a.txt"_s, "theirs");
        QTRY_COMPARE(kept.size(), 1);
        QCOMPARE(kept[0][1].toInt(), 2); // 4 and 5 were there.
        QCOMPARE(read(at(u"Documents/a.txt"_s)), "mine");
        QCOMPARE(read(at(u"Documents/a (2).txt"_s)), "theirs");
        QCOMPARE(read(at(u"Documents/b (2)"_s)), "a file");
        QCOMPARE(read(at(u"Documents/c (2)"_s)), "a file too");
        QVERIFY(!QFile::exists(at(u"nowhere"_s)) && !QFile::exists(at(u"Documents/a (3).txt"_s)));
    }
    void aNameIsOnlyGivenToWhatIsOnTheDisk()
    {
        s_folder = at(u"Documents"_s);
        {
            Keeper keeper;
            QSignalSpy kept(&keeper, &Keeper::kept);
            bring(keeper, 1, u"documents"_s, u"a.txt"_s, "abc");
            QVERIFY(!QFile::exists(at(u"Documents/a.txt"_s)));
            QTRY_COMPARE(kept.size(), 1);
            // Asked before it had its name, and once more after, for the name.
            QCOMPARE(s_early, QStringList({u"a.txt"_s}));
        }
        s_folder.clear();
        {
            // The name itself did not get there: that is not "arrived" either.
            s_breaks = 1;
            Keeper keeper;
            QSignalSpy kept(&keeper, &Keeper::kept), refused(&keeper, &Keeper::refused);
            bring(keeper, 3, u"documents"_s, u"c.txt"_s, "abc");
            QTRY_COMPARE(refused.size(), 1);
            QCOMPARE(kept.size(), 0);
            QVERIFY(QFile::remove(at(u"Documents/c.txt"_s)));
        }
        s_syncs = false;
        Keeper keeper;
        QSignalSpy kept(&keeper, &Keeper::kept), refused(&keeper, &Keeper::refused);
        bring(keeper, 2, u"documents"_s, u"b.txt"_s, "abc");
        QTRY_COMPARE(refused.size(), 1);
        QCOMPARE(refused[0], QVariantList({2, u"disk"_s}));
        QCOMPARE(kept.size(), 0);
        QCOMPARE(all(), QStringList({u"Documents/a.txt"_s}));
    }
    void someRoomIsAlwaysLeft()
    {
        Keeper keeper;
        QSignalSpy kept(&keeper, &Keeper::kept), refused(&keeper, &Keeper::refused);
        s_room = Keeper::leaveFree + 3;
        bring(keeper, 1, u"videos"_s, u"a"_s, "abc");
        keeper.begin(2, u"videos"_s, u"b"_s, 4, 0); // Said before any of it comes.
        QCOMPARE(refused.size(), 1);
        QCOMPARE(refused[0], QVariantList({2, u"room"_s}));
        // Something else fills the disk while it comes.
        keeper.begin(3, u"videos"_s, u"c"_s, 3, 0);
        keeper.take("a");
        s_room = Keeper::leaveFree;
        keeper.take("b");
        QCOMPARE(refused.size(), 2);
        QCOMPARE(refused[1], QVariantList({3, u"room"_s}));
        keeper.take("c"); // Was on its way already.
        QTRY_COMPARE(kept.size(), 1);
        QCOMPARE(all(), QStringList({u"Videos/a"_s}));
    }
    void aDiskThatTakesNoMoreIsNoticed()
    {
        // As on a full disk, writing stops in the middle of a file.
        rlimit before;
        QCOMPARE(getrlimit(RLIMIT_FSIZE, &before), 0);
        const auto old = std::signal(SIGXFSZ, SIG_IGN);
        const rlimit little{100'000, before.rlim_max}, less{2, before.rlim_max};
        Keeper keeper;
        QSignalSpy kept(&keeper, &Keeper::kept), refused(&keeper, &Keeper::refused);
        setrlimit(RLIMIT_FSIZE, &little);
        bring(keeper, 1, u"videos"_s, u"large"_s, QByteArray(300'000, 'a'));
        setrlimit(RLIMIT_FSIZE, &less); // A short one is noticed only once it is all there.
        bring(keeper, 2, u"videos"_s, u"small"_s, "abc");
        setrlimit(RLIMIT_FSIZE, &before);
        std::signal(SIGXFSZ, old);
        QCOMPARE(refused.size(), 2);
        QCOMPARE(refused[0], QVariantList({1, u"disk"_s}));
        QCOMPARE(refused[1], QVariantList({2, u"disk"_s}));
        bring(keeper, 3, u"videos"_s, u"after"_s, "abc");
        QTRY_COMPARE(kept.size(), 1);
        QCOMPARE(all(), QStringList({u"Videos/after"_s}));
    }
    void whatIsHalfThereGoesAway()
    {
        {
            Keeper keeper;
            QSignalSpy refused(&keeper, &Keeper::refused);
            bring(keeper, 1, u"music"_s, u"whole"_s, "abc");
            keeper.begin(2, u"music"_s, u"half"_s, 9, 0);
            keeper.take("abc");
            QCOMPARE(all().filter(u".part"_s).size(), 2);
            keeper.begin(3, u"music"_s, u"more"_s, 2, 0); // The one before was never finished.
            keeper.take("more than it said");
            QCOMPARE(refused.size(), 1);
            QCOMPARE(refused[0], QVariantList({3, u"disk"_s}));
            keeper.begin(4, u"music"_s, u"../../out"_s, 2, 0);
            keeper.begin(5, u"root"_s, u"a"_s, 2, 0);
            keeper.begin(6, u"music"_s, u"a"_s, -1, 0);
            QCOMPARE(refused.size(), 4);
            QCOMPARE(refused[1][1], u"name"_s);
            keeper.begin(7, u"music"_s, u"half"_s, 9, 0);
        }
        // Closing keeps what was whole.
        QCOMPARE(all(), QStringList({u"Music/whole"_s}));
        // A power cut leaves these. What else someone put there is not ours to delete.
        write(at(u"Music/.crumpet-movein/1234.part"_s), "abc");
        write(at(u"Videos/.crumpet-movein/note.txt"_s), "abc");
        Keeper::tidy();
        QCOMPARE(all(), QStringList({u"Music/whole"_s, u"Videos/.crumpet-movein/note.txt"_s}));
        QVERIFY(!QDir(at(u"Music/.crumpet-movein"_s)).exists());
    }
    void contactsComeOneByOne()
    {
        const QByteArray ann = "BEGIN:VCARD\r\nVERSION:3.0\r\nFN:Ann\r\nEND:VCARD\r\n", bob = "BEGIN:VCARD\r\nVERSION:3.0\r\nFN:Bob\r\nEND:VCARD\r\n";
        QCOMPARE(cards(ann + bob), QList<QByteArray>({ann, bob}));
        QCOMPARE(cards("\xef\xbb\xbf" "begin:vcard \nFN:A\nend:vcard"), QList<QByteArray>({"BEGIN:VCARD\r\nFN:A\nend:vcard\r\n"}));
        // A contact within a contact stays with it, and half a one at the end is none.
        QCOMPARE(cards("BEGIN:VCARD\nAGENT:\nBEGIN:VCARD\nEND:VCARD\nEND:VCARD\nBEGIN:VCARD\nFN:x"), QList<QByteArray>({"BEGIN:VCARD\r\nAGENT:\nBEGIN:VCARD\nEND:VCARD\nEND:VCARD\n"}));
        QCOMPARE(cards("no contacts").size(), 0);

        Keeper keeper;
        QSignalSpy kept(&keeper, &Keeper::kept), refused(&keeper, &Keeper::refused);
        bring(keeper, 1, u"contacts"_s, u"all.vcf"_s, ann + bob);
        QTRY_COMPARE(kept.size(), 1);
        QCOMPARE(kept[0][2].toJsonObject(), QJsonObject({{u"contacts"_s, 2}}));
        const QDir folder(at(u".local/share/kpeoplevcard"_s));
        QCOMPARE(folder.entryList({u"*.vcf"_s}, QDir::Files).size(), 2);
        QCOMPARE(all().size(), 2);
        // Once more, with one that is new.
        bring(keeper, 2, u"contacts"_s, u"all.vcf"_s, ann + bob + QByteArray(ann).replace("Ann", "Cy"));
        QTRY_COMPARE(kept.size(), 2);
        QCOMPARE(kept[1][2].toJsonObject(), QJsonObject({{u"contacts"_s, 1}}));
        QCOMPARE(folder.entryList({u"*.vcf"_s}, QDir::Files).size(), 3);
        // No contact gets its name before the disk has it.
        s_folder = folder.path();
        s_early.clear();
        bring(keeper, 6, u"contacts"_s, u"all.vcf"_s, QByteArray(ann).replace("Ann", "Di"));
        QTRY_COMPARE(kept.size(), 3);
        QCOMPARE(s_early.size(), 3 + 3 + 4); // the file, its contacts, their names
        s_folder.clear();
        QVERIFY(QFile::remove(folder.filePath(folder.entryList({u"*.vcf"_s}, QDir::Files, QDir::Time).first())));
        kept.removeLast();
        // Many short ones take up more room than the file they came in.
        s_room = Keeper::leaveFree + 100'000;
        QByteArray many;
        for (int i = 0; i < 100; ++i)
            many += QByteArray(bob).replace("Bob", QByteArray::number(i));
        bring(keeper, 7, u"contacts"_s, u"all.vcf"_s, many);
        QTRY_COMPARE(refused.size(), 1);
        refused.clear();
        s_room = 100 * Keeper::leaveFree;
        QCOMPARE(folder.entryList({u"*.vcf"_s}, QDir::Files).size(), 3);
        // One that cannot get its name is not "here already".
        const QString aside = folder.path() + u".aside"_s;
        QVERIFY(QFile::rename(folder.path(), aside) && QFile::link(u"/proc"_s, folder.path())); // Nothing gets there, whoever asks.
        bring(keeper, 8, u"contacts"_s, u"all.vcf"_s, QByteArray(ann).replace("Ann", "Ed"));
        QTRY_COMPARE(refused.size(), 1);
        refused.clear();
        QVERIFY(QFile::remove(folder.path()) && QFile::rename(aside, folder.path()));
        QCOMPARE(kept[1][1].toInt(), 0);
        bring(keeper, 5, u"contacts"_s, u"all.vcf"_s, ann + bob);
        QTRY_COMPARE(kept.size(), 3);
        QCOMPARE(kept[2][1].toInt(), 1); // Nothing new in it.
        QCOMPARE(kept[2][2].toJsonObject(), QJsonObject());
        bring(keeper, 3, u"contacts"_s, u"all.vcf"_s, "a letter");
        QTRY_COMPARE(refused.size(), 1);
        // Where no app shows contacts, the file itself is kept for later.
        s_contacts = false;
        bring(keeper, 4, u"contacts"_s, u"all.vcf"_s, ann + bob);
        QTRY_COMPARE(kept.size(), 4);
        QCOMPARE(read(at(u"Documents/all.vcf"_s)), ann + bob);
    }

    void whatThePageBringsAndWhatItLeaves()
    {
        QJSEngine engine;
        const auto js = [&](const QString &what) {
            const QJSValue value = engine.evaluate(what);
            return value.isError() ? value.toString() : engine.evaluate(u"JSON.stringify"_s).call({value}).toString();
        };
        // Unlike in a browser, only this kind of name is known to the next piece of script.
        const QByteArray sort = read(here(u"page/sort.js"_s)).replace("'use strict';", "").replace("const Sort =", "var Sort =");
        QVERIFY(!engine.evaluate(QString::fromUtf8(sort), u"sort.js"_s).isError());
        const auto placed = [&](const QString &shelf, const QString &path) { return js(u"(one => one && one.shelf + ': ' + one.path)(Sort.place('%1', '%2'))"_s.arg(shelf, path)); };
        QCOMPARE(placed(u"pictures"_s, u"Pictures/Trip/1.jpg"_s), u"\"pictures: Trip/1.jpg\""_s);
        QCOMPARE(placed(u"pictures"_s, u"Bilder/Trip/1.jpg"_s), u"\"pictures: Trip/1.jpg\""_s);
        QCOMPARE(placed(u"pictures"_s, u"Holiday/1.jpg"_s), u"\"pictures: Holiday/1.jpg\""_s);
        QCOMPARE(placed(u"pictures"_s, u"IMG_1.MOV"_s), u"\"videos: Moved in/IMG_1.MOV\""_s);
        QCOMPARE(placed(u"pictures"_s, u"Pictures/Photos Library.photoslibrary/originals/1/A.heic"_s), u"\"pictures: Photos Library/A.heic\""_s);
        for (const QString &path : {u"Pictures/Photos Library.photoslibrary/database/a.db"_s, u"Documents/desktop.ini"_s, u"Documents/.DS_Store"_s, u"Documents/~$letter.docx"_s, u"Desktop/Game.lnk"_s, u"Downloads/a.crdownload"_s})
            QCOMPARE(placed(u"documents"_s, path), u"null"_s);
        // Someone's whole folder, whichever button was pressed.
        QCOMPARE(js(u"Sort.chosen('documents', ['ann/Pictures/a.jpg', 'ann/Music/b.mp3', 'ann/AppData/c', 'ann/NTUSER.DAT', 'ann/.ssh/id', 'ann/Work/d', 'ann/e.txt']).map(one => one && one.shelf + ': ' + one.path)"_s),
                 u"[\"pictures: a.jpg\",\"music: b.mp3\",null,null,null,\"documents: Work/d\",\"documents: e.txt\"]"_s);
        // Lists of passwords, as Chrome, Firefox, Bitwarden and Apple write them. Never sent.
        for (const QString &heads : {u"name,url,username,password,note"_s, u"\"url\",\"username\",\"password\",\"httpRealm\""_s, u"folder,favorite,type,name,notes,fields,reprompt,login_uri,login_username,login_password,login_totp"_s, u"\\ufeffTitle,URL,Username,Password,Notes,OTPAuth"_s,
                                     u"Name,Url,MatchUrl,Login,Pwd,Note"_s, u"sep=,\\r\\nurl,username,password"_s, u"\"sep=;\"\\r\\nurl;username;password"_s, u"Webseite;Benutzername;Passwort"_s, u"{ \"encrypted\": false, \"items\": ["_s})
            QCOMPARE(js(u"Sort.holdsPasswords('%1\\r\\nx')"_s.arg(heads)), u"true"_s);
        QCOMPARE(js(u"Sort.holdsPasswords('name,street,town\\nmy password,url,x')"_s), u"false"_s);
        const auto kind = [&](const QString &agent, int fingers) { return js(u"Sort.kindOf('%1', %2)"_s.arg(agent).arg(fingers)); };
        QCOMPARE(kind(u"Mozilla/5.0 (Windows NT 10.0; Win64; x64)"_s, 10), u"\"Windows computer\""_s);
        QCOMPARE(kind(u"Mozilla/5.0 (Macintosh; Intel Mac OS X 10_15_7)"_s, 0), u"\"Mac\""_s);
        QCOMPARE(kind(u"Mozilla/5.0 (Macintosh; Intel Mac OS X 10_15_7)"_s, 5), u"\"iPad\""_s);
        QCOMPARE(kind(u"Mozilla/5.0 (Linux; Android 16; K)"_s, 5), u"\"Android phone\""_s);
        QCOMPARE(kind(u"Mozilla/5.0 (X11; CrOS x86_64 14541.0.0)"_s, 0), u"\"Chromebook\""_s);
    }

    // A text without a translation shows up in English in the middle of another language.
    void everyLanguageHasEveryText()
    {
        QStringList texts;
        const auto gather = [&](const QString &path, const char *how) {
            const qsizetype before = texts.size();
            for (auto found = QRegularExpression(QLatin1String(how)).globalMatch(QString::fromUtf8(read(here(path)))); found.hasNext();)
                if (const QString text = found.next().captured(1).trimmed(); text.contains(QRegularExpression(u"[a-z]{2}|OK"_s)))
                    texts << text;
            QVERIFY2(texts.size() > before, qPrintable(path));
        };
        gather(u"ui/Main.qml"_s, "qsTr\\(\"([^\"]+)\"\\)");
        gather(u"src/door.cpp"_s, "translate\\(\"\", \"([^\"]+)\"\\)");
        gather(u"page/movein.js"_s, "\\bw\\('([^']+)'");
        gather(u"page/index.html"_s, "(?<!<noscript)>([^<>]+)<");
        const QStringList files = QDir(here(u"words"_s)).entryList({u"*.json"_s});
        QCOMPARE(files.size(), 11); // English needs none.
        const QString tile = QString::fromUtf8(read(here(u"session/io.github.oncrumpet.movein.desktop"_s)));
        for (const QString &name : files) {
            const QJsonObject words = QJsonDocument::fromJson(read(here(u"words/"_s + name))).object();
            for (const QString &text : std::as_const(texts)) {
                const QString said = words[text].toString();
                QVERIFY2(!said.isEmpty(), qPrintable(name + u" lacks: "_s + text));
                for (const QString &place : {u"%1"_s, u"%2"_s, u"%3"_s})
                    QVERIFY2(said.count(place) == text.count(place), qPrintable(name + u" loses "_s + place + u" in: "_s + text));
            }
            // The page sends people to this tile by its name.
            const QString id = name.chopped(5);
            QVERIFY2(tile.contains(u"\nName[%1]=%2\n"_s.arg(id, words[u"Move in"].toString())), qPrintable(name));
            QVERIFY2(tile.contains(u"\nComment[%1]="_s.arg(id)), qPrintable(name));
        }
    }
};
QTEST_GUILESS_MAIN(PartsTest)
#include "parts.moc"
