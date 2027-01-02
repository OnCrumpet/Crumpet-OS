#!/usr/bin/env python3
"""test-other-systems.py: checks which other systems are found in a firmware's list, in a moment and without a
virtual machine. The script is the real one; the list and the disks are made up, byte for byte as firmware keeps them."""
import contextlib, importlib.machinery, importlib.util, io, os, shutil, signal, struct, subprocess, sys, tempfile, time, unittest, uuid
from pathlib import Path

top = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ROOT = Path(top)
sys.dont_write_bytecode = True
# Numbers with a zero in front, as one in 16 has.
OURS, WIN, LIN, GONE = (f"0{n}{n}{n}{n}{n}{n}{n}-0aaa-4bbb-8ccc-0123456789ab" for n in "1234")
WINDOWS = r"\EFI\Microsoft\Boot\bootmgfw.efi"


def load():
    path = f"{top}/mkosi.extra/usr/lib/crumpet-os/other-systems"
    loader = importlib.machinery.SourceFileLoader("others", path)
    module = importlib.util.module_from_spec(importlib.util.spec_from_loader("others", loader))
    loader.exec_module(module)
    return module


def node(kind, sub, data):
    return struct.pack("<BBH", kind, sub, 4 + len(data)) + data


def wide(text):
    return text.encode("utf-16-le") + b"\0\0"


def entry(name, part, file, flags=1, before=b"", after=b""):
    path = before
    if part:
        path += node(4, 1, struct.pack("<IQQ", 1, 2048, 204800) + uuid.UUID(part).bytes_le + b"\2\2")
    path += (node(4, 4, wide(file)) if file else b"") + node(0x7F, 0xFF, b"")
    return struct.pack("<IH", flags, len(path)) + wide(name) + path + after


