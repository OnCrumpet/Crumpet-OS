#!/usr/bin/env python3
"""pages.py PROGRAM REPAIR FONTS: what someone presses, and what the script "repair" is told then."""
import glob, json, os, re, subprocess, sys, tempfile

program, here, fonts = sys.argv[1:]
paper = os.path.join(tempfile.mkdtemp(), "page.ppm")
failed = 0


def answers(lines, size=(1920, 1080)):
    done = subprocess.run([program, "--share", here, "--fonts", fonts, "--picture", *map(str, size), paper],
                          input="\n".join(lines) + "\n", capture_output=True, text=True, check=True)
    return done.stdout.split("\n")[:-1]


def check(what, got, wanted):
    global failed
    if got != wanted:
        failed += 1
        print(f"FAILED {what}: {got}, not {wanted}")


MENU = ["title Repair Crumpet OS", "item one\tStart again", "detail Nothing is changed", "item two\tErase everything", "item cancel\tCancel"]
PIN = ["title Enter the owner PIN", "pin", "item forgot\tForgot the PIN?", "item cancel\tCancel", "show"]
press = lambda *keys: [f"press {key}" for key in keys]
soon, firm = "countdown 60 one\tStarting again in %1", "wait 60 one\tErasing in %1"

check("the first is chosen", answers(MENU + ["show"] + press("ok")), ["one"])
check("the selected one is chosen", answers(MENU + ["select two", "show"] + press("ok")), ["two"])
check("down and OK", answers(MENU + ["show"] + press("down", "ok")), ["two"])
check("the end is the end", answers(MENU + ["show"] + press("up", "up", "ok")), ["one"])
check("back cancels", answers(MENU + ["show"] + press("back")), ["cancel"])
check("back does nothing where nothing can be cancelled", answers(MENU[:4] + ["show"] + press("back")), [])
check("one answer for each page", answers(MENU + ["show"] + press("ok", "ok", "down", "ok")), ["one"])
check("nothing before there is a page", answers(MENU + press("ok")), [])
check("time runs out", answers(MENU + [soon, "show", "later"]), ["one"])
check("a press ends the countdown", answers(MENU + [soon, "show"] + press("down") + ["later"]), [])
check("only choosing ends a wait", answers(MENU + [firm, "show"] + press("down", "up") + ["touch 5 5", "later"]), ["one"])
check("cancelling a wait", answers(MENU + [firm, "show"] + press("back") + ["later"]), ["cancel"])
check("digits", answers(PIN + press(2, 5, 8, 0, "delete", 1) + press("down", "down", "down", "right", "right", "ok")), ["pin 2581"])
check("digits with the arrows", answers(PIN + press("ok", "right", "ok", "down", "ok", "down", "down", "right", "ok")), ["pin 125"])
check("no empty PIN", answers(PIN + press("down", "down", "down", "right", "right", "ok")), [])
check("from the digits to what is below", answers(PIN + press("down", "down", "down", "down", "ok")), ["forgot"])
check("another language", answers(MENU + ["show"] + press("down", "down", "down", "ok", "down", "ok", "ok")), ["language ar", "one"])
check("touch", answers(MENU + ["show", "touch 1300 110"]), ["one"])
check("touch, from right to left", answers(["language ar_EG.UTF-8"] + MENU + ["show", "touch 1300 110", "touch 500 110"]), ["one"])
check("touch on a phone", answers(MENU + ["show", "touch 500 330"], (1080, 2340)), ["one"])

# Every text is there in every language, and there are no others.
with open(f"{here}/repair") as f:
    script = "\n".join(line for line in f if not re.match(r"\s*(#|log|echo)|.*(\|\| log|awk) ", line))
said = {text for text in re.findall(r'"([A-Z][^"$\\]*?)"', script) if text not in ("SCREEN",)}
said |= {"There is no newer version.", "That is not the PIN.", "Too many wrong PINs. Try again in %1 minutes.",
         "Too many wrong PINs. Try again in 1 minute.",
         "The update could not be installed. Nothing was changed.", "Language", "Delete", "English", "Nothing was changed.", "That did not work.",
         "The earlier version is not complete.", "The start files could not be changed.",
         "The update server could not be reached, or its answer was not signed by Crumpet OS."}
for path in sorted(glob.glob(f"{here}/words/*.json")):
    name = os.path.basename(path)
    with open(path, encoding="utf-8") as f:
        raw = f.read()
    words = json.loads(raw)
    check(f"{name} has no \\u", "\\u" in raw, False)
    check(f"{name} is complete", sorted(said - set(words)), [])
    check(f"{name} has nothing old", sorted(set(words) - said), [])
    check(f"{name} keeps every %1", [text for text, other in words.items() if text.count("%1") != other.count("%1")], [])
print("All as it should be." if not failed else f"{failed} failed.")
sys.exit(bool(failed))
