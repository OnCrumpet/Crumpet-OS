#!/usr/bin/env python3
"""test-protect.py: checks how the PINs are kept, in seconds and without a virtual machine. The script is
the real one. Its clock, its folders and a full disk are made up. With node installed, also what
polkit's rules ask for the PIN."""
import errno, importlib.machinery, importlib.util, os, shutil, subprocess, sys, tempfile, unittest

top = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.dont_write_bytecode = True
HOUR = 3600


def load():
    path = f"{top}/mkosi.extra/usr/lib/crumpet-os/protect"
    loader = importlib.machinery.SourceFileLoader("protect", path)
    module = importlib.util.module_from_spec(importlib.util.spec_from_loader("protect", loader))
    loader.exec_module(module)
    return module


class Pins(unittest.TestCase):
    def setUp(self):
        self.work = tempfile.mkdtemp()
        self.addCleanup(shutil.rmtree, self.work)
        self.p = p = load()
        p.HERE, p.IN_MEMORY, p.ROOM = (f"{self.work}/{name}" for name in ("protection", "run", "room"))
        os.makedirs(p.HERE), os.makedirs(p.IN_MEMORY), os.makedirs(p.ROOM)
        self.now, self.start = 1000, "one"
        p.clock, p.this_start = lambda: self.now, lambda: self.start
        # Programs may set the time of day, so it is never the same here and must not matter.
        days = iter(range(0, 10**9, 86400))
        self.addCleanup(setattr, p.time, "time", p.time.time)
        p.time.time = lambda: next(days)
        write, self.full = p.write, False

        def on_a_disk(name, text, mode, where=None):
            if self.full and where is None:
                raise OSError(errno.ENOSPC, "No space left on device")
            write(name, text, mode, where)
        p.write = on_a_disk
        p.choose("ask", "2580", "")

    def says(self, pin):
        try:
            self.p.check(pin)
        except self.p.No as no:
            return str(no)

    def restart(self):
        self.now, self.start = 5, self.start + "."
        shutil.rmtree(self.p.IN_MEMORY), os.makedirs(self.p.IN_MEMORY)

    def wrong(self, times):
        for _ in range(times):
            self.assertEqual(self.says("0000"), "That is not the PIN.")

    def test_right_and_wrong(self):
        self.assertIsNone(self.says("2580"))
        self.wrong(4)
        self.assertIsNone(self.says("2580"))
        self.wrong(5)

    def test_the_wait_grows(self):
        self.wrong(5)
        for wait in (30, 60, 120, 240, 480, 960, 1920, HOUR, HOUR):
            self.assertIn("Try again in", self.says("2580"))
            self.now += wait - 1
            self.assertEqual(self.says("2580"), "Too many wrong PINs. Try again in 1 minute.")
            self.now += 1
            self.wrong(1)
        self.now += HOUR
        self.assertIsNone(self.says("2580"))

    def test_a_thousand_wrong_ones(self):
        self.p.count(1000)
        self.assertEqual(self.says("2580"), "Too many wrong PINs. Try again in 60 minutes.")
        self.now += HOUR
        self.assertIsNone(self.says("2580"))

    def test_a_restart_does_not_shorten_the_wait(self):
        self.wrong(5)
        for _ in range(3):
            self.now += 29
            self.restart()
            self.assertIn("Try again in", self.says("2580"))
        self.now = 30
        self.assertIsNone(self.says("2580"))

    def test_what_cannot_be_read_gives_no_free_tries(self):
        for text in ("", "x y", "\0\0\0"):
            self.restart()
            self.p.write("wrong", text, 0o600)
            self.now = 10
            self.assertIn("Try again in", self.says("2580"))
            self.now = 40
            self.assertIsNone(self.says("2580"))

    def test_a_full_disk(self):
        self.full, self.now = True, HOUR
        self.assertIsNone(self.says("2580"))
        self.wrong(5)
        self.assertIn("Try again in", self.says("2580"))
        self.now += 30
        self.assertIsNone(self.says("2580"))
        self.wrong(2)
        self.full = False
        self.wrong(3)
        self.assertIn("Try again in", self.says("2580"))
        self.assertEqual(os.listdir(self.p.IN_MEMORY), [])

    def test_a_full_disk_and_the_room_set_aside(self):
        write = self.p.write
        for name in "12":
            open(f"{self.p.ROOM}/{name}", "w").close()

        def with_room(name, text, mode, where=None):
            if where is None and os.path.exists(f"{self.p.ROOM}/1"):
                raise OSError(errno.ENOSPC, "No space left on device")
            write(name, text, mode, where)
        self.p.write = with_room
        self.wrong(5)
        self.restart()
        self.assertIn("Try again in", self.says("2580"))
        self.assertEqual(os.listdir(self.p.ROOM), ["2"])

    def test_only_one_piece_of_room_in_each_start(self):
        self.full = True
        for name in "1234":
            open(f"{self.p.ROOM}/{name}", "w").close()
        for left in (3, 2):
            for _ in range(5):
                self.says("2580")
            self.assertEqual(len(os.listdir(self.p.ROOM)), left)
            self.restart()

    def test_a_full_disk_and_restarts(self):
        self.full, tried = True, 0
        for _ in range(20):
            self.restart()
            for _ in range(HOUR - 10):  # A guess each second, for nearly an hour.
                tried += self.says("0000") == "That is not the PIN."
                self.now += 1
        self.assertEqual(tried, 0)
        self.restart()
        self.now = HOUR
        self.assertIsNone(self.says("2580"))

    def test_the_version_before_reads_the_count(self):
        self.wrong(3)
        wrong, since = map(int, self.p.read("wrong").split())
        self.assertEqual(wrong, 3)
        self.p.write("wrong", "0 0", 0o600)  # And as that one leaves it.
        os.unlink(f"{self.p.HERE}/wrong-at")
        self.now = 1
        self.wrong(5)

    def test_the_real_clock(self):
        real = load()
        before = real.clock()
        with open("/proc/uptime") as f:
            self.assertLess(abs(before - float(f.read().split()[0])), 60)
        self.assertRegex(real.this_start(), "^[0-9a-f-]{36}$")

    def test_forgotten(self):
        self.now += 1
        self.wrong(5)
        self.p.forget()
        self.assertEqual(self.p.read("mode"), "open")
        self.assertTrue(os.path.exists(f"{self.p.HERE}/switched-off"))
        self.p.choose("ask", "1379", "")
        self.assertIsNone(self.says("1379"))
        self.assertFalse(os.path.exists(f"{self.p.HERE}/switched-off"))

    def test_forgotten_with_a_full_disk(self):
        open(f"{self.p.ROOM}/1", "w").close()
        write = self.p.write

        def with_room(*rest):
            if os.listdir(self.p.ROOM):
                raise OSError(errno.ENOSPC, "No space left on device")
            write(*rest)
        self.p.write = with_room
        self.p.forget()
        self.assertEqual(self.p.read("mode"), "open")

    def test_forgotten_while_it_is_needed(self):
        os.makedirs(f"{self.p.HERE}/needed-by")
        with open(f"{self.p.HERE}/needed-by/family", "w") as f:
            f.write("Remove the children's profiles first.\n")
        with self.assertRaisesRegex(self.p.No, "children"):
            self.p.forget()
        self.assertEqual(self.p.read("mode"), "ask")


