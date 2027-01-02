#!/bin/bash
# Builds our own programs and runs their tests without an image, on any Linux with a shell and root, such as a cloud
# session. The first time it also fetches the day of Arch's packages that the images are built from: about 1.3 GB, which
# become 5 GB in /var/tmp/crumpet-here (or CRUMPET_HERE). After that only what changed is compiled again.
#
# tools/here.sh tv|phone|desk [ARGUMENT OF CTEST...]
#   tools/here.sh tv                     all that this edition builds and tests, about half an hour
#   tools/here.sh tv -E '^backup'        without Backup's, which take ten minutes, for a phone and a desk too
#   tools/here.sh tv -R '^family$'       only one; -N lists their names
# tools/here.sh in COMMAND...            anything else in there, in a copy of the working folder
#
# What is tested is the working folder as it is, also what is not committed. It cannot start an image: what needs a
# real kernel, a disk or the whole desktop is tested by tools/check.py, on GitHub.
set -euo pipefail
cd "$(dirname "$0")/.."
what=${1:-}; shift || true
case $what in
  tv|phone|desk|in) ;;
  *) sed -n '2,/^set/s/^# \{0,1\}//p' "$0" >&2; exit 2 ;;
esac
[ "$(id -u)" = 0 ] || { echo "This needs root, for the folder that it builds in." >&2; exit 1; }
[ "$(uname -m)" = x86_64 ] || { echo "Arch keeps old days only for x86-64." >&2; exit 1; }

