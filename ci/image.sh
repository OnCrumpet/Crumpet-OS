#!/bin/bash
# ci/image.sh EDITION VERSION
# Builds one image and checks it, as root in an Arch container that can be thrown away: it
# changes the system it runs on. Leaves pictures, logs and the package list in result/.
# FROM_COPY=true also builds it a second time with no network, from our own package copy.
# KEEP=true leaves what a release needs in keep/.
set -euo pipefail
cd "$(dirname "$(readlink -f "$0")")/.."
arch=; [ "$(uname -m)" != aarch64 ] || arch=-arm64
edition=$1 version=$2 name=crumpet-os-$1${arch}_$2
mkdir -p result

. ci/tools.sh
echo "::group::Build $name"
again_if_download_lost ./build.sh "$edition" "$version"
echo "::endgroup::"
cp "out/$name.manifest" "result/packages.json"
du -h --apparent-size out/* | tee result/sizes.txt

if [ "${FROM_COPY:-}" = true ]; then
  echo "::group::Build it again from our own copy, with no network"
  tools/package-copy.py pkgcache /var/tmp/copy
  mkdir -p /var/tmp/first; mv out/* /var/tmp/first/
  mkdir /var/tmp/empty-cache
  cat > mkosi.local.conf <<C
[Distribution]
Mirror=http://127.0.0.1:8001
[Build]
Incremental=no
PackageCacheDirectory=/var/tmp/empty-cache
CacheDirectory=/var/tmp/empty-cache
C
  unshare --net bash -ec '
    ip link set lo up
    python3 -m http.server 8001 --bind 127.0.0.1 --directory /var/tmp/copy >/dev/null 2>&1 & sleep 2
    ./build.sh "$@"' - "$edition" "$version"
  python3 - "/var/tmp/first/$name.manifest" "out/$name.manifest" <<'P'
import json, sys
a, b = ({(p["name"], p["version"]) for p in json.load(open(f))["packages"]} for f in sys.argv[1:])
print(len(a), "packages the first time,", len(b), "from the copy")
sys.exit(a != b and f"They differ: {a ^ b}")
P
  rm -rf /var/tmp/first
  echo "::endgroup::"
fi

tools/check.py "out/$name.raw" "$edition" "$version" result

echo "::group::Make the download of an update"
mkdir -p keep
# --long=27 finds what repeats within 128 MB instead of 4: 5% smaller, and hardly slower to make. It is
# the most that the updater unpacks, and takes it 140 MB of memory. -15 and up save little for their time.
zstd -T0 -12 --long=27 "out/$name.root.raw" -o "keep/$name.root.raw.zst"
echo "::endgroup::"
# GitHub takes no larger file into a release. The largest one is looked at for every change, since a release
# would only find out after everything was built.
small_enough() {
  local size most=$((2 ** 31 - 1)); size=$(stat -c %s "$1")
  echo "$1 is $((size / 1000000)) MB, and can be $((most / 1000000)) MB."
  [ "$size" -le "$most" ] || { echo "::error::The $edition edition is too large for a release."; exit 1; }
}
small_enough "keep/$name.root.raw.zst"

if [ "${KEEP:-}" = true ]; then
  echo "::group::Keep what a release needs"
  cp "out/$name.efi" keep/
  xz -T0 < "out/$name.raw" > "keep/disk-$name.raw.xz"
  tools/install-stick.sh "out/$name.raw" /var/tmp/stick.raw
  xz -T0 < /var/tmp/stick.raw > "keep/install-$name.raw.xz"
  rm /var/tmp/stick.raw
  small_enough "keep/disk-$name.raw.xz"
  small_enough "keep/install-$name.raw.xz"
  tools/package-copy.py pkgcache /var/tmp/release-copy
  # Their licences ask for the source of what is made here, with every change to it.
  [ "$edition" != phone ] || cp -r apps/sources mkosi.profiles/phone/calls /var/tmp/release-copy/
  # In parts, as it can be larger than one file may be. "cat packages-*.tar.*" joins them.
  tar -c -C /var/tmp/release-copy . | split -b 1500M -d - "keep/packages-${edition}_$version.tar."
  du -h --apparent-size keep/*
  echo "::endgroup::"
  # The very files people get, and the kind of disk a real device has.
  xz -dc "keep/disk-$name.raw.xz" > /var/tmp/disk.raw
  cmp "out/$name.raw" /var/tmp/disk.raw
  CRUMPET_DISK=nvme,serial=1 tools/check.py /var/tmp/disk.raw "$edition" "$version" result/installed
  rm /var/tmp/disk.raw
  xz -dc "keep/install-$name.raw.xz" > /var/tmp/stick.raw
  echo "::group::Install from the stick, as a person does"
  PICTURES=result/installer STICK=/var/tmp/stick.raw tools/test-sticks.sh "out/$name.raw" screens beside
  echo "::endgroup::"
elif [ "$edition" = tv ]; then
  echo "::group::Install from a stick, as a person does"
  PICTURES=result/installer tools/test-sticks.sh "out/$name.raw" screens beside
  echo "::endgroup::"
fi
