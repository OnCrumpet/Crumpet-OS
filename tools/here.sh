#!/bin/bash
# Builds our own programs and runs their tests without an image, on any Linux with a shell and root, such as a cloud
# session. The first time it also fetches the day of Arch's packages that the images are built from: about 1.3 GB, which
# become 5 GB in /var/tmp/crumpet-here (or CRUMPET_HERE). After that only what changed is compiled again.
#
# tools/here.sh tv|phone|desk [ARGUMENT OF CTEST...]
#   tools/here.sh tv                     all tests, a quarter of an hour
#   tools/here.sh tv -E '^backup'        without Backup's, which take most of that
#   tools/here.sh tv -R '^family$'       only one; -N lists their names
# tools/here.sh in COMMAND...            anything else in there, in a copy of the working folder
#
# What is tested is the working folder as it is, also what is not committed. It cannot start an image: what needs a
# real kernel, a disk or the whole desktop is tested by tools/check.py, on GitHub.
set -euo pipefail
cd "$(dirname "$0")/.."
what=${1:-}; shift || true
case $what in
  tv) script=mkosi.build.chroot ;;
  phone) script=mkosi.profiles/phone/mkosi.build.chroot ;;
  desk) script=desk/build.chroot ;;
  in) script= ;;
  *) sed -n '2,/^set/s/^# \{0,1\}//p' "$0" >&2; exit 2 ;;
esac
[ "$(id -u)" = 0 ] || { echo "This needs root, for the folder that it builds in." >&2; exit 1; }
[ "$(uname -m)" = x86_64 ] || { echo "Arch keeps old days only for x86-64." >&2; exit 1; }

# One at a time: they use the same folders.
place=${CRUMPET_HERE:-/var/tmp/crumpet-here}; mkdir -p "$place"
exec 9> "$place/lock"; flock 9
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

# In a mount table of its own: the mounts go with it, nothing of it can reach this machine's /dev when a folder is
# removed, and the tests can make namespaces, which a mere chroot forbids.
inside() {
  # shellcheck disable=SC2016
  unshare --mount --propagation private bash -ec 'mount --bind "$1" "$1"; cd "$1"
    mount -t proc proc proc; mount --rbind /dev dev; pivot_root . .; umount -l .; cd /; shift
    exec /usr/bin/env -i HOME=/root PATH=/usr/bin LANG=C.UTF-8 LC_ALL=C.UTF-8 TERM=dumb "$@"' - "$root" "$@"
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
  [ -e "$root/etc/pacman.d/gnupg/trustdb.gpg" ] || { inside pacman-key --init; inside pacman-key --populate archlinux; } > /dev/null 2>&1
  local log=$place/packages.log net=(https_proxy="${HTTPS_PROXY:-${https_proxy:-}}" CURL_CA_BUNDLE=/etc/here.crt SSL_CERT_FILE=/etc/here.crt)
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
fill
# The same folder each time, which ccache needs. Without the results of image builds, which git ignores.
git ls-files -co --exclude-standard -z | while IFS= read -rd '' file; do [ ! -e "$file" ] && [ ! -L "$file" ] || printf '%s\0' "$file"; done > "$place/files"
for folder in crumpet dest build tmp; do rm -rf "$root/work/$folder"; mkdir -p "$root/work/$folder"; done
xargs -0 cp -P --preserve=mode,timestamps --parents -t "$root/work/crumpet" < "$place/files"
surroundings=(SRCDIR=/work/crumpet DESTDIR=/work/dest BUILDDIR=/work/build TMPDIR=/work/tmp PROFILES="$what" QT_QPA_PLATFORM=offscreen
  CMAKE_C_COMPILER_LAUNCHER=ccache CMAKE_CXX_COMPILER_LAUNCHER=ccache CCACHE_DIR=/work/ccache CCACHE_BASEDIR=/work CCACHE_NOHASHDIR=1)
if [ "$what" = in ]; then
  inside "${surroundings[@]}" bash -c 'cd /work/crumpet && exec "$@"' - "$@"
  exit
fi
# The image's own script, with what was asked for added to its ctest.
if [ $# -gt 0 ]; then
  grep -q -- ' --output-on-failure' "$script" || { echo "$script has no ctest to give this to." >&2; exit 1; }
  sed -i "s/ --output-on-failure/&$(printf ' %q' "$@" | sed 's/[&\\/]/\\&/g')/" "$root/work/crumpet/$script"
fi
log=$place/$what.log
echo "All it says is in $log" >&2
if inside "${surroundings[@]}" bash -c 'cd /work/crumpet && bash "$1"' - "$script" > "$log" 2>&1; then
  grep -E 'tests passed|^ +Test +#' "$log" || { echo "No test has that name." >&2; exit 1; }
else
  code=$?
  grep -nE 'error:|undefined reference|CMake Error|\*\*\*|tests passed|^FAIL' "$log" | cut -c1-240 | head -40 || true
  tail -n 5 "$log" | cut -c1-240
  exit $code
fi