# One at a time: they use the same folders.
place=${CRUMPET_HERE:-/var/tmp/crumpet-here}; mkdir -p "$place"
exec 9> "$place/lock"
flock -n 9 || { echo "Waiting for another one that is still at work in $place." >&2; flock 9; }
day=$(sed -n 's/^Snapshot=//p' mkosi.conf)
root=$place/${day//\//-}
archive=https://archive.archlinux.org

# What the programs use while they are built and tested: all that the images have, but for what only a real device
# needs. So a new feature's packages are there without anyone adding them here.
packages() {
  echo ccache
  awk 'FNR == 1 { on = 0 } /^(Build)?Packages=/ { on = 1; sub(/^[A-Za-z]*=/, ""); if ($0 != "") print; next }
       /^[^ \t#]/ { on = 0 } on && !/^[ \t]*#/ { print $1 }' \
    mkosi.conf mkosi.conf.d/*.conf mkosi.profiles/{tv,phone,desk}/mkosi.conf mkosi.profiles/{tv,phone,desk}/mkosi.conf.d/*.conf |
    grep -vE '^$|^linux|firmware|-ucode$|nvidia|^vulkan-(intel|radeon)$|^intel-media|^wireless-regdb$' | sort -u
}

# In a mount table of its own: the mounts go with it, and the tests can make namespaces, which a mere chroot forbids.
# It gets a small /dev of its own too: Arch's packages set owners there when they come in, by Arch's numbers.
inside() {
  # shellcheck disable=SC2016
  unshare --mount --propagation private bash -ec 'mount --bind "$1" "$1"; cd "$1"
    mount -t proc proc proc
    mount -t tmpfs -o mode=755 tmpfs dev; mkdir dev/pts dev/shm
    while read -r name major minor; do mknod -m 666 "dev/$name" c "$major" "$minor"; done <<< "null 1 3
zero 1 5
full 1 7
random 1 8
urandom 1 9
tty 5 0
fuse 10 229"
    mount -t devpts -o newinstance,ptmxmode=666,mode=620 devpts dev/pts; mount -t tmpfs tmpfs dev/shm
    ln -s pts/ptmx dev/ptmx; ln -s /proc/self/fd dev/fd
    for number in 0 1 2; do ln -s "fd/$number" "dev/$(cut -d" " -f$((number + 1)) <<< "stdin stdout stderr")"; done
    pivot_root . .; umount -l .; cd /; shift
    exec /usr/bin/env -i HOME=/root PATH=/usr/bin LANG=C.UTF-8 LC_ALL=C.UTF-8 TERM=dumb "$@"' - "$root" "$@" 9>&-
}

unpack() { # A cloud session may have no zstd. Node and newer Pythons can do it too.
  if command -v zstd > /dev/null; then zstd -dqc "$1"
  elif python3 -Ic 'import compression.zstd' 2> /dev/null; then
    python3 -Ic 'import compression.zstd as z, shutil, sys; shutil.copyfileobj(z.open(sys.argv[1]), sys.stdout.buffer)' "$1"
  else node -e 'const z = require("zlib"); require("fs").createReadStream(process.argv[1]).pipe(z.createZstdDecompress()).pipe(process.stdout)' "$1"; fi
}

begin() {
  local month name=archlinux-bootstrap-x86_64.tar.zst new=$place/new
  month=$(sed -E 's#/#.#g; s#\.[0-9]+$#.01#' <<< "$day")
  echo "Fetching Arch as it was on $day. This happens once." >&2
  rm -rf --one-file-system "$new"; mkdir "$new" # what an interrupted one left
  curl -fsS --retry 5 -o "$place/$name" "$archive/iso/$month/$name"
  curl -fsS --retry 5 "$archive/iso/$month/sha256sums.txt" | grep " $name\$" | (cd "$place" && sha256sum -c --quiet)
  unpack "$place/$name" | tar -xf - -C "$new" --strip-components=1 --numeric-owner
  rm "$place/$name"
  mv "$new" "$root"
}
fill() {
  # Written only once all is there, so that a broken download is simply tried again.
  local list; list=$(packages)
  [ "$list" != "$(cat "$root/.packages" 2> /dev/null)" ] || return 0
  cp -L /etc/resolv.conf "$root/etc/resolv.conf"
  # The certificates of this machine: a company or a cloud session may look into the traffic.
  cat "${CURL_CA_BUNDLE:-${SSL_CERT_FILE:-/etc/ssl/certs/ca-certificates.crt}}" > "$root/etc/here.crt"
  printf '[options]\nArchitecture = auto\nParallelDownloads = 5\nSigLevel = Required DatabaseOptional\n' > "$root/etc/pacman.conf"
  printf '[%s]\nServer = '"$archive/repos/$day"'/$repo/os/$arch\n' core extra >> "$root/etc/pacman.conf"
  local log=$place/packages.log net=(https_proxy="${HTTPS_PROXY:-${https_proxy:-}}" CURL_CA_BUNDLE=/etc/here.crt SSL_CERT_FILE=/etc/here.crt)
  # What one that was ended in the middle left behind. Nobody else is in there, we have the lock.
  rm -f "$root/var/lib/pacman/db.lck"
  if [ ! -e "$root/.keys" ]; then
    { inside pacman-key --init && inside pacman-key --populate archlinux; } > "$log" 2>&1 || { tail -n 5 "$log" >&2; return 1; }
    touch "$root/.keys"
  fi
  # The keys first: somebody may have joined Arch since the month began.
  # shellcheck disable=SC2086
  if ! { inside "${net[@]}" pacman -Sy --noconfirm --needed --noprogressbar archlinux-keyring &&
         inside "${net[@]}" pacman -Su --noconfirm --needed --noprogressbar $list; } > "$log" 2>&1; then
    grep -v 'downloading\.\.\.$' "$log" | tail -n 15 >&2
    echo "The packages could not be fetched. Try again: what is there already is kept. All of it is in $log" >&2
    return 1
  fi
  rm -rf "$root"/var/cache/pacman/pkg/*
  echo "$list" > "$root/.packages"
}

[ -d "$root" ] || begin
inside true || { echo "This machine does not let us make mounts, so nothing can be built here." >&2; exit 1; }
fill
# The same folder each time, which ccache needs. Without the results of image builds, which git ignores.
git ls-files -co --exclude-standard -z | while IFS= read -rd '' file; do [ ! -e "$file" ] && [ ! -L "$file" ] || printf '%s\0' "$file"; done > "$place/files"
for folder in crumpet dest build tmp; do rm -rf "$root/work/$folder"; mkdir -p "$root/work/$folder"; done
# Again when what it gets has changed, as its file names have no versions. What did not change is in fetched/.
wanted=$(sha256sum fetch-apps.sh mkosi.profiles/phone/calls/sources)
if [ ! -d apps/networks ] || [ ! -d apps/sources ] || [ "$wanted" != "$(cat "$place/apps-wanted" 2> /dev/null)" ]; then
  ./fetch-apps.sh >&2
  echo "$wanted" > "$place/apps-wanted"
fi
mkdir "$root/work/crumpet/apps"; cp -R apps/networks apps/sources "$root/work/crumpet/apps/"
xargs -0 cp -P --preserve=mode,timestamps --parents -t "$root/work/crumpet" < "$place/files"
surroundings=(SRCDIR=/work/crumpet DESTDIR=/work/dest BUILDDIR=/work/build TMPDIR=/work/tmp PROFILES="$what" QT_QPA_PLATFORM=offscreen
  CMAKE_C_COMPILER_LAUNCHER=ccache CMAKE_CXX_COMPILER_LAUNCHER=ccache CCACHE_DIR=/work/ccache CCACHE_BASEDIR=/work CCACHE_NOHASHDIR=1)
if [ "$what" = in ]; then
  inside "${surroundings[@]}" bash -c 'cd /work/crumpet && exec "$@"' - "$@"
  exit
fi
# The image's own scripts, as mkosi finds them: one beside each mkosi.conf, and those that the files name. What was
# asked for is added to their ctest.
scripts=()
for folder in . "mkosi.profiles/$what"; do
  while read -r script; do scripts+=("$(realpath --relative-to=. "$folder/$script")"); done < <(
    [ ! -e "$folder/mkosi.build.chroot" ] || echo mkosi.build.chroot
    sed -n 's/^BuildScripts=//p' "$folder/mkosi.conf" "$folder"/mkosi.conf.d/*.conf)
done
if [ $# -gt 0 ]; then
  more=$(printf ' %q' "$@" | sed 's/[&\\/]/\\&/g')
  for script in "${scripts[@]}"; do sed -i "s/ --output-on-failure/&$more/" "$root/work/crumpet/$script"; done
fi
log=$place/$what.log
echo "All it says is in $log" >&2
: > "$log"
for script in "${scripts[@]}"; do
  echo "== $script" >> "$log"
  from=$(wc -l < "$log")
  if inside "${surroundings[@]}" bash -c 'cd /work/crumpet && bash "$1"' - "$script" >> "$log" 2>&1; then
    said=$(tail -n "+$from" "$log" | grep -E 'tests passed|^ +Test +#' || true)
    if [ -n "$said" ]; then echo "$script:"; echo "$said"; some=yes
    elif [ $# = 0 ]; then echo "$script: built, it has no tests"; some=yes; fi
  else
    code=$?
    echo "$script failed:"
    tail -n "+$from" "$log" | grep -E 'error:|undefined reference|CMake Error|\*\*\*|tests passed|^FAIL' | cut -c1-240 | head -40 || true
    tail -n 5 "$log" | cut -c1-240
    exit $code
  fi
done
[ -n "${some:-}" ] || { echo "No test has that name." >&2; exit 1; }