RULES = """
const units = process.argv.slice(2), rules = [];
const polkit = {Result: {YES: "yes", AUTH_ADMIN: "pin"}, spawn() {}, addRule(f) { rules.push(f); }, addAdminRule() {}};
eval(require("fs").readFileSync(process.argv[1], "utf8"));
for (const unit of units) console.log(rules[0]({id: "org.freedesktop.systemd1.manage-units",
    lookup: what => what === "verb" ? "start" : `crumpet-os-${unit}.service`}, {local: true, active: true}) || "no");
"""


@unittest.skipUnless(shutil.which("node"), "needs node")
class Rules(unittest.TestCase):
    def test_what_asks(self):
        wanted = {"status": "yes", "check": "yes", "install": "yes", "again": "yes", "again@changes": "pin", "again@x": "no",
                  "rollback": "pin", "reset": "pin", "change@tested": "yes", r"change@install\x20tested": "yes",
                  "change@newest": "pin", r"change@add\x20htop": "pin", r"change@install\x20without\x20htop": "pin",
                  "automatic@install": "yes", "automatic@look": "yes", "automatic@off": "pin", "repair": "no"}
        path = f"{top}/mkosi.extra/usr/share/polkit-1/rules.d/50-crumpet-os.rules"
        said = subprocess.run(["node", "-e", RULES, path, *wanted], capture_output=True, text=True, check=True).stdout.split()
        self.assertEqual(dict(zip(wanted, said)), wanted)


unittest.main()
