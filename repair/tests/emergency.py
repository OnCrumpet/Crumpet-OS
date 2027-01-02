#!/usr/bin/env python3
"""emergency.py REPAIR: calls for help from the page that asks for the start code, with a pretend screen that presses
what is written here, and a pretend phone. The numbers are invented: no test calls a real one."""
import json, os, re, subprocess, sys, tempfile

here = sys.argv[1]
failed = 0

# Shows nothing. For each page it expects, it writes down what was on it, and gives the answer that belongs to it.
SCREEN = """#!/usr/bin/env python3
import json, os, sys
work = os.path.dirname(os.path.abspath(__file__))
page = []
with open(work + "/plan") as f:
    plan = json.load(f)
seen = open(work + "/seen", "a", buffering=1)
for line in sys.stdin:
    page.append(line.rstrip("\\n"))
    if page[-1] != "show":
        continue
    title = next((one[6:] for one in page if one.startswith("title ")), "")
    if "busy" not in page:
        seen.write(" | ".join(page) + "\\n")
        wanted, answer = plan.pop(0) if plan else ("nothing more", None)
        if title != wanted:
            seen.write(f"WRONG: {title!r} came, not {wanted!r}\\n")
            os.system("pkill -P %d; kill %d" % (os.getppid(), os.getppid()))
            sys.exit()
        if answer:
            print(answer, flush=True)
    elif os.path.exists(work + "/late"):
        # The call is over, and somebody presses what was there until now.
        os.unlink(work + "/late")
        print("end", flush=True)
    page = []
"""
# data: only 4071938265 opens the files.
DATA = """#!/bin/sh
read -r code; [ "$code" = 4071938265 ] || exit 2
"""
# 999000 is the emergency number here. A call goes on until somebody hangs up, or fails as the file "fails" says.
PHONE = """#!/bin/bash
work=$(dirname "$0"); echo "$*" >> "$work/asked"
case $1 in
  numbers) cp "$CRUMPET_LANGUAGE" "$work/language"; sleep .3; echo 999000; echo 999111 ;;
  may) exit 1 ;; # There is no network yet, so it does not know better.
  hang-up) [ ! -e "$work/refuses" ] || { touch "$work/over"; exit 1; }
    [ ! -e "$work/quiet" ] || { rm "$work/quiet"; exit 1; }
    [ ! -e "$work/stuck" ] && touch "$work/over" || rm "$work/stuck" ;;
  call)
    [ "$2" = 999000 ] || exit 2
    echo "dialing $2"
    if [ -e "$work/lost" ]; then until [ -e "$work/over" ]; do sleep .05; done; exit 3; fi
    if [ -e "$work/fails" ]; then why=$(cat "$work/fails"); rm "$work/fails"; echo "failed $why"; exit 3; fi
    echo "ringing $2"; echo "active $(cat "$work/other" 2> /dev/null || echo "$2")"
    until [ -e "$work/over" ]; do sleep .05; done
    rm "$work/over"; [ ! -e "$work/itself" ] || echo unconfirmed; echo ended; touch "$work/late" ;;
esac
"""


def run(plan, phone=True, **files):
    """What was on the pages, what the phone was asked, and how it ended."""
    with tempfile.TemporaryDirectory() as work:
        def write(name, text, mode=0o755):
            with open(f"{work}/{name}", "w") as f:
                f.write(text)
            os.chmod(f"{work}/{name}", mode)
        with open(f"{here}/ask-start-code") as f:
            script, changed = re.subn(r"^here=\S+ run=\S+", f"here={work} run={work}/run", f.read(), flags=re.M)
        assert changed == 1
        write("ask-start-code", script)
        write("crumpet-repair-screen", SCREEN)
        write("data", DATA)
        write("plan", json.dumps(plan))
        for name in "udevadm", "systemctl":
            write(name, "#!/bin/sh\n")
        if phone:
            write("emergency-call", PHONE)
        for name, text in files.items():
            write(name, text)
        try:
            ended = subprocess.run([f"{work}/ask-start-code", "de_DE.UTF-8"], env={**os.environ, "PATH": f"{work}:{os.environ['PATH']}"},
                                   stderr=subprocess.DEVNULL, timeout=20).returncode
        except subprocess.TimeoutExpired:
            ended = "never"
        read = lambda name: open(f"{work}/{name}").read().splitlines() if os.path.exists(f"{work}/{name}") else []
        return read("seen"), read("asked") + read("language"), ended


