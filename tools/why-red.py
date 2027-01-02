#!/usr/bin/python3 -I
"""Why a build on GitHub failed, in a few lines. The logs are long, and most of it is pictures written as text.

tools/why-red.py PULL-REQUEST      its newest builds, in the merge queue too: how each is doing, and why it failed
tools/why-red.py COMMIT            the same for one commit
tools/why-red.py ... --all FOLDER  also for those that passed, with logs and pictures kept in FOLDER

Logs and pictures go to a new folder in /tmp unless one is named. Needs "gh", signed in.
Ends with 0 if all passed, 1 if one failed, 3 if none failed but some are still at work.
"""
import base64, json, pathlib, re, subprocess, sys, tempfile

REPOSITORY = "OnCrumpet/Crumpet-OS"
WRONG = re.compile(r"CHECK FAIL|^##\[error\]|(: |fatal )error: |^error: (?!command failed to execute)|undefined reference|CMake Error|\*\*\*(Failed|Exception|Timeout|Not Run)|tests failed|"
                   r"did not finish|^Traceback|^(BAD|FAIL)\b")
PICTURE = re.compile(r"[A-Za-z0-9+/]{20,}={0,2}|[A-Za-z0-9+/]{1,18}={1,2}|")  # a line of one, written as text
AFTER = 3  # What was asked says why in the lines after it.
LINES, WIDE = 60, 240


def gh(path, raw=False):
    done = subprocess.run(["gh", "api", f"repos/{REPOSITORY}/{path}"], capture_output=True)
    if done.returncode and raw and b"HTTP 404" in done.stderr:
        return None  # It was stopped before it had a machine.
    if done.returncode:
        sys.exit(f"GitHub did not answer for {path}: {done.stderr.decode(errors='replace').strip()}")
    return done.stdout.decode(errors="replace") if raw else json.loads(done.stdout)


def split(log):
    """The lines without their times, and the pictures by name."""
    lines, pictures, name, held = [], {}, None, []
    for line in log.splitlines():
        line = re.sub(r"^\ufeff?\d{4}-\d\d-\d\dT[\d:.]+Z ?", "", line)
        line = re.sub(r"\x1b\[[\d;]*m", "", line)
        if begins := re.match(r"##\[group\]PICTURE ([\w.-]+)", line):
            name, held = begins[1], []
        elif name and line.startswith("##["):
            try:
                pictures[pathlib.Path(name).stem + ".jpg"] = base64.b64decode("".join(held), validate=True)
            except ValueError:
                lines += [f"(The picture {name} could not be read.)"] + [one for one in held if not PICTURE.fullmatch(one)]
            name = None
            if not line.startswith("##[endgroup]"): # cut off in the middle of a picture
                lines.append(line)
        elif name:
            held.append(line.strip())
        else:
            lines.append(line)
    if name: # The log ends inside a picture. Its last lines may say why.
        lines += [one for one in held if not PICTURE.fullmatch(one)]
    return lines, pictures


def why(lines):
    """What went wrong, with the lines after it."""
    wanted = set()
    for number, line in enumerate(lines):
        if not WRONG.search(line):
            continue
        wanted.add(number)
        for after in range(number + 1, min(number + 1 + AFTER, len(lines))):
            if lines[after].startswith(("CHECK ", "##[")):
                break
            wanted.add(after)
    return [f"{n + 1}: {lines[n][:WIDE]}" for n in sorted(wanted)]


def main(asked):
    folder, everything = None, False
    if "--all" in asked:
        at = asked.index("--all")
        everything, folder, asked = True, pathlib.Path(*asked[at + 1:at + 2] or sys.exit(__doc__)), asked[:at] + asked[at + 2:]
    if len(asked) != 1 or not re.fullmatch(r"\d{1,6}|[0-9a-f]{7,40}", asked[0]):
        sys.exit(__doc__)
    number = re.fullmatch(r"\d{1,6}", asked[0])
    commits = [gh(f"pulls/{asked[0]}")["head"]["sha"] if number else asked[0]]
    if number:  # The queue builds a commit of its own, which the pull request does not show.
        runs = gh("actions/runs?event=merge_group&per_page=100")["workflow_runs"]
        mine = [run for run in runs if f"/pr-{asked[0]}-" in run["head_branch"]]
        commits += [run["head_sha"] for run in mine[:1]]
    folder = folder or pathlib.Path(tempfile.mkdtemp(prefix="why-red-"))
    states = set()
    for place, commit in enumerate(commits):
        checks = gh(f"commits/{commit}/check-runs?per_page=100")["check_runs"]
        if place:
            # A repair came after it: this says why it was needed, and nothing about how it is now.
            old = mine[0]["created_at"] < newest
            print(f"In the merge queue, {mine[0]['created_at']}{', before the newest change' if old else ''}:")
            there = tell(checks, folder / "queue", everything)
            states |= set() if old else there
            continue
        newest = max((check["started_at"] or "" for check in checks), default="")
        if all(check["conclusion"] == "skipped" for check in checks):
            print(f"{commit[:8]} was not built. A draft never is.")
            states.add("none")
            continue
        states |= tell(checks, folder, everything)
    return 1 if states & {"bad", "none"} else 3 if "working" in states else 0


def tell(checks, folder, everything):
    """Prints how each is doing. Gives which of "bad" and "working" there were."""
    folder.mkdir(parents=True, exist_ok=True)
    states = set()
    for check in sorted(checks, key=lambda one: one["name"]):
        end = check["conclusion"] or check["status"]
        print(f"{check['name']}: {end}")
        working = check["status"] != "completed"
        bad = not working and end not in ("success", "skipped", "neutral")
        states |= {"working"} if working else {"bad"} if bad else set()
        if check["app"]["slug"] != "github-actions" or not (bad or everything and end == "success"):
            continue
        log = gh(f"actions/jobs/{check['id']}/logs", raw=True)
        if log is None:
            print("  It has no log.")
            continue
        lines, pictures = split(log)
        stem = re.sub(r"\W+", "-", check["name"]).strip("-")
        (folder / f"{stem}.log").write_text("\n".join(lines))
        if pictures:
            (folder / stem).mkdir(exist_ok=True)
        for name, picture in pictures.items():
            (folder / stem / name).write_bytes(picture)
        if bad:
            said = why(lines)
            print("\n".join("  " + line for line in said[:LINES]) or "  Nothing in it says why. See the end of the log.")
            if len(said) > LINES:
                print(f"  ... and {len(said) - LINES} lines more like these")
        print(f"  {folder / stem}.log" + (f", {len(pictures)} pictures in {folder / stem}" if pictures else ""))
    return states


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
