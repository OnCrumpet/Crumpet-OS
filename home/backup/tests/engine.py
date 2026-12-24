"""Backs up a made-up person and puts everything back on another device, with the real restic."""
import concurrent.futures, datetime, importlib.machinery, importlib.util, json, os, shutil, subprocess, sys, tempfile, time, unittest, unittest.mock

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
        engine.LIST = f"{HERE}/../belongings.json"
        engine.drives = self.drive
        engine.own_join = engine.join
        engine.networks = lambda: [{"name": "Home", "hidden": False, "kind": "wpa-psk", "password": "secret1234"}]
        engine.flatpaks = lambda: [{"id": "org.videolan.VLC", "from": "flathub"}]
        engine.joined = []
        engine.join = lambda listed: engine.joined.extend(listed or [])
        engine.device_name = lambda: name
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
        self.file(new, ".config/app/other", "a new file")
        self.file(new, ".config/crumpet-home/chosen", "crumpet")
        result = self.restore(new, " ".join(code[i:i + 4] for i in range(0, 20, 4)))
        self.assertEqual((result["put"], result["failed"], result["restart"]), (4, 0, True))
        self.assertEqual(self.text(new, "Pictures/2024/beach.jpg"), "sea")
        self.assertEqual(os.stat(f"{new.HOME}/Pictures/2024/beach.jpg").st_mtime, 1_700_000_000)
        self.assertEqual(os.readlink(f"{new.HOME}/Pictures/2024/best.jpg"), "beach.jpg")
        self.assertEqual(self.text(new, ".local/share/kpeoplevcard/ann.vcf"), "ann")
        self.assertEqual(new.joined[0]["name"], "Home")
        self.assertFalse(os.path.exists(f"{new.INCOMING}/about.json"), "it has passwords")
        # Not under the feet of an app that is open.
        self.assertEqual(self.text(new, ".config/app/settings"), "red")
        new.at_sign_in()
        self.assertEqual(self.text(new, ".config/app/settings"), "blue")
        self.assertFalse(os.path.exists(f"{new.HOME}/.config/app/other"), "settings of two times are not mixed")
        self.assertEqual(self.text(new, ".var/app/org.videolan.VLC/data/db"), "films")
        for left in (".cache/thing", ".var/app/org.videolan.VLC/cache/big", ".config/kscreenlockerrc"):
            self.assertFalse(os.path.exists(f"{new.HOME}/{left}"), left)
        self.assertEqual(self.text(new, ".config/crumpet-home/settings.conf"), "size=1.2")
        self.assertEqual(self.text(new, ".config/crumpet-home/chosen"), "crumpet", "which home screen it is belongs to this device")
        self.assertEqual(new.status()["apps"], 1)
        # And it goes on backing up to the same drive, beside the old device.
        new.change(drive="AAAA-1111")
        new.back_up()
        self.assertEqual([b["mine"] for b in new.backups("AAAA-1111")["backups"]], [True, False])

        new.undo()
        new.at_sign_in()
        self.assertEqual(self.text(new, ".config/app/settings"), "red")
        self.assertEqual(self.text(new, ".config/app/other"), "a new file")
        self.assertFalse(os.path.exists(f"{new.HOME}/.var/app/org.videolan.VLC"))
        self.assertEqual(self.text(new, "Pictures/2024/beach.jpg"), "sea", "the person's own files stay")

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
        result = self.tv.fetch("AAAA-1111", backup, ["Pictures", "Letter [1].txt"])
        self.assertEqual((result["put"], result["same"], result["kept_both"], result["restart"]), (1, 1, 1, False))
        self.assertEqual(self.text(self.tv, "Pictures/2024/beach.jpg"), "painted over")
        day = datetime.date.today().isoformat()
        self.assertEqual(self.text(self.tv, f"Pictures/2024/beach ({day}).jpg"), "sea")
        # The same again changes nothing more.
        self.tv.fetch("AAAA-1111", backup, ["Pictures"])
        self.assertEqual(sorted(os.listdir(f"{self.tv.HOME}/Pictures/2024")), [f"beach ({day}).jpg", "beach.jpg", "best.jpg"])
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
        self.no("wrong_code", new.unlock, "AAAA-1111", code)
        new.unlock("AAAA-1111", another)
        self.tv.back_up()
        # Neither the code nor the key can be read from the drive or in what the app is told.
        key = self.tv.state()["drives"]["AAAA-1111"]["key"]
        self.assertNotIn(key, json.dumps(self.tv.status()))
        said = subprocess.run(["grep", "-rlE", f"{key}|{another}|secret1234|dear", self.drive.path], capture_output=True, text=True).stdout
        self.assertEqual(said, "")

    def test_without_a_code(self):
        self.fill(self.tv)
        self.assertIsNone(self.tv.set_up("AAAA-1111", True)["code"])
        self.tv.back_up()
        self.assertTrue(self.tv.peek("AAAA-1111")["open"])
        new = self.device("new")
        self.assertEqual(self.restore(new, "")["put"], 4)
        self.assertEqual(new.joined, [], "whoever finds the drive does not get the network's password")

    def test_an_open_drive_after_one_with_a_code(self):
        """What was written for the drive with a code must not reach the other one with the home folder."""
        self.tv.set_up("AAAA-1111")
        self.tv.back_up()
        self.assertFalse(os.path.exists(self.tv.ABOUT), "the passwords do not stay behind either")
        # As if that had been cut off.
        self.file(self.tv, f"{self.tv.OURS}/about/about.json", "secret1234")
        self.tv.set_up("AAAA-1111", True)
        backup = self.tv.back_up()["backup"]
        with self.tv.opened("AAAA-1111") as path:
            store = self.tv.store_on(path, "AAAA-1111")
            files = [n["path"] for n in self.tv.contents(store, backup, "/") if n["type"] == "file"]
            abouts = [f for f in files if f.endswith("/about.json")]
            self.assertEqual(len(abouts), 1, abouts)
            self.assertNotIn("secret1234", store.run("dump", backup, abouts[0])[1])

    def test_a_backup_that_someone_prepared(self):
        """What it calls its folders is given to restic, and may not be an order to it."""
        self.tv.set_up("AAAA-1111", True)
        about = f"{self.tv.HOME}/{self.tv.OURS}/about"
        for path, fine in ((self.tv.HOME, True), ("--password-command=touch x", False), ("/a/../b", False), ("/a//b", False), (3, False)):
            one = {"id": "a" * 64, "time": "2026-12-24T12:00:00.123456789Z", "paths": [path, about]}
            store = unittest.mock.Mock()
            store.snapshots.return_value = [one, 5, {}, {**one, "paths": 5}, {**one, "time": 5}, {**one, "id": "--help"}, {**one, "tags": 5},
                                            {**one, "summary": 5}, {**one, "summary": {"total_bytes_processed": "x"}}]
            self.assertEqual(len(self.tv.described(store)), fine, path)
        sign = f"{self.place}/sign"
        with self.tv.opened("AAAA-1111") as path, self.assertRaises(self.tv.No):
            self.tv.back_up()
            store = self.tv.store_on(path, "AAAA-1111")
            self.tv.contents(store, store.snapshots()[0]["id"], f"--password-command=touch {sign}")
            raise self.tv.No("nothing happened")
        self.assertFalse(os.path.exists(sign))

    def test_what_someone_wrote_never_stands_in_the_way(self):
        """Whatever is in the list of networks and apps: the files come, and the next backup is made."""
        self.tv.set_up("AAAA-1111", True)
        good = {"name": "Home", "kind": "wpa-psk", "password": "secret1234"}
        asked = []
        self.tv.quiet_run = lambda *what, **_: asked.append(what) or ""
        for number, about in enumerate(({"networks": 5, "apps": 5}, {"networks": [5, {}, {"name": 5}, {**good, "password": "a\0b"}, {**good, "kind": 5}, good]},
                                        {"apps": [5, {"id": 5, "from": 5}, {"id": "--help", "from": "x"}]}, [], "x", None)):
            self.file(self.tv, f"box/files/Documents/{number}", "x")
            if about is None:
                os.mkfifo(f"{self.tv.HOME}/box/about.json")
            else:
                self.file(self.tv, "box/about.json", json.dumps(about))
            asked.clear()
            with unittest.mock.patch.dict(self.tv.__dict__, {"join": self.tv.own_join, "networks": lambda: []}):
                self.assertEqual(self.tv.put_back(f"{self.tv.HOME}/box")["put"], 1, about)
                self.assertEqual(len(asked), number == 1, "only the good one")
            os.unlink(f"{self.tv.HOME}/box/about.json")
        # And should something still go wrong that nobody thought of: it is said, and does not stay.
        self.file(self.tv, "box/files/Documents/z", "x")
        with unittest.mock.patch.object(self.tv, "sort_out", side_effect=TypeError("nobody thought of it")):
            self.no("failed", self.tv.put_back, f"{self.tv.HOME}/box")
        self.assertFalse(self.tv.status()["unfinished"])
        with unittest.mock.patch.object(self.tv, "tidy", side_effect=TypeError("nor of this")), unittest.mock.patch.object(self.tv, "go_on", side_effect=TypeError("nor this")):
            self.assertTrue(self.tv.main(["now", "--if-due"])["ok"])

    def test_every_answer_is_one(self):
        """Also when something is wrong in here. The app waits for it."""
        os.makedirs(self.tv.KEPT)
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
        self.assertEqual((result["put"], result["failed"]), (3, 1))
        self.assertRegex(result["lost"][0], "^Documents/[abc]$")
        back = [n for n in "abc" if os.path.exists(f"{new.HOME}/Documents/{n}")]
        self.assertEqual(len(back), 2, "one with holes in it is not given back as if it were good")
        for name in back:
            self.assertEqual(self.text(new, f"Documents/{name}"), self.text(self.tv, f"Documents/{name}"))
        self.assertEqual(self.text(new, "Letter.txt"), "dear")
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
        self.assertEqual(self.tv.fetch("AAAA-1111", backup, list(self.NAMES))["put"], len(self.NAMES))
        self.no("gone", self.tv.fetch, "AAAA-1111", backup, ["Plane"])
        self.assertEqual(self.tv.fetch("AAAA-1111", backup, ["Plain", "Plane"])["lost"], ["Plane"])
        # Nor does a strange one bring more than was asked for.
        shutil.rmtree(f"{self.tv.HOME}/tab\there")
        self.assertEqual(self.tv.fetch("AAAA-1111", backup, ["Plain", "", "..", "tab\there/file"])["put"], 0)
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
        self.file(self.tv, ".config/app/deep/settings", "blue")
        self.file(self.tv, ".mozilla/firefox/profile", "blue")
        self.file(self.tv, ".config/one/settings", "sound of one")
        self.file(self.tv, ".config/two/half", "half of two")
        self.file(self.tv, ".config/two/settings", "blue")
        self.tv.set_up("AAAA-1111", True)
        old = self.tv.back_up()["backup"]
        self.spoil(self.tv, ("tree", '"name":"song"'), ("tree", '"name":"deep"'), ("tree", '"name":"profile"'),
                   ("data", '"networks"'), ("data", "sound of one"), ("data", "half of two"))
        new = self.device("new")
        self.file(new, ".mozilla/firefox/profile", "red")
        self.file(new, ".config/one/settings", "red")
        self.file(new, ".config/two/settings", "red")
        self.file(new, ".config/app/settings", "red")
        new.unlock("AAAA-1111", "")
        self.assertEqual(new.look("AAAA-1111", old)["folders"], ["Documents", "Music", "run", "Videos"])
        result = new.fetch("AAAA-1111", old)
        self.assertEqual((self.text(new, "Documents/a"), self.text(new, "Videos/film")), ("x", "f"))
        self.assertEqual((result["failed"], result["lost"], result["unknown"]), (5, [".config/app", ".config/one/settings", ".config/two/half", ".mozilla/firefox", "Music"], True))
        new.at_sign_in()
        for path in (".config/app/settings", ".config/one/settings", ".mozilla/firefox/profile"):
            self.assertEqual(self.text(new, path), "red", "nothing does not take the place of something")
        self.assertEqual(self.text(new, ".config/two/settings"), "blue", "but some of it does")
        os.unlink(f"{new.HOME}/Videos/film")
        self.assertEqual(new.fetch("AAAA-1111", old, ["Music", "Videos"])["put"], 1)
        snapshots = f"{self.drive.path}/Crumpet Backup/data/snapshots"
        shutil.copy(f"{snapshots}/{old}", f"{snapshots}/{'a' * 64}")
        shutil.rmtree(f"{new.HOME}/.cache")
        self.assertEqual([b["id"] for b in new.backups("AAAA-1111")["backups"]], [old])
        # And one that the drive does not even hand over.
        os.unlink(f"{snapshots}/{'a' * 64}")
        os.mkdir(f"{snapshots}/{'a' * 64}")
        self.assertEqual([b["id"] for b in new.backups("AAAA-1111")["backups"]], [old])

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
        old = f"{self.tv.BEFORE}/1000/.config/app/roots"
        os.makedirs(old)
        self.tv.change(before={"1000": ["2026-01-01", 40]}, undo={"kept": f"{self.tv.BEFORE}/1000", "whole": [".config/app"], "at": 1})
        with unittest.mock.patch.object(os, "rmdir", rmdir):
            for _ in range(2):
                self.tv.change_drive("AAAA-1111", last=None)
                self.assertTrue(self.tv.back_up(True)["ok"])
            self.assertEqual(os.listdir(f"{self.tv.MOMENT}/Many"), ["roots"], "all that can go is gone")
            with self.assertRaises(OSError):
                self.tv.remove(self.tv.MOMENT)
        self.assertTrue(os.path.exists(old))
        self.assertFalse(self.tv.status()["undo"], "half of it is not offered")
        self.assertNotIn("1000", self.tv.state()["before"] if self.tv.state()["before"].get("1000", ["", 0])[1] > 2 else {})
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
        self.assertTrue(os.path.exists(f"{self.tv.INCOMING}/files/Pictures"))
        self.tv.tidy()
        self.assertTrue(os.path.exists(self.tv.INCOMING), "what was fetched is used when it goes on soon")
        # Something else can be put back meanwhile.
        self.file(self.tv, "box/files/Videos/film", "f")
        self.assertEqual(self.tv.put_back(f"{self.tv.HOME}/box")["put"], 1)
        with self.assertRaises(self.tv.Stopped):
            self.tv.bring = cut
            self.tv.fetch("AAAA-1111", backup)
        os.utime(f"{self.tv.HERE}/job.json", (1, 1))
        self.tv.tidy()
        self.assertFalse(os.path.exists(self.tv.INCOMING), "and takes no room for ever")
        self.tv.bring = real
        self.assertEqual(self.tv.fetch("AAAA-1111", backup)["failed"], 0)

    def test_undo_outlives_a_wrong_clock(self):
        tv = self.tv
        self.file(tv, "box/files/.config/app/settings", "blue")
        self.file(tv, ".config/app/settings", "red")
        tv.put_back(f"{tv.HOME}/box")
        with unittest.mock.patch.object(tv.time, "time", lambda: 1_000_000_000.0):
            tv.at_sign_in()
        tv.tidy()
        self.assertTrue(tv.status()["undo"])

        class Day(datetime.date):
            number = 0

            @classmethod
            def today(cls):
                return cls(2030, 1, 1) + datetime.timedelta(cls.number)
        with unittest.mock.patch.object(tv.datetime, "date", Day):
            for Day.number in range(28):
                tv.tidy()
                tv.tidy()
            self.assertTrue(tv.status()["undo"])
            for Day.number in range(28, 31):
                tv.tidy()
        self.assertFalse(tv.status()["undo"])
        self.assertEqual(os.listdir(tv.BEFORE), [])

    def test_an_undo_that_did_not_work(self):
        tv = self.tv
        self.file(tv, "box/files/.config/app/settings", "blue")
        self.file(tv, ".config/app/settings", "red")
        tv.put_back(f"{tv.HOME}/box")
        tv.at_sign_in()
        tv.undo()
        real = tv.swap

        def swap(*_):
            raise PermissionError("no")
        tv.swap = swap
        tv.at_sign_in()
        self.assertEqual(tv.status()["swapped"]["failed"], [".config/app"])
        self.assertTrue(tv.status()["undo"])
        tv.swap = real
        tv.undo()
        tv.at_sign_in()
        self.assertEqual(self.text(tv, ".config/app/settings"), "red")
        self.assertFalse(tv.status()["undo"])
        self.assertIsNone(tv.status()["swapped"])
        # The same for what was not there before, and only has to go.
        self.file(tv, "box/files/.config/fresh/settings", "f")
        tv.put_back(f"{tv.HOME}/box")
        tv.at_sign_in()
        tv.undo()

        def rename(source, target, real=os.rename):
            if source.endswith(".config/fresh"):
                raise PermissionError("no")
            real(source, target)
        with unittest.mock.patch.object(os, "rename", rename):
            tv.at_sign_in()
        self.assertEqual(tv.status()["swapped"]["failed"], [".config/fresh"])
        self.assertFalse(tv.status()["restart"], "it does not stay in the way")
        tv.undo()
        tv.at_sign_in()
        self.assertFalse(os.path.exists(f"{tv.HOME}/.config/fresh"))

    def test_reminding(self):
        said = []
        with unittest.mock.patch.object(subprocess, "run", lambda what, **k: said.append(what)):
            for last, wanted in ((time.time() - 86400, 0), (time.time() - 20 * 86400, 1), (time.time() - 20 * 86400, 1), (time.time() + 400 * 86400, 1), (time.time() + 400 * 86400, 0)):
                if last > time.time():
                    self.tv.change(reminded=0)
                    said.clear()
                    self.tv.CLOCK = "/" if wanted else "/nowhere"
                self.tv.remind({**self.tv.state(), "drive": "a", "drives": {"a": {"name": "A", "last": last}}})
                self.assertEqual(len(said), wanted, last)

    def test_another_disk(self):
        """Videos can be a link to another disk, where a file is copied and not moved."""
        self.file(self.tv, "box/files/Videos/film", "new")
        os.mkdir(f"{self.place}/disk")
        os.symlink(f"{self.place}/disk", f"{self.tv.HOME}/Videos")
        import errno

        def link(*_, **__):
            raise OSError(errno.EXDEV, "another disk")
        real = os.rename

        def cut(source, target):
            if source.endswith(".crumpet-part"):
                raise KeyboardInterrupt
            real(source, target)
        # A power cut leaves the half file: nothing is there to take it away.
        with unittest.mock.patch.object(os, "link", link):
            with unittest.mock.patch.object(os, "rename", cut), unittest.mock.patch.object(os, "unlink", lambda _: None), self.assertRaises(KeyboardInterrupt):
                self.tv.put_back(f"{self.tv.HOME}/box")
            self.assertEqual(len(os.listdir(f"{self.place}/disk")), 1)
            flushed = []

            def flush(folder):
                flushed.append((folder, os.path.exists(f"{self.tv.HOME}/box/files/Videos/film")))
                raise OSError(errno.EINVAL, "it cannot do that")
            real_flush, self.tv.flush, sync, synced = self.tv.flush, flush, os.fsync, []
            with unittest.mock.patch.object(os, "fsync", lambda f: (synced.append(os.readlink(f"/proc/self/fd/{f}")), sync(f))):
                self.assertEqual(self.tv.go_on()["failed"], 0)
            self.tv.flush = real_flush
            self.assertTrue([f for f in synced if f.endswith(".crumpet-part")])
            self.assertIn((f"{self.tv.HOME}/Videos", True), flushed, "the copy is safe before the first one goes")
        self.assertEqual(os.listdir(f"{self.place}/disk"), ["film"])
        self.assertEqual(self.text(self.tv, "Videos/film"), "new")

    def test_a_power_cut_while_putting_back(self):
        """After every single step that changes something, the same again ends the same."""
        class Cut(BaseException):
            pass

        def go(cut):
            folder = f"{self.place}/cut"
            shutil.rmtree(folder, ignore_errors=True)
            os.mkdir(folder)
            os.mkdir(f"{folder}/run")
            tv, tv.HOME = self.tv, folder
            tv.HERE, tv.KEPT, tv.RUNNING = f"{folder}/h", f"{folder}/k", f"{folder}/run/r"
            tv.BEFORE, tv.INCOMING, tv.MOMENT = f"{folder}/h/before", f"{folder}/h/incoming", f"{folder}/h/moment"
            self.file(tv, "Documents/a", "mine")
            self.file(tv, "Documents/b", "both")
            self.file(tv, ".config/app/settings", "red")
            self.file(tv, ".config/crumpet-home/chosen", "crumpet")
            for path, text in (("Documents/a", "theirs"), ("Documents/b", "both"), ("Documents/c/d", "new"), (".config/app/settings", "blue"),
                               (".config/fresh", "f"), (".config/crumpet-home/chosen", "bigscreen")):
                self.file(tv, f"box/files/{path}", text, 1_600_000_000)
            steps, real = [0], {n: getattr(os, n) for n in ("link", "unlink", "rename", "replace", "mkdir", "rmdir")}

            def counted(name):
                def does(*a, **k):
                    steps[0] += 1
                    if steps[0] == cut:
                        raise Cut
                    return real[name](*a, **k)
                return does
            for name in real:
                setattr(os, name, counted(name))
            ended = True
            try:
                tv.put_back(f"{folder}/box")
                tv.at_sign_in()
            except Cut:
                ended = False
            finally:
                for name in real:
                    setattr(os, name, real[name])
            if not ended:
                # The next start: first the sign-in, then the app or the timer.
                tv.at_sign_in()
                if tv.go_on() == {"skipped": True} and os.path.exists(f"{folder}/box/files/Documents"):
                    tv.put_back(f"{folder}/box")
                tv.at_sign_in()
            self.assertEqual(self.text(tv, "Documents/a"), "mine", cut)
            self.assertEqual(self.text(tv, "Documents/c/d"), "new", cut)
            names = os.listdir(f"{folder}/Documents")
            self.assertEqual(len(names), 4, (cut, names))
            self.assertEqual(self.text(tv, ".config/app/settings"), "blue", cut)
            self.assertEqual(self.text(tv, ".config/fresh"), "f", cut)
            self.assertEqual(self.text(tv, ".config/crumpet-home/chosen"), "crumpet", cut)
            tv.undo()
            tv.at_sign_in()
            self.assertEqual(self.text(tv, ".config/app/settings"), "red", cut)
            return ended
        cut = 1
        while not go(cut):
            cut += 1
        self.assertGreater(cut, 25)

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
        tv.change(automatic=False)
        self.assertEqual(tv.back_up(True), {"skipped": True})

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
        self.assertFalse(self.tv.peek("AAAA-1111")["open"])
        os.unlink(f"{folder}/about.json")
        about = f"{self.place}/about.json"
        with open(about, "w") as f:
            f.write('{"open": true}')
        self.assertTrue(self.tv.from_a_stick(about))
        os.symlink(about, f"{folder}/about.json")
        self.assertFalse(self.tv.peek("AAAA-1111")["open"])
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


if __name__ == "__main__":
    if len(sys.argv) > 1:
        unittest.main()
    # Side by side: restic takes its time over every key, on purpose.
    names = unittest.defaultTestLoader.getTestCaseNames(EngineTest)
    with concurrent.futures.ThreadPoolExecutor(os.cpu_count()) as pool:
        done = list(pool.map(lambda n: subprocess.run([sys.executable, __file__, f"EngineTest.{n}"], capture_output=True, text=True), names))
    for name, one in zip(names, done):
        print("ok    " if one.returncode == 0 else "FAILED", name)
        if one.returncode:
            print(one.stderr)
    sys.exit(any(one.returncode for one in done) or not names)
