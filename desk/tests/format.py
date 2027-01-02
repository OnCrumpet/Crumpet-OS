#!/usr/bin/env python3
"""Which drives format-stick offers, what it refuses, and its words. Both udisks and the kernel are made up
here; tools/checks/desk/format.sh formats a pretend stick in the real image."""
import glob, importlib.machinery, importlib.util, json, os, re, subprocess, sys, tempfile, unittest

sys.dont_write_bytecode = True
here = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
loader = importlib.machinery.SourceFileLoader("stick", f"{here}/format/format-stick")
spec = importlib.util.spec_from_loader("stick", loader)
engine = importlib.util.module_from_spec(spec)
loader.exec_module(engine)
D, GB = engine.DISKS, 10**9


class Computer:
    """An internal disk that the system runs from, and a stick that the person opened."""
    def __init__(self, root):
        self.root, self.objects, self.calls, self.fails = root, {}, [], {}
        self.numbers = 0
        self.mounts, self.swaps = [], []
        self.disk("sda", 1, bus="", removable=False, system=True)
        self.disk("sdb", 1, label="HOLIDAYS")
        self.mounts = [("sda1", "/", "ext4"), ("sdb1", "/run/media/crumpet/HOLIDAYS", "vfat")]

    def file(self, path, text):
        os.makedirs(os.path.dirname(f"{self.root}/{path}"), exist_ok=True)
        with open(f"{self.root}/{path}", "w") as f:
            f.write(text)

    def kernel(self, name, inside=""):
        self.numbers += 1
        for path in {f"sys/class/block/{name}", f"sys/class/block/{inside or name}"}:
            self.file(f"{path}/dev", f"8:{self.numbers}\n")
            self.file(f"{path}/diskseq", f"{self.numbers}\n")
            os.makedirs(f"{self.root}/{path}/holders", exist_ok=True)
        self.file(f"dev/{name}", "")

    def disk(self, name, parts, bus="usb", removable=True, system=False, label="", size=32 * GB, **drive):
        self.kernel(name)
        self.file(f"sys/class/block/{name}/removable", f"{int(removable)}\n")
        self.objects[f"/drives/{name}"] = {f"{D}.Drive": {"Removable": removable, "ConnectionBus": bus, "Optical": False,
                                                            "MediaAvailable": True, "Vendor": "Maker", "Model": name, **drive}}
        one = {"Drive": f"/drives/{name}", "HintSystem": system, "HintIgnore": False, "ReadOnly": False, "IdLabel": ""}
        self.objects[f"/blocks/{name}"] = {f"{D}.Block": {**one, "Device": list(f"/dev/{name}\0".encode()), "Size": size}}
        for part in (f"{name}{i + 1}" for i in range(parts)):
            self.kernel(part, f"{name}/{part}")
            self.file(f"sys/class/block/{name}/{part}/partition", "1\n")
            self.objects[f"/blocks/{part}"] = {f"{D}.Block": {**one, "Device": list(f"/dev/{part}\0".encode()), "Size": size, "IdLabel": label},
                                               f"{D}.Partition": {"UUID": f"ID-{part}"}, f"{D}.Filesystem": {"MountPoints": [[47, 0]] if label else []}}

    def opened(self, part, name):
        """What is on this partition was unlocked, and is now another device."""
        self.kernel(name)
        os.makedirs(f"{self.root}/sys/class/block/{part}/holders/{name}", exist_ok=True)

    def ready(self):
        number = engine.Kernel(self.root).number
        # A Btrfs says a number of its own.
        self.file("proc/self/mountinfo", "".join(f"36 1 {number(n) if kind != 'btrfs' else '0:99'} / {at} rw shared:1 - {kind} /dev/{n} rw\n"
                                                 for n, at, kind in self.mounts) + "22 1 0:21 / /proc rw - proc proc rw\n")
        self.file("proc/swaps", "Filename Type Size Used Priority\n" + "".join(f"/dev/{n} partition 1 0 -2\n" for n in self.swaps))

    def bus(self, *what):
        if what[2] == "GetManagedObjects":
            return [self.objects]
        self.calls.append(what)
        if what[2] in self.fails:
            raise engine.No(self.fails[what[2]])


