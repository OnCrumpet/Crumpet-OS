"""Backs up a made-up person and puts everything back on another device, with the real restic."""
import concurrent.futures, contextlib, datetime, io, importlib.machinery, importlib.util, json, os, shutil, signal, subprocess, sys, tempfile, time, unittest, unittest.mock

HERE = os.path.dirname(os.path.abspath(__file__))
sys.dont_write_bytecode = True


class Fake:
    """Stands in for udisks: a folder that is "plugged in"."""
    def __init__(self, path):
        self.path, self.there, self.mounted = path, True, 0

    def list(self):
        return [{"id": "AAAA-1111", "name": "STICK", "size": 1 << 30, "at": "x", "path": self.path if self.mounted else None, "fixed": False}] if self.there else []

    def mount(self, _):
        self.mounted += 1
        return self.path

    def unmount(self, _):
        self.mounted -= 1


class EngineTest(unittest.TestCase):
    def setUp(self):
        self.place = tempfile.mkdtemp(dir=os.environ.get("CRUMPET_TRY"))
        self.addCleanup(lambda: (subprocess.run(["chmod", "-R", "u+rwX", self.place]), shutil.rmtree(self.place)))
        os.mkdir(f"{self.place}/stick")
        self.drive = Fake(f"{self.place}/stick")
        self.tv = self.device("tv")

    def device(self, name):
        home = f"{self.place}/{name}"
        # On Btrfs, as on a device, else an ordinary folder.
        if subprocess.run(["btrfs", "subvolume", "create", home], capture_output=True).returncode:
            os.mkdir(home)
        os.environ.update(HOME=home, XDG_RUNTIME_DIR=f"{home}/run")
        os.mkdir(f"{home}/run", 0o700)
        loader = importlib.machinery.SourceFileLoader(f"engine_{name}", f"{HERE}/../engine")
        engine = importlib.util.module_from_spec(importlib.util.spec_from_loader(loader.name, loader))
        loader.exec_module(engine)
        engine.drives = self.drive
        engine.device_name = lambda: name
        engine.RESERVE = 1 << 20
        # Without "Back up" it saves nothing, so in most tests that is pressed right after setting up.
        engine.change(drive="AAAA-1111", choice={"without": [], "every": "day"})
        engine.pressed, set_up = True, engine.set_up

        def set_up_and_press(drive, *more):
            answer = set_up(drive, *more)
            if engine.pressed:
                engine.change(drive=drive)
            return answer
        engine.set_up = set_up_and_press
        return engine

    def file(self, engine, path, text="x", when=1_700_000_000):
        path = f"{engine.HOME}/{path}"
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, "w") as f:
            f.write(text)
        os.utime(path, (when, when))

    def text(self, engine, path):
        with open(f"{engine.HOME}/{path}") as f:
            return f.read()

    def no(self, error, does, *what):
        with self.assertRaises(Exception) as raised:
            does(*what)
        self.assertEqual(getattr(raised.exception, "answer", {}).get("error"), error, raised.exception)

    def fill(self, engine):
        self.file(engine, "Pictures/2024/beach.jpg", "sea")
        self.file(engine, "Letter [1].txt", "dear")
        self.file(engine, ".config/app/settings", "blue")
        self.file(engine, ".config/crumpet-home/settings.conf", "size=1.2")
        self.file(engine, ".config/crumpet-home/chosen", "bigscreen")
        self.file(engine, ".config/kscreenlockerrc", "no lock")
        self.file(engine, ".var/app/org.videolan.VLC/data/db", "films")
        self.file(engine, ".var/app/org.videolan.VLC/cache/big", "left out")
        self.file(engine, ".cache/thing", "left out")
        self.file(engine, ".local/share/kpeoplevcard/ann.vcf", "ann")
        self.file(engine, ".local/share/fonts/hand.ttf", "font")
        os.symlink("beach.jpg", f"{engine.HOME}/Pictures/2024/best.jpg")

    def restore(self, engine, code, only=()):
        engine.unlock("AAAA-1111", code)
        newest = engine.backups("AAAA-1111")["backups"][0]["id"]
        return engine.fetch("AAAA-1111", newest, only)

    # ------------------------------------------------------------------------------------------

    def test_everything_comes_back_on_a_new_device(self):
        self.fill(self.tv)
        code = self.tv.set_up("AAAA-1111")["code"]
        self.assertTrue(self.tv.back_up()["ok"])
        self.assertEqual(self.drive.mounted, 0)
        self.assertFalse(os.path.exists(self.tv.MOMENT))

        new = self.device("new")
        self.file(new, ".config/app/settings", "red")
        result = self.restore(new, " ".join(code[i:i + 4] for i in range(0, 20, 4)))
        came = result["folder"]
        self.assertEqual((came, result["failed"]), (f"From the backup of {datetime.date.today().isoformat()}", 0))
        self.assertEqual(set(os.listdir(f"{new.HOME}/{came}")), {"Pictures", "Letter [1].txt", "Contacts", "Fonts", "run"})
        self.assertEqual(self.text(new, f"{came}/Pictures/2024/beach.jpg"), "sea")
        self.assertEqual(os.stat(f"{new.HOME}/{came}/Pictures/2024/beach.jpg").st_mtime, 1_700_000_000)
        self.assertEqual(os.readlink(f"{new.HOME}/{came}/Pictures/2024/best.jpg"), "beach.jpg")
        self.assertEqual(self.text(new, f"{came}/Contacts/ann.vcf"), "ann")
        self.assertEqual(self.text(new, f"{came}/Fonts/hand.ttf"), "font")
        self.assertEqual(self.text(new, ".config/app/settings"), "red")
        # And it goes on backing up to the same drive, beside the old device.
        new.change(drive="AAAA-1111")
        new.back_up()
        self.assertEqual([b["mine"] for b in new.backups("AAAA-1111")["backups"]], [True, False])

    def test_nothing_hidden_is_in_a_backup(self):
        """Settings hold passwords, and cannot be put back yet. The app says that they are not in it."""
        self.fill(self.tv)
        for path in (".ssh/key", ".profile", ".local/bin/tool", ".local/share/other/x", "Pictures/.hidden", "Pictures/.Trash-1000/files/x"):
            self.file(self.tv, path)
        self.tv.set_up("AAAA-1111", True)
        backup = self.tv.back_up()["backup"]
        with self.tv.opened("AAAA-1111") as path:
            store = self.tv.store_on(path, "AAAA-1111")
            root = self.tv.find(store, backup)["files"]
            files = {n["path"][len(root) + 1:] for n in self.tv.contents(store, backup, root) if n["type"] == "file"}
        self.assertEqual({f for f in files if not f.startswith("run/")},
                         {"Pictures/2024/beach.jpg", "Pictures/.hidden", "Letter [1].txt", ".local/share/kpeoplevcard/ann.vcf", ".local/share/fonts/hand.ttf"})
        self.assertNotIn("extra", self.tv.look("AAAA-1111", backup))

    def test_without_btrfs(self):
        """Then the files are read as they are, and nothing else is different."""
        real = subprocess.run
        with unittest.mock.patch.object(subprocess, "run", lambda what, *a, **k: real(["false"] if what[0] == "btrfs" else what, *a, **k)):
            self.test_everything_comes_back_on_a_new_device()

    def test_nothing_of_the_persons_is_ever_replaced(self):
        self.fill(self.tv)
        self.tv.set_up("AAAA-1111")
        self.tv.back_up()
        backup = self.tv.backups("AAAA-1111")["backups"][0]["id"]
        self.file(self.tv, "Pictures/2024/beach.jpg", "painted over", 1_710_000_000)
        os.unlink(f"{self.tv.HOME}/Letter [1].txt")
        folders = [self.tv.fetch("AAAA-1111", backup, ["Pictures", "Letter [1].txt"])["folder"] for _ in range(2)]
        self.assertEqual(self.text(self.tv, "Pictures/2024/beach.jpg"), "painted over")
        self.assertFalse(os.path.exists(f"{self.tv.HOME}/Letter [1].txt"))
        self.assertEqual(folders[1], f"{folders[0]} (2)")
        for folder in folders:
            self.assertEqual(self.text(self.tv, f"{folder}/Pictures/2024/beach.jpg"), "sea")
            self.assertEqual(sorted(os.listdir(f"{self.tv.HOME}/{folder}")), ["Letter [1].txt", "Pictures"])
        self.assertFalse(os.path.exists(self.tv.INCOMING))

    def test_codes(self):
        code = self.tv.set_up("AAAA-1111")["code"]
        self.assertRegex(code, "^[0-9]{20}$")
        for i in range(20):
            wrong = code[:i] + str((int(code[i]) + 1) % 10) + code[i + 1:]
            self.no("mistyped", self.tv.clean_code, wrong)
        new = self.device("new")
        self.no("needs_code", new.backups, "AAAA-1111")
        self.no("wrong_code", new.unlock, "AAAA-1111", self.tv.new_code())
        another = self.tv.another_code("AAAA-1111")["code"]
        # Until the person has kept the new one, both open it. A cut now would otherwise leave none.
        store = self.tv.Store(self.drive.path, code)
        self.assertTrue(store.key_id())
        self.no("failed", self.tv.only_code, "AAAA-1111", self.tv.new_code())
        self.assertTrue(store.key_id())
        self.assertEqual(self.tv.only_code("AAAA-1111", another), {"ok": True})
        self.no("wrong_code", new.unlock, "AAAA-1111", code)
        new.unlock("AAAA-1111", another)
        self.tv.back_up()
        # Neither the code nor the key can be read from the drive or in what the app is told.
        key = self.tv.state()["drives"]["AAAA-1111"]["key"]
        self.assertNotIn(key, json.dumps(self.tv.status()))
        said = subprocess.run(["grep", "-rlE", f"{key}|{another}|dear", self.drive.path], capture_output=True, text=True).stdout
        self.assertEqual(said, "")

    def test_without_a_code(self):
        self.fill(self.tv)
        self.assertIsNone(self.tv.set_up("AAAA-1111", True)["code"])
        self.tv.back_up()
        self.assertTrue(self.tv.peek("AAAA-1111")["open"])
        new = self.device("new")
        self.assertEqual(self.restore(new, "")["failed"], 0)

    def test_a_backup_that_someone_prepared(self):
        """What it calls its folders is given to restic, and may not be an order to it."""
        self.tv.set_up("AAAA-1111", True)
        for path, fine in ((self.tv.HOME, True), ("--password-command=touch x", False), ("/a/../b", False), ("/a//b", False), (3, False)):
            one = {"id": "a" * 64, "time": "2026-12-24T12:00:00.123456789Z", "paths": [path]}
            store = unittest.mock.Mock()
            store.snapshots.return_value = [one, 5, {}, {**one, "paths": [path, path]}, {**one, "paths": 5}, {**one, "time": 5}, {**one, "id": "--help"}, {**one, "tags": 5},
                                            {**one, "summary": 5}, {**one, "summary": {"total_bytes_processed": "x"}}]
            self.assertEqual(len(self.tv.described(store)), fine, path)
        sign = f"{self.place}/sign"
        with self.tv.opened("AAAA-1111") as path, self.assertRaises(self.tv.No):
            self.tv.back_up()
            store = self.tv.store_on(path, "AAAA-1111")
            self.tv.contents(store, store.snapshots()[0]["id"], f"--password-command=touch {sign}")
            raise self.tv.No("nothing happened")
        self.assertFalse(os.path.exists(sign))

    def test_nothing_stands_in_the_way(self):
        """Should something go wrong that nobody thought of: it is said, and stops no backup."""
        self.tv.set_up("AAAA-1111", True)
        with unittest.mock.patch.object(self.tv, "tidy", side_effect=TypeError("nor of this")):
            self.assertTrue(self.tv.main(["now", "--if-due"])["ok"])

    def test_every_answer_is_one(self):
        """Also when something is wrong in here. The app waits for it."""
        os.makedirs(self.tv.KEPT, exist_ok=True)
        with open(f"{self.tv.KEPT}/state.json", "w") as f:
            f.write("5")
        done = subprocess.run([f"{HERE}/../engine", "status"], capture_output=True, text=True, env={**os.environ, "HOME": self.tv.HOME})
        self.assertEqual(json.loads(done.stdout)["error"], "failed")

    def test_one_bad_spot_does_not_keep_everything_back(self):
        for name in "abc":
            self.file(self.tv, f"Documents/{name}", os.urandom(3_000_000).hex())
        self.file(self.tv, "Letter.txt", "dear")
        code = self.tv.set_up("AAAA-1111")["code"]
        self.tv.back_up()
        packs = [f"{at}/{n}" for at, _, names in os.walk(f"{self.drive.path}/Crumpet Backup/data/data") for n in names]
        largest = max(packs, key=os.path.getsize)
        os.chmod(largest, 0o600)
        with open(largest, "r+b") as f:
            f.seek(1000)
            f.write(b"broken")
        new = self.device("new")
        result = self.restore(new, code)
        self.assertEqual(result["failed"], 1)
        self.assertRegex(result["lost"][0], "^Documents/[abc]$")
        came = result["folder"]
        good = [n for n in "abc" if open(f"{new.HOME}/{came}/Documents/{n}", "rb").read() == open(f"{self.tv.HOME}/Documents/{n}", "rb").read()]
        self.assertEqual(len(good), 2)
        self.assertNotIn(result["lost"][0][-1], good, "the one with holes in it is the one that is named")
        self.assertEqual(self.text(new, f"{came}/Could not be read.txt"), result["lost"][0] + "\n")
        self.assertEqual(self.text(new, f"{came}/Letter.txt"), "dear")
        self.assertFalse(os.path.exists(new.INCOMING))

    NAMES = ("Plain", 'My "best"', "新しい\u3000フォルダー", "Fam\u200dily", "Back\\slash", "a\u00a0b", "tab\there", "x\\u3000", "🎂")

    def test_every_name(self):
        for name in self.NAMES:
            self.file(self.tv, f"{name}/file")
        self.tv.set_up("AAAA-1111")
        backup = self.tv.back_up()["backup"]
        self.assertEqual(set(self.tv.look("AAAA-1111", backup)["folders"]), {*self.NAMES, "run"})
        for name in self.NAMES:
            shutil.rmtree(f"{self.tv.HOME}/{name}")
        self.assertEqual(set(os.listdir(f"{self.tv.HOME}/{self.tv.fetch('AAAA-1111', backup, list(self.NAMES))['folder']}")), set(self.NAMES))
        self.no("gone", self.tv.fetch, "AAAA-1111", backup, ["Plane"])
        self.assertEqual(self.tv.fetch("AAAA-1111", backup, ["Plain", "Plane"])["lost"], ["Plane"])
        # Nor does a strange one bring more than was asked for.
        came = self.tv.fetch("AAAA-1111", backup, ["Plain", "", "..", "tab\there/file"])
        self.assertEqual(set(os.listdir(f"{self.tv.HOME}/{came['folder']}")), {"Plain", "Could not be read.txt"})
        store = unittest.mock.Mock()
        for name in ("\\ud800", "\\x", "\\U00110000"):
            store.run.return_value = (0, json.dumps({"nodes": [{"name": name}]}))
            self.no("damaged", self.tv.top, store, "x", "/")
        for tree in ("[]", '{"nodes": [5]}', '{"nodes": 5}', "5", "x"):
            store.run.return_value = (0, tree)
            self.no("damaged", self.tv.top, store, "x", "/")
        # Should one still be missed, it is told.
        real = self.tv.bring
        self.tv.bring = lambda *_: []
        self.assertEqual(self.tv.fetch("AAAA-1111", backup, ["Plain"])["lost"], ["Plain"])
        self.tv.bring = real

    def spoil(self, engine, *wanted):
        """Breaks the pieces of a backup that are of this kind and have this text in them."""
        left = list(wanted)
        with engine.opened("AAAA-1111") as path:
            store = engine.store_on(path, "AAAA-1111")
            packs = [p for index in os.listdir(f"{store.at}/index") for p in json.loads(store.run("cat", "index", index)[1])["packs"]]
            pieces = [(pack["id"], blob, store.run("cat", "blob", blob["id"])[1]) for pack in packs for blob in pack["blobs"]]
            for pack, blob, text in pieces:
                for one in [w for w in left if w[0] == blob["type"] and w[1] in text]:
                    left.remove(one)
                    file = f"{store.at}/data/{pack[:2]}/{pack}"
                    os.chmod(file, 0o600)
                    with open(file, "r+b") as f:
                        f.seek(blob["offset"] + 20)
                        f.write(b"XXXX")
        self.assertEqual(left, [], "no such piece")

    def test_a_bad_spot_in_a_list(self):
        """In the list of one folder, and then in one of two backups."""
        self.file(self.tv, "Documents/a", "x")
        self.file(self.tv, "Music/song", "la")
        self.file(self.tv, "Videos/film", "f")
        self.tv.set_up("AAAA-1111", True)
        old = self.tv.back_up()["backup"]
        self.spoil(self.tv, ("tree", '"name":"song"'))
        new = self.device("new")
        new.unlock("AAAA-1111", "")
        self.assertEqual(new.look("AAAA-1111", old)["folders"], ["Documents", "Music", "run", "Videos"])
        result = new.fetch("AAAA-1111", old)
        self.assertEqual((self.text(new, f"{result['folder']}/Documents/a"), self.text(new, f"{result['folder']}/Videos/film")), ("x", "f"))
        self.assertEqual((result["failed"], result["lost"]), (1, ["Music"]))
        self.assertEqual(new.fetch("AAAA-1111", old, ["Music", "Videos"])["lost"], ["Music"])
        snapshots = f"{self.drive.path}/Crumpet Backup/data/snapshots"
        shutil.copy(f"{snapshots}/{old}", f"{snapshots}/{'a' * 64}")
        shutil.rmtree(f"{new.HOME}/.cache")
        self.assertEqual([b["id"] for b in new.backups("AAAA-1111")["backups"]], [old])
        # And one that the drive does not even hand over.
        os.unlink(f"{snapshots}/{'a' * 64}")
        os.mkdir(f"{snapshots}/{'a' * 64}")
        self.assertEqual([b["id"] for b in new.backups("AAAA-1111")["backups"]], [old])

    def test_contacts_and_fonts_are_missed_when_their_list_is_broken(self):
        """Nobody chose them by name, and they are hidden, so nothing else would say it."""
        self.fill(self.tv)
        self.tv.set_up("AAAA-1111", True)
        backup = self.tv.back_up()["backup"]
        data, kept = f"{self.drive.path}/Crumpet Backup/data", f"{self.place}/kept"
        shutil.copytree(data, kept)
        for number, (inside, lost) in enumerate((('"name":"share"', ["Contacts", "Fonts"]), ('"name":"kpeoplevcard"', ["Contacts", "Fonts"]), ('"name":"ann.vcf"', ["Contacts"]))):
            shutil.rmtree(data)
            shutil.copytree(kept, data)
            self.spoil(self.tv, ("tree", inside))
            new = self.device(f"new{number}")
            new.unlock("AAAA-1111", "")
            result = new.fetch("AAAA-1111", backup)
            self.assertEqual(sorted(result["lost"]), lost, inside)
            self.assertEqual(sorted(self.text(new, f"{result['folder']}/Could not be read.txt").split()), lost)
            self.assertEqual(self.text(new, f"{result['folder']}/Pictures/2024/beach.jpg"), "sea")

    def test_a_locked_drive_that_is_open_now_is_not_used(self):
        self.file(self.tv, "Documents/a", "x")
        self.tv.set_up("AAAA-1111")
        self.tv.back_up()
        shutil.rmtree(f"{self.drive.path}/Crumpet Backup")
        self.device("other").set_up("AAAA-1111", True)
        self.no("wrong_code", self.tv.back_up)
        self.no("now_open", self.tv.unlock, "AAAA-1111", "")
        self.no("needs_code", self.tv.back_up)
        # What is on it now can be put back: the drive may be the family's. Nothing goes on it.
        self.file(self.tv, "Documents/b", "theirs")
        other = self.device("third")
        other.unlock("AAAA-1111", "")
        self.file(other, "Documents/b", "theirs")
        backup = other.back_up()["backup"]
        os.environ.update(HOME=self.tv.HOME)
        self.tv.unlock("AAAA-1111", "", True)
        came = self.tv.fetch("AAAA-1111", backup)
        self.assertEqual(self.text(self.tv, f"{came['folder']}/Documents/b"), "theirs")
        self.assertTrue(self.tv.peek("AAAA-1111")["changed"])
        self.no("now_open", self.tv.choose, "AAAA-1111", '{"without": [], "every": "day"}')
        self.no("now_open", self.tv.back_up)
        # The other device locks it again: the code is asked for, and works.
        os.environ.update(HOME=other.HOME)
        code = other.set_up("AAAA-1111")["code"]
        backup = other.back_up()["backup"]
        os.environ.update(HOME=self.tv.HOME)
        self.no("wrong_code", self.tv.backups, "AAAA-1111")
        self.assertEqual([self.tv.peek("AAAA-1111")[k] for k in ("known", "open", "changed")], [False] * 3)
        self.tv.unlock("AAAA-1111", code, True)
        self.assertEqual([b["id"] for b in self.tv.backups("AAAA-1111")["backups"]], [backup])
        self.tv.set_up("AAAA-1111")
        other.set_up("AAAA-1111", True)
        self.no("wrong_code", self.tv.back_up)
        self.tv.unlock("AAAA-1111", "", True)
        # Forgotten, it is a drive like any other that opens without a code.
        self.tv.main(["forget", "AAAA-1111"])
        self.tv.unlock("AAAA-1111", "")
        self.assertFalse(self.tv.peek("AAAA-1111")["changed"])
        # A new backup on it is the way on.
        self.tv.write(self.tv.CODES, {"AAAA-1111": {"key": None, "open": True, "error": "now_open"}})
        self.tv.set_up("AAAA-1111")
        self.assertFalse(self.tv.peek("AAAA-1111")["changed"])
        self.assertTrue(self.tv.back_up()["ok"])
        self.assertEqual(self.tv.codes(), {})

    def test_a_drive_that_does_not_answer(self):
        bad = f"{self.place}/bin"
        os.mkdir(bad)
        with open(f"{bad}/restic", "w") as f:
            f.write("#!/bin/sh\nexec sleep 40\n")
        os.chmod(f"{bad}/restic", 0o755)
        os.makedirs(f"{self.place}/stick/Crumpet Backup/data/snapshots")
        store, began = self.tv.Store(f"{self.place}/stick", "k"), time.monotonic()
        with unittest.mock.patch.dict(os.environ, {"PATH": f"{bad}:{os.environ['PATH']}"}):
            self.no("failed", lambda: store.run("snapshots", within=0.5))
        self.assertLess(time.monotonic() - began, 20)
        with open(f"{store.at}/snapshots/{'a' * 64}", "w"):
            pass
        limits = []

        def run(*_, within=None):
            limits.append(within)
            raise self.tv.No("failed")
        store.run = run
        self.no("gone", store.snapshots)  # pulled out meanwhile
        limits.clear()
        with open(f"{store.at}/config", "w"):
            pass
        self.no("damaged", store.snapshots)
        self.assertEqual(len(limits), 2)
        self.assertNotIn(None, limits)

    def test_a_folder_that_cannot_be_emptied(self):
        """As after "sudo": the snapshot of it stays, and the next backups are made all the same."""
        self.fill(self.tv)
        self.file(self.tv, "Shut/away", "x")
        self.file(self.tv, "Shut/in/here", "x")
        os.chmod(f"{self.tv.HOME}/Shut", 0)
        self.tv.set_up("AAAA-1111")
        unread = self.tv.back_up()["unread"]
        self.assertEqual(unread, [] if os.geteuid() == 0 else ["Shut"])
        self.assertEqual(self.tv.status()["drives"][0]["unread"], unread)
        for number in range(6 * bool(unread)):
            self.file(self.tv, f"Shut{number}/x")
            os.chmod(f"{self.tv.HOME}/Shut{number}", 0)
        self.assertEqual(self.tv.back_up()["unread"][5:], ["+2"] if unread else [])
        self.assertFalse(os.path.exists(self.tv.MOMENT))
        # Here nobody can make a folder of root's, so taking that one away fails, and all else works.
        real = os.rmdir

        def rmdir(path, *more, **also):
            if os.path.basename(path) == "roots":
                raise PermissionError(1, "not yours", path)
            real(path, *more, **also)
        for name in ("a", "roots", "z"):
            self.file(self.tv, f"Many/{name}/x")
        with unittest.mock.patch.object(os, "rmdir", rmdir):
            for _ in range(2):
                self.tv.change_drive("AAAA-1111", last=None)
                self.assertTrue(self.tv.back_up(True)["ok"])
            if os.path.exists(self.tv.MOMENT):  # Only on Btrfs is there a snapshot.
                self.assertEqual(os.listdir(f"{self.tv.MOMENT}/Many"), ["roots"], "all that can go is gone")
                with self.assertRaises(OSError):
                    self.tv.remove(self.tv.MOMENT)
        self.assertEqual(len(self.tv.backups("AAAA-1111")["backups"]), 4)
        self.tv.snapshot_away()

        def broken(*_):
            raise PermissionError("something else")
        self.tv.write_backup = broken
        with self.assertRaises(PermissionError):
            self.tv.back_up()
        self.assertEqual(self.tv.status()["drives"][0]["trouble"]["error"], "failed", "it is not silent about it")

    def test_full(self):
        """A full drive makes room by letting old backups go. A full device must not cost any."""
        self.fill(self.tv)
        self.tv.set_up("AAAA-1111")
        for _ in range(4):
            self.tv.back_up()
        real, tries = self.tv.Store.run, []

        def run(store, *what, **more):
            if what[0] == "backup":
                tries.append(what)
                if len(tries) == 1:
                    raise self.tv.No("full")
            return real(store, *what, **more)
        room = shutil.disk_usage(self.place)._replace(free=300_000_000)
        with unittest.mock.patch.object(self.tv.Store, "run", run), unittest.mock.patch.object(shutil, "disk_usage", lambda _: room):
            self.no("no_room", self.tv.back_up)
            before = self.tv.backups("AAAA-1111")["backups"]
            self.assertEqual(len(before), 4)
            room = room._replace(free=1_000_000)
            tries.clear()
            self.assertTrue(self.tv.back_up()["ok"])
        # Otherwise the oldest of all stays, too.
        after = {b["id"] for b in self.tv.backups("AAAA-1111")["backups"]}
        self.assertEqual([b["id"] in after for b in before], [True, True, True, False])
        # When the clock was ahead for some of them, the one made last looks like the oldest, and stays.
        last, described = self.tv.state()["drives"]["AAAA-1111"]["newest"][0], self.tv.described
        with unittest.mock.patch.object(self.tv, "described", lambda store: [{**b, "time": 1 if b["id"] == last else b["time"] + 1e9} for b in described(store)]), \
                unittest.mock.patch.object(self.tv.Store, "run", run), unittest.mock.patch.object(shutil, "disk_usage", lambda _: room):
            for _ in range(2):
                tries.clear()
                self.assertTrue(self.tv.back_up()["ok"])
                self.assertIn(last, {b["id"] for b in self.tv.backups("AAAA-1111")["backups"]})

    def test_a_fetch_that_was_stopped(self):
        self.fill(self.tv)
        self.tv.set_up("AAAA-1111")
        self.tv.back_up()
        backup = self.tv.backups("AAAA-1111")["backups"][0]["id"]
        real = self.tv.bring

        def cut(*what):
            real(*what)
            raise self.tv.Stopped
        self.tv.bring = cut
        with self.assertRaises(self.tv.Stopped):
            self.tv.fetch("AAAA-1111", backup)
        self.tv.bring = real
        self.assertTrue(os.path.exists(f"{self.tv.INCOMING}/Pictures"))
        self.tv.tidy()
        self.assertTrue(os.path.exists(self.tv.INCOMING), "what was fetched is used when it goes on soon")
        # Something else is asked for instead, and nothing of the first comes with it.
        self.assertEqual(os.listdir(f"{self.tv.HOME}/{self.tv.fetch('AAAA-1111', backup, ['Letter [1].txt'])['folder']}"), ["Letter [1].txt"])
        with self.assertRaises(self.tv.Stopped):
            self.tv.bring = cut
            self.tv.fetch("AAAA-1111", backup)
        self.assertEqual(self.tv.status()["failed"]["error"], "cut_off")
        for day in (2, 1, 3):  # The clock can jump. What counts is on how many days it was on.
            self.tv.tidy()
            with unittest.mock.patch.object(self.tv.datetime, "date", unittest.mock.Mock(**{"today.return_value": datetime.date(2030, 1, day)})):
                self.tv.tidy()
        self.assertIsNone(self.tv.status()["failed"])
        self.assertFalse(os.path.exists(self.tv.INCOMING), "and takes no room for ever")
        self.tv.bring = real
        self.assertEqual(self.tv.fetch("AAAA-1111", backup)["failed"], 0)

    def test_reminding(self):
        said = []
        with unittest.mock.patch.object(subprocess, "run", lambda what, **k: said.append(what) or subprocess.CompletedProcess(what, 0, "", "")):
            for last, wanted in ((time.time() - 86400, 0), (time.time() - 20 * 86400, 1), (time.time() - 20 * 86400, 1), (time.time() + 400 * 86400, 1), (time.time() + 400 * 86400, 0)):
                if last > time.time():
                    self.tv.change(reminded=0)
                    said.clear()
                    self.tv.CLOCK = "/" if wanted else "/nowhere"
                self.tv.remind({**self.tv.state(), "drive": "a", "drives": {"a": {"name": "A", "last": last}}})
                self.assertEqual(len(said), wanted, last)

    def test_a_backup_that_was_cut_off(self):
        self.fill(self.tv)
        self.tv.set_up("AAAA-1111")
        self.tv.back_up()
        # A pulled plug leaves its lock. After the restart its process number can be another program's,
        # and then restic takes it for one in use. Here restic itself still runs, waiting for input.
        known = self.tv.state()["drives"]["AAAA-1111"]
        locks = f"{self.drive.path}/Crumpet Backup/data/locks"
        other = subprocess.Popen(["restic", "--repo", os.path.dirname(locks), "--no-cache", "backup", "--stdin"], stdin=subprocess.PIPE,
                                 stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, env={**os.environ, "RESTIC_PASSWORD": known["key"]})
        self.addCleanup(other.wait)
        self.addCleanup(other.kill)
        end = time.monotonic() + 60
        while not os.listdir(locks):
            self.assertLess(time.monotonic(), end, "restic made no lock")
            time.sleep(0.05)
        # And the files as they were at that moment.
        os.makedirs(f"{self.tv.MOMENT}/left", exist_ok=True)
        self.tv.back_up()
        self.assertEqual(len(self.tv.backups("AAAA-1111")["backups"]), 2)

    def test_a_damaged_drive_is_noticed(self):
        self.file(self.tv, "Documents/a", os.urandom(300_000).hex())
        self.tv.set_up("AAAA-1111")
        self.tv.back_up()
        packs = [f"{at}/{n}" for at, _, names in os.walk(f"{self.drive.path}/Crumpet Backup/data/data") for n in names]
        largest = max(packs, key=os.path.getsize)
        os.chmod(largest, 0o600)
        with open(largest, "r+b") as f:
            f.seek(1000)
            f.write(b"broken")
        self.no("damaged", self.tv.back_up)
        self.assertEqual(self.tv.status()["drives"][0]["trouble"]["error"], "damaged")

    def test_old_backups_are_put_aside_and_never_deleted(self):
        self.tv.set_up("AAAA-1111")
        self.tv.back_up()
        # Also when its most important file is missing: someone may still repair it.
        os.unlink(f"{self.drive.path}/Crumpet Backup/data/config")
        self.tv.set_up("AAAA-1111")
        self.assertTrue(os.listdir(f"{self.drive.path}/Crumpet Backup (old 1)/data/snapshots"))

    def test_when_it_is_time(self):
        tv = self.tv
        self.assertEqual(tv.back_up(True), {"skipped": True})
        tv.set_up("AAAA-1111")
        self.assertTrue(tv.back_up(True)["ok"])
        self.assertEqual(tv.back_up(True), {"skipped": True})
        tv.change_drive("AAAA-1111", last=time.time() + 90 * 86400)
        self.assertTrue(tv.back_up(True)["ok"], "a clock that was wrong does not stop it for months")
        tv.change_drive("AAAA-1111", last=1)
        self.drive.there = False
        self.assertEqual(tv.back_up(True), {"skipped": True})
        self.drive.there = True
        for every, ago, due in (("never", 90, False), ("week", 1, False), ("week", 6, False), ("week", 6.9, True), ("day", 0.5, False), ("day", 0.9, True)):
            tv.change(choice={"without": [], "every": every})
            tv.change_drive("AAAA-1111", last=time.time() - ago * 86400)
            self.assertEqual("ok" in tv.back_up(True), due, (every, ago))

    def choose(self, engine, line, drive="AAAA-1111"):
        with unittest.mock.patch.object(sys, "stdin", io.StringIO(line + "\n")):
            return engine.answer_to(["choose", drive])

    def unasked(self, engine):
        """As a device is before the person ever pressed "Back up"."""
        engine.pressed = False
        with contextlib.suppress(FileNotFoundError):
            os.unlink(f"{engine.KEPT}/state.json")

    def saves_nothing(self, engine):
        before = os.listdir(f"{self.drive.path}/Crumpet Backup/data/snapshots")
        self.assertEqual(engine.answer_to(["now", "--if-due"]), {"skipped": True})
        self.assertIn(engine.answer_to(["now"]).get("error"), ("no_drive", "ask_first"))
        self.assertEqual(os.listdir(f"{self.drive.path}/Crumpet Backup/data/snapshots"), before)

    def test_only_the_button_makes_a_drive_the_one_that_is_used(self):
        """Each step before it, as when the app is closed while the code is on the screen."""
        tv = self.tv
        self.fill(tv)
        self.unasked(tv)
        code = tv.answer_to(["set-up", "AAAA-1111"])["code"]
        self.saves_nothing(tv)
        self.assertTrue(tv.status()["drives"][0]["code_shown"])
        self.assertEqual(self.choose(tv, '{"without": ["Pictures"], "every": "day"}'), {"ok": True})
        self.assertNotIn("code_shown", tv.status()["drives"][0])
        self.assertNotIn("Pictures/2024/beach.jpg", self.inside(tv, tv.back_up()["backup"]))
        new = self.device("new")
        self.fill(new)
        self.unasked(new)
        new.unlock("AAAA-1111", code)
        self.saves_nothing(new)
        # And not again after "Stop backing up to this drive", whatever was chosen then.
        tv.main(["forget", "AAAA-1111"])
        tv.unlock("AAAA-1111", code)
        self.saves_nothing(tv)
        # The one in use, set up anew: neither its schedule nor its old answers count.
        tv.unlock("AAAA-1111", code)
        self.assertEqual(self.choose(tv, '{"without": [], "every": "day"}'), {"ok": True})
        tv.set_up("AAAA-1111")
        self.assertTrue(tv.status()["drives"][0]["code_shown"])
        self.saves_nothing(tv)
        # Another drive: the one that is used stays until the button is pressed.
        tv.change(drive="old")
        tv.change_drive("old", open=True)
        tv.set_up("AAAA-1111", True)
        self.assertEqual(tv.state()["drive"], "old")
        self.assertFalse(tv.status()["drives"][0]["code_shown"], "there is none")
        self.assertEqual(self.choose(tv, '{"without": [], "every": "day"}', "never seen")["error"], "needs_code")
        self.assertEqual(tv.state()["drive"], "old")

    def test_a_choice_counts_at_once(self):
        """Also when it comes while a backup is about to start, or is going on."""
        tv = self.tv
        self.fill(tv)
        tv.set_up("AAAA-1111", True)
        tidy, off = tv.tidy, '{"without": ["Pictures"], "every": "day"}'
        with unittest.mock.patch.object(tv, "tidy", lambda: (tidy(), self.choose(tv, off))):
            self.assertNotIn("Pictures/2024/beach.jpg", self.inside(tv, tv.back_up(True)["backup"]))
        tv.change_drive("AAAA-1111", last=None)
        with unittest.mock.patch.object(tv, "tidy", lambda: (tidy(), self.choose(tv, '{"without": [], "every": "never"}'))):
            self.assertEqual(tv.back_up(True), {"skipped": True})
        for doing, stops in (("backup", True), ("room", True), ("check", False), ("fetch", False)):
            tv.change(choice={"without": [], "every": "day"})
            going = [{"doing": doing, "pid": 1}]
            with unittest.mock.patch.object(tv, "going_on", lambda: going and going[0]), unittest.mock.patch.object(tv, "halt", side_effect=going.clear) as halted:
                self.assertEqual(self.choose(tv, '{"without": [], "every": "day"}'), {"ok": True})
                halted.assert_not_called()  # It is the answer that it has already.
                self.assertEqual(self.choose(tv, off), {"ok": True})
                self.assertEqual(halted.called, stops, doing)
        # The same in another order is no new answer, but another drive is one.
        tv.change(choice={"without": ["Music", "Pictures"], "every": "day"})
        for drive, stops in (("AAAA-1111", False), ("other", True)):
            tv.change_drive("other", open=True)
            going, looks = [{"doing": "backup", "pid": 1}], []

            def ends_later():
                looks.append(1)
                if len(looks) > 4:
                    going.clear()
                return going and going[0]
            with unittest.mock.patch.object(tv, "going_on", ends_later), unittest.mock.patch.object(tv, "halt") as halted:
                self.choose(tv, '{"without": ["Pictures", "Music"], "every": "day"}', drive)
            self.assertEqual((halted.called, not going), (stops, stops), "it waits until the old one has ended")
        written = []
        with unittest.mock.patch.object(tv, "write", lambda path, what, *_: written.append(what)):
            self.choose(tv, '{"without": ["x"], "every": "week"}')
        self.assertEqual([(w["drive"], w["choice"]["without"]) for w in written], [("AAAA-1111", ["x"])], "in one step")

    def test_what_is_going_on_is_said_before_the_answers_are_read(self):
        """Or one that comes in between would be neither read nor stop anything."""
        tv, said = self.tv, []
        tv.set_up("AAAA-1111", True)
        tell, state = tv.tell, tv.state

        def write_backup(*_):
            raise tv.No("failed")
        with unittest.mock.patch.object(tv, "tell", lambda what, *a, **k: (said.append(what), tell(what, *a, **k))), \
                unittest.mock.patch.object(tv, "state", lambda: (said.append("read"), state())[1]), unittest.mock.patch.object(tv, "write_backup", write_backup):
            tv.answer_to(["now"])
        self.assertEqual(said[said.index("short"):][:3], ["short", "backup", "read"])

    def test_what_is_off_stays_off_when_the_drive_was_full(self):
        tv, real, full = self.tv, self.tv.Store.run, [True]
        self.fill(tv)
        os.symlink(f"{self.place}/x", f"{tv.HOME}/Pictures/more")
        tv.set_up("AAAA-1111", True)
        tv.change(choice={"without": ["Pictures"], "every": "day"})

        def run(store, *what, **more):
            if what[0] == "backup" and full:
                full.clear()
                raise tv.No("full")
            return real(store, *what, **more)
        with unittest.mock.patch.object(tv.Store, "run", run), unittest.mock.patch.object(shutil, "disk_usage", lambda _: unittest.mock.Mock(free=0)):
            done = tv.back_up()
        self.assertFalse(full)
        self.assertEqual({p for p in self.inside(tv, done["backup"]) if p.startswith("Pictures")}, set())
        self.assertEqual(done["unread"], [], "what was turned off is not called missing")

    def test_never_is_not_reminded_of(self):
        for every, told in (("never", 0), ("week", 1)):
            with unittest.mock.patch.object(self.tv, "quiet_run") as quiet:
                self.tv.remind({"drives": {"x": {"since": 1}}, "drive": "x", "choice": {"without": [], "every": every}})
            self.assertEqual(quiet.call_count, told, every)

    def test_counting_ends(self):
        self.fill(self.tv)
        clock = iter(range(0, 10_000, 11))
        with unittest.mock.patch.object(self.tv.time, "monotonic", lambda: next(clock)):
            self.assertEqual(self.tv.sizes(), {})

    def test_nothing_is_saved_before_the_person_was_asked(self):
        tv = self.tv
        self.fill(tv)
        self.unasked(tv)
        tv.set_up("AAAA-1111", True)
        tv.change(drive="AAAA-1111")
        for wrong in ("", '{"without": [""], "every": "day"}', '{"without": ["a/b"], "every": "day"}', "{}", "[" * 100_000, '{"without": [], "every": "hour"}', '{"without": [3], "every": "day"}', '{"without": "Music", "every": "day"}', '{"every": "day"}', '{"without": [], "every": []}'):
            self.assertEqual(self.choose(tv, wrong).get("error"), "usage", wrong[:40])
            tv.change(choice=wrong)  # Nor when that is what the file says.
            self.assertEqual(tv.back_up(True), {"skipped": True})
            self.assertEqual(tv.answer_to(["now"])["error"], "ask_first")
        with unittest.mock.patch.object(tv, "quiet_run") as told:
            tv.aside(tv.remind, {**tv.state(), "drives": {"AAAA-1111": {"since": 1}}})
        told.assert_not_called()
        self.assertEqual(os.listdir(f"{self.drive.path}/Crumpet Backup/data/snapshots"), [])
        self.assertEqual(self.choose(tv, '{"without": [], "every": "never"}'), {"ok": True})
        self.assertEqual(tv.back_up(True), {"skipped": True})
        self.assertTrue(tv.answer_to(["now"])["ok"])

    def inside(self, engine, backup):
        with engine.opened("AAAA-1111") as path:
            store = engine.store_on(path, "AAAA-1111")
            root = engine.find(store, backup)["files"]
            return {n["path"][len(root) + 1:].replace("\ufffd", "\udce4") for n in engine.contents(store, backup, root) if n["type"] != "dir" and not n["path"].startswith(f"{root}/run/")}

    def test_only_what_was_chosen_is_saved(self):
        tv = self.tv
        self.fill(tv)
        strange = ["A [b]*?", "$HOME", "ends in a space ", " begins with one", "!not", "#hash", "back\\slash", "two\nlines", "old \udce4", "-x", "--exclude=Pictures"]
        for name in strange:
            self.file(tv, f"{name}/off")
            self.file(tv, f"{name}s/on")
            self.file(tv, f"Pictures/{name}/on")  # Only the one that is directly in the home was turned off.
        os.symlink("Pictures", f"{tv.HOME}/link")
        self.file(tv, "$1.txt")
        tv.set_up("AAAA-1111", True)
        contacts, fonts = ".local/share/kpeoplevcard", ".local/share/fonts"
        self.assertEqual(sorted(tv.offered(tv.HOME)), sorted([*strange, *(f"{n}s" for n in strange), "Pictures", "run", tv.LOOSE, contacts, fonts]))
        pictures = {"Pictures/2024/beach.jpg", "Pictures/2024/best.jpg", *(f"Pictures/{n}/on" for n in strange)}
        on, loose = {f"{n}s/on" for n in strange}, {"Letter [1].txt", "$1.txt", "link"}
        hidden = {f"{contacts}/ann.vcf", f"{fonts}/hand.ttf"}
        for off, wanted in ((strange, pictures | on | loose | hidden), ([*strange, tv.LOOSE], pictures | on | hidden),
                            ([*strange, tv.LOOSE, contacts], pictures | on | hidden - {f"{contacts}/ann.vcf"}),
                            ([*strange, "Pictures", fonts], on | loose | hidden - {f"{fonts}/hand.ttf"})):
            tv.change(choice={"without": off, "every": "day"})
            done = tv.back_up()
            self.assertEqual(self.inside(tv, done["backup"]), wanted, off)
            # What it leads to is in no backup then, and that is said.
            self.assertEqual(done["unread"], ["link"] if "Pictures" in off else [])

    def test_a_new_folder_is_saved_and_an_empty_choice_is_not(self):
        tv = self.tv
        self.fill(tv)
        tv.set_up("AAAA-1111", True)
        tv.change(choice={"without": tv.offered(tv.HOME), "every": "day"})
        self.assertEqual(tv.answer_to(["now"])["error"], "nothing_chosen")
        self.file(tv, "New/one")
        self.assertEqual(self.inside(tv, tv.back_up()["backup"]), {"New/one"})

    def test_what_was_turned_off_is_not_called_missing(self):
        tv = self.tv
        self.fill(tv)
        os.symlink(f"{self.place}/elsewhere", f"{tv.HOME}/Music")
        os.symlink(f"{self.place}/elsewhere", f"{tv.HOME}/Pictures/more")
        self.file(tv, "../book")
        os.symlink(f"{self.place}/book", f"{tv.HOME}/book")
        os.mkdir(f"{self.place}/elsewhere")
        shutil.rmtree(f"{tv.HOME}/.local/share/fonts")
        os.symlink(f"{self.place}/elsewhere", f"{tv.HOME}/.local/share/fonts")
        fonts = ".local/share/fonts"
        self.assertEqual(sorted(tv.left_behind(tv.HOME)), sorted(["Music", "book", "Pictures/more", fonts]))
        # The app lists no linked folder, so that it is missing is said even without the loose files.
        os.makedirs(f"{tv.HOME}/Films/new")
        os.symlink("Films/new", f"{tv.HOME}/Premiere")
        self.assertNotIn("Premiere", tv.left_behind(tv.HOME))
        self.assertIn("Premiere", tv.left_behind(tv.HOME, ["Films"]), "it leads to what is turned off")
        for off, said in ((tv.LOOSE, ["Music", "Pictures/more", fonts]), ("Music", ["book", "Pictures/more", fonts]), ("Pictures", ["Music", "book", fonts]), (fonts, ["Music", "book", "Pictures/more"])):
            self.assertEqual(sorted(tv.left_behind(tv.HOME, [off])), sorted(said))

    def test_the_app_can_turn_off_any_name(self):
        """It gets and gives back only plain text, whatever a folder is called."""
        tv, names = self.tv, ["old \udce4", "50% off", "ä b", "two\nlines"]
        for name in names:
            self.file(tv, f"{name}/x")
        ids = [one["id"] for one in json.loads(json.dumps(tv.answer_to(["offer"])))["items"] if one["name"] in names]
        self.assertTrue(all(one.isascii() for one in ids))
        tv.set_up("AAAA-1111", True)
        # What is away for now stays turned off for when it comes back.
        self.assertEqual(self.choose(tv, json.dumps({"without": [*ids, "gone"], "every": "week"})), {"ok": True})
        self.assertEqual(sorted(tv.state()["choice"]["without"]), sorted([*names, "gone"]))
        self.assertEqual(sorted(tv.answer_to(["offer"])["choice"]["without"]), sorted([*ids, "gone"]))
        self.assertLessEqual(set(ids), set(tv.answer_to(["sizes"])["sizes"]))

    def test_how_large_it_is(self):
        self.fill(self.tv)
        self.file(self.tv, ".hidden", "x" * 1000)
        found = self.tv.answer_to(["sizes"])["sizes"]
        self.assertEqual({k: v for k, v in found.items() if k != "run"}, {"Pictures": 3 + 9, ".": 4, ".local/share/fonts": 4, ".local/share/kpeoplevcard": 3})
        self.assertEqual(self.tv.answer_to(["offer"]), {"items": [{"id": n, "name": n} for n in ("Pictures", "run", ".", ".local/share/fonts", ".local/share/kpeoplevcard")], "choice": {"without": [], "every": "day"}})

    def test_no_room(self):
        self.fill(self.tv)
        self.tv.set_up("AAAA-1111")
        self.tv.back_up()
        backup = self.tv.backups("AAAA-1111")["backups"][0]["id"]
        self.tv.FREE = 1 << 60
        self.no("no_room", self.tv.fetch, "AAAA-1111", backup)
        # And when the room goes while it is under way, that is no damage to the drive.
        store = unittest.mock.Mock(wrong=[("/a", "write a: no space left on device")])
        store.run.return_value = (1, "")
        self.no("no_room", self.tv.bring, store, "x:/", self.place, [], lambda _: None)

    def test_strange_things_on_a_stick(self):
        folder = f"{self.drive.path}/Crumpet Backup"
        os.mkdir(folder)
        for text in ("[]", "{", '{"devices": {"a": 1, "b": {"name": 3, "last": 1}}}', '{"devices": []}', "[" * 5000):
            with open(f"{folder}/about.json", "w") as f:
                f.write(text)
            self.assertEqual(self.tv.peek("AAAA-1111")["devices"], [], text[:50])
        os.unlink(f"{folder}/about.json")
        os.mkfifo(f"{folder}/about.json")  # Whoever opens one waits until somebody writes.
        self.assertEqual(self.tv.from_a_stick(f"{folder}/about.json"), {})
        os.unlink(f"{folder}/about.json")
        about = f"{self.place}/about.json"
        with open(about, "w") as f:
            f.write('{"open": true}')
        self.assertTrue(self.tv.from_a_stick(about))
        os.symlink(about, f"{folder}/about.json")
        self.assertEqual(self.tv.from_a_stick(f"{folder}/about.json"), {})
        os.unlink(f"{folder}/about.json")
        with open(about, "a") as f:
            f.write(" " * 5_000_000)
        self.assertFalse(self.tv.from_a_stick(about))
        os.rmdir(folder)
        os.symlink(self.tv.HOME, folder)
        self.no("cannot_open", self.tv.set_up, "AAAA-1111")

    def test_one_at_a_time(self):
        self.tv.set_up("AAAA-1111")
        with self.tv.alone():
            other = subprocess.run([f"{HERE}/../engine", "now"], capture_output=True, text=True)
            self.assertIn("no_drive" if "no_drive" in other.stdout else "busy", other.stdout)
            self.assertIsNotNone(self.tv.going_on())
        self.assertIsNone(self.tv.going_on())
        # The app looks with the same lock whether something is going on. That is over in a moment.
        import fcntl
        import threading
        with open(f"{self.tv.HERE}/lock") as f:
            fcntl.flock(f, fcntl.LOCK_SH)
            threading.Timer(0.1, fcntl.flock, (f, fcntl.LOCK_UN)).start()
            with self.tv.alone():
                pass

    def test_every_error_is_known(self):
        """The app has a sentence for each, see Backup.qml."""
        import re
        with open(f"{HERE}/../engine") as f:
            errors = set(re.findall(r'No\("([a-z_]+)"', f.read())) - {"usage"}
        page = f"{HERE}/../ui/Main.qml"
        with open(page) as f:
            text = f.read()
        self.assertGreater(len(errors), 12)
        for error in errors:
            self.assertRegex(text, rf"\b{error}:", error)


def by_itself(file, name):
    """One test in a process of its own. What it says goes into a file: a program that a failed test left behind
    would hold a pipe open, and the build would wait for it."""
    with tempfile.TemporaryFile("w+", errors="replace") as said:
        one = subprocess.Popen([sys.executable, file, name], stdout=said, stderr=said, start_new_session=True)
        one.wait()
        with contextlib.suppress(ProcessLookupError):
            os.killpg(one.pid, signal.SIGKILL)
        said.seek(0)
        return one.returncode, said.read()


def side_by_side(cases, file):
    """restic takes its time over every key, on purpose."""
    if len(sys.argv) > 1:
        unittest.main()
    names = [f"{case.__name__}.{n}" for case in cases for n in unittest.defaultTestLoader.getTestCaseNames(case)]
    with concurrent.futures.ThreadPoolExecutor(os.cpu_count()) as pool:
        done = list(pool.map(lambda n: by_itself(file, n), names))
    for name, (code, said) in zip(names, done):
        print("ok    " if code == 0 else "FAILED", name)
        if code:
            print(said)
    sys.exit(any(code for code, _ in done) or not names)


if __name__ == "__main__":
    side_by_side((EngineTest,), __file__)