def check(what, got, wanted):
    global failed
    if got != wanted:
        failed += 1
        print(f"FAILED {what}: {got}, not {wanted}")


CODE, PAD, CALLING, TALKING, SURE, NOT = ("Enter the start code", "Emergency call", "Calling %1\t999000", "In a call with %1\t999000",
                                          "End the call?", "The call did not go through")
opens = (CODE, "pin 4071938265")
# The page also says when it rings.
begins = [(CODE, "emergency"), (PAD, "pin 999000"), (CALLING, None), (CALLING, None)]

seen, asked, ended = run(begins + [(TALKING, "end"), (SURE, "cancel"), (TALKING, "end"), (SURE, "hang-up"), (PAD, "cancel"), opens])
check("a call, and then the code", ended, 0)
check("one call was made, and ended by hand", [one for one in asked if not one.startswith(("numbers", "LANG"))], ["call 999000", "hang-up"])
check("no cheek presses anything during a call", [one for one in seen if "999000" in one.split(" | ")[0] and "rest 5 button" not in one], [])
check("the phone's language tells it the country", asked[-1], "LANG=de_DE.UTF-8")
check("it says which numbers there are", "text Emergency numbers here: %1\t999000, 999111" in seen[1], True)
check("it says that the call is over", "text The call has ended." in seen[-2], True)

seen, asked, ended = run([(CODE, "emergency"), (PAD, "pin 5551234"), ("Calling %1\t5551234", None), (PAD, "cancel"), opens])
check("no other number", (ended, [one for one in asked if one.startswith("call")]), (0, ["call 5551234"]))
check("and it says so", "text That is not an emergency number." in seen[3], True)

seen, asked, ended = run([(CODE, "emergency"), (PAD, "pin 999000"), (CALLING, None), (NOT, "again"), (CALLING, None), (CALLING, None),
                          (TALKING, "end"), (SURE, "hang-up"), (PAD, "cancel"), opens], fails="no-modem")
check("a failed call, and another try", (ended, asked.count("call 999000")), (0, 2))
check("it says that there is no modem", "text This phone found no modem to call with." in seen[3], True)

seen, asked, ended = run(begins + [(TALKING, "end"), (SURE, "hang-up"), (TALKING, "end"), (SURE, "hang-up"), (PAD, "cancel"), opens], stuck="")
check("a call that does not end can be ended again", (ended, asked.count("hang-up")), (0, 2))

seen, asked, ended = run(begins + [("In a call with %1\t999111", "end"), (SURE, "cancel"), ("In a call with %1\t999111", "end"), (SURE, "hang-up"), (PAD, "cancel"), opens], other="999111")
check("it shows the number that was called in the end", ended, 0)

seen, asked, ended = run(begins + [(TALKING, "end"), (SURE, "hang-up"), (PAD, "cancel"), (CODE, "pin 1"), opens], refuses="")
UNSURE = "text The modem did not confirm that the call has ended. Turn the phone off to be sure."
only_unsure = lambda page: UNSURE in page and "text The call has ended." not in page
check("it does not claim that a call is over when the modem refused", (ended, only_unsure(seen[-3])), (0, True))
check("the page with the way to turn it off says so too, also after a wrong code", [UNSURE in one for one in seen[-2:]], [True, True])
seen, asked, ended = run(begins + [(TALKING, "end"), (SURE, "hang-up"), (PAD, "cancel"), opens], itself="")
check("nor when the program that calls was refused", (ended, only_unsure(seen[-2])), (0, True))
seen, asked, ended = run([(CODE, "emergency"), (PAD, "pin 999000"), (CALLING, "end"), (SURE, "hang-up"), (NOT, "cancel"), (PAD, "cancel"), opens], lost="", refuses="")
check("nor when the call did not get through", (ended, UNSURE in seen[-3]), (0, True))
seen, asked, ended = run(begins + [(TALKING, "end"), (SURE, "hang-up"), (TALKING, "end"), (SURE, "hang-up"), (PAD, "cancel"), opens], quiet="")
check("a second yes does not make up for it", (ended, asked.count("hang-up"), only_unsure(seen[-2])), (0, 2, True))

seen, asked, ended = run([(CODE, "pin 1"), opens], phone=False)
check("no button without a phone", (ended, [one for one in seen if "emergency" in one]), (0, []))
print("All as it should be." if not failed else f"{failed} failed.")
sys.exit(bool(failed))
