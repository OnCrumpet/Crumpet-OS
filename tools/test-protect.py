#!/usr/bin/env python3
"""test-protect.py: checks how the PINs are kept, in seconds and without a virtual machine. The script is
the real one. Its clock, its folders and a full disk are made up. With node installed, also what
polkit's rules ask for the PIN."""
import errno, importlib.machinery, importlib.util, json, os, shutil, socket, subprocess, sys, tempfile, unittest, unittest.mock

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
        p.HERE, p.IN_MEMORY = f"{self.work}/protection", f"{self.work}/run"
        os.makedirs(p.HERE), os.makedirs(p.IN_MEMORY)
        self.now, self.start = 1000, "one"
        p.clock, p.this_start = lambda: self.now, lambda: self.start
        # Programs may set the time of day, so it is never the same here and must not matter.
        days = iter(range(0, 10**9, 86400))
        self.addCleanup(setattr, p.time, "time", p.time.time)
        p.time.time = lambda: next(days)
        write, self.full, self.broken = p.write, False, False
        fill_slot = p.fill_slot

        def slot(text):
            if self.broken:
                raise OSError(errno.ENOSPC, "No space left on device")
            fill_slot(text)
        p.fill_slot = slot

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
        self.full = True
        for _ in range(3):
            self.assertIsNone(self.says("2580"))
            self.restart()
        self.wrong(4)
        self.restart()
        self.wrong(1)
        self.assertIn("Try again in", self.says("2580"))
        self.restart()
        self.assertIn("Try again in", self.says("2580"))
        self.now = 30
        self.assertIsNone(self.says("2580"))
        self.wrong(2)
        self.full = False
        self.wrong(3)
        self.assertIn("Try again in", self.says("2580"))
        self.assertEqual(os.listdir(self.p.IN_MEMORY), [])
        self.restart()
        self.now = 30
        self.assertIsNone(self.says("2580"))

    def test_a_full_disk_and_restarts(self):
        self.full, tried = True, 0
        for _ in range(20):
            self.restart()
            for _ in range(HOUR):  # A guess each second.
                tried += self.says("0000") == "That is not the PIN."
                self.now += 1
        self.assertLess(tried, 40)

    def test_not_even_the_slot(self):
        self.full = self.broken = True
        for _ in range(3):
            self.restart()
            for _ in range(HOUR - 10):
                self.assertIn("Try again in", self.says("2580"))
                self.now += 1
        self.now = HOUR
        self.assertIsNone(self.says("2580"))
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
        self.wrong(5)
        self.full = True
        self.p.forget()
        self.assertIsNone(self.p.read("mode"))
        self.assertTrue(os.path.exists(f"{self.p.HERE}/switched-off"))
        self.full = False
        self.p.choose("ask", "1379", "")
        self.assertIsNone(self.says("1379"))

    def test_the_slot(self):
        slot = f"{self.p.HERE}/{self.p.SLOT}"
        self.assertEqual(os.stat(slot).st_size, 4096)
        inode = os.stat(slot).st_ino
        open(slot, "w").close()  # The power went while it was made.
        self.assertIsNone(self.says("2580"))
        self.assertEqual(os.stat(slot).st_size, 4096)
        self.full = True
        self.wrong(1)
        self.assertEqual((os.stat(slot).st_ino, os.stat(slot).st_size), (inode, 4096))

    def test_a_new_pin_begins_anew(self):
        self.wrong(3)
        self.p.write("mode", "open", 0o644)
        self.p.choose("ask", "1379", "")
        self.wrong(5)

    def lock_screen_of(self, edition):
        p = self.p
        p.EDITION, p.HERE = f"{self.work}/edition", f"{self.work}/lock-screen"
        os.makedirs(p.HERE, exist_ok=True)
        with open(p.EDITION, "w") as f:
            f.write(edition + "\n")

    def test_a_desk_has_a_password(self):
        self.lock_screen_of("desk")
        for wrong in ("", "abc", "x" * 65, "abcd\n", "ab\0cd", "abc\tdef"):
            with self.assertRaisesRegex(self.p.No, "password"):
                self.p.choose("ask", wrong, "")
        self.assertIsNone(self.p.read("mode"))
        self.p.choose("ask", "Gr\u00fc\u00dfe, 12", "")
        self.assertIsNone(self.says("Gr\u00fc\u00dfe, 12"))
        self.assertIsNone(self.says("Gru\u0308\u00dfe, 12"))  # From a keyboard that sends the dots by themselves.
        for wrong in ("", "\n", "nothing", "gr\u00fc\u00dfe, 12"):
            self.assertEqual(self.says(wrong), "That is not the PIN.")

    def test_only_the_lock_screen_of_a_desk_takes_letters(self):
        with self.assertRaisesRegex(self.p.No, "digits"):
            self.p.choose("ask", "letters", "2580")
        self.lock_screen_of("phone")
        with self.assertRaisesRegex(self.p.No, "digits"):
            self.p.choose("ask", "letters", "")
        os.unlink(self.p.EDITION)
        with self.assertRaisesRegex(self.p.No, "digits"):
            self.p.choose("ask", "letters", "")

    def test_changing_it_as_the_disk_fills_up(self):
        kept = self.p.write

        def only_the_pin(name, *rest):
            if name == "mode":
                raise OSError(errno.ENOSPC, "No space left on device")
            kept(name, *rest)
        self.p.write = only_the_pin
        self.p.choose("ask", "1379", "2580")  # It is kept, so nobody may be told that it is not.
        self.assertIsNone(self.says("1379"))

    def test_forgetting_one_leaves_the_other(self):
        system = self.p.HERE
        self.lock_screen_of("desk")
        lock = self.p.HERE
        self.p.choose("ask", "letters", "")
        self.p.HERE = system
        with unittest.mock.patch.object(self.p, "PLACES", {"system": system, "lock-screen": lock}), \
                unittest.mock.patch.object(sys, "argv", ["protect", "forget", "lock-screen"]):
            self.p.main()
        self.p.HERE = lock
        self.assertEqual(self.p.read("mode"), "open")
        self.p.HERE = system
        self.assertEqual(self.p.read("mode"), "ask")

    def test_forgotten_while_it_is_needed(self):
        os.makedirs(f"{self.p.HERE}/needed-by")
        with open(f"{self.p.HERE}/needed-by/family", "w") as f:
            f.write("Remove the children's profiles first.\n")
        with self.assertRaisesRegex(self.p.No, "children"):
            self.p.forget()
        self.assertEqual(self.p.read("mode"), "ask")