class Case(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.pc = Computer(folder.name)
        engine.kernel = engine.Kernel(folder.name)
        engine.bus = self.pc.bus

    def offered(self):
        self.pc.ready()
        return [one["at"].rsplit("/", 1)[1] for one in engine.sticks(self.pc.objects)]

    def started(self, partition):
        folder = f"{self.pc.root}/sys/firmware/efi/efivars"
        os.makedirs(folder, exist_ok=True)
        with open(f"{folder}/LoaderDevicePartUUID-4a67b082-0a4c-41cf-b6c7-440b29bb8c4f", "wb") as f:
            f.write(b"\6\0\0\0" + f"{partition}\0".encode("utf-16-le"))

    def id(self, name="sdb"):
        return engine.kernel.id(name)


class WhatIsOffered(Case):
    def test_the_stick_and_not_the_computer(self):
        self.assertEqual(self.offered(), ["sdb"])
        stick, = engine.sticks(self.pc.objects)
        self.assertEqual(([part["label"] for part in stick["parts"]], stick["model"], stick["devices"]), (["HOLIDAYS"], "Maker sdb", ["/dev/sdb", "/dev/sdb1"]))

    def test_not_a_second_disk_inside(self):
        self.pc.disk("sdc", 1, bus="", removable=False, system=True)
        self.pc.disk("sdd", 1, system=True)  # Not even if udisks contradicts itself.
        self.pc.disk("sde", 1, bus="", removable=False)
        self.assertEqual(self.offered(), ["sdb"])

    def test_a_disk_on_a_cable(self):
        self.pc.disk("sdc", 2, removable=False)
        self.assertEqual(self.offered(), ["sdb", "sdc"])

    def test_not_the_stick_that_the_system_runs_from(self):
        for place in ("/", "/boot", "/home", "/var/lib/flatpak"):
            self.pc.mounts = [("sdb1", place, "ext4")]
            self.assertEqual(self.offered(), [], place)
        self.pc.mounts = [("sdb", "/", "ext4")]
        self.assertEqual(self.offered(), [])
        self.pc.mounts = [("sdb1", "/var", "btrfs")]
        self.assertEqual(self.offered(), [])
        self.pc.mounts, self.pc.swaps = [], ["sdb1"]
        self.assertEqual(self.offered(), [])
        self.pc.swaps = []
        self.assertEqual(self.offered(), ["sdb"])

    def test_nor_when_it_is_encrypted_there(self):
        self.pc.opened("sdb1", "dm-0")
        self.pc.opened("dm-0", "dm-1")
        os.makedirs(f"{self.pc.root}/dev/mapper")
        os.symlink("../dm-1", f"{self.pc.root}/dev/mapper/root")
        for kind in ("ext4", "btrfs"):
            self.pc.mounts = [("dm-1", "/", kind)]
            self.assertEqual(self.offered(), [], kind)
        self.pc.ready()
        with open(f"{self.pc.root}/proc/self/mountinfo", "w") as f:
            f.write("36 1 0:99 / /var rw - btrfs /dev/mapper/root rw\n")
        self.assertEqual(engine.sticks(self.pc.objects), [])
        self.pc.mounts = [("dm-1", "/run/media/crumpet/secret", "ext4")]
        self.assertEqual(self.offered(), ["sdb"])

    def test_nor_half_of_a_pool(self):
        for member in ("sda1", "sdb1"):
            self.pc.file(f"sys/fs/btrfs/0-1/devices/{member}", "")
        self.assertEqual(self.offered(), [])

    def test_a_memory_card_but_not_what_is_soldered_in(self):
        self.pc.disk("mmcblk0", 1, bus="sdio")
        self.pc.disk("mmcblk1", 1, bus="sdio")
        self.pc.file("sys/class/block/mmcblk0/device/type", "MMC\n")
        self.pc.file("sys/class/block/mmcblk1/device/type", "SD\n")
        self.assertEqual(self.offered(), ["mmcblk1", "sdb"])

    def test_not_a_disk_that_the_maker_wired_to_usb_inside(self):
        def wire(name, says):
            port = f"sys/devices/hub/{name}-port"
            self.pc.file(f"{port}/idVendor", "1209\n")
            self.pc.file(f"{port}/removable", says)
            self.pc.file("sys/devices/hub/idVendor", "1d6b\n")
            self.pc.file("sys/devices/hub/removable", "fixed\n")
            os.makedirs(f"{self.pc.root}/{port}/host/disk")
            os.symlink(f"{self.pc.root}/{port}/host/disk", f"{self.pc.root}/sys/class/block/{name}/device")
        for name, removable, says in (("sdc", False, "fixed\n"), ("sdd", False, "unknown\n"), ("sde", False, "removable\n"), ("sdf", True, "fixed\n")):
            self.pc.disk(name, 1, removable=removable)
            wire(name, says)
        self.assertEqual(self.offered(), ["sdb", "sdd", "sde", "sdf"])
        # Another system on a disk that may be built in, and an install disk that is certainly not.
        self.started("id-SDA1")
        for name in ("sdd", "sde", "sdf"):
            self.pc.objects[f"/blocks/{name}1"][f"{D}.Block"]["HintIgnore"] = True
        self.assertEqual(self.offered(), ["sdb", "sde", "sdf"])

    def test_an_install_stick_but_not_our_own_start_menu(self):
        self.pc.objects["/blocks/sdb1"][f"{D}.Block"]["HintIgnore"] = True
        self.assertEqual(self.offered(), [])  # Nothing tells what this computer started from.
        for started, offered in (("id-SDB1", []), ("id-SDA1", ["sdb"])):
            self.started(started)
            self.assertEqual(self.offered(), offered)
        self.pc.objects["/blocks/sdb"][f"{D}.Block"]["HintIgnore"] = True
        self.assertEqual(self.offered(), [])

    def test_not_when_it_is_two_disks_in_one(self):
        self.pc.objects["/blocks/other"] = {f"{D}.Block": dict(self.pc.objects["/blocks/sdb"][f"{D}.Block"])}
        self.assertEqual(self.offered(), [])

    def test_everything_that_would_be_lost_is_told(self):
        self.pc.disk("sdc", 2)
        self.pc.objects["/blocks/sdc2"][f"{D}.Block"]["IdLabel"] = "TRANSFER"
        self.pc.disk("sdd", 0)
        self.pc.disk("sde", 0)
        self.pc.objects["/blocks/sde"][f"{D}.Block"].update(IdLabel="Live", IdUsage="filesystem")
        self.pc.ready()
        self.assertEqual([[part["label"] for part in one["parts"]] for one in engine.sticks(self.pc.objects)], [["HOLIDAYS"], ["", "TRANSFER"], [], ["Live"]])

    def test_nothing_when_the_kernel_does_not_tell(self):
        self.pc.ready()
        os.remove(f"{self.pc.root}/proc/self/mountinfo")
        self.assertEqual(engine.sticks(self.pc.objects), [])

    def test_no_discs_and_no_empty_readers(self):
        self.pc.disk("sr0", 0, Optical=True)
        self.pc.disk("sdc", 0, MediaAvailable=False)
        self.pc.disk("sdd", 0, size=0)
        self.assertEqual(self.offered(), ["sdb"])


class Formatting(Case):
    def fails(self, word, *what):
        with self.assertRaises(engine.No) as no:
            engine.format_(*what)
        self.assertEqual(str(no.exception), word)

    def test_it_is_closed_first_and_then_erased(self):
        self.pc.ready()
        engine.format_(self.id(), "exfat", "Trip")
        self.assertEqual([(c[0], c[2]) for c in self.pc.calls],
                         [("/blocks/sdb1", "Unmount"), ("/blocks/sdb", "Format"), ("/blocks/sdb", "CreatePartitionAndFormat")])
        self.assertIn("dos", self.pc.calls[1])
        self.assertEqual(self.pc.calls[2][6], "0x07")
        for call in self.pc.calls:  # Nobody has the password that could be asked for.
            self.assertIn(engine.QUIET[0], call)
        self.assertEqual(self.pc.calls[2][-8:], ("exfat", "2", *engine.QUIET, "label", "s", "Trip"))

    def test_a_very_large_one_gets_the_newer_table(self):
        self.pc.disk("sdc", 0, size=4000 * GB)
        self.pc.ready()
        engine.format_(self.id("sdc"), "ext4", "")
        self.assertIn("gpt", self.pc.calls[0])
        self.assertEqual(self.pc.calls[1][6], engine.KINDS["ext4"][2])
        self.assertEqual(self.pc.calls[1][-3:], ("take-ownership", "b", "true"))

    def test_another_stick_in_the_same_port(self):
        self.pc.ready()
        before = self.id()
        self.pc.file("sys/class/block/sdb/diskseq", "77\n")
        self.fails("gone", before, "exfat", "")
        self.assertEqual(self.pc.calls, [])

    def test_never_the_system(self):
        self.pc.ready()
        self.fails("gone", self.id("sda"), "exfat", "")
        self.assertEqual(self.pc.calls, [])

    def test_became_the_system_while_it_was_closed(self):
        self.pc.ready()
        real = self.pc.bus

        def bus(*what):
            if what[2] == "Unmount":
                self.pc.mounts.append(("sdb1", "/mnt", "ext4"))
                self.pc.ready()
            return real(*what)
        engine.bus = bus
        self.fails("gone", self.id(), "exfat", "")
        self.assertEqual([c[2] for c in self.pc.calls], ["Unmount"])

    def test_still_open(self):
        self.pc.ready()
        self.pc.fails["Unmount"] = "target is busy"
        self.fails("busy", self.id(), "exfat", "")
        self.assertEqual([c[2] for c in self.pc.calls], ["Unmount"])

    def test_locked(self):
        self.pc.objects["/blocks/sdb"][f"{D}.Block"]["ReadOnly"] = True
        self.pc.ready()
        self.fails("locked", self.id(), "exfat", "")
        self.assertEqual(self.pc.calls, [])

    def test_it_does_not_work(self):
        self.pc.ready()
        for step in ("Format", "CreatePartitionAndFormat"):
            self.pc.fails = {step: "Input/output error"}
            self.fails("failed", self.id(), "exfat", "")

    def test_one_that_was_unlocked_is_locked(self):
        self.pc.objects["/blocks/dm"] = {f"{D}.Block": {"CryptoBackingDevice": "/blocks/sdb1"}, f"{D}.Filesystem": {"MountPoints": [[47, 0]]}}
        self.pc.objects["/blocks/sdb1"].pop(f"{D}.Filesystem")
        self.pc.ready()
        engine.format_(self.id(), "exfat", "")
        self.assertEqual([c[:1] + c[2:3] for c in self.pc.calls[:3]], [("/blocks/dm", "Unmount"), ("/blocks/sdb1", "Lock"), ("/blocks/sdb", "Format")])

    def test_each_kind_says_what_it_is(self):
        basic, linux = "ebd0a0a2-b9e5-4433-87c0-68b6b72699c7", "0fc63daf-8483-4772-8e79-3d69d8477de4"
        self.pc.disk("sdc", 0, size=4000 * GB)
        self.pc.ready()
        for kind, old, new in (("exfat", "0x07", basic), ("fat", "0x0c", basic), ("ext4", "0x83", linux)):
            for name, number in (("sdb", old), ("sdc", new)):
                engine.format_(self.id(name), kind, "")
                self.assertEqual(self.pc.calls[-1][6], number)

    def test_the_program_says_when_it_did_not_work(self):
        """As the window hears it, with a busctl that fails."""
        with tempfile.TemporaryDirectory() as work:
            with open(f"{work}/busctl", "w") as f:
                f.write("#!/bin/sh\necho no >&2\nexit 1\n")
            os.chmod(f"{work}/busctl", 0o755)
            for what in (["list"], ["format", "sdb:1", "exfat", ""], ["format", "sdb:1", "fat", "Été"]):
                done = subprocess.run([sys.executable, "-I", f"{here}/format/format-stick", *what], env={"PATH": work}, capture_output=True, text=True)
                self.assertEqual(done.returncode, 1, what)
                self.assertEqual(done.stdout, "name\n" if "Été" in what else "no\n")

    def test_names(self):
        for kind, name, good in (("exfat", "Été", True), ("fat", "Été", False), ("fat", "MUSIC 1", True), ("exfat", "a/b", False),
                                 ("exfat", "x" * 12, False), ("ext4", "x" * 16, True), ("ext4", "é" * 9, False), ("exfat", "a\nb", False), ("fat", "", True)):
            self.assertEqual(engine.good_name(kind, name), good, (kind, name))
        self.pc.ready()
        self.fails("name", self.id(), "fat", "Été")


class Words(unittest.TestCase):
    def test_each_language_is_complete(self):
        with open(f"{here}/format/Format.qml", encoding="utf-8") as f:
            needed = sorted(set(re.findall(r'qsTr\("([^"]+)"\)', f.read())))
        self.assertGreater(len(needed), 10)
        languages = {os.path.basename(path)[:-5]: path for path in glob.glob(f"{here}/format/words/*.json")}
        self.assertEqual(sorted(languages), "ar de es fr hi it ja ko pt ru zh".split())
        for language, path in languages.items():
            with open(path, encoding="utf-8") as f:
                self.assertEqual(sorted(json.load(f)), needed, language)

    def test_the_menus_say_what_the_window_says(self):
        title = "Format a stick or memory card"
        for name in ("io.github.oncrumpet.format.desktop", "crumpet-format-stick.desktop"):
            with open(f"{here}/format/{name}", encoding="utf-8") as f:
                there = dict(re.findall(r"^Name(?:\[(\w+)\])?=(.+)$", f.read(), re.M))
            self.assertEqual(there.pop(""), title)
            self.assertEqual(len(there), 11)
            for language, text in there.items():
                with open(f"{here}/format/words/{language}.json", encoding="utf-8") as f:
                    self.assertEqual(json.load(f)[title], text, (name, language))


unittest.main()
