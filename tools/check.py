#!/usr/bin/env python3
"""Starts an image in a virtual machine and checks that it works.

check.py IMAGE EDITION VERSION RESULTS

The image is the one people would get, not one built with "test": the checks are handed over
from outside, as systemd credentials that the virtual machine's firmware carries
(https://systemd.io/CREDENTIALS). They run from memory and leave nothing in the image.
RESULTS gets a picture of each screen and everything the machine said.

A phone gets a modem too, a pretend one (modem.py) on a USB serial adapter. A TV and a desk get ports
for the pretend USB devices of usb/, which the checks plug in and take out.
"""
import base64, glob, gzip, io, os, socket, subprocess, sys, time

from PIL import Image, ImageChops, ImageOps
import functools, http.server, threading

# How many times longer everything may take. Without KVM all of it is emulated.
SLOWER = 1 if os.path.exists("/dev/kvm") else 6
LONGEST = 30 * 60 * SLOWER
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
ExecStart=/bin/bash -c 'zcat "$$CREDENTIALS_DIRECTORY/crumpet.check" > /run/check && exec bash /run/check "$$@"' check {edition} {version} {SLOWER}
"""

def checks():
    """The checks, with those that have a file of their own put in."""
    parts = [p for folder in ("all", edition) for p in sorted(glob.glob(f"{HERE}/checks/{folder}/*.sh"))]
    main, line = open(f"{HERE}/check-inside.sh").read(), "\n# PARTS\n"
    if main.count(line) != 1:
        sys.exit("check-inside.sh does not say where the files in checks/ go.")
    return main.replace(line, "\n" + "\n".join(open(p).read() for p in parts) + "\n")


credentials = {
    # Packed, as all of these together have to fit into 64 kB: with more, the machine starts but never
    # hears of them, and is only "stuck".
    "crumpet.check": gzip.compress(checks().encode()),
    "systemd.extra-unit.crumpet-check.service": UNIT.encode(),
    "systemd.unit-dropin.graphical.target": "[Unit]\nWants=crumpet-check.service\n".encode(),
}
if edition == "phone":
    # ModemManager leaves such adapters alone unless it is told that there is a modem behind one.
    credentials["udev.rules.70-pretend-modem"] = (
        'ATTRS{idVendor}=="0403", ATTRS{idProduct}=="6001", ENV{ID_MM_DEVICE_PROCESS}="1"\n'.encode())
extra = []
if (size := sum(len(name) + len(base64.b64encode(value)) for name, value in credentials.items())) > 60000:
    sys.exit(f"The checks are too large for the machine to receive: {size} of 60000 bytes.")
for name, value in credentials.items():
    path = os.path.join(machine, name)
    with open(path, "w") as f:
        f.write(f"io.systemd.credential.binary:{name}={base64.b64encode(value).decode()}")
    extra += ["-smbios", f"type=11,path={path}"]
# A line of its own to report on: the ordinary serial port gets a sign-in prompt.
report = os.path.join(machine, "report.log")
extra += ["-chardev", f"file,id=check,path={report}", "-device", "virtserialport,chardev=check,name=crumpet.check"]
if edition == "tv":
    # Without a card of its own any other would be welcome to the sound.
    extra += ["-device", "intel-hda", "-audiodev", "none,id=silent", "-device", "hda-output,audiodev=silent"]
    # A USB stick with holiday photos on it, for Crumpet Photos.
    stick = os.path.join(machine, "stick.img")
    subprocess.check_call(["rm", "-f", stick])
    subprocess.check_call(["mkfs.fat", "-n", "HOLIDAYS", "-C", stick, "32768"], stdout=subprocess.DEVNULL)
    for number, colours in enumerate((("navy", "orange"), ("darkgreen", "skyblue"), ("maroon", "gold"))):
        photo = os.path.join(machine, f"IMG_{number}.jpg")
        ImageOps.colorize(Image.linear_gradient("L").resize((1600, 1200)), *colours).save(photo)
        subprocess.check_call(["mcopy", "-i", stick, photo, "::"])
    extra += ["-drive", f"if=none,id=stick,format=raw,file={stick}", "-device", "usb-storage,drive=stick,removable=on"]
# An empty one as large as a real one, for Crumpet Backup. It takes no room here until it is written to.
empty = os.path.join(machine, "empty.img")
subprocess.check_call(["rm", "-f", empty])
subprocess.check_call(["truncate", "-s", "8G", empty])
subprocess.check_call(["mkfs.fat", "-F", "32", "-n", "BACKUP", empty], stdout=subprocess.DEVNULL)
extra += ["-drive", f"if=none,id=empty,format=raw,file={empty}", "-device", "usb-storage,drive=empty,removable=on"]
modem = {name: os.path.join(machine, f"modem.{name}") for name in ("line", "control", "log")}
if edition == "phone":
    extra += ["-chardev", f"socket,id=modem,path={modem['line']},server=on,wait=off", "-device", "usb-serial,chardev=modem"]
has_drawer = edition != "phone"
if has_drawer:
    sys.path.insert(0, f"{HERE}/usb")
    import drawer
    extra += drawer.for_qemu(machine)
    # What the checks plug in as sticks: empty ones, as each system makes them.
    for kind, make in (("exfat", ["mkfs.exfat", "-q", "-L"]), ("ntfs", ["mkntfs", "-q", "-F", "-L"]), ("ext4", ["mkfs.ext4", "-q", "-L"])):
        path = os.path.join(machine, f"{kind}.img")
        subprocess.check_call(["rm", "-f", path])
        subprocess.check_call(["truncate", "-s", "64M", path])
        subprocess.check_call([*make, kind.upper(), path], stdout=subprocess.DEVNULL)
    photos = os.path.join(machine, "photos")  # and what is on the phone
    os.makedirs(photos, exist_ok=True)
    Image.effect_noise((640, 480), 60).save(os.path.join(photos, "holiday.jpg"))
os.environ["CRUMPET_QEMU"] = " ".join(extra)


def vm(*what):
    subprocess.check_call([sys.executable, f"{HERE}/vm.py", *what])


def tiny(name):
    return Image.open(os.path.join(results, f"{name}.png")).convert("RGB").resize((320, 180))


def picture(name):
    """Takes a picture, and says whether there is anything on it."""
    path = os.path.join(results, f"{name}.png")
    vm("shot", path)
    image = Image.open(path).convert("RGB")
    # Also in the log, small, as not everyone who reads that can get at the results.
    small = io.BytesIO()
    image.resize((image.width * 540 // image.height, 540)).save(small, "JPEG", quality=60)
    text = base64.b64encode(small.getvalue()).decode()
    print(f"::group::PICTURE {os.path.basename(path)}, small, in base64", *(text[i:i + 1000] for i in range(0, len(text), 1000)), "::endgroup::", sep="\n", flush=True)
    colours = tiny(name).getcolors(320 * 180)
    # QEMU writes on black that the screen is off, which has many greys but is nearly all black.
    black = sum(count for count, colour in colours if max(colour) < 8)
    return len(colours) > 50 and black < 0.995 * 320 * 180


def differ(one, other, share=0.3):
    """Whether two pictures show something else, not only another time on the clock: in more than this share of them."""
    changed = ImageChops.difference(tiny(one), tiny(other)).convert("L").point(lambda grey: 255 * (grey > 12))
    return changed.histogram()[255] > share * 320 * 180


ACCENT = (0xf0, 0xa0, 0x70)  # repair/src/page.cpp


def chosen_key():
    """Where the digit 1 is on the page that asks for the start code, as it is the one that is lit: a large box of that
    colour, a third as wide as the screen. None if that page is not there."""
    path = os.path.join(results, "start-code-now.png")
    vm("shot", path)
    image = Image.open(path).convert("RGB")
    lit = ImageChops.difference(image, Image.new("RGB", image.size, ACCENT)).convert("L").point(lambda grey: 255 * (grey < 3))
    # Only where the keys are: dots and bars have the colour too.
    for top in range(0, image.height - 60, 10):
        box = lit.crop((0, top, image.width, top + 40)).getbbox()
        if box and 0.2 < (box[2] - box[0]) / image.width < 0.4 and box[3] - box[1] == 40:
            whole = lit.crop((0, top, image.width, min(image.height, top + image.height // 8))).getbbox()
            return box[0], top + whole[1], box[2] - box[0], whole[3] - whole[1], image.size
    return None


def type_start_code(code):
    """With a finger, where the files of the phone are still locked and nothing inside can report."""
    end = time.monotonic() + 300 * SLOWER

    def page(before=None):
        while time.monotonic() < end:
            time.sleep(2)
            if (key := chosen_key()) and key != before:
                return key
        raise TimeoutError

    def types(digits, key):
        x, y, w, h, (width, height) = key
        gap = width * 8 / 620
        for digit in [*digits, "ok"]:
            at = "123456789.0o".index(digit[0])
            vm("tap", *(f"{100 * place:.2f}" for place in ((x + w / 2 + at % 3 * (w + gap)) / width, (y + h / 2 + at // 3 * (h + gap)) / height)))
            time.sleep(0.3 * SLOWER)

    try:
        key = page()
        picture("start-code")
        types("1111111111", key)
        # It says that this was wrong, which moves the keys down.
        types(code, page(key))
    except TimeoutError:
        picture("start-code")
        failed.append("the page for the start code did not come, or did not say that a code was wrong")


def ask_modem(command):
    with socket.socket(socket.AF_UNIX) as s:
        s.connect(modem["control"])
        s.sendall(command.encode() + b"\n")


def modem_did(what):
    """Whether this got as far as the modem, now or in a moment."""
    end = time.monotonic() + 20 * SLOWER
    while time.monotonic() < end:
        with open(modem["log"]) as f:
            if what in f.read().split("\n"):
                return True
        time.sleep(0.5)
    return False


def contrast(picture):
    """How much each pixel differs from the one beside it. Blurring lowers this, sharpening raises it."""
    beside = ImageChops.difference(picture.crop((1, 0, *picture.size)), picture.crop((0, 0, picture.width - 1, picture.height)))
    grey = beside.convert("L").histogram()
    return sum(value * value * count for value, count in enumerate(grey)) / sum(grey)


def apart(one, other):
    """How far two pictures are from each other, on average, of 255."""
    grey = ImageChops.difference(one, other).convert("L").histogram()
    return sum(value * count for value, count in enumerate(grey)) / sum(grey)


def sharpened(one, plain):
    """Whether one is the same picture as plain, only sharper: a little different, and not blurred. Each
    quarter for itself, or half a picture would do. Seen from afar, at a fourth of the size, sharper lines
    hardly show, but a picture that is moved, darker or of other colours does. The limits lie between
    what the filters give (3.2 and 1.2) and what faults put in on purpose gave (4.5 or 1.7)."""
    one_picture, plain_picture = (Image.open(os.path.join(results, f"{name}.png")).convert("RGB") for name in (one, plain))
    w, h = plain_picture.width // 2, plain_picture.height // 2
    good = one_picture.size == plain_picture.size
    for x, y in ((0, 0), (w, 0), (0, h), (w, h)):
        ours, theirs = (whole.crop((x, y, x + w, y + h)) for whole in (one_picture, plain_picture))
        near, afar = apart(ours, theirs), apart(ours.reduce(4), theirs.reduce(4))
        sharper = contrast(ours) / max(contrast(theirs), 0.01)
        print(f"{one} from {x},{y} differs from {plain} by {near:.2f} of 255, from afar by {afar:.2f}, and has {sharper:.2f} times the contrast")
        good = good and near < 4 and afar < 1.5 and sharper > 1.05
    return good


class Page(http.server.SimpleHTTPRequestHandler):
    """Gives video.html to the virtual machine, which sees this one as 10.0.2.2. It is also how the
    page, the machine and this program wait for each other: /say/WORD keeps a word, /said/WORD answers
    200 once it was said, and /taken/NAME once there is a picture of that name."""
    words, began = set(), time.time()

    def do_GET(self):
        what, _, name = self.path[1:].partition("/")
        if what not in ("say", "said", "taken"):
            return super().do_GET()
        if what == "say":
            self.words.add(name)
        there = name in self.words
        if what == "taken":
            try:
                path = os.path.join(results, os.path.basename(name) + ".png")
                Image.open(path).load()
                there = os.path.getmtime(path) >= self.began  # Not one of an earlier run.
            except OSError:
                pass  # Not there yet, or half written.
        self.send_response(200 if there else 404)
        self.send_header("Content-Length", "0")
        self.end_headers()

    def log_message(self, *_):
        pass


page = http.server.ThreadingHTTPServer(("127.0.0.1", 8001), functools.partial(Page, directory=HERE))
threading.Thread(target=page.serve_forever, daemon=True).start()

def usb(words):
    """What the checks want done with the pretend devices. Returns what went wrong, if anything. "vainly" in
    front: the machine is not to take it, and that is what goes wrong otherwise."""
    if words.startswith("vainly "):
        wrong = usb(words.removeprefix("vainly "))
        return None if wrong and "did not take" in wrong else wrong or "it was taken"
    what, name, *rest = words.split()
    if what == "plug":
        if rest and rest[0] not in ("exfat.img", "ntfs.img", "ext4.img", "photos"):
            return f"there is no file {rest[0]}"
        rest = [os.path.join(machine, rest[0])] if rest else []
    elif what == "did":
        rest = [rest[0], str(10 * SLOWER)]
    try:
        drawer.ask(machine, what, name, *rest)
    except (ValueError, OSError) as wrong:
        return str(wrong)


vm("start", image, *(("720", "1440") if edition == "phone" else ()))
if edition == "phone":
    open(modem["log"], "w").close()
    subprocess.Popen([sys.executable, f"{HERE}/modem.py", modem["line"], modem["control"], modem["log"]])
if has_drawer:
    subprocess.Popen([sys.executable, f"{HERE}/usb/drawer.py", machine, "open", str(20 * SLOWER)])
failed, seen, ended, hands_on = [], 0, False, True
stop = time.monotonic() + LONGEST
touched = time.monotonic()
try:
    while not ended and time.monotonic() < stop:
        time.sleep(1)
        # As if someone were there: after five minutes a phone turns its screen off and locks it.
        if hands_on and time.monotonic() - touched > 60:
            vm("key", "shift")
            touched = time.monotonic()
        with open(report, errors="replace") as f:
            lines = f.read().split("\n")[:-1]  # The last one may be half written.
        for line in (line.strip() for line in lines[seen:]):
            print(line, flush=True)
            if line.startswith("CHECK FAIL "):
                failed.append(line.removeprefix("CHECK FAIL "))
            elif line.startswith("CHECK sharpened "):
                one, plain = line.split()[2:]
                if not sharpened(one, plain):
                    failed.append(f"{one} is not {plain} made sharper")
            elif line.startswith("CHECK shot "):
                name = line.removeprefix("CHECK shot ")
                there = picture(name)
                # KWin calls a screen on once it was asked to light it, and lights it with the next thing it draws. The
                # emulated phone twice drew nothing for a minute while it rang. A touch makes it draw. The log keeps
                # that it took one, and with KVM, where it never happened, a dark screen stays a failure.
                if not there and edition == "phone" and SLOWER > 1:
                    print(f"The screen was dark for {name}. Touching it, and looking again.", flush=True)
                    vm("tap", "50", "75")
                    for _ in range(4):
                        if not there:
                            time.sleep(5)
                            there = picture(name)
                if not there:
                    failed.append(f"the picture of {name} is empty")
            elif line.startswith("CHECK key "):
                vm("key", *line.removeprefix("CHECK key ").split())
            elif line.startswith("CHECK tap "):
                vm("tap", *line.removeprefix("CHECK tap ").split())
            elif line in ("CHECK hands off", "CHECK hands on"):
                hands_on, touched = line.endswith("on"), time.monotonic()
            elif line.startswith("CHECK differ "):
                one, other, *share = line.split()[2:]
                if not differ(one, other, *map(float, share)):
                    failed.append(f"the pictures of {one} and {other} show the same")
            elif line.startswith("CHECK alike "):
                one, other = line.split()[2:]
                if differ(one, other):
                    failed.append(f"the pictures of {one} and {other} do not show the same")
            elif line.startswith("CHECK start-code "):
                hands_on = False  # A key could wake the page or hide what it says.
                type_start_code(line.removeprefix("CHECK start-code "))
                hands_on, touched = True, time.monotonic()
            elif line.startswith("CHECK modem "):
                ask_modem(line.removeprefix("CHECK modem "))
            elif line.startswith("CHECK modem-did "):
                what = line.removeprefix("CHECK modem-did ")
                if not modem_did(what):
                    print(f"The modem never saw: {what}", flush=True)
                    failed.append(f"the modem never saw: {what}")
            elif line.startswith("CHECK usb "):
                words = line.removeprefix("CHECK usb ")
                if wrong := usb(words):
                    print(f"USB: {wrong}", flush=True)
                    failed.append(f"the pretend USB devices: {words}: {wrong}")
            ended = ended or line == "CHECK end"
        seen = len(lines)
    if not ended:
        picture("stuck")
        failed.append(f"the checks did not finish in {LONGEST // 60} minutes")
finally:
    subprocess.call(["cp", report, os.path.join(machine, "serial.log"), *([modem["log"]] if edition == "phone" else []), results])
    subprocess.call([sys.executable, f"{HERE}/vm.py", "quit"])
    if has_drawer:
        subprocess.call([sys.executable, f"{HERE}/usb/drawer.py", machine, "close"])

for what in failed:
    print(f"::error title={edition}::{what}")
print(f"{edition} {version}: " + (f"{len(failed)} failed" if failed else "all checks passed"))
sys.exit(bool(failed))