class Client(unittest.TestCase):
    """What crumpet-os-protect hands on, with a stand-in that only listens."""
    def asks(self, typed, *what, mode=None):
        with tempfile.TemporaryDirectory() as work, socket.socket(socket.AF_UNIX) as s:
            os.mkdir(f"{work}/lock-screen")
            if mode:
                with open(f"{work}/lock-screen/mode", "w") as f:
                    f.write(mode + "\n")
            s.bind(f"{work}/socket")
            s.listen()
            s.settimeout(20)
            with open(f"{top}/mkosi.extra/usr/bin/crumpet-os-protect") as f:
                script = f.read()
            for there, mine in (("/run/crumpet-os-protect", f"{work}/socket"), ("/var/lib/crumpet-os/", f"{work}/")):
                self.assertEqual(script.count(there), 1)
                script = script.replace(there, mine)
            client = subprocess.Popen([sys.executable, "-I", "-c", script, "lock-screen", *what], stdin=subprocess.PIPE, text=True)
            client.stdin.write(typed)
            client.stdin.close()
            asked = s.accept()[0]
            with asked, asked.makefile("rw") as f:
                request = json.loads(f.readline())
                f.write("{}\n")
            self.assertEqual(client.wait(), 0)
            return request

    def test_an_empty_field_is_no_password(self):
        for typed in ("", "\0", "\n"):
            asked = self.asks(typed, "check")["check"]
            self.assertTrue(asked)  # Or it would be taken for another request.
            self.assertFalse(asked.isprintable())  # And nobody can have chosen it.

    def test_spaces_at_the_ends_never_count(self):
        self.assertEqual(self.asks(" let me in \0", "check")["check"], "let me in")
        self.assertEqual(self.asks(" let me in \n", "choose", "ask"), {"for": "lock-screen", "mode": "ask", "pin": "let me in"})
        self.assertEqual(self.asks("before\nafter\n", "choose", "ask", mode="ask"), {"for": "lock-screen", "mode": "ask", "old": "before", "pin": "after"})


RULES = """
const units = process.argv.slice(2), rules = [], who = JSON.parse(process.env.WHO || '{"local": true, "active": true}');
const polkit = {Result: {YES: "yes", AUTH_ADMIN: "pin"}, spawn() {}, addRule(f) { rules.push(f); }, addAdminRule() {}};
eval(require("fs").readFileSync(process.argv[1], "utf8"));
for (const unit of units) console.log(rules[0]({id: "org.freedesktop.systemd1.manage-units",
    lookup: what => what === "verb" ? "start" : `crumpet-os-${unit}.service`}, who) || "no");
"""


@unittest.skipUnless(shutil.which("node"), "needs node")
class Rules(unittest.TestCase):
    def test_what_asks(self):
        wanted = {"status": "yes", "check": "yes", "install": "yes", "again": "yes", "again@changes": "pin", "again@x": "no",
                  "rollback": "pin", "reset": "pin", "change@tested": "yes", r"change@install\x20tested": "yes",
                  "change@newest": "pin", r"change@add\x20htop": "pin", r"change@install\x20without\x20htop": "pin",
                  "automatic@install": "yes", "automatic@look": "yes", "automatic@off": "pin", "repair": "no", "old-system-remove": "pin", "old-system-go-on": "no",
                  "other@0003": "yes", "other@none": "yes", "other@3": "no", "other@0003/x": "no", "other@000a": "no"}
        path = f"{top}/mkosi.extra/usr/share/polkit-1/rules.d/50-crumpet-os.rules"
        said = subprocess.run(["node", "-e", RULES, path, *wanted], capture_output=True, text=True, check=True).stdout.split()
        self.assertEqual(dict(zip(wanted, said)), wanted)
        # Somebody who is not at the device, or not in front of it now.
        for who in ('{"local": false, "active": true}', '{"local": true, "active": false}'):
            said = subprocess.run(["node", "-e", RULES, path, *wanted], capture_output=True, text=True, check=True, env={**os.environ, "WHO": who}).stdout.split()
            self.assertEqual(said, ["no"] * len(wanted), who)


unittest.main()
