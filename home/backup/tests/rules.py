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
        tv.MOMENT, tv.CODES, tv.WHOLE, tv.NOTES = (f"{tv.HERE}/{n}" for n in ("moment", "codes.json", "read-back.json", "notes.json"))
        tv.INCOMING = f"{folder}/.crumpet-backup-incoming"
        tv.change(choice={"without": [], "every": "day"})
        return folder

    # ---- 1, 3, 5: putting back -----------------------------------------------------------------

    def each_step(self, does, error, for_good):
        at = 1
        while does(f"{'all' if for_good else 'one'}{at}", at, error, for_good) >= at:
            at += 1
        return at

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
                self.assertEqual(new.fetch(STICK, backup, ["Documents"])["failed"], 0)
                with self.assertRaises(new.No) as no:
                    new.choose(STICK, '{"without": [], "every": "day"}')
                self.assertEqual(no.exception.answer["error"], why)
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

    # ---- putting back, into a folder of its own --------------------------------------------------------

    def everything(self, folder, but=""):
        """What is in it: folders, links and files with their text."""
        found = {}
        for at, names, files in os.walk(folder):
            names[:] = [n for n in names if not (at == folder and n in ("crumpet-backup", "k", "run", ".cache", ".crumpet-backup-incoming", but))]
            for name in names + files:
                path = f"{at}/{name}"
                found[os.path.relpath(path, folder)] = os.readlink(path) if os.path.islink(path) else "" if os.path.isdir(path) else open(path, errors="replace").read()
        return found

    def fetch_with(self, name, at, error, for_good):
        """The real restic made the backup once. Here a stand-in restores it, as only our own steps are tried."""
        tv, folder = self.tv, self.another_home(name)
        for path in ("Documents/a", ".config/app/settings"):
            self.file(tv, path, "mine")
        before, why = self.everything(folder), (name, at, error, for_good)
        tree = {"Documents/a": "theirs", "Documents/c/d": "new"}

        def run(store, *what, lines=None, **_):
            store.wrong = []
            if "restore" in what:
                to = what[what.index("--target") + 1]
                for path, text in ({"f": "font"} if what[2].endswith("fonts") else tree).items():
                    os.makedirs(os.path.dirname(f"{to}/{path}"), exist_ok=True)
                    with open(f"{to}/{path}", "w") as f:
                        f.write(text)
                lines({"message_type": "summary"})
            if "tree" in what:
                inside = {"/h": ["Documents", ".local"], "/h/.local": ["share"], "/h/.local/share": ["fonts"]}
                return 0, json.dumps({"nodes": [{"name": n, "type": "dir"} for n in inside.get(what[-1].partition(":")[2], [])]})
            if "ls" in what:
                for path, kind in (("Documents", "dir"), (".local/share/fonts", "dir"), (".local/share/fonts/f", "file")):
                    lines({"message_type": "node", "path": f"/h/{path}", "type": kind, "size": 1})
            return 0, json.dumps([{"id": "a" * 64, "paths": ["/h"], "time": "2026-01-01T12:00:00Z"}]) if "snapshots" in what else ""
        store = f"{self.place}/stick-f/Crumpet Backup/data"
        if not os.path.exists(store):
            os.makedirs(f"{store}/snapshots")
            for one in ("config", f"snapshots/{'a' * 64}"):
                open(f"{store}/{one}", "w").close()
        self.drive.path = f"{self.place}/stick-f"
        tv.change_drive(STICK, open=True, name="stick")
        answer, came = {}, "From the backup of 2026-01-01"
        with unittest.mock.patch.object(tv.Store, "run", run):
            with fault(at, error, for_good) as count, contextlib.suppress(Cut):
                answer = tv.answer_to(["fetch", STICK, "a" * 64])
            now = self.everything(folder, came)
            self.assertEqual(now, before, (why, "nothing that was there is touched"))
            whole = {"Documents": "", "Documents/a": "theirs", "Documents/c": "", "Documents/c/d": "new", "Fonts": "", "Fonts/f": "font"}
            if os.path.exists(f"{folder}/{came}"):
                self.assertEqual(self.everything(f"{folder}/{came}"), whole, (why, "whole or not there"))
                self.assertIsNone(tv.status()["failed"], why)
                self.assertNotIn("error", answer, (why, "it is there, whatever happens afterwards"))
            else:
                self.assertTrue("error" in answer or error is Cut, why)
            # And again. It works, and there is one more folder at most.
            again = tv.answer_to(["fetch", STICK, "a" * 64])
            self.assertEqual(again.get("failed"), 0, (why, again))
            self.assertEqual(self.everything(f"{folder}/{again['folder']}"), whole, why)
            tv.tidy()
            self.assertEqual((os.path.exists(tv.INCOMING), os.path.exists(f"{tv.HERE}/job.json"), tv.status()["failed"]), (False, False, None), why)
        return count[0]

    def test_putting_back_with_a_full_disk(self):
        self.assertGreater(self.each_step(self.fetch_with, errno.ENOSPC, True), 15)

    def test_putting_back_when_one_step_fails(self):
        self.assertGreater(self.each_step(self.fetch_with, errno.EIO, False), 15)

    def test_putting_back_when_the_power_goes(self):
        self.assertGreater(self.each_step(self.fetch_with, Cut, True), 15)

    def test_what_comes_back_does_nothing_by_itself(self):
        """Links to the settings, and to where programs start from, on both sides; closed folders, names that
        no text can hold, and the fonts folder as a link."""
        tv = self.tv
        odd = os.fsdecode(b"caf\xe9.txt")
        for path in (f"Documents/{odd}", "Documents/z", "Closed/a", ".local/share/fonts/f", ".config/autostart/x", "From the backup of x/a", "Fonts/mine"):
            self.file(tv, path, "backup")
        for name, to in (("way", ".config/autostart"), ("Videos", f"{self.place}/disk"), ("self", "self")):
            os.symlink(to, f"{tv.HOME}/{name}")
        os.chmod(f"{tv.HOME}/Closed", 0o500)
        tv.set_up(STICK, True)
        backup = tv.back_up()["backup"]
        new = self.device("new")
        # Everything there leads somewhere else.
        os.makedirs(f"{new.HOME}/.config/autostart")
        os.makedirs(f"{new.HOME}/.local/share")
        for name in ("Documents", "Closed", "way", "Fonts", "Contacts", ".local/share/fonts"):
            os.symlink(f"{new.HOME}/.config/autostart", f"{new.HOME}/{name}")
        day = datetime.date.today().isoformat()
        os.symlink(".config/autostart", f"{new.HOME}/From the backup of {day}")
        new.unlock(STICK, "")
        result = new.fetch(STICK, backup)
        self.assertEqual((result["failed"], result["folder"]), (0, f"From the backup of {day} (2)"))
        self.assertEqual(os.listdir(f"{new.HOME}/.config/autostart"), [])
        came = f"{new.HOME}/{result['folder']}"
        self.assertEqual({n for n in os.listdir(came) if n != "run"}, {"Documents", "Closed", "way", "Videos", "self", "From the backup of x", "Fonts", "Fonts (2)"})
        self.assertEqual(set(os.listdir(f"{came}/Documents")), {odd, "z"})
        self.assertEqual((os.listdir(f"{came}/Fonts"), os.listdir(f"{came}/Fonts (2)")), (["mine"], ["f"]))
        self.assertEqual(os.stat(f"{came}/Closed").st_mode & 0o777, 0o500)

    def test_a_damaged_file_costs_no_other(self):
        """With a name in an old encoding, which restic writes as marks. The good ones are there, and the
        damaged one is named."""
        tv, odd = self.tv, os.fsdecode("фото.jpg".encode("cp1251"))
        for name in ("beach.jpg", "ann.jpg", "dog.jpg"):
            self.file(tv, f"Pictures/{name}", name * 9)
        self.file(tv, f"Pictures/{odd}", os.urandom(1_000_000).hex())
        tv.set_up(STICK, True)
        backup = tv.back_up()["backup"]
        self.spoil(self.pack(), os.path.getsize(self.pack()) // 2)  # Small files can be at its start.
        result = tv.fetch(STICK, backup)
        self.assertEqual(result["failed"], 1)
        came = f"{tv.HOME}/{result['folder']}"
        for name in ("beach.jpg", "ann.jpg", "dog.jpg"):
            self.assertEqual(open(f"{came}/Pictures/{name}").read(), name * 9)
        self.assertRegex(open(f"{came}/Could not be read.txt").read(), "^Pictures/.*jpg\n$")

    def test_what_comes_back_is_on_the_disk_before_it_is_seen(self):
        tv, order = self.tv, []
        self.file(tv, "Documents/a", "x")
        tv.set_up(STICK, True)
        backup = tv.back_up()["backup"]
        settle, rename = tv.settle, os.rename
        tv.settle = lambda path: order.append("written") if path == tv.HOME else settle(path)
        with unittest.mock.patch.object(os, "rename", lambda a, b: (order.append("seen") if a == tv.INCOMING else None, rename(a, b))):
            tv.fetch(STICK, backup)
        self.assertEqual(order, ["written", "seen"])

    def test_which_pieces_are_known_to_be_whole(self):
        """It is written down on the way, as nothing tidies up in a power cut. And it is of one drive only."""
        tv, seen, noted, clock = self.tv, [], [], [0]
        self.file(tv, "Documents/a", os.urandom(300_000).hex())
        tv.set_up(STICK, True)
        real = tv.as_it_was

        def look(path):
            noted.append(len(tv.read(tv.WHOLE)[STICK]["names"]))
            seen.append(path)
            clock[0] += 31
            return real(path)
        tv.as_it_was = look
        with unittest.mock.patch.object(tv.time, "monotonic", lambda: clock[0]):
            tv.back_up()
        self.assertEqual(noted[:3], [0, 1, 2])
        old = self.pack()
        self.assertIn(old, seen)
        seen.clear()
        tv.note_whole("another", [])
        tv.back_up()
        self.assertNotIn(old, seen)
        # Without its list, only a drive on which nothing went wrong is taken for whole.
        os.unlink(tv.WHOLE)
        tv.back_up()
        self.assertNotIn(old, seen)
        os.unlink(tv.WHOLE)
        tv.change_drive(STICK, trouble={"error": "in_use"})
        tv.back_up()
        self.assertNotIn(old, seen, "that one says nothing about it")
        os.unlink(tv.WHOLE)
        tv.change_drive(STICK, trouble={"error": "damaged"})
        tv.back_up()
        self.assertIn(old, seen)

    def test_another_drive_in_between_hides_no_damage(self):
        tv, second = self.tv, f"{self.place}/second"
        os.mkdir(second)
        self.file(tv, "Documents/a", os.urandom(300_000).hex())
        tv.set_up(STICK, True)
        real = tv.Store.run
        tv.Store.run = lambda store, *what, **more: (0, "") if what[0] == "check" else real(store, *what, **more)
        with self.after("backup", lambda: self.spoil(self.pack())):
            self.assertEqual(tv.answer_to(["now"])["error"], "damaged")
        first, self.drive.path = self.drive.path, second
        with unittest.mock.patch.object(tv, "drives", self.drive), unittest.mock.patch.object(self.drive, "list", lambda: [{"id": "BBBB-2222", "name": "SECOND", "path": second, "at": "x", "size": 1 << 40, "fixed": False}]):
            tv.set_up("BBBB-2222", True)
            self.assertTrue(tv.back_up()["ok"])
        self.drive.path = first
        tv.change(drive=STICK)
        tv.change_drive(STICK, trouble=None)  # As after a cut, which notes none.
        self.assertEqual(tv.answer_to(["now"])["error"], "damaged")
        self.assertIsNone(tv.state()["drives"][STICK]["last"])

    def test_reading_back_goes_on_where_it_was(self):
        tv, seen = self.tv, []
        for number in range(3):
            self.file(tv, f"Documents/{number}", os.urandom(10_000_000).hex())
        tv.set_up(STICK, True)
        real = tv.as_it_was

        def cut_at_the_third(path):
            if len(seen) == 3:
                raise tv.Stopped
            seen.append(path)
            return real(path)
        tv.as_it_was = cut_at_the_third
        self.assertEqual(tv.answer_to(["now"])["error"], "stopped")
        first, tv.as_it_was = list(seen), lambda path: seen.append(path) or real(path)
        self.assertTrue(tv.answer_to(["now"])["ok"])
        self.assertEqual(sorted(seen), sorted(set(seen)), "none twice")
        self.assertTrue(set(first) < set(seen))
        # Also a power cut, after which nothing tidies up, costs only half a minute.
        self.assertEqual(set(tv.read(tv.WHOLE)[STICK]["names"]), tv.names_on(f"{self.drive.path}/Crumpet Backup/data"))

    def test_what_making_room_writes_is_read_back_too(self):
        tv = self.tv
        self.file(tv, "Documents/a", os.urandom(300_000).hex())
        tv.set_up(STICK, True)
        real = tv.Store.run

        def run(store, *what, **more):
            if what[0] == "check":
                return 0, ""
            said = real(store, *what, **more)
            if what[0] == "prune":
                # As it does when some of a piece is not needed any more.
                name = f"{store.at}/data/00/{'0' * 64}"
                os.path.exists(name) and os.chmod(name, 0o600)
                with open(name, "w") as f:
                    f.write("lost by the drive")
            return said
        with unittest.mock.patch.object(tv.Store, "run", run):
            self.assertEqual(tv.answer_to(["now"])["error"], "damaged")

    def test_the_key_of_the_code_is_read_back(self):
        tv = self.tv
        self.file(tv, "Documents/a", "x")
        tv.set_up(STICK)
        keys, mine = f"{self.drive.path}/Crumpet Backup/data/keys", tv.state()["drives"][STICK]["hint"]
        self.spoil(f"{keys}/{next(k for k in os.listdir(keys) if k != mine)}")
        self.assertEqual(tv.answer_to(["now"])["error"], "damaged")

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

    def spoil(self, path, at=100):
        os.chmod(path, 0o600)
        with open(path, "r+b") as f:
            f.seek(at)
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

    def test_a_folder_that_cannot_be_listed_is_not_taken_for_empty(self):
        tv = self.tv
        tv.set_up(STICK, True)
        at = f"{self.drive.path}/Crumpet Backup/data"
        self.assertTrue(tv.names_on(at))
        for where, error in ((at, "damaged"), (f"{self.place}/nothing", "gone")):
            with unittest.mock.patch.object(tv.os, "scandir", side_effect=PermissionError(13, "no")), self.assertRaises(tv.No) as raised:
                tv.names_on(where, True)
            self.assertEqual(raised.exception.answer["error"], error)

    def test_backups_that_are_not_on_the_drive_are_forgotten_with_its_key(self):
        tv = self.tv
        code = tv.set_up(STICK)["code"]
        tv.change_drive(STICK, newest=["f" * 64])
        tv.unlock(STICK, code)
        self.assertEqual(tv.state()["drives"][STICK]["newest"], [])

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
    others.side_by_side((RulesTest,), __file__)
