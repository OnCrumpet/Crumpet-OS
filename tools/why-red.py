#!/usr/bin/python3 -I
"""Why a build on GitHub failed, in a few lines. The logs are long, and most of it is pictures written as text.

tools/why-red.py PULL-REQUEST      its newest builds: how each is doing, and why it failed
tools/why-red.py COMMIT            the same for one commit
tools/why-red.py ... --all FOLDER  also for those that passed, with logs and pictures kept in FOLDER

Logs and pictures go to a new folder in /tmp unless one is named. Needs "gh", signed in.
"""
import base64, binascii, json, pathlib, re, subprocess, sys, tempfile

REPOSITORY = "OnCrumpet/Crumpet-OS"
WRONG = re.compile(r"CHECK FAIL|^##\[error\]|(: |fatal )error: |^error: (?!command failed to execute)|undefined reference|CMake Error|\*\*\*(Failed|Exception|Timeout|Not Run)|tests failed|"
                   r"did not finish|^Traceback|^(BAD|FAIL)\b")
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
        elif name and line.startswith("##[endgroup]"):
            try:
                pictures[pathlib.Path(name).stem + ".jpg"] = base64.b64decode("".join(held), validate=True)
            except binascii.Error:
                lines.append(f"(The picture {name} could not be read.)")
            name = None
        elif name:
            held.append(line.strip())
        else:
            lines.append(line)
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
    commit = gh(f"pulls/{asked[0]}")["head"]["sha"] if re.fullmatch(r"\d{1,6}", asked[0]) else asked[0]
    checks = gh(f"commits/{commit}/check-runs?per_page=100")["check_runs"]
    if not checks:
        sys.exit(f"{commit[:8]} has no builds. A draft is not built.")
    folder = folder or pathlib.Path(tempfile.mkdtemp(prefix="why-red-"))
    folder.mkdir(parents=True, exist_ok=True)
    failed = False
    for check in sorted(checks, key=lambda one: one["name"]):
        end = check["conclusion"] or check["status"]
        print(f"{check['name']}: {end}")
        bad = end not in ("success", "skipped", "neutral", "queued", "in_progress", "waiting", "pending")
        failed |= bad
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
    return failed


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
