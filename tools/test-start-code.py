#!/usr/bin/env python3
"""Checks the start code of a phone, with the real cryptsetup on a file: that only the code and the recovery key open
what it locks, and that nobody is locked out and nothing stays open when the power goes at any step.

What stands between is the real "data", "start-code" and "ask-start-code". Made up are the disk's table, the screen and
whoever sits at it. Keys are made quicker to guess here than on a phone, but for one check that looks at that.
"""
import json, os, re, shutil, subprocess, sys, tempfile

top = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
work = tempfile.mkdtemp()
part, mapper, run = f"{work}/part", f"{work}/mapper", f"{work}/run"
path = os.environ["PATH"] + ":/usr/sbin:/sbin"
real = shutil.which("cryptsetup", path=path) or sys.exit("cryptsetup is missing.")
failed = 0
for folder in "bin", "lib", "mapper", "run":
    os.mkdir(f"{work}/{folder}")


def program(name, text):
    with open(f"{work}/{name}", "w") as f:
        f.write(text)
    os.chmod(f"{work}/{name}", 0o755)


# While there is a "bad", the disk has a spot that cannot be read: cryptsetup gives up there, and not on a copy.
# What is in "cut" kills whoever runs it, as when the power goes: "3 before" or "3 after" is the third change to the
# keys, and "3 fails" only fails.
program("bin/cryptsetup", f'''#!/bin/bash
args=() opens= name=
echo "$*" >> {work}/did
for a; do case $a in
  524288) args+=(32768 --pbkdf-force-iterations 4) ;;
  *) args+=("$a") ;;
esac; done
[ "$1" != --batch-mode ] || what=$2; what=${{what:-$1}}
[ "$what" != status ] || {{ echo "  device:  {part}"; exit; }}
if [ -e {work}/bad ] && [[ $what == @(open|luksDump) && $* == *" {part}"* && " $* " != *" --header "* ]]; then exit 1; fi
if [ "$what" = open ] && [[ " $* " != *" --test-passphrase "* ]]; then
  opens=yes; unset 'args[-1]'; args+=(--test-passphrase)
fi
case $what in luksAddKey | luksKillSlot | token)
  n=$(($(cat {work}/count) + 1)); echo $n > {work}/count
  read -r at when < {work}/cut
  if [ "$at" = $n ]; then
    [ "$when" != fails ] || exit 1
    [ "$when" != before ] || {{ kill -9 $PPID; exit 9; }}
  fi ;;
esac
{real} "${{args[@]}}"; ok=$?
[ "${{at:-}}" != "${{n:-no}}" ] || [ "$when" != after ] || kill -9 $PPID
[ $ok != 0 ] || [ -z "$opens" ] || touch {mapper}/crumpet-data
exit $ok
''')
table = json.dumps({"partitiontable": {"partitions": [{"name": "crumpet-data", "node": part}]}})
program("bin/sfdisk", f"#!/bin/bash\necho '{table}'\n")
program("bin/findmnt", "#!/bin/bash\necho /dev/disk1\n")
program("bin/lsblk", "#!/bin/bash\necho disk\n")
for name, ends in ("systemctl", f"[[ $* != *crumpet-os-reset* ]] || {{ echo Not now. > {run}/error; exit 1; }}"), ("systemd-notify", ""), ("udevadm", ""), ("mount", ""), ("umount", ""), ("bootctl", "exit 1"):
    program(f"bin/{name}", f"#!/bin/bash\necho {name} $* >> {work}/did\n{ends}\n")
# The right PIN and whose it is are in "pin".
program("lib/protect", f"#!/bin/bash\ngrep -qxF \"$*:$(cat)\" {work}/pin || {{ echo 'That is not the PIN.'; exit 1; }}\n")
program("bin/systemd-ask-password", f"#!/bin/bash\nIFS= read -r line < {work}/typed || exit 1; sed -i 1d {work}/typed; echo \"$line\"\n")
# Somebody at the screen: for each page, an answer from "typed". What the pages said is in "pages".
program("lib/crumpet-repair-screen", f'''#!/bin/bash
[ ! -e {work}/no-screen ] || exit 3
busy=
while read -r line; do
  echo "$line" >> {work}/pages
  case $line in
    busy*) busy=yes ;;
    show) [ -z "$busy" ] || {{ busy=; continue; }}
      IFS= read -r answer < {work}/typed || exit; sed -i 1d {work}/typed; echo "$answer" ;;
  esac
done
''')


