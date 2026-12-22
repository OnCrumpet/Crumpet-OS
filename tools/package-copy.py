#!/usr/bin/env python3
"""Makes our own copy of the Arch packages an image was built from, to build it again without Arch.

package-copy.py CACHE FOLDER

CACHE is the package cache mkosi built from. Everything in it from the day in mkosi.conf is
copied, because the list mkosi leaves beside an image misses what only the start file uses.
FOLDER is laid out like archive.archlinux.org, so serving it over HTTP and giving mkosi that
address as Mirror is all a build needs. The packages keep Arch's signatures.
"""
import os, shutil, subprocess, sys

cache, folder = sys.argv[1:]
packages = os.path.join(cache, "cache/pacman/pkg")
conf = os.path.join(os.path.dirname(os.path.abspath(__file__)), "../mkosi.conf")
day = next(line.split("=")[1].strip() for line in open(conf) if line.startswith("Snapshot="))
count = size = 0

for repo in ("core", "extra"):
    path = f"repos/{day}/{repo}/os/x86_64"
    here = os.path.join(folder, path)
    os.makedirs(here, exist_ok=True)
    subprocess.check_call(["curl", "-fsSL", "--retry", "8", "--retry-all-errors", "-o", f"{here}/{repo}.db",
                           f"https://archive.archlinux.org/{path}/{repo}.db"])
    listing = subprocess.run(["bsdtar", "-xOf", f"{here}/{repo}.db", "*/desc"],
                             check=True, capture_output=True, text=True).stdout
    for entry in listing.split("%FILENAME%\n")[1:]:
        package = os.path.join(packages, entry.split("\n", 1)[0])
        if not os.path.exists(package):
            continue
        for file in (package, package + ".sig"):
            if os.path.exists(file):
                shutil.copy(file, here)
        count += 1
        size += os.path.getsize(package)

print(f"{count} packages, {size / 1e9:.2f} GB, in {folder}")
