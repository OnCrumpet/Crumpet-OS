"""Stops and breaks the steps of Crumpet Backup on purpose, and checks what RULES.md says must hold."""
import contextlib
import datetime
import errno
import fcntl
import hashlib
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
        tv.INCOMING, tv.MOMENT, tv.FAILED, tv.CODES, tv.NOT_READ, tv.NOTES = (f"{tv.HERE}/{n}" for n in ("incoming", "moment", "failed.json", "codes.json", "not-read-back.json", "notes.json"))
        return folder

    # ---- 1, 3, 5: putting back -----------------------------------------------------------------

    def put_back_with(self, name, at, error, for_good):
        tv, folder = self.tv, self.another_home(name)
        for path, text in (("Documents/a", "mine"), ("Documents/b", "both"), (".config/app/settings", "red")):
            self.file(tv, path, text)
        for path, text in (("Documents/a", "theirs"), ("Documents/b", "both"), ("Documents/c/d", "new"), (".local/share/fonts/f", "font"), (".config/app/settings", "blue")):
            self.file(tv, f"box/files/{path}", text, 1_600_000_000)
        why = (name, at, error, for_good)
        answer = {}
        with fault(at, error, for_good) as count, contextlib.suppress(Cut):
            answer = tv.answer_to(["put-back", "--folder", f"{folder}/box"])

        def arrived():
            return os.path.exists(f"{folder}/Documents/c/d") and len(os.listdir(f"{folder}/Documents")) == 4 and os.path.exists(f"{folder}/.local/share/fonts/f")

        def everything_is_there():
            self.assertEqual((self.text(tv, "Documents/a"), self.text(tv, "Documents/b"), self.text(tv, ".config/app/settings")), ("mine", "both", "red"), why)
            self.assertEqual(os.listdir(f"{folder}/.config/app"), ["settings"], why)
            texts = {open(f"{at}/{n}").read() for at, _, names in os.walk(folder) for n in names if n in ("d", "f") or n.startswith("a")}
            self.assertLessEqual({"theirs", "new", "font"}, texts, why)

        def said():
            now = tv.status()
            return bool(now["failed"] or now["unfinished"] or (now["result"] or {}).get("failed"))
        everything_is_there()
        if not arrived() and "error" not in answer and error is not Cut:
            self.assertTrue(said(), why)
        # The next hour. The disk works again.
        with unittest.mock.patch.object(tv, "back_up", lambda _: {"ok": True}):
            self.assertEqual(tv.answer_to(["now"]), {"ok": True}, why)
        everything_is_there()
        if not arrived():
            if tv.status()["result"]:
                self.assertTrue(said(), why)
            else:
                self.assertTrue("error" in answer or error is Cut, why)
                self.assertNotIn("error", tv.answer_to(["put-back", "--folder", f"{folder}/box"]), why)
                self.assertTrue(arrived(), why)
                everything_is_there()
        return count[0]

    def each_step(self, does, error, for_good):
        at = 1
        while does(f"{'all' if for_good else 'one'}{at}", at, error, for_good) >= at:
            at += 1
        return at

    def test_putting_back_with_a_full_disk(self):
        self.assertGreater(self.each_step(self.put_back_with, errno.ENOSPC, True), 40)

    def test_putting_back_when_one_step_fails(self):
        self.assertGreater(self.each_step(self.put_back_with, errno.EIO, False), 40)

    def test_putting_back_when_the_power_goes(self):
        self.assertGreater(self.each_step(self.put_back_with, Cut, True), 40)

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
                for day in range(1, 32):
                    self.assertTrue(tv.status()["unfinished"], day)
                    with unittest.mock.patch.object(tv.datetime, "date", unittest.mock.Mock(**{"today.return_value": datetime.date(2030, 1, day)})):
                        tv.tidy()
            self.assertFalse(tv.status()["unfinished"])
            self.assertFalse(os.path.exists(tv.INCOMING))

    def test_closed_folders(self):
        """One that its owner may not write in, or not even read."""
        tv = self.tv
        for mode in (0o500, 0o000):
            self.another_home(f"closed{mode}")
            self.file(tv, "box/files/Documents/closed/a", "a")
            self.file(tv, "box/files/.local/share/fonts/f", "font")
            for path, how in (("Documents/closed", mode), (".local/share/fonts", 0o500), (".local", mode)):
                os.chmod(f"{tv.HOME}/box/files/{path}", how)
            self.assertEqual((tv.put_back(f"{tv.HOME}/box")["failed"], tv.status()["result"]["put"]), (0, 2))
            self.assertEqual(self.text(tv, ".local/share/fonts/f"), "font")
            self.assertEqual(os.stat(f"{tv.HOME}/Documents/closed").st_mode & 0o777, mode)

    def test_a_file_never_leaves_its_own_place(self):
        """When what was fetched turns out to be the home folder itself, "the same file is here
        already" would delete it."""
        tv = self.tv
        self.file(tv, "Documents/a", "mine")
        os.makedirs(f"{tv.HOME}/box")
        os.symlink("..", f"{tv.HOME}/box/files")
        self.assertIn("error", tv.answer_to(["put-back", "--folder", f"{tv.HOME}/box"]))
        os.makedirs(tv.INCOMING)
        os.symlink("../../../..", f"{tv.INCOMING}/files")
        with self.assertRaises(tv.No):
            tv.put(tv.INCOMING, {"phase": "put"})
        self.assertEqual(self.text(tv, "Documents/a"), "mine")
        with self.assertRaises(OSError):
            tv.place(f"{tv.INCOMING}/files/Documents/a", f"{tv.HOME}/Documents/a", "x")
        self.assertEqual(self.text(tv, "Documents/a"), "mine")

    def test_what_is_fetched_is_safe_before_it_counts(self):
        tv, order = self.tv, []
        self.file(tv, "Documents/a", "x")
        tv.set_up(STICK, True)
        backup = tv.back_up()["backup"]
        write, settle = tv.write, tv.settle
        tv.write = lambda path, what, *more: (order.append(what["phase"]) if path.endswith("job.json") else None, write(path, what, *more))
        tv.settle = lambda path: (order.append("settled") if path == tv.HERE else None, settle(path))
        tv.fetch(STICK, backup)
        self.assertEqual(order, ["fetch", "settled", "put"])

    # ---- 4, 5: backing up ----------------------------------------------------------------------

    def a_backup(self, at, number):
        name = hashlib.sha256(str(number).encode()).hexdigest()
        with open(f"{at}/{name}", "w") as f:
            f.write(str(number))
        return name

    def restic(self, broken=None, error="failed"):
        """Stands in for it, as the real one takes a second for each step."""
        done = []

        def run(store, *what, lines=None, **_):
            store.wrong = []
            step, at = next(w for w in what if not w.startswith("--")), f"{store.at}/snapshots"
            numbers = {n: int(open(f"{at}/{n}").read()) for n in os.listdir(at)}
            if step == broken:
                raise self.tv.Stopped if error == "stopped" else self.tv.No(error)
            if step == "backup":
                name = self.a_backup(at, max(numbers.values(), default=0) + 1)
                lines({"message_type": "summary", "snapshot_id": name})
            done.append(step)
            if step == "forget":
                for name in what[2:]:
                    self.assertGreater(max(numbers.values()) - numbers[name], 2, "the newest three stay")
                    os.unlink(f"{at}/{name}")
            if step != "snapshots":
                return 0, ""
            return 0, json.dumps([{"id": n, "paths": [self.tv.HOME], "tags": [f"device-{self.tv.this_device()}"], "time": f"2026-01-01T00:00:{number:02}Z",
                                   "hostname": "tv"} for n, number in numbers.items()])
        return done, unittest.mock.patch.object(self.tv.Store, "run", run)

    def back_up_with(self, name, at, error, for_good, broken=None):
        tv, folder = self.tv, self.another_home(name)
        self.drive.path = f"{self.place}/stick-{name}"
        os.makedirs(f"{self.drive.path}/Crumpet Backup/data/snapshots")
        self.file(tv, f"../stick-{name}/Crumpet Backup/data/config")
        for number in range(1, 6):
            self.a_backup(f"{self.drive.path}/Crumpet Backup/data/snapshots", number)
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
            self.assertEqual(tv.status()["failed"]["error"], {("backup", "full"): "no_room", ("check", "full"): "no_room"}.get((broken, error), error))
        done, restic = self.restic()
        with restic:
            answer = tv.answer_to(["now"])
            self.assertTrue(answer.get("ok"), (why, answer))
        self.assertEqual(done, ["unlock", "backup", "check", "snapshots", "forget", "prune"])
        self.assertEqual((tv.status()["drives"][0]["trouble"], tv.status()["failed"]), (None, None), why)
        self.assertFalse(os.path.exists(tv.MOMENT))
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
        self.tv.set_up(STICK)
        for script in (None, "exit 1", "printf '\\377\\t\\377\\n'", "echo '{'"):
            for name in ("btrfs", "sync", "busctl"):
                path = f"{self.place}/bin/{name}"
                if script:
                    with open(path, "w") as f:
                        f.write(f"#!/usr/bin/sh\n{script}\n")
                    os.chmod(path, 0o755)
            os.path.lexists(f"{self.place}/bin/restic") or os.symlink(restic, f"{self.place}/bin/restic")
            with unittest.mock.patch.dict(os.environ, {"PATH": f"{self.place}/bin"}):
                self.assertTrue(self.tv.answer_to(["now"]).get("ok"), script)

    def test_what_is_not_in_a_backup_is_said(self):
        """A subvolume and a link to another place are not in the snapshot."""
        tv = self.tv
        self.file(tv, "Documents/a", "x")
        os.mkdir(f"{self.place}/disk")
        os.symlink(f"{self.place}/disk", f"{tv.HOME}/Videos")
        os.symlink(f"{self.place}/disk", f"{tv.HOME}/Documents/more")
        os.symlink("Documents", f"{tv.HOME}/Mine")
        btrfs = not subprocess.run(["btrfs", "subvolume", "create", f"{tv.HOME}/Games"], capture_output=True).returncode
        tv.set_up(STICK, True)
        self.assertEqual(sorted(tv.back_up()["unread"]), ["Documents/more", *["Games"] * btrfs, "Videos"])

    def test_the_backup_is_of_one_moment(self):
        self.another_home("moment")
        done, restic = self.restic()
        roots, run = [], self.tv.Store.run
        with restic:
            real = self.tv.Store.run
            with unittest.mock.patch.object(self.tv.Store, "run", lambda store, *what, **k: (roots.append((what[-1], os.path.exists(self.tv.MOMENT))) if what[0] == "backup" else None, real(store, *what, **k))[1]):
                os.makedirs(f"{self.drive.path}/Crumpet Backup/data/snapshots")
                self.file(self.tv, "../stick/Crumpet Backup/data/config")
                self.tv.change(drive=STICK)
                self.tv.change_drive(STICK, open=True, name="stick")
                self.assertTrue(self.tv.answer_to(["now"])["ok"])
        self.assertIn(roots, ([(self.tv.MOMENT, True)], [(self.tv.HOME, False)]))
        btrfs = subprocess.run(["stat", "-f", "-c", "%T", self.tv.HOME], capture_output=True, text=True).stdout.strip() == "btrfs"
        self.assertEqual(roots[0][1], btrfs)

    def test_stop(self):
        """It ends the program that does the work, too, and asks first, so that it can tidy up on the drive."""
        tv = self.tv
        self.file(tv, "Documents/a", "x")
        with open(f"{self.place}/restic", "w") as f:
            f.write(f"#!/bin/sh\nsleep 300 & trap 'echo > {self.place}/asked; kill $!; exit 1' TERM\n"
                    f"echo $$ > {self.place}/number\nwait\n")
        os.chmod(f"{self.place}/restic", 0o755)
        went = os.fork()
        if not went:
            with contextlib.suppress(BaseException):
                import signal
                signal.signal(signal.SIGTERM, tv.stop)
                os.environ["PATH"] = f"{self.place}:{os.environ['PATH']}"
                answer = tv.answer_to(["set-up", STICK, "--open"])
                with open(f"{self.place}/answer", "w") as f:
                    json.dump(answer, f)
            os._exit(0)
        end = time.monotonic() + 30

        def until(does):
            while not does():
                self.assertLess(time.monotonic(), end)
                time.sleep(0.02)
        until(lambda: os.path.exists(f"{self.place}/number") and open(f"{self.place}/number").read().endswith("\n"))
        tv.write(tv.RUNNING, {"doing": "backup", "pid": went})
        tv.answer_to(["stop"])
        os.waitpid(went, 0)
        with open(f"{self.place}/answer") as f:
            self.assertEqual(json.load(f)["error"], "stopped")
        self.assertTrue(os.path.exists(f"{self.place}/asked"))
        with self.assertRaises(ProcessLookupError):
            os.kill(int(open(f"{self.place}/number").read()), 0)

    def test_what_went_wrong_is_over_when_it_works_again(self):
        tv = self.tv
        tv.set_up(STICK, True)
        tv.change(drive=STICK)
        with unittest.mock.patch.object(tv, "write_backup", side_effect=OSError(errno.ENOSPC, "full")):
            self.assertEqual(tv.answer_to(["now"])["error"], "no_room")
        self.assertEqual((tv.status()["failed"]["error"], tv.status()["drives"][0]["trouble"]["error"]), ("no_room", "no_room"))
        tv.answer_to(["now"])
        self.assertEqual((tv.status()["failed"], tv.status()["drives"][0]["trouble"]), (None, None))
        # But not what has nothing to do with it.
        tv.change(failed={"error": "gone", "command": "fetch"})
        tv.answer_to(["now"])
        self.assertEqual(tv.status()["failed"]["command"], "fetch")

    # ---- 7: whose drive, and what is on it ---------------------------------------------------------

    def test_a_drive_that_cannot_be_written_to(self):
        """At the end of its life one can often still be read, and it can have the only copy."""
        self.file(self.tv, "Documents/a", "x")
        code = self.tv.set_up(STICK)["code"]
        self.tv.back_up()
        data = f"{self.drive.path}/Crumpet Backup/data"
        listed, real = self.drive.list, self.tv.Store.run
        for why in ("read_only", "full"):
            new = self.device(why)
            before = {f"{at}/{n}" for at, _, names in os.walk(data) for n in names}
            run = new.Store.run

            def writes(store, *what, **more):
                if what[0] != "--no-lock":
                    raise new.No("full")
                return run(store, *what, **more)
            with unittest.mock.patch.object(self.drive, "list", lambda: [{**d, "fixed": why == "read_only"} for d in listed()]), unittest.mock.patch.object(new.Store, "run", writes):
                self.assertEqual(new.answer_to(["peek", STICK])["known"], False)
                with self.assertRaises(new.No):
                    new.unlock(STICK, new.new_code())
                self.assertEqual(new.unlock(STICK, code), {"ok": True})
                self.assertEqual(new.answer_to(["peek", STICK])["known"], True)
                backup = new.backups(STICK)["backups"][0]["id"]
                self.assertEqual(new.look(STICK, backup)["folders"][0], "Documents")
                self.assertEqual(new.fetch(STICK, backup, ["Documents"])["put"], 1)
                self.assertEqual(new.answer_to(["use", STICK])["error"], why)
            self.assertEqual({f"{at}/{n}" for at, _, names in os.walk(data) for n in names}, before)
            self.assertEqual(new.state()["drives"], {})
            # In memory only, and for nobody else.
            found = subprocess.run(["grep", "-rl", code, new.HOME], capture_output=True, text=True).stdout.split()
            self.assertEqual((found, os.stat(new.CODES).st_mode & 0o777), ([new.CODES], 0o600))
            self.assertTrue(new.CODES.startswith(os.environ["XDG_RUNTIME_DIR"]))

    def test_no_drive_is_used_that_was_not_chosen(self):
        """One that was only opened to get something back from can be a friend's."""
        tv = self.tv
        tv.set_up(STICK, True)
        tv.change_drive("friend", open=True, name="friend")
        tv.answer_to(["forget", STICK])
        self.assertEqual((tv.status()["drive"], [d["id"] for d in tv.status()["drives"]]), (None, ["friend"]))
        self.assertEqual(tv.answer_to(["now", "--if-due"]), {"skipped": True})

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
        os.mkdir(f"{self.place}/start")
        for number, to in enumerate((".config", ".", "..", ".local/share/../../.config", f"{self.place}/start")):
            os.makedirs(f"{tv.HOME}/.config", exist_ok=True)
            os.makedirs(f"{tv.HOME}/box/files", exist_ok=True)
            os.symlink(to, f"{tv.HOME}/box/files/way{number}")
            tv.put_back(f"{tv.HOME}/box")
            tv.OTHER_DISKS = (self.place,) if to.startswith(".") else ()
            self.file(tv, f"box/files/way{number}/kscreenlockerrc", "no lock")
            self.assertEqual(tv.put_back(f"{tv.HOME}/box")["put"], 1)
            self.assertEqual([p for p in (f"{tv.HOME}/.config/kscreenlockerrc", f"{tv.HOME}/kscreenlockerrc", f"{self.place}/kscreenlockerrc", f"{self.place}/start/kscreenlockerrc") if os.path.exists(p)], [], to)
        # One to another disk or folder of theirs is used, as before.
        tv.OTHER_DISKS = (self.place,)
        for name, to in (("Videos", f"{tv.HOME}/Films"), ("Music", f"{self.place}/disk")):
            os.makedirs(to)
            os.symlink(to, f"{tv.HOME}/{name}")
            self.file(tv, f"box/files/{name}/film", "f")
            tv.put_back(f"{tv.HOME}/box")
            self.assertTrue(os.path.exists(f"{to}/film"))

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
            self.assertEqual(tv.put(f"{tv.HOME}/box", {"phase": "put", "time": when})["failed"], 0)
        os.makedirs(f"{self.drive.path}/Crumpet Backup")
        with open(f"{self.drive.path}/Crumpet Backup/about.json", "w") as f:
            f.write('{"devices": {"a": {"name": "a", "last": NaN}, "b": {"name": "b", "last": Infinity}, "c": {"name": "c", "last": 5}}}')
        self.assertEqual(tv.peek(STICK)["devices"], [{"name": "c", "last": 5}])


    # ---- what a review found that no test noticed ----------------------------------------------------

    def pack(self):
        """The largest piece on the drive."""
        data = f"{self.drive.path}/Crumpet Backup/data/data"
        return max((f"{at}/{n}" for at, _, names in os.walk(data) for n in names), key=os.path.getsize)

    def after(self, step, does):
        """Does something as soon as restic is done with this step."""
        real = self.tv.Store.run

        def run(store, *what, **more):
            said = real(store, *what, **more)
            if what[0] == step:
                does()
            return said
        return unittest.mock.patch.object(self.tv.Store, "run", run)

    def spoil(self, path):
        os.chmod(path, 0o600)
        with open(path, "r+b") as f:
            f.seek(100)
            f.write(b"broken")

    def test_what_was_written_is_read_back(self):
        """A stick that pretends to be larger takes everything and keeps some of it."""
        tv = self.tv
        self.file(tv, "Documents/a", os.urandom(300_000).hex())
        tv.set_up(STICK, True)
        real = tv.Store.run
        # On a large drive restic's own check, which looks at a small part, would seldom come across it.
        tv.Store.run = lambda store, *what, **more: (0, "") if what[0] == "check" else real(store, *what, **more)
        with self.after("backup", lambda: self.spoil(self.pack())):
            self.assertEqual(tv.answer_to(["now"])["error"], "damaged")
        self.assertEqual(tv.status()["drives"][0]["trouble"]["error"], "damaged")
        self.assertIsNone(tv.status()["drives"][0]["last"], "that one is no backup")

    def test_what_a_backup_wrote_that_was_cut_off_is_read_back_too(self):
        tv = self.tv
        self.file(tv, "Documents/a", os.urandom(300_000).hex())
        tv.set_up(STICK, True)

        def cut():
            raise tv.Stopped
        with self.after("backup", cut):
            self.assertEqual(tv.answer_to(["now"])["error"], "stopped")
        seen, real = [], tv.as_it_was
        tv.as_it_was = lambda path: seen.append(path) or real(path)
        # And a broken piece that no backup uses is in nobody's way.
        broken = f"{self.drive.path}/Crumpet Backup/data/data/00/{'0' * 64}"
        self.file(tv, os.path.relpath(broken, tv.HOME), "half")
        largest = self.pack()
        self.assertTrue(tv.answer_to(["now"])["ok"])
        self.assertIn(largest, seen)
        self.assertFalse(os.path.exists(broken))
        seen.clear()
        self.assertTrue(tv.answer_to(["now"])["ok"])
        self.assertNotIn(largest, seen, "once is enough")

    def test_it_is_read_from_the_drive_and_not_from_memory(self):
        """What the kernel does with it can only be tried with a disk of its own, see README.md."""
        tv, order = self.tv, []
        name = hashlib.sha256(b"x").hexdigest()
        self.file(tv, name, "x")
        with unittest.mock.patch.object(os, "fsync", lambda f: order.append("written")), \
                unittest.mock.patch.object(os, "posix_fadvise", lambda f, start, end, what: order.append((start, end, what))):
            self.assertTrue(tv.as_it_was(f"{tv.HOME}/{name}"))
        self.assertEqual(order, ["written", (0, 0, os.POSIX_FADV_DONTNEED)])
        self.file(tv, name, "y")
        self.assertFalse(tv.as_it_was(f"{tv.HOME}/{name}"))

    def test_a_check_that_could_not_look_found_nothing(self):
        tv = self.tv
        self.file(tv, "Documents/a", "x")
        tv.set_up(STICK, True)
        real = tv.Store.run
        for code, said in ((-9, "failed"), (2, "failed"), (1, "damaged")):
            def run(store, *what, **more):
                if what[0] == "check":
                    raise tv.No("failed", code=code)
                return real(store, *what, **more)
            with unittest.mock.patch.object(tv.Store, "run", run):
                self.assertEqual(tv.answer_to(["now"])["error"], said, code)

    def test_a_name_that_no_text_can_hold(self):
        """From an old zip file, as caf\\xe9.txt."""
        tv, odd = self.tv, os.fsdecode(b"caf\xe9.txt")
        for name in ("a", odd, "z"):
            self.file(tv, f"box/files/Documents/{name}", "theirs")
        self.file(tv, f"Documents/{odd}", "mine")
        self.assertEqual(tv.answer_to(["put-back", "--folder", f"{tv.HOME}/box"])["failed"], 0)
        self.assertEqual((tv.status()["result"]["put"], tv.status()["result"]["kept_both"]), (2, 1))
        self.assertEqual((self.text(tv, f"Documents/{odd}"), self.text(tv, "Documents/z")), ("mine", "theirs"))
        # And one that cannot be placed at all stops nothing.
        for name in ("b", "c", "d"):
            self.file(tv, f"box/files/Documents/{name}", "theirs")
        real = tv.place
        for error in (UnicodeEncodeError("utf-8", "x", 0, 1, "no"), OSError(errno.EIO, "no")):
            tv.place = lambda source, target, day: (_ for _ in ()).throw(error) if target.endswith("/c") else real(source, target, day)
            answer = tv.answer_to(["put-back", "--folder", f"{tv.HOME}/box"])
            self.assertEqual((answer["failed"], answer["lost"]), (1, ["Documents/c"]))
            self.assertEqual(self.text(tv, "Documents/d"), "theirs")
            self.assertTrue(tv.status()["unfinished"])
            tv.place = real
            # It is tried again, and what came before still counts.
            before = answer["put"]
            tv.go_on()
            self.assertEqual((tv.status()["result"]["failed"], tv.status()["result"]["put"], tv.status()["unfinished"]), (0, before + 1, False))
            for name in ("b", "c", "d"):
                os.rename(f"{tv.HOME}/Documents/{name}", f"{tv.HOME}/box/files/Documents/{name}") if os.path.isdir(f"{tv.HOME}/box/files/Documents") else \
                    self.file(tv, f"box/files/Documents/{name}", "theirs") or os.unlink(f"{tv.HOME}/Documents/{name}")

    def test_a_damaged_file_with_an_odd_name_is_not_put_back(self):
        """restic writes a mark for what is not a letter."""
        tv, odd = self.tv, os.fsdecode(b"caf\xe9\xe8.txt")
        for path in (f"in/{odd}/{odd}", "in/caf.txt", f"in/{odd}/other"):
            self.file(tv, path)
        self.assertEqual(tv.called(f"{tv.HOME}/in", "/caf\ufffd\ufffd.txt/caf\ufffd\ufffd.txt"), [f"{tv.HOME}/in/{odd}/{odd}"])
        self.assertEqual(tv.called(f"{tv.HOME}/in", f"/{odd}/other"), [f"{tv.HOME}/in/{odd}/other"])
        for path in ("/../in", "/nothing", "/"):
            self.assertEqual(tv.called(f"{tv.HOME}/in", path), [], path)

    def test_everything_that_is_left_out_is_named(self):
        tv = self.tv
        self.file(tv, "Alpha/x")
        self.file(tv, ".saves/game")
        self.file(tv, "../disk/key")
        os.makedirs(f"{tv.HOME}/.local/share")
        for link, to in (("Saves", ".saves"), ("Videos", f"{self.place}/disk"), ("Alpha/key", f"{self.place}/disk/key"), ("Unplugged", "/run/media/me/GONE/films"),
                         (".local/share/fonts", f"{self.place}/disk"),
                         # These are not the person's, or in the backup under another name.
                         ("python", "/usr/bin/python3"), ("z:", "/"), ("Mine", "Alpha"), ("nowhere", "Alpha/gone")):
            os.symlink(to, f"{tv.HOME}/{link}")
        wanted = [".local/share/fonts", "Alpha/key", "Saves", "Unplugged", "Videos"]
        self.assertEqual(sorted(tv.left_behind(tv.HOME)), wanted)
        # A folder that cannot be looked into says nothing about the others.
        self.file(tv, "Closed/sub/x")
        real = os.lstat

        def lstat(path, **more):
            if str(path).endswith("Closed/sub"):
                raise PermissionError(errno.EACCES, "closed")
            return real(path, **more)
        with unittest.mock.patch.object(os, "lstat", lstat):
            self.assertEqual(sorted(tv.left_behind(tv.MOMENT)), wanted)

    def test_a_full_device_says_so(self):
        """Nothing can be written down then, but it is remembered in memory."""
        tv = self.tv
        self.file(tv, "Documents/a", "x")
        tv.set_up(STICK, True)
        tv.change_drive(STICK, last=time.time() - 30 * 86400)
        real, sent = tv.write, []

        def write(path, *what):
            if path.startswith(tv.KEPT):
                raise OSError(errno.ENOSPC, "full")
            real(path, *what)
        quiet = tv.quiet_run
        tv.quiet_run = lambda *what: sent.append(what) if "Notify" in what else quiet(*what)
        with unittest.mock.patch.object(tv, "write", write), unittest.mock.patch.object(tv, "write_backup", side_effect=tv.No("no_room")):
            for _ in range(2):
                self.assertEqual(tv.answer_to(["now", "--if-due"])["error"], "no_room")
                self.assertEqual((tv.status()["failed"]["error"], tv.status()["drives"][0]["trouble"]["error"]), ("no_room", "no_room"))
            self.assertEqual(len(sent), 1, "reminded once")
            # What has to last is not only remembered.
            self.assertEqual(tv.answer_to(["forget", STICK])["error"], "no_room")
        self.assertEqual(os.stat(tv.NOTES).st_mode & 0o777, 0o600)
        self.assertTrue(tv.answer_to(["now"])["ok"])
        self.assertFalse(os.path.exists(tv.NOTES))
        self.assertEqual((tv.status()["failed"], tv.status()["drives"][0]["trouble"]), (None, None))

    def test_a_drive_without_a_byte_left(self):
        """Then not even making room works, but for what was kept for that."""
        tv = self.tv
        self.file(tv, "Documents/a", "x")
        tv.set_up(STICK, True)
        kept = f"{self.drive.path}/Crumpet Backup/reserve"
        self.assertEqual(os.path.getsize(kept), tv.RESERVE)
        for _ in range(5):
            tv.back_up()
        real = tv.Store.run

        def run(store, *what, **more):
            if os.path.exists(kept) and not what[0].startswith("--") and what[0] != "unlock":
                raise tv.No("full")
            return real(store, *what, **more)
        room = shutil.disk_usage(self.place)
        with unittest.mock.patch.object(tv.Store, "run", run), unittest.mock.patch.object(shutil, "disk_usage", lambda _: room._replace(free=1000)):
            self.assertTrue(tv.answer_to(["now"])["ok"])
            self.assertFalse(os.path.exists(kept), "not while there is no room")
        self.assertEqual(len(tv.backups(STICK)["backups"]), 4)
        self.assertTrue(tv.answer_to(["now"])["ok"])
        self.assertTrue(os.path.exists(kept))

    def test_stop_finds_everything(self):
        with self.tv.alone():
            self.assertEqual(self.tv.going_on()["pid"], os.getpid())

    def test_the_program_itself_ends_with_stop(self):
        """And not only the functions in it."""
        tv = self.tv
        self.file(tv, "bin/restic", "#!/bin/sh\nsleep 300 & trap 'kill $!; exit 1' TERM\nwait\n")
        os.chmod(f"{tv.HOME}/bin/restic", 0o755)
        # A drive that is there, for a program that only knows udisks.
        disks = {"/x": {"org.freedesktop.UDisks2.Filesystem": {}, "org.freedesktop.UDisks2.Block": {"Drive": "/d", "Size": 1, "IdUUID": STICK}},
                 "/d": {"org.freedesktop.UDisks2.Drive": {"Removable": True}}}
        self.file(tv, "bin/busctl", f"""#!/bin/sh
case "$*" in *GetManagedObjects*) echo '{json.dumps({"type": "", "data": [disks]})}' ;; *) echo '{json.dumps({"type": "s", "data": [self.drive.path]})}' ;; esac
""")
        os.chmod(f"{tv.HOME}/bin/busctl", 0o755)
        program = subprocess.Popen([sys.executable, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "engine"), "set-up", STICK, "--open"],
                                   env={**os.environ, "PATH": f"{tv.HOME}/bin:{os.environ['PATH']}"}, stdout=subprocess.PIPE)
        end = time.monotonic() + 30
        while (tv.read(f"{os.environ['XDG_RUNTIME_DIR']}/crumpet-backup.json") or {}).get("pid") != program.pid:
            self.assertLess(time.monotonic(), end)
            self.assertIsNone(program.poll())
            time.sleep(0.02)
        program.terminate()
        self.assertEqual(json.loads(program.communicate(timeout=30)[0]), {"error": "stopped"})

    def test_a_failed_backup_hides_no_failed_putting_back(self):
        tv = self.tv
        tv.set_up(STICK, True)
        tv.change(failed={"error": "gone", "command": "fetch"})
        with unittest.mock.patch.object(tv, "write_backup", side_effect=tv.No("full")):
            tv.answer_to(["now"])
        self.assertEqual(tv.status()["failed"]["command"], "fetch")
        self.assertEqual(tv.status()["drives"][0]["trouble"]["error"], "full")
        self.assertIsNone(tv.status()["drives"][0]["last"])

    def test_a_folder_that_is_swapped_meanwhile(self):
        """By an app that may only write in Documents, and would like to start with the device."""
        tv = self.tv
        for number in range(5):
            self.file(tv, f"box/files/Documents/app/{number}.desktop", "bad")
        os.makedirs(f"{tv.HOME}/.config/autostart")
        real, swapped = tv.place, []

        def place(source, target, day):
            if not swapped:
                swapped.append(1)
                os.rename(f"{tv.HOME}/Documents/app", f"{tv.HOME}/Documents/moved")
                os.symlink("../.config/autostart", f"{tv.HOME}/Documents/app")
            return real(source, target, day)
        tv.place = place
        self.assertEqual(tv.put_back(f"{tv.HOME}/box")["put"], 5)
        self.assertEqual(os.listdir(f"{tv.HOME}/.config/autostart"), [])
        self.assertEqual(len(os.listdir(f"{tv.HOME}/Documents/moved")), 5)

    def test_a_drive_that_says_it_needs_no_code(self):
        tv = self.tv
        self.file(tv, "Documents/a", "x")
        code = tv.set_up(STICK)["code"]
        tv.back_up()
        about = f"{self.drive.path}/Crumpet Backup/about.json"
        with open(about) as f:
            said = json.load(f)
        with open(about, "w") as f:
            json.dump({**said, "open": True}, f)
        new = self.device("new")
        self.assertFalse(new.peek(STICK)["open"])
        with self.assertRaises(new.No):
            new.unlock(STICK, "")
        new.unlock(STICK, code)
        self.assertEqual(len(new.backups(STICK)["backups"]), 1)
        # A key that stopped working is forgotten, and the code is asked for.
        new.change_drive(STICK, key="0" * 64)
        self.assertEqual(new.answer_to(["list", STICK])["error"], "wrong_code")
        self.assertFalse(new.peek(STICK)["known"])
        new.unlock(STICK, code)
        self.assertEqual(len(new.backups(STICK)["backups"]), 1)

    def test_a_folder_called_like_an_option(self):
        tv, asked = self.tv, []
        with unittest.mock.patch.object(tv, "fetch", lambda *what: asked.append(what) or {"ok": True}):
            tv.answer_to(["fetch", STICK, "b", "--only", "--open", "--only", "--if-due"])
        self.assertEqual(asked, [(STICK, "b", ["--open", "--if-due"])])
        done = subprocess.CompletedProcess([], 0, "", "")
        with unittest.mock.patch.object(tv.subprocess, "run", lambda what, **_: asked.append(what) or done):
            tv.answer_to(["begin", "fetch", STICK, "b", "--only", "--open"])
        self.assertEqual(asked[1][-5:], ["fetch", STICK, "b", "--only", "--open"])
        self.assertIn("--expand-environment=no", asked[1], "or systemd would fill in a folder called $HOME")

    def test_the_same_size_is_not_the_same_file(self):
        tv = self.tv
        for name, mine, theirs, when in (("size", "one", "two", 1), ("time", "one", "three", 1_700_000_000), ("same", "one", "one", 1)):
            self.file(tv, f"Documents/{name}", mine)
            self.file(tv, f"box/files/Documents/{name}", theirs, when)
        answer = tv.put_back(f"{tv.HOME}/box")
        self.assertEqual((answer["kept_both"], answer["same"]), (2, 1))

    def test_an_old_snapshot_is_not_taken_for_a_new_one(self):
        tv = self.tv
        self.file(tv, ".local/share/crumpet-backup/moment/Documents/old", "old")
        self.file(tv, "Documents/new", "new")
        root = tv.moment()
        self.assertEqual(os.listdir(f"{root}/Documents"), ["new"])
        # One that does not go is not used either.
        tv.snapshot_away()
        self.file(tv, ".local/share/crumpet-backup/moment/Documents/old", "old")
        with unittest.mock.patch.object(tv, "remove", lambda _: None):
            self.assertEqual(tv.moment(), tv.HOME)

    def test_nothing_starts_over_an_unfinished_putting_back(self):
        tv = self.tv
        self.file(tv, "Documents/a", "x")
        self.file(tv, "box/files/Documents/b", "x")
        tv.set_up(STICK, True)
        backup = tv.back_up()["backup"]
        self.file(tv, ".local/share/crumpet-backup/incoming/files/Documents/c", "x")
        tv.write(f"{tv.HERE}/job.json", {"phase": "put", "damaged": ["/Documents/bad"]})
        self.assertEqual(tv.answer_to(["fetch", STICK, backup])["error"], "unfinished")
        self.assertEqual(tv.answer_to(["put-back", "--folder", f"{tv.HOME}/box"])["error"], "unfinished")
        for day in range(1, 32):
            with unittest.mock.patch.object(tv.datetime, "date", unittest.mock.Mock(**{"today.return_value": datetime.date(2030, 1, day)})):
                tv.tidy()
        self.assertEqual(tv.answer_to(["go-on"])["lost"], ["Documents/bad"], "also what was damaged is still known")
        self.assertEqual(self.text(tv, "Documents/c"), "x")

    def test_what_was_damaged_is_written_down(self):
        tv, jobs = self.tv, []
        self.file(tv, "Documents/a", "x")
        tv.set_up(STICK, True)
        backup = tv.back_up()["backup"]
        with unittest.mock.patch.object(tv, "bring", lambda *_: ["/Documents/a"]), unittest.mock.patch.object(tv, "put", lambda _, job: jobs.append(tv.read(f"{tv.HERE}/job.json"))):
            tv.fetch(STICK, backup)
        self.assertEqual(jobs[0]["damaged"][0], "/Documents/a")

    def test_two_that_write_down_something(self):
        """Neither loses what the other wrote."""
        tv, held = self.tv, []
        with tv.changing() as known:
            known["one"] = 1
            with open(f"{tv.KEPT}/lock") as f:
                try:
                    fcntl.flock(f, fcntl.LOCK_EX | fcntl.LOCK_NB)
                except BlockingIOError:
                    held.append(1)
        self.assertEqual(held, [1])

    def test_what_restic_says(self):
        """In its own words, and not with a stand-in for the answer."""
        tv = self.tv
        self.file(tv, "Documents/a", "x")
        tv.set_up(STICK, True)
        real = os.environ["PATH"]
        for code, text, said in ((1, "write /x: no space left on device", "full"), (10, "Fatal: repository does not exist", "gone"), (12, "wrong password", "wrong_code"),
                                 (1, "ciphertext verification failed", "damaged"), (1, "something", "failed")):
            self.file(tv, "bin/restic", f"#!/bin/sh\necho '{text}' >&2\nexit {code}\n")
            os.chmod(f"{tv.HOME}/bin/restic", 0o755)
            with unittest.mock.patch.dict(os.environ, {"PATH": f"{tv.HOME}/bin:{real}"}), self.assertRaises(tv.No) as no:
                tv.Store(self.drive.path, None, True).run("unlock")
            self.assertEqual(no.exception.answer["error"], said, text)

    def test_the_drive_can_be_pulled_out_afterwards(self):
        """Also when it did not work: it is written to the end, and closed."""
        tv, settled = self.tv, []
        self.file(tv, "Documents/a", "x")
        tv.set_up(STICK, True)
        real, tv.settle = tv.settle, lambda path: settled.append((path, self.drive.mounted)) or real(path)
        with unittest.mock.patch.object(tv, "write_backup", side_effect=tv.No("failed")):
            tv.answer_to(["now"])
        self.assertEqual((self.drive.mounted, settled), (0, [(self.drive.path, 1)]))
        # One that another app opened for reading only is opened again.
        self.drive.mounted, only_read, vfs = 1, [True], os.statvfs
        unmount, self.drive.unmount = self.drive.unmount, lambda drive: only_read.clear() or unmount(drive)
        with unittest.mock.patch.object(os, "statvfs", lambda path: unittest.mock.Mock(f_flag=os.ST_RDONLY if only_read else 0) if path == self.drive.path else vfs(path)):
            self.assertTrue(tv.answer_to(["now"])["ok"])

    def test_a_drive_is_complete_or_not_there(self):
        """A cut while one is prepared leaves nothing that opens for nobody. And who it is of is written on it."""
        tv = self.tv
        with unittest.mock.patch.object(tv.Store, "add_key", side_effect=tv.Stopped), self.assertRaises(tv.Stopped):
            tv.set_up(STICK)
        self.assertFalse(tv.peek(STICK)["has"])
        tv.set_up(STICK)
        self.assertEqual(os.listdir(self.drive.path), ["Crumpet Backup"], "nothing was put aside")
        self.assertEqual(tv.peek(STICK)["devices"], [])
        tv.back_up()
        self.assertEqual([d["name"] for d in tv.peek(STICK)["devices"]], ["tv"])

    def test_what_is_written_is_on_the_disk_before_it_counts(self):
        tv, order = self.tv, []
        sync, replace = os.fsync, os.replace
        with unittest.mock.patch.object(os, "fsync", lambda f: order.append("written") or sync(f)), unittest.mock.patch.object(os, "replace", lambda *w: order.append("in place") or replace(*w)):
            tv.write(f"{tv.HOME}/x/y", "z")
        self.assertEqual(order, ["written", "in place", "written"])


if __name__ == "__main__":
    others.side_by_side(RulesTest, __file__)