def copy(source, name, *changes):
    with open(f"{top}/{source}") as f:
        text = f.read()
    for old, new in (("/dev/mapper", mapper), ("/run/crumpet-os", run), ("/usr/lib/crumpet-os", f"{work}/lib"), *changes):
        text = text.replace(old, new)
    program(f"lib/{name}", text)


copy("mkosi.extra/usr/lib/crumpet-os/data", "data", ("[ -b ", "[ -f "), ("iflag=direct ", ""))
copy("repair/ask-start-code", "ask-start-code", ("/sys/firmware/efi/efivars", work))
with open(f"{work}/LoaderDevicePartUUID-4a67b082-0a4c-41cf-b6c7-440b29bb8c4f", "wb") as f:
    f.write(b"\0\0\0\0" + "ABC-1\0".encode("utf-16-le"))
copy("mkosi.profiles/phone/mkosi.extra/usr/lib/crumpet-os/start-code", "start-code", ("/etc/locale.conf", f"{work}/locale.conf"),
     ("/var/lib/crumpet-os", f"{work}/pins"))
with open(f"{work}/locale.conf", "w") as f:
    f.write("LANG=de_DE.UTF-8\n")
environment = {**os.environ, "PATH": f"{work}/bin:{path}"}


def put(name, text):
    with open(f"{work}/{name}", "w") as f:
        f.write(text)


def check(what, got, wanted=True):
    global failed
    failed += got != wanted
    print("ok   " if got == wanted else "FAIL ", what, "" if got == wanted else f": {got!r}, not {wanted!r}")


def edition(name):
    put("lib/edition", name + "\n")


def cut(how="no"):
    put("count", "0\n")
    put("cut", how + "\n")


def fresh():
    """As "data" makes it at the first start."""
    with open(part, "wb") as f:
        f.truncate(20 << 20)
    quick = ["--pbkdf", "pbkdf2", "--pbkdf-force-iterations", "1000"]
    subprocess.run([real, "luksFormat", "-q", "--type", "luks2", *quick, "--key-file", "-", part], input=b"crumpet", check=True)
    put("word", "crumpet")
    subprocess.run([real, "luksAddKey", "-q", *quick, "--key-file", f"{work}/word", part, f"{work}/word"], check=True)
    cut()


def request(**what):
    done = subprocess.run([f"{work}/lib/start-code", "serve"], input=json.dumps(what) + "\n", capture_output=True, text=True, env=environment)
    return json.loads(done.stdout) if done.stdout else None


def data(*what, typed=""):
    """How it ended. Afterwards it is closed again."""
    for name in os.listdir(mapper):
        os.unlink(f"{mapper}/{name}")
    done = subprocess.run([f"{work}/lib/data", *what], input=typed, capture_output=True, text=True, env=environment)
    return done.returncode, os.listdir(mapper) == ["crumpet-data"]


def opens(secret):
    return subprocess.run([real, "open", "--test-passphrase", "--key-file", "-", part], input=secret.encode(), capture_output=True).returncode == 0


def keys():
    about = json.loads(subprocess.check_output([real, "luksDump", "--dump-json-metadata", part]))
    return sorted(slot["kdf"]["type"] for slot in about["keyslots"].values()), list(about["tokens"].values())


def start(*typed):
    put("typed", "".join(line + "\n" for line in typed))
    put("pages", "")
    put("did", "")
    return data("open")


def said(name, what):
    with open(f"{work}/{name}") as f:
        return what in f.read()


CODE, OTHER = "4071938265", "90210774613"
edition("phone")
fresh()
check("without a code it says so", request(status=True), {"mode": "open"})
check("and nobody is asked at the start", (start(), said("pages", "title")), ((0, True), False))
for bad, why in (("407193826", "at least 10"), ("40719x8265", "at least 10"), ("4" * 30, "at least 10"), ("", "at least 10"), ("1111111111", "easy"),
                 ("1234567890", "easy"), ("0987654321", "easy"), ("1212121212", "easy"), ("2580258025", "easy"), ("1234512345", "easy"), ("1122334455", "easy"), ("1234567899", "easy"), ("1234554321", "easy")):
    check(f"{bad or 'nothing'} is not taken", why in request(mode="ask", code=bad).get("error", ""))
edition("tv")
check("only on a phone", "Only a phone" in request(mode="ask", code=CODE)["error"])
edition("phone")
check("none of these changed anything", keys(), (["pbkdf2", "pbkdf2"], []))

