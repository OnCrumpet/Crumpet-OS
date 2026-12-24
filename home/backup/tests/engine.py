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

    def test_strange_things_on_a_stick(self):
        folder = f"{self.drive.path}/Crumpet Backup"
        os.mkdir(folder)
        for text in ("[]", "{", '{"devices": {"a": 1, "b": {"name": 3, "last": 1}}}', '{"devices": []}', "[" * 5000):
            with open(f"{folder}/about.json", "w") as f:
                f.write(text)
            self.assertEqual(self.tv.peek("AAAA-1111")["devices"], [], text[:50])
        os.unlink(f"{folder}/about.json")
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