class Others(unittest.TestCase):
    def setUp(self):
        self.work = tempfile.mkdtemp()
        self.addCleanup(shutil.rmtree, self.work)
        self.o = o = load()
        o.VARS, o.PARTS, o.BLOCKS = (f"{self.work}/{name}" for name in ("vars", "parts", "blocks"))
        o.MOUNTS, o.HERE = f"{self.work}/mounts", f"{self.work}/here"
        for folder in (o.VARS, o.PARTS, o.BLOCKS):
            os.makedirs(folder)
        for number, (part, model) in enumerate(((OURS, "Disk A  "), (WIN, "Disk B"), (LIN, "Disk B"))):
            whole = f"{self.work}/devices/{number}"
            os.makedirs(f"{whole}/device"), os.makedirs(f"{whole}/sd{number}")
            self.write(f"{whole}/device/model", model.encode() + b"\n")
            self.write(f"{whole}/sd{number}/dev", b"8:%d\n" % number)
            os.symlink(f"{whole}/sd{number}", f"{o.BLOCKS}/sd{number}")
            self.write(f"{self.work}/sd{number}", b"")
            os.symlink(f"{self.work}/sd{number}", f"{o.PARTS}/{part}")
            os.makedirs(f"{self.work}/mnt{number}")
        self.write(o.MOUNTS, "".join(f"2{n} 1 8:{n} / {self.work}/mnt{n} rw - vfat x rw\n" for n in range(3)).encode())
        self.put("LoaderDevicePartUUID", wide(OURS.upper()), o.LOADER)

    def write(self, path, data):
        with open(path, "wb") as f:
            f.write(data)

    def put(self, name, data, vendor=None):
        self.write(f"{self.o.VARS}/{name}-{vendor or self.o.FIRMWARE}", b"\7\0\0\0" + data)

    def has(self, *entries, order=None):
        for number, one in enumerate(entries):
            self.put(f"Boot{number:04X}", one)
        order = range(len(entries)) if order is None else order
        self.put("BootOrder", b"".join(struct.pack("<H", n) for n in order))

    def names(self):
        return [one["name"] for one in self.o.listed()]

    def run_as(self, *arguments):
        """What it ends with, as a program."""
        sys.argv, before = ["other-systems", *arguments], sys.argv
        try:
            with contextlib.redirect_stderr(io.StringIO()):
                self.o.main()
        except SystemExit as end:
            return end.code
        finally:
            sys.argv = before
        return 0

    def next(self):
        return self.o.variable("BootNext")

    def test_windows_beside_us(self):
        self.has(entry("Linux Boot Manager", OURS, r"\EFI\systemd\systemd-bootx64.efi"),
                 entry("Windows Boot Manager", WIN, WINDOWS, after=b"WINDOWS\0more that Windows keeps there"))
        self.assertEqual(self.o.listed(), [{"id": "0001", "name": "Windows", "disk": "Disk B"}])

    def test_windows_on_our_own_start_partition(self):
        self.has(entry("UEFI OS", OURS, r"\EFI\BOOT\BOOTX64.EFI"), entry("Windows Boot Manager", OURS, WINDOWS.upper()),
                 entry("Ours", OURS, r"\EFI\Linux\crumpet-os_1.efi"))
        self.assertEqual(self.names(), ["Windows"])

    def test_the_path_through_the_whole_machine(self):
        # Some firmwares write down how they get to the disk as well.
        self.has(entry("Windows Boot Manager", WIN, WINDOWS, before=node(2, 1, b"\xd0\x41\x03\x0a\0\0\0\0") + node(1, 1, b"\0\x1f")))
        self.assertEqual(self.names(), ["Windows"])

    def test_what_is_no_system(self):
        self.has(entry("UEFI: PXE", None, "", before=node(3, 11, b"\0" * 33)), entry("Setup", None, r"\x.efi"),
                 entry("Windows Boot Manager", WIN, WINDOWS, flags=0), entry("Windows Boot Manager", WIN, WINDOWS, flags=9),
                 entry("Windows Boot Manager", WIN, WINDOWS, flags=0x101), entry("USB stick", WIN, ""),
                 entry("Linux Firmware Updater", LIN, r"\EFI\fedora\fwupdx64.efi"), entry("MOK", LIN, r"\EFI\ubuntu\mmx64.efi"))
        self.assertEqual(self.names(), [])

    def test_a_disk_that_was_taken_out(self):
        self.has(entry("Windows Boot Manager", GONE, WINDOWS))
        self.assertEqual(self.names(), [])

    def test_a_usb_stick(self):
        self.has(entry("UEFI: Stick", LIN, r"\EFI\BOOT\BOOTX64.EFI"))
        self.assertEqual(self.names(), ["Linux"])
        for says, names in (("0", ["Linux"]), ("1", [])):
            self.write(f"{self.work}/devices/2/removable", says.encode() + b"\n")
            self.assertEqual(self.names(), names)

    def test_names(self):
        self.has(entry("ubuntu", LIN, r"\EFI\ubuntu\shimx64.efi"), entry("endeavouros-1234", LIN, r"\EFI\endeavouros-1234\grubx64.efi"),
                 entry("My\nown\x1b <b>Linux</b> " + "x" * 90, LIN, r"\EFI\mine\grubx64.efi"), entry("", LIN, r"\EFI\other\grubx64.efi"))
        names = self.names()
        self.assertEqual(names[:2] + names[3:], ["Ubuntu", "EndeavourOS", "Linux"])
        self.assertRegex(names[2], r"^My own <b>Linux</b> x{20}$")

    def test_the_same_one_twice(self):
        self.has(entry("UEFI OS", LIN, r"\EFI\BOOT\BOOTX64.EFI"), entry("Fedora", LIN, r"\EFI\fedora\shimx64.efi"),
                 entry("Fedora", LIN, r"\EFI\Fedora\shimx64.efi"), entry("UEFI OS", WIN, r"\EFI\BOOT\BOOTX64.EFI"))
        self.assertEqual([(one["id"], one["name"]) for one in self.o.listed()], [("0001", "Fedora"), ("0003", "Linux")])

    def test_two_of_one_name(self):
        self.has(*(entry("Windows Boot Manager", part, WINDOWS) for part in (WIN, LIN, OURS)))
        self.assertEqual([(one["id"], one["name"]) for one in self.o.listed()], [("0000", "Windows"), ("0001", "Windows (2)"), ("0002", "Windows (3)")])

    def test_the_order_of_the_firmware(self):
        self.has(entry("Fedora", LIN, r"\EFI\fedora\shimx64.efi"), entry("Windows Boot Manager", WIN, WINDOWS), order=[1, 7])
        self.assertEqual(self.names(), ["Windows", "Fedora"])

    def test_broken_entries(self):
        whole = entry("Windows Boot Manager", WIN, WINDOWS)
        for end in range(len(whole)):
            self.has(whole[:end])
            self.assertLessEqual(len(self.names()), 1)
        self.has(whole[:-4] + struct.pack("<BBH", 4, 4, 0), b"\xff" * 40)
        self.names()

    def test_no_uefi(self):
        shutil.rmtree(self.o.VARS)
        self.assertEqual(self.names(), [])

    def there(self, number, file=WINDOWS):
        path = f"{self.work}/mnt{number}/" + file.replace("\\", "/")
        os.makedirs(os.path.dirname(path), exist_ok=True)
        self.write(path, b"")

    def order(self):
        return list(struct.unpack(f"<{len(self.o.variable('BootOrder')) // 2}H", self.o.variable("BootOrder")))

    def test_our_own_place_in_the_list(self):
        # bootctl makes two, and firmware one more by itself. With any of them in front, we would not come
        # once but always.
        self.has(entry("Windows Boot Manager", WIN, WINDOWS), entry("UEFI OS", OURS, r"\EFI\BOOT\BOOTX64.EFI"),
                 entry("Linux Boot Manager", OURS, r"\EFI\systemd\systemd-bootx64.efi"), entry("Fedora", LIN, r"\EFI\fedora\shimx64.efi"),
                 entry("Fallback Linux Boot Manager", OURS, r"\EFI\systemd\systemd-boot-fallbackx64.efi"), order=[4, 2, 3, 1, 0])
        self.assertEqual(self.run_as("start", OURS.upper(), "once"), 0)
        self.assertEqual((self.order(), self.next()), ([3, 0, 2, 4, 1], b"\2\0"))
        self.assertEqual(self.run_as("start", OURS, "first"), 0)
        self.assertEqual(self.order(), [2, 4, 1, 3, 0])
        # It may be in the list only once, and is the one to come next only if that is asked for.
        self.o.set_next(None)
        self.assertEqual(self.run_as("start", OURS, "last"), 0)
        self.assertEqual((self.order(), self.next()), ([3, 0, 2, 4, 1], b""))
        self.assertEqual(self.run_as("start", OURS, "first"), 0)
        self.assertEqual(self.run_as("start", GONE, "first"), "The firmware does not know it.")
        self.assertEqual(self.order(), [2, 4, 1, 3, 0])

    def test_one_that_is_not_in_the_order(self):
        self.has(entry("Fedora", LIN, r"\EFI\fedora\shimx64.efi"), entry("Linux Boot Manager", OURS, r"\EFI\systemd\systemd-bootx64.efi"), order=[0])
        self.run_as("start", OURS, "once")
        self.assertEqual(self.order(), [0, 1])

    def test_taking_one_out(self):
        self.has(entry("Linux Boot Manager", OURS, r"\EFI\systemd\systemd-bootx64.efi"), entry("Fedora", LIN, r"\EFI\fedora\shimx64.efi"),
                 entry("UEFI OS", LIN, r"\EFI\BOOT\BOOTX64.EFI"), entry("Windows Boot Manager", WIN, WINDOWS))
        self.o.set_next("0003")
        self.assertEqual(self.run_as("forget", LIN.upper()), 0)
        self.assertEqual(self.next(), b"\3\0")
        self.assertEqual(self.order(), [0, 3])
        self.assertEqual(sorted(n for n in os.listdir(self.o.VARS) if n.startswith("Boot0")), [f"Boot000{n}-{self.o.FIRMWARE}" for n in (0, 3)])
        self.assertEqual(self.run_as("forget", GONE), 0)
        self.assertEqual(self.run_as("forget", WIN), 0)
        self.assertEqual((self.order(), self.next()), ([0], b""))
        self.assertEqual(self.run_as("forget", GONE), 0)
        self.assertEqual(self.order(), [0])

    def test_an_order_that_is_not_kept(self):
        # Then it is still gone, as the firmware passes over what is not there.
        self.has(entry("Linux Boot Manager", OURS, r"\EFI\systemd\systemd-bootx64.efi"), entry("Fedora", LIN, r"\EFI\fedora\shimx64.efi"))
        self.o.set_order = lambda numbers: sys.exit("The firmware did not keep it.")
        self.assertEqual(self.run_as("start", OURS, "once"), "The firmware did not keep it.")
        self.assertEqual(self.next(), b"")
        self.assertEqual(self.run_as("forget", OURS), "The firmware did not keep it.")
        self.assertEqual([part for _, part, _ in self.o.entries().values()], [LIN])

    def test_choosing(self):
        self.has(*[entry("x", None, "")] * 10, entry("Windows Boot Manager", WIN, WINDOWS))
        self.there(1)
        self.assertEqual(self.run_as("next", "000A"), 0)
        self.assertEqual(self.next(), b"\x0a\0")
        # And once more, over the one before.
        self.assertEqual(self.run_as("next", "000A"), 0)
        with open(f"{self.o.VARS}/BootNext-{self.o.FIRMWARE}", "rb") as f:
            self.assertEqual(f.read(), b"\7\0\0\0\x0a\0")
        self.assertEqual(self.run_as("next", "none"), 0)
        self.assertEqual(self.next(), b"")
        self.assertEqual(self.run_as("next", "none"), 0)

    def test_what_cannot_be_chosen(self):
        self.has(entry("Linux Boot Manager", OURS, r"\EFI\systemd\systemd-bootx64.efi"), entry("UEFI: PXE", None, ""),
                 entry("Windows Boot Manager", WIN, WINDOWS), entry("Fedora", LIN, r"\EFI\..\..\etc\x.efi"))
        os.makedirs(f"{self.work}/mnt2/EFI"), os.makedirs(f"{self.work}/etc")
        self.write(f"{self.work}/etc/x.efi", b"")
        # Windows was deleted, and the firmware still lists it.
        for number in ("0000", "0001", "0002", "0003", "0009", "x", ""):
            self.assertEqual(self.run_as("next", number), 3, number)
        self.assertEqual(self.next(), b"")

    def test_a_firmware_that_forgets(self):
        self.has(entry("Windows Boot Manager", WIN, WINDOWS))
        self.there(1)
        read = self.o.variable
        self.o.variable = lambda name, *more: b"" if name == "BootNext" else read(name, *more)
        self.assertEqual(self.run_as("next", "0000"), "The firmware did not keep it.")

    def test_on_a_disk_that_is_not_mounted(self):
        # Windows on a second disk, as most have it. "mount" is a stand-in that puts a folder there.
        self.has(entry("Windows Boot Manager", WIN, WINDOWS))
        self.write(self.o.MOUNTS, b"")
        os.makedirs(f"{self.work}/bin")
        path = os.environ["PATH"]
        self.addCleanup(os.environ.__setitem__, "PATH", path)
        os.environ["PATH"] = f"{self.work}/bin:{path}"
        put = f'mkdir -p "$7/EFI/Microsoft/Boot"; : > "$7/EFI/Microsoft/Boot/bootmgfw.efi"'
        for does, ends in ((":", 3), ("exit 32", 0), (put, 0)):
            self.write(f"{self.work}/bin/mount", f'#!/bin/sh\necho "$*" > "{self.work}/asked"; set -- x "$@"\n{does}\n'.encode())
            os.chmod(f"{self.work}/bin/mount", 0o755)
            self.assertEqual(self.run_as("next", "0000"), ends, does)
            with open(f"{self.work}/asked") as f:
                self.assertEqual(f.read().strip(), f"-t vfat -o ro,nosuid,nodev,noexec /dev/sd1 {self.o.HERE}")
            self.assertEqual(self.next(), b"" if ends else b"\0\0")
            self.run_as("next", "none")