put("did", "")
recovery = request(mode="ask", code=CODE)["recovery"]
check("there is a recovery key", len(recovery) == 30 and recovery.isdigit())
check("they are slow to guess", said("did", "--pbkdf argon2id --pbkdf-memory 524288") and keys()[0] == ["argon2id"] * 3)
check("neither is an argument of a program", said("did", CODE) or said("did", recovery), False)
check("what everybody knows opens nothing any more", opens("crumpet"), False)
check("it says that there is a code", request(status=True), {"mode": "ask"})
check("the code opens it", data("try", typed=CODE + "\n"), (0, True))
check("the recovery key opens it, as it was written down", data("try", typed=" ".join(recovery[i:i + 5] for i in range(0, 30, 5)) + "\n"), (0, True))
check("a wrong code does not", data("try", typed=OTHER + "\n"), (2, False))
check("nor a wrong recovery key", data("try", typed="1" * 30 + "\n"), (2, False))
check("nor nothing", data("try", typed="\n"), (2, False))

check("the page at the start takes the code", start("pin " + CODE), (0, True))
check("a slow person is not taken for a start that is stuck", os.path.exists(f"{run}/asked") and said("did", "start --no-block crumpet-os-deadline-unlocked.timer"))
check("the page knows the language", said("pages", "language de_DE.UTF-8"))
check("it asks again after a wrong one", (start("pin 1", "pin " + CODE), said("pages", "text That is not the start code.")), ((0, True), True))
check("it takes the recovery key", start("forgot", "recovery", "pin 2", "pin " + recovery), (0, True))
check("  and says when it was wrong", said("pages", "text That is not the recovery key."))
check("nobody can go past it", start("forgot", "cancel", "forgot", "recovery", "cancel", "cancel", "pin 3"), (1, False))
start("forgot", "erase", "cancel", "cancel")
check("erasing is asked about first", said("did", "crumpet-os-reset"), False)
start("forgot", "erase", "yes", "cancel", "cancel")
check("and can be cancelled for an hour", (said("pages", "wait 3600 go"), said("did", "crumpet-os-reset")), (True, False))
os.makedirs(run, exist_ok=True)
start("forgot", "erase", "yes", "go", "cancel", "cancel")
with open(f"{work}/did") as f:
    did = [line.strip() for line in f if line.startswith(("mount", "umount")) or "crumpet-os-reset" in line]
at = "/efi" if os.path.isdir("/efi") else "/boot"
check("then it erases, with the start files where it looks for them", did,
      [f"mount -t vfat -o umask=0077 /dev/disk/by-partuuid/abc-1 {at}", "systemctl start --job-mode=ignore-dependencies crumpet-os-reset.service", f"umount {at}"])
check("  and says why that did not work", said("pages", "text Not now."))
with open(f"{work}/pages") as f:
    check("  and nobody can miss it for an hour", "rest" in f.read().split("wait 3600 go")[1].split("show")[0], False)
open(f"{work}/bad", "w").close()
check("a bad spot does not hide that there is a code", start("pin " + CODE), (0, True))
check("  nor is a wrong one right there", data("try", typed=OTHER + "\n"), (2, False))
os.unlink(f"{work}/bad")
open(f"{work}/no-screen", "w").close()
check("without a screen it asks in letters", start("12", "", CODE), (0, True))
os.unlink(f"{work}/no-screen")
environment["CRUMPET_ASK_NOBODY"] = "yes"
check("the repair screen is not asked behind its back", (start("pin " + CODE), said("pages", "title")), ((1, False), False))
del environment["CRUMPET_ASK_NOBODY"]

before = keys()
check("a wrong old code changes nothing", (request(mode="ask", code=OTHER, old="5555512345"), keys() == before), ({"error": "That is not the start code."}, True))
check("nor does none", "error" in request(mode="open") and "error" in request(mode="ask", code=OTHER) and keys() == before)
newer = request(mode="ask", code=OTHER, old=recovery)["recovery"]
check("who forgot the code can choose another", [opens(one) for one in (OTHER, newer, CODE, recovery, "crumpet")], [True, True, False, False, False])
check("it can be switched off", (request(mode="open", old=OTHER), keys(), opens("crumpet"), opens(OTHER), opens(newer)), ({}, (["pbkdf2", "pbkdf2"], []), True, False, False))
check("and nobody is asked then", start(), (0, True))
open(f"{work}/bad", "w").close()
check("  and a bad spot is still no matter", start(), (0, True))
os.unlink(f"{work}/bad")

