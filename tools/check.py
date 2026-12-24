#!/usr/bin/env python3
"""Starts an image in a virtual machine and checks that it works.

check.py IMAGE EDITION VERSION RESULTS

The image is the one people would get, not one built with "test": the checks are handed over
from outside, as systemd credentials that the virtual machine's firmware carries
(https://systemd.io/CREDENTIALS). They run from memory and leave nothing in the image.
RESULTS gets a picture of each screen and everything the machine said.
"""
import base64, glob, os, subprocess, sys, time

from PIL import Image, ImageOps

# How many times longer everything may take. Without KVM all of it is emulated.
SLOWER = 1 if os.path.exists("/dev/kvm") else 6
LONGEST = 15 * 60 * SLOWER
HERE = os.path.dirname(os.path.abspath(__file__))
image, edition, version, results = sys.argv[1:]
machine = os.path.abspath(os.environ.setdefault("CRUMPET_VM", "/var/tmp/crumpet-check"))
os.makedirs(machine, exist_ok=True)
os.makedirs(results, exist_ok=True)

UNIT = f"""[Unit]
Description=Checks from outside
ConditionPathExists=!/etc/initrd-release
# Without this the target below would wait for the checks, which wait for the target.
DefaultDependencies=no
After=basic.target
[Service]
ImportCredential=crumpet.check
ExecStart=/bin/bash ${{CREDENTIALS_DIRECTORY}}/crumpet.check {edition} {version} {SLOWER}
"""

def checks():
    """The checks, with those that have a file of their own put in."""
    parts = [p for folder in ("all", edition) for p in sorted(glob.glob(f"{HERE}/checks/{folder}/*.sh"))]
    main, line = open(f"{HERE}/check-inside.sh").read(), "\n# PARTS\n"
    if main.count(line) != 1:
        sys.exit("check-inside.sh does not say where the files in checks/ go.")
    return main.replace(line, "\n" + "\n".join(open(p).read() for p in parts) + "\n")


credentials = {
    "crumpet.check": checks(),
    "systemd.extra-unit.crumpet-check.service": UNIT,
    "systemd.unit-dropin.graphical.target": "[Unit]\nWants=crumpet-check.service\n",
}
extra = []
for name, text in credentials.items():
    path = os.path.join(machine, name)
    with open(path, "w") as f:
        f.write(f"io.systemd.credential.binary:{name}={base64.b64encode(text.encode()).decode()}")
    extra += ["-smbios", f"type=11,path={path}"]
# A line of its own to report on: the ordinary serial port gets a sign-in prompt.
report = os.path.join(machine, "report.log")
extra += ["-chardev", f"file,id=check,path={report}", "-device", "virtserialport,chardev=check,name=crumpet.check"]
if edition == "tv":
    # A USB stick with holiday photos on it, for Crumpet Photos.
    stick = os.path.join(machine, "stick.img")
    subprocess.check_call(["rm", "-f", stick])
    subprocess.check_call(["mkfs.fat", "-n", "HOLIDAYS", "-C", stick, "32768"], stdout=subprocess.DEVNULL)
    for number, colours in enumerate((("navy", "orange"), ("darkgreen", "skyblue"), ("maroon", "gold"))):
        photo = os.path.join(machine, f"IMG_{number}.jpg")
        ImageOps.colorize(Image.linear_gradient("L").resize((1600, 1200)), *colours).save(photo)
        subprocess.check_call(["mcopy", "-i", stick, photo, "::"])
    extra += ["-drive", f"if=none,id=stick,format=raw,file={stick}", "-device", "usb-storage,drive=stick,removable=on"]
os.environ["CRUMPET_QEMU"] = " ".join(extra)


def vm(*what):
    subprocess.check_call([sys.executable, f"{HERE}/vm.py", *what])


def picture(name):
    """Takes a picture, and says whether there is anything on it."""
    path = os.path.join(results, f"{name}.png")
    vm("shot", path)
    colours = Image.open(path).convert("RGB").resize((320, 180)).getcolors(320 * 180)
    return len(colours) > 50


vm("start", image, *(("720", "1440") if edition == "phone" else ()))
failed, seen, ended = [], 0, False
stop = time.monotonic() + LONGEST
touched = time.monotonic()
try:
    while not ended and time.monotonic() < stop:
        time.sleep(1)
        # As if someone were there: after five minutes a phone turns its screen off and locks it.
        if time.monotonic() - touched > 60:
            vm("key", "shift")
            touched = time.monotonic()
        with open(report, errors="replace") as f:
            lines = f.read().split("\n")[:-1]  # The last one may be half written.
        for line in (line.strip() for line in lines[seen:]):
            print(line, flush=True)
            if line.startswith("CHECK FAIL "):
                failed.append(line.removeprefix("CHECK FAIL "))
            elif line.startswith("CHECK shot "):
                name = line.removeprefix("CHECK shot ")
                if not picture(name):
                    failed.append(f"the picture of {name} is empty")
            elif line.startswith("CHECK key "):
                vm("key", *line.removeprefix("CHECK key ").split())
            ended = ended or line == "CHECK end"
        seen = len(lines)
    if not ended:
        picture("stuck")
        failed.append(f"the checks did not finish in {LONGEST // 60} minutes")
finally:
    subprocess.call(["cp", report, os.path.join(machine, "serial.log"), results])
    subprocess.call([sys.executable, f"{HERE}/vm.py", "quit"])

for what in failed:
    print(f"::error title={edition}::{what}")
print(f"{edition} {version}: " + (f"{len(failed)} failed" if failed else "all checks passed"))
sys.exit(bool(failed))
