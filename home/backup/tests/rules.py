"""Stops and breaks the steps of Crumpet Backup on purpose, and checks what RULES.md says must hold."""
import contextlib
import errno
import json
import os
import shutil
import subprocess
import sys
import time
import unittest
import unittest.mock

import engine as others

STICK = "AAAA-1111"
CHANGES = ("link", "unlink", "rename", "replace", "mkdir", "rmdir", "chmod", "scandir", "open", "fsync", "utime")


class Cut(BaseException):
    """The power is gone: nothing after it runs, not even what tidies up."""


@contextlib.contextmanager
def fault(at, error, for_good=False):
    """The step number AT of those that touch the disk goes wrong, or all from there on. Gives a list
    with one number: how many there were."""
    real, count = {n: getattr(os, n) for n in CHANGES}, [0]

    def broken(name):
        def does(*a, **k):
            count[0] += 1
            if count[0] == at or for_good and count[0] > at:
                raise Cut if error is Cut else OSError(error, os.strerror(error))
            return real[name](*a, **k)
        return does
    try:
        for name in real:
            setattr(os, name, broken(name))
        yield count
    finally:
        for name in real:
            setattr(os, name, real[name])


class RulesTest(unittest.TestCase):
    setUp, device, file, text = (vars(others.EngineTest)[n] for n in ("setUp", "device", "file", "text"))

    def another_home(self, name):
        folder, tv = f"{self.place}/{name}", self.tv
        # On Btrfs, as on a device, else an ordinary folder.
        subprocess.run(["btrfs", "subvolume", "create", folder], capture_output=True)
        os.makedirs(f"{folder}/run")
        tv.HOME, tv.HERE, tv.KEPT, tv.RUNNING = folder, f"{folder}/crumpet-backup", f"{folder}/k", f"{folder}/run/r"
        tv.BEFORE, tv.INCOMING, tv.MOMENT, tv.FAILED, tv.ABOUT = (f"{tv.HERE}/{n}" for n in ("before", "incoming", "moment", "failed.json", "about"))
        return folder

    # ---- 1, 3, 5: putting back -----------------------------------------------------------------

    def put_back_with(self, name, at, error, for_good):
        tv, folder = self.tv, self.another_home(name)
        for path, text in (("Documents/a", "mine"), ("Documents/b", "both"), (".config/app/settings", "red"), (".config/crumpet-home/chosen", "crumpet")):
            self.file(tv, path, text)
        for path, text in (("Documents/a", "theirs"), ("Documents/b", "both"), ("Documents/c/d", "new"), (".config/app/settings", "blue"), (".config/crumpet-home/chosen", "bigscreen")):
            self.file(tv, f"box/files/{path}", text, 1_600_000_000)
        why = (name, at, error, for_good)
        answer = {}
        with fault(at, error, for_good) as count, contextlib.suppress(Cut):
            answer = tv.answer_to(["put-back", "--folder", f"{folder}/box"])
            tv.answer_to(["at-sign-in"])
        steps = count[0]

        def arrived():
            return os.path.exists(f"{folder}/Documents/c/d") and len(os.listdir(f"{folder}/Documents")) == 4 and os.path.exists(f"{folder}/.config/app/settings") and self.text(tv, ".config/app/settings") == "blue"

        def everything_is_there():
            self.assertEqual(self.text(tv, "Documents/a"), "mine", why)
            texts = {open(f"{at}/{n}").read() for at, _, names in os.walk(folder) for n in names if n in ("settings", "chosen")}
            self.assertLessEqual({"red", "crumpet"}, texts, why)
        everything_is_there()

        def said():
            now = tv.status()
            return bool(now["failed"] or now["unfinished"] or now["restart"] or (now["result"] or {}).get("failed") or (now["swapped"] or {}).get("failed"))
        if not arrived() and "error" not in answer and error is not Cut:
            self.assertTrue(said(), why)
        # The next hour, and the next start. The disk works again.
        with unittest.mock.patch.object(tv, "back_up", lambda _: {"ok": True}):
            self.assertEqual(tv.answer_to(["now"]), {"ok": True}, why)
        tv.answer_to(["at-sign-in"])
        everything_is_there()
        self.assertEqual(self.text(tv, ".config/crumpet-home/chosen"), "crumpet", why)
        if not arrived():
            if os.path.exists(f"{folder}/box/files/Documents/c/d") and not tv.status()["result"]:
                self.assertTrue("error" in answer or error is Cut, why)
                self.assertNotIn("error", tv.answer_to(["put-back", "--folder", f"{folder}/box"]), why)
                tv.answer_to(["at-sign-in"])
                self.assertTrue(arrived(), why)
            else:
                self.assertTrue(said(), why)
        undone = tv.answer_to(["undo"])
        if self.text(tv, ".config/app/settings") != "red":
            self.assertNotIn("error", undone, why)
        tv.answer_to(["at-sign-in"])
        self.assertEqual((self.text(tv, ".config/app/settings"), self.text(tv, ".config/crumpet-home/chosen")), ("red", "crumpet"), why)
        everything_is_there()
        return steps

    def each_step(self, does, error, for_good):
        at = 1
        while does(f"{'all' if for_good else 'one'}{at}", at, error, for_good) >= at:
            at += 1
        return at

    def test_putting_back_with_a_full_disk(self):
        self.assertGreater(self.each_step(self.put_back_with, errno.ENOSPC, True), 60)

    def test_putting_back_when_one_step_fails(self):
        self.assertGreater(self.each_step(self.put_back_with, errno.EIO, False), 60)

    def test_putting_back_when_the_power_goes(self):
        self.assertGreater(self.each_step(self.put_back_with, Cut, True), 60)

    def test_a_putting_back_that_failed_is_tried_again(self):
        """It is said, what was fetched stays, and nothing waits for it."""
        tv = self.tv
        self.file(tv, "Documents/a", "x")
        tv.set_up(STICK, True)
        tv.back_up()
        backup = tv.backups(STICK)["backups"][0]["id"]
        os.unlink(f"{tv.HOME}/Documents/a")
        real, tv.sort_out = tv.sort_out, unittest.mock.Mock(side_effect=OSError(errno.EIO, "no"))
        self.assertEqual(tv.answer_to(["fetch", STICK, backup])["error"], "failed")
        for _ in range(2):
            self.assertTrue(tv.answer_to(["now"])["ok"])
            tv.tidy()
            self.assertEqual((tv.status()["failed"]["command"], tv.status()["unfinished"]), ("go-on", True))
            self.assertEqual(self.text(tv, ".local/share/crumpet-backup/incoming/files/Documents/a"), "x")
        tv.sort_out = real
        self.assertTrue(tv.answer_to(["now"])["ok"])
        self.assertEqual(self.text(tv, "Documents/a"), "x")
        self.assertEqual((tv.status()["failed"], tv.status()["unfinished"]), (None, False))
        # Something else can be asked for instead. And it does not take room for ever.
        for instead in (True, False):
            tv.sort_out = unittest.mock.Mock(side_effect=OSError(errno.EIO, "no"))
            tv.answer_to(["fetch", STICK, backup])
            self.assertTrue(tv.status()["unfinished"])
            tv.sort_out = real
            if instead:
                self.assertNotIn("error", tv.answer_to(["fetch", STICK, backup, "--only", "Documents"]))
            else:
                os.utime(tv.FAILED, (1, 1))
                tv.tidy()
            self.assertFalse(tv.status()["unfinished"])
            self.assertFalse(os.path.exists(tv.INCOMING))

    def test_closed_folders(self):
        """A folder that its owner may not write in cannot be moved, and one may not even be read."""
        tv = self.tv
        for mode in (0o500, 0o000):
            for ours in (0o700, 0o500):
                self.another_home(f"closed{mode}-{ours}")
                self.file(tv, ".config/app/settings", "red")
                self.file(tv, "box/files/.config/app/settings", "blue")
                self.file(tv, "box/files/Documents/closed/a", "a")
                os.chmod(f"{tv.HOME}/box/files/Documents/closed", mode)
                os.chmod(f"{tv.HOME}/box/files/.config/app", 0o500)
                os.chmod(f"{tv.HOME}/box/files/.config", mode)
                os.chmod(f"{tv.HOME}/.config/app", ours)
                self.assertEqual(tv.put_back(f"{tv.HOME}/box")["failed"], 0)
                tv.at_sign_in()
                self.assertEqual(tv.status()["swapped"]["failed"], [])
                self.assertEqual(self.text(tv, ".config/app/settings"), "blue")
                self.assertEqual(os.stat(f"{tv.HOME}/.config/app").st_mode & 0o777, 0o500)
                tv.undo()
                tv.at_sign_in()
                self.assertEqual(self.text(tv, ".config/app/settings"), "red")
                self.assertEqual(os.stat(f"{tv.HOME}/.config/app").st_mode & 0o777, ours)

    def test_old_settings_go_back_when_the_new_ones_cannot(self):
        tv, real = self.tv, os.rename
        for back_too in (True, False):
            self.another_home(f"swap{back_too}")
            self.file(tv, ".config/app/settings", "red")
            self.file(tv, "box/files/.config/app/settings", "blue")
            tv.put_back(f"{tv.HOME}/box")

            def rename(source, target):
                if target == f"{tv.HOME}/.config/app" and ("/box/" in source or not back_too):
                    raise OSError(errno.EIO, "no")
                real(source, target)
            with unittest.mock.patch.object(os, "rename", rename):
                tv.at_sign_in()
            self.assertEqual(tv.status()["swapped"]["failed"], [".config/app"])
            if not back_too:
                # Not even that worked. Then it is at least not forgotten.
                self.assertFalse(os.path.exists(f"{tv.HOME}/.config/app"))
                tv.undo()
                tv.at_sign_in()
            self.assertEqual(self.text(tv, ".config/app/settings"), "red")

    # ---- 4, 5: backing up ----------------------------------------------------------------------

    def restic(self, broken=None, error="failed"):
        """Stands in for it, as the real one takes a second for each step."""
        done = []

        def run(store, *what, lines=None, **_):
            store.wrong = []
            step = next(w for w in what if not w.startswith("--"))
            if step == broken:
                raise self.tv.Stopped if error == "stopped" else self.tv.No(error)
            if step == "backup":
                name = f"{len(os.listdir(f'{store.at}/snapshots')):064x}"
                with open(f"{store.at}/snapshots/{name}", "w") as f:
                    f.write("x")
                lines({"message_type": "summary", "snapshot_id": name})
            done.append(step)
            if step != "snapshots":
                return 0, ""
            return 0, json.dumps([{"id": n, "paths": [self.tv.HOME, self.tv.ABOUT], "tags": [f"device-{self.tv.this_device()}"], "time": f"2026-01-01T00:00:{int(n, 16):02}Z",
                                   "hostname": "tv"} for n in sorted(os.listdir(f"{store.at}/snapshots"))])
        return done, unittest.mock.patch.object(self.tv.Store, "run", run)

    def back_up_with(self, name, at, error, for_good, broken=None):
        tv, folder = self.tv, self.another_home(name)
        self.drive.path = f"{self.place}/stick-{name}"
        os.makedirs(f"{self.drive.path}/Crumpet Backup/data/snapshots")
        self.file(tv, f"../stick-{name}/Crumpet Backup/data/config")
        tv.change(drive=STICK)
        tv.change_drive(STICK, open=True, name="stick")
        why, answer = (name, at, error, for_good, broken), None
        done, restic = self.restic(broken, error)
        with restic, fault(at, error, for_good) if not broken else contextlib.nullcontext([0]) as count, contextlib.suppress(Cut):
            answer = tv.answer_to(["now"])
        if answer is not None:
            if broken in ("snapshots", "forget", "prune"):
                self.assertTrue(answer.get("ok"), (why, answer))
            self.assertEqual(answer.get("ok", False), "check" in done, (why, answer, done))
        if "check" not in done and error in ("full", "failed", "damaged"):
            self.assertTrue(tv.status()["drives"][0]["trouble"] and tv.status()["failed"], why)
            # With room on the drive, it is the device that has none. And a drive that fails the check is damaged.
            self.assertEqual(tv.status()["failed"]["error"], {("backup", "full"): "no_room", ("check", "failed"): "damaged"}.get((broken, error), error))
        done, restic = self.restic()
        with restic:
            answer = tv.answer_to(["now"])
            self.assertTrue(answer.get("ok"), (why, answer))
        self.assertEqual(done, ["unlock", "backup", "snapshots", "forget", "prune", "check"])
        self.assertIsNone(tv.status()["drives"][0]["trouble"])
        self.assertFalse(os.path.exists(tv.ABOUT) or os.path.exists(tv.MOMENT), "it has passwords")
        return count[0]

    def test_backing_up_with_a_full_disk(self):
        self.assertGreater(self.each_step(self.back_up_with, errno.ENOSPC, True), 40)

    def test_backing_up_when_one_step_fails(self):
        self.assertGreater(self.each_step(self.back_up_with, errno.EIO, False), 40)

    def test_backing_up_when_the_power_goes(self):
        self.assertGreater(self.each_step(self.back_up_with, Cut, True), 40)

    def test_backing_up_when_restic_fails(self):
        for step in ("unlock", "backup", "snapshots", "forget", "prune", "check"):
            for error in ("failed", "damaged", "full", "gone", "stopped"):
                if step in ("snapshots", "forget", "prune") and error == "stopped":
                    continue  # Then it is not complete, and nothing says that it is.
                self.back_up_with(f"{step}-{error}", 0, error, False, step)

    def test_without_the_other_programs(self):
        """None of them is worth a backup, whatever it does."""
        os.mkdir(f"{self.place}/bin")
        restic = shutil.which("restic")
        self.file(self.tv, "Documents/a", "x")
        self.tv.flatpaks, self.tv.networks = (vars(self.fresh())[n] for n in ("flatpaks", "networks"))
        self.tv.set_up(STICK)
        for script in (None, "exit 1", "printf '\\377\\t\\377\\n'", "echo '{'", "echo a:802-11-wireless"):
            for name in ("btrfs", "sync", "nmcli", "flatpak", "busctl"):
                path = f"{self.place}/bin/{name}"
                if script:
                    with open(path, "w") as f:
                        f.write(f"#!/usr/bin/sh\n{script}\n")
                    os.chmod(path, 0o755)
            os.path.lexists(f"{self.place}/bin/restic") or os.symlink(restic, f"{self.place}/bin/restic")
            with unittest.mock.patch.dict(os.environ, {"PATH": f"{self.place}/bin"}):
                self.assertTrue(self.tv.answer_to(["now"]).get("ok"), script)

    def fresh(self):
        import importlib.machinery
        import importlib.util
        loader = importlib.machinery.SourceFileLoader("engine_fresh", f"{others.HERE}/../engine")
        module = importlib.util.module_from_spec(importlib.util.spec_from_loader(loader.name, loader))
        loader.exec_module(module)
        return module

    # ---- 2, 6, 8: a drive that someone prepared --------------------------------------------------

    def test_links_and_pipes_on_a_drive(self):
        """Nothing outside the folder on the drive is written, read as a backup, or deleted, and nothing waits for ever."""
        tv = self.tv
        self.file(tv, "Documents/a", "x")
        tv.set_up(STICK, True)
        tv.back_up()
        backup = tv.backups(STICK)["backups"][0]["id"]
        whole, victim = f"{self.place}/whole", f"{self.place}/victim"
        os.rename(self.drive.path, whole)
        inside = [f"data/{n}" for n in ("data", "index", "keys", "locks", "snapshots", "config", "data/00")]

        def seen(folder):
            return sorted((at, tuple(sorted(dirs)), tuple(sorted(names))) for at, dirs, names in os.walk(folder))
        for place in ("", "data", "data.new", "about.json", "README.txt", "about.json.new", "README.txt.new", *inside, *(f"{n}/{'a' * 64}" for n in inside[:5])):
            for kind in ("link", "pipe"):
                shutil.copytree(whole, self.drive.path, symlinks=True)
                shutil.rmtree(victim, ignore_errors=True)
                shutil.copytree(f"{whole}/Crumpet Backup", victim)
                for folder in (victim, f"{victim}/data", f"{victim}/data/data", f"{victim}/data/locks", f"{victim}/data/snapshots"):
                    with open(f"{folder}/{'b' * 64}", "w") as f:
                        f.write("mine")
                before, path = seen(victim), f"{self.drive.path}/Crumpet Backup/{place}".rstrip("/")
                shutil.rmtree(path) if os.path.isdir(path) else os.path.exists(path) and os.unlink(path)
                to = f"{victim}/{place}".rstrip("/")
                os.symlink(to if os.path.exists(to) else victim, path) if kind == "link" else os.mkfifo(path)
                began = time.monotonic()
                # In a program of its own, so that one that waits can be ended.
                for asked in (["now"], ["unlock", STICK], ["fetch", STICK, backup], ["set-up", STICK, "--open"]):
                    process = os.fork()
                    if not process:
                        with contextlib.suppress(BaseException):
                            sys.stdin = open(os.devnull)
                            tv.answer_to(asked)
                        os._exit(0)
                    while os.waitpid(process, os.WNOHANG) == (0, 0):
                        if time.monotonic() - began > 40:
                            os.kill(process, 9)
                            self.fail(f"{asked} waits at the {kind} {place}")
                        time.sleep(0.01)
                self.assertEqual(seen(victim), before, (place, kind))
                shutil.rmtree(self.drive.path)

    def test_a_way_round_what_belongs_to_the_device(self):
        """First a link to the settings comes back as a file of the person's, then a folder of that name."""
        tv = self.tv
        for number, to in enumerate((".config", ".", "..", ".local/share/../../.config")):
            os.makedirs(f"{tv.HOME}/.config", exist_ok=True)
            os.makedirs(f"{tv.HOME}/box/files", exist_ok=True)
            os.symlink(to, f"{tv.HOME}/box/files/way{number}")
            tv.put_back(f"{tv.HOME}/box")
            self.file(tv, f"box/files/way{number}/kscreenlockerrc", "no lock")
            self.assertEqual(tv.put_back(f"{tv.HOME}/box")["put"], 1)
            self.assertEqual([p for p in (f"{tv.HOME}/.config/kscreenlockerrc", f"{tv.HOME}/kscreenlockerrc", f"{self.place}/kscreenlockerrc") if os.path.exists(p)], [], to)
        # One to another disk or folder of theirs is used, as before.
        os.makedirs(f"{tv.HOME}/Films")
        os.symlink("Films", f"{tv.HOME}/Videos")
        self.file(tv, "box/files/Videos/film", "f")
        tv.put_back(f"{tv.HOME}/box")
        self.assertEqual(self.text(tv, "Films/film"), "f")

    def test_odd_things_in_a_backup(self):
        """Folders as deep as they can be, and times that no calendar has."""
        tv = self.tv
        at = os.open(tv.HOME, os.O_RDONLY)
        for part in ["box", "files", "Deep"] + ["d"] * 1500:
            os.mkdir(part, dir_fd=at)
            new = os.open(part, os.O_RDONLY, dir_fd=at)
            os.close(at)
            at = new
        os.close(at)
        self.file(tv, "box/files/Later/a", "x")
        done = subprocess.run([f"{others.HERE}/../engine", "put-back", "--folder", f"{tv.HOME}/box"], capture_output=True, text=True, env={**os.environ, "HOME": tv.HOME})
        self.assertEqual(json.loads(done.stdout).get("failed"), 0, done.stderr[-500:])
        self.assertEqual(self.text(tv, "Later/a"), "x")
        for when in (-62_135_596_800, 253_402_300_799, float("inf"), float("nan"), 1e300, "x", None):
            self.file(tv, "box/files/a", str(when))
            with unittest.mock.patch.object(tv, "offered", lambda _: {"name": None, "networks": [], "apps": []}):
                self.assertEqual(tv.put(f"{tv.HOME}/box", {"phase": "put", "time": when})["failed"], 0)
        os.makedirs(f"{self.drive.path}/Crumpet Backup")
        with open(f"{self.drive.path}/Crumpet Backup/about.json", "w") as f:
            f.write('{"devices": {"a": {"name": "a", "last": NaN}, "b": {"name": "b", "last": Infinity}, "c": {"name": "c", "last": 5}}}')
        self.assertEqual(tv.peek(STICK)["devices"], [{"name": "c", "last": 5}])

    def test_many_networks(self):
        tv, asked = self.tv, []
        listed = {"networks": [{"name": f"n{i}", "kind": ""} for i in range(150_000)]}
        self.file(tv, "box/files/a", "x")
        self.file(tv, "box/about.json", json.dumps(listed))
        tv.join, tv.networks = tv.own_join, lambda: []
        tv.quiet_run = lambda *what: asked.append(what)
        self.assertEqual(tv.put_back(f"{tv.HOME}/box")["not_joined"], ["n0", "n1", "n2", "n3", "n4"])
        self.assertEqual(len(asked), 200)
        # And if each takes its time.
        asked.clear()
        clock = [0.0]

        def slow(*what):
            clock[0] += 50
            asked.append(what)
            return ""
        tv.quiet_run = slow
        with unittest.mock.patch.object(tv.time, "monotonic", lambda: clock[0]):
            self.assertEqual(len(tv.join([{"name": f"n{i}", "kind": "", "hidden": False} for i in range(9)])), 6)
        self.assertEqual(len(asked), 3)


if __name__ == "__main__":
    others.side_by_side(RulesTest, __file__)
