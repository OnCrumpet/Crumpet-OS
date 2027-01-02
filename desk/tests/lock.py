#!/usr/bin/env python3
"""Checks the words of the lock password, what is said on the lock screen, and when a start is locked. In a
second, without Plasma: whether the lock really opens is tried in an image (tools/checks/desk/lock.sh)."""
import glob, importlib.machinery, importlib.util, json, os, re, subprocess, sys, tempfile, unittest

here = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
top = os.path.dirname(here)
sys.dont_write_bytecode = True


def text(path):
    with open(f"{top}/{path}", encoding="utf-8") as f:
        return f.read()


def words(language):
    return json.loads(text(f"desk/words/{language}.json"))


class Words(unittest.TestCase):
    def test_each_language_is_complete(self):
        page = set(re.findall(r'qsTr\("([^"]+)"\)', text("desk/ui/LockPassword.qml")))
        pin = set(re.findall(r'tr\("([^"]+)"\)', text("home/src/pin.cpp")))
        said = set(re.findall(r'No\("([^"]+)"\)', text("mkosi.extra/usr/lib/crumpet-os/protect")))
        self.assertGreater(min(len(page), len(pin), len(said)), 3)
        # These can't come from a lock screen.
        said -= {"There is no such choice.", "A PIN needs at least 4 digits, and nothing but digits."}
        turning = set(re.findall(r'qsTr\("([^"]+)"\)', text("desk/turning/main.qml")))
        self.assertEqual(len(turning), 3)
        needed = page | turning | said | (pin - {"Remove the children's profiles first."})
        languages = sorted(os.path.basename(path)[:-5] for path in glob.glob(f"{here}/words/*.json"))
        self.assertEqual(languages, "ar de en es fr hi it ja ko pt ru zh".split())
        for language in languages:
            there = words(language)
            if language == "en":  # Only what has to be said otherwise.
                needed_here = {one for one in needed if "PIN" in one}
            else:
                needed_here = needed
            self.assertEqual(sorted(needed_here - set(there)), [], language)
            for one, other in there.items():
                self.assertEqual(one.count("%1"), other.count("%1"), (language, one))
                self.assertNotIn("PIN", other, language)

    def test_what_the_system_says_to_both_pages(self):
        # It comes in English, and a page only translates it when it knows it word for word.
        said, = re.findall(r'No\("(A password needs [^"]+)"\)', text("mkosi.extra/usr/lib/crumpet-os/protect"))
        for page in ("desk/ui/LockPassword.qml", "home/setup/Setup.qml"):
            self.assertIn(f'=== "{said}" ? qsTr("{said}")', text(page), page)


class OnTheLockScreen(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.work = folder.name

    def says(self, why, locale, code=1):
        """What check-password says when the system answers that."""
        with open(f"{self.work}/protect", "w") as f:
            f.write(f"#!/bin/sh\ncat > {self.work}/given\necho '{why}' >&2\nexit {code}\n")
        os.chmod(f"{self.work}/protect", 0o755)
        with open(f"{self.work}/locale.conf", "w") as f:
            f.write(locale)
        script = text("desk/check-password")
        for there, mine in (("/usr/bin/crumpet-os-protect", f"{self.work}/protect"), ("/etc/locale.conf", f"{self.work}/locale.conf"),
                            ("/usr/share/crumpet-desk/words", f"{here}/words")):
            self.assertEqual(script.count(there), 1)
            script = script.replace(there, mine)
        asked = subprocess.run([sys.executable, "-I", "-c", script], input="1234\0", capture_output=True, encoding="utf-8")
        self.assertEqual(asked.stderr, "")
        with open(f"{self.work}/given") as f:
            self.assertEqual(f.read(), "1234\0")
        return asked.returncode, asked.stdout.strip()

    def test_it_says_how_long_to_wait(self):
        wait = "Too many wrong PINs. Try again in 8 minutes."
        self.assertEqual(self.says(wait, "LANG=de_DE.UTF-8\n"), (1, words("de")["Too many wrong PINs. Try again in %1 minutes."].replace("%1", "8")))
        for locale in ("LANG=en_IE.UTF-8\n", "LANG=C.UTF-8\n", "LANG=../x\n", ""):
            self.assertEqual(self.says(wait, locale), (1, "Too many wrong passwords. Try again in 8 minutes."))
        self.assertEqual(self.says("Too many wrong PINs. Try again in 1 minute.", "LANG=fr_CA.UTF-8\n")[1], words("fr")["Too many wrong PINs. Try again in 1 minute."])

    def test_plasma_says_itself_that_it_was_wrong(self):
        self.assertEqual(self.says("That is not the PIN.", "LANG=de_DE.UTF-8\n"), (1, ""))

    def test_only_a_yes_opens_it(self):
        self.assertEqual(self.says("", ""), (1, ""))
        self.assertEqual(self.says("", "", code=0), (0, ""))


class TheStart(unittest.TestCase):
    """Which settings Plasma reads first, and with them whether it starts locked."""
    def dirs(self, answer, before):
        with tempfile.TemporaryDirectory() as work:
            with open(f"{work}/no-password", "w") as f:
                f.write(f"#!/bin/sh\nexit {answer}\n")
            os.chmod(f"{work}/no-password", 0o755)
            script = text("mkosi.profiles/desk/mkosi.extra/etc/xdg/plasma-workspace/env/crumpet-lock.sh")
            self.assertEqual(script.count("/usr/lib/crumpet-desk/no-password"), 1)
            script = script.replace("/usr/lib/crumpet-desk/no-password", f"{work}/no-password")
            return subprocess.run(["bash", "--posix", "-c", f'{script}\nprintf %s "$XDG_CONFIG_DIRS"'], env={"PATH": "/usr/bin:/bin", **before},
                                  capture_output=True, text=True, check=True).stdout

    def test_it(self):
        ours = "/usr/share/crumpet-desk/open"
        for before in ({}, {"XDG_CONFIG_DIRS": ""}, {"XDG_CONFIG_DIRS": "/etc/xdg"}, {"XDG_CONFIG_DIRS": f"{ours}:/etc/xdg"}):
            self.assertEqual(self.dirs(0, before), f"{ours}:/etc/xdg")
            self.assertEqual(self.dirs(1, before), "/etc/xdg")
        self.assertEqual(self.dirs(1, {"XDG_CONFIG_DIRS": f"/a:{ours}:/b"}), "/a:/b")


unittest.main()