# Whoever chooses a code and tells nobody has as good as erased the phone.
fresh()
put("pin", "check lock-screen:2580\ncheck:1357\n")
for folders, pins, wrong, right in ((("lock-screen",), ["lock-screen"], ("", "1357"), "2580"), (("protection",), ["system"], ("", "2580"), "1357"),
                                    (("lock-screen", "protection"), ["system", "lock-screen"], ("", "1357", "2580", "2580\n1357", "1357\n1111"), "1357\n2580")):
    fresh()
    for folder in folders:
        os.makedirs(f"{work}/pins/{folder}")
        put(f"pins/{folder}/mode", "ask\n")
    check(f"a first code needs {' and '.join(pins)}", (request(status=True), [request(mode="ask", code=CODE, old=one) for one in wrong], keys()),
          ({"mode": "open", "pins": pins}, [{"error": "That is not the PIN."}] * len(wrong), (["pbkdf2", "pbkdf2"], [])))
    check("  and takes what is right", "recovery" in request(mode="ask", code=CODE, old=right))
    if len(pins) == 1:
        shutil.rmtree(f"{work}/pins")
check("  the code itself is enough for another", "recovery" in request(mode="ask", code=OTHER, old=CODE))
shutil.rmtree(f"{work}/pins")

# The files are on the way to another place, which has the keys of now.
fresh()
was, place = keys(), f"{mapper}/crumpet-place"
open(place, "w").close()
check("while the files move there is no new code", request(mode="ask", code=CODE).get("error", "")[:21], "Your files are moving")
check("  and the keys stay as they are", keys(), was)
os.unlink(place)

# Two at once: the second finds the code of the first.
fresh()
both = [subprocess.Popen([f"{work}/lib/start-code", "serve"], stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, text=True, env=environment) for _ in range(2)]
for one, code in zip(both, (CODE, OTHER)):
    one.stdin.write(json.dumps({"mode": "ask", "code": code}) + "\n")
    one.stdin.flush()
answers = [json.loads(one.communicate()[0]) for one in both]
check("of two at once, one is told that there is a code now", sorted(answer.get("error", "") for answer in answers), ["", "That is not the start code."])

# What the programs on the screen know it by.
with open(f"{top}/phone/src/startcode.cpp") as f, open(f"{top}/home/setup/Setup.qml") as g:
    known = re.findall(r'\{u"([^"]+)"_s, *tr\(|\{u"([^"]+)"_s,\n|why == "([^"]+)"', f.read()) + [("", "", one) for one in re.findall(r'why === "(That code[^"]+)"', g.read())]
spoken = "".join(open(f"{top}/{name}").read() for name in ("mkosi.profiles/phone/mkosi.extra/usr/lib/crumpet-os/start-code", "mkosi.profiles/phone/mkosi.extra/usr/bin/crumpet-os-start-code"))
check("they know it by the words that it says", (len(known) >= 6, [one for found in known for one in found if one and one not in spoken]), (True, []))

# The power goes, or the disk fails, at each change to the keys.
fresh()
with open(part, "rb") as f:
    never = f.read()
request(mode="ask", code=CODE)
with open(part, "rb") as f:
    locked = f.read()
for what, disk, changes, asked in (("choosing one", never, 6, {"mode": "ask", "code": CODE}), ("changing it", locked, 7, {"mode": "ask", "code": OTHER, "old": CODE}),
                                   ("switching it off", locked, 6, {"mode": "open", "old": CODE})):
    for how in "before", "after", "fails":
        for number in range(1, changes + 1):
            with open(part, "wb") as f:
                f.write(disk)
            cut(f"{number} {how}")
            answer = request(**asked)
            with open(f"{work}/count") as f:
                reached = int(f.read()) >= number
            cut()
            left = request(status=True).get("left")
            # Whoever comes next tries the code that they know now, and else the one of before.
            worked = start(f"pin {asked.get('code') or CODE}", f"pin {CODE}")
            kinds, tokens = keys()
            # From the token on it counts, and a key that stays is no reason to say otherwise.
            counts = bool(keys()[1]) and opens(asked["code"]) if "code" in asked else not keys()[1]
            right = reached and worked == (0, True) and (answer is None if how != "fails" else ("error" in answer) != counts)
            check_left = not (answer or {}).get("left") or left
            right = right and check_left and (how != "fails" or "recovery" not in (answer or {}) or answer.get("left") is True)
            # Either it asks, and then only for what was chosen, or it does not.
            right = right and opens("crumpet") != bool(tokens) and (not tokens or kinds == ["argon2id"] * 3)
            check(f"{what}, {how} change {number}", right)
    with open(part, "wb") as f:
        f.write(disk)
    cut("no")
    request(**asked)
    with open(f"{work}/count") as f:
        check(f"{what} takes as many changes as were tried", int(f.read()), changes)

shutil.rmtree(work)
print("All as it should be." if not failed else f"{failed} failed.")
sys.exit(bool(failed))