class Command(unittest.TestCase):
    """crumpet-os-switch and the desk's window, with stand-ins for systemd, logind and the screen."""

    def setUp(self):
        self.dir = tempfile.TemporaryDirectory()
        self.addCleanup(self.dir.cleanup)
        self.at = Path(self.dir.name)
        # As the real one: what was asked for goes on when who asked is stopped, and no other
        # start waits for it.
        self.program("systemctl", """
          case "$*" in
            *show*) cat "$AT/status" 2>/dev/null || echo 0 ;;
            *@none*) rm -f "$AT/next" ;;
            *) [ ! -e "$AT/status" ] || exit 1
               setsid bash -c 'touch "$AT/working"; sleep "${SLOW:-0}"; echo 3 > "$AT/next"; touch "$AT/done"' &
               while [ -d "$AT" ] && [ ! -e "$AT/done" ]; do sleep 0.02; done ;;
          esac""")
        self.program("busctl", '[ ! -e "$AT/refuses" ] || { echo "Call failed: refused" >&2; exit 1; }; cp "$AT/next" "$AT/restarted"')
        self.program("crumpet-os-switch", f'[ "$1" != list ] || {{ echo \'[{{"id":"0003","name":"Windows","disk":""}}]\'; exit; }}; exec bash {ROOT}/mkosi.extra/usr/bin/crumpet-os-switch "$@"')
        self.program("qml", 'echo "${@: -1}" >> "$AT/shown"; [[ ${@: -1} != "["* ]] || exit 10')
        window = (ROOT / "mkosi.profiles/desk/mkosi.extra/usr/lib/crumpet-os/switch-window").read_text()
        self.assertIn("/usr/lib/qt6/bin/qml", window)
        self.program("window", window.replace("/usr/lib/qt6/bin/qml", "qml"))
        self.env = {**os.environ, "AT": str(self.at), "PATH": f"{self.at}:{os.environ['PATH']}"}

    def program(self, name, lines):
        (self.at / name).write_text("#!/bin/bash\n" + lines)
        (self.at / name).chmod(0o755)

    def run_it(self, *command):
        return subprocess.run(command, env=self.env, capture_output=True, text=True, timeout=30)

    def test_it_restarts_with_the_choice(self):
        done = self.run_it("crumpet-os-switch", "to", "0003")
        self.assertEqual((done.returncode, done.stderr), (0, ""))
        self.assertTrue((self.at / "restarted").exists() and (self.at / "next").exists())

    def test_a_refused_restart(self):
        (self.at / "refuses").touch()
        self.assertNotEqual(self.run_it("crumpet-os-switch", "to", "0003").returncode, 0)
        self.assertTrue((self.at / "done").exists())
        self.assertFalse((self.at / "next").exists())

    def test_stopped_while_it_chooses(self):
        for number in signal.SIGINT, signal.SIGHUP:
            with self.subTest(number):
                for name in "working", "done", "next", "restarted":
                    (self.at / name).unlink(missing_ok=True)
                # A group of its own, as in a terminal: Ctrl-C reaches every program in it.
                it = subprocess.Popen(["crumpet-os-switch", "to", "0003"], env={**self.env, "SLOW": "1"}, start_new_session=True,
                                      preexec_fn=lambda: signal.signal(signal.SIGINT, signal.SIG_DFL))
                until = time.monotonic() + 20
                while not (self.at / "working").exists():
                    self.assertLess(time.monotonic(), until)
                    time.sleep(0.02)
                os.killpg(it.pid, number)
                self.assertEqual(it.wait(20), 1)
                while not (self.at / "done").exists():
                    self.assertLess(time.monotonic(), until)
                    time.sleep(0.02)
                self.assertFalse((self.at / "next").exists())
                self.assertFalse((self.at / "restarted").exists())

    def test_what_the_window_says(self):
        for status, refuses, says in (None, False, None), ("3", False, "gone"), ("1", False, "failed"), ("0", False, "refused"), (None, True, "refused"):
            with self.subTest(says=says, status=status):
                for name in "status", "refuses", "done", "next", "shown":
                    (self.at / name).unlink(missing_ok=True)
                if status:
                    (self.at / "status").write_text(status)
                if refuses:
                    (self.at / "refuses").touch()
                self.run_it("window")
                shown = (self.at / "shown").read_text().splitlines()
                self.assertTrue(shown[0].startswith("["))
                self.assertEqual(shown[1:], [says] if says else [])


unittest.main()
