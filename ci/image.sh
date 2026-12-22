#!/bin/bash
# ci/image.sh EDITION VERSION
# Builds one image and checks it, as root in an Arch container that can be thrown away: it
# changes the system it runs on. Leaves pictures, logs and the package list in result/.
# FROM_COPY=true also builds it a second time with no network, from our own package copy.
set -euo pipefail
cd "$(dirname "$(readlink -f "$0")")/.."
edition=$1 version=$2 name=crumpet-os-$1_$2
day=$(sed -n 's/^Snapshot=//p' mkosi.conf)
mkdir -p result

# Building takes minutes, so only a lost download is worth another try.
again_if_download_lost() {
  local try
  for try in 1 2 3 4 5; do
    "$@" 2>&1 | tee /tmp/last.log && return
    grep -qE "failed retrieving file|failed to retrieve|failed to synchronize|Could not resolve|curl: \(" /tmp/last.log || return 1
    echo "A download was lost (try $try). Going on from there."
    sleep $((try * 15))
  done
  return 1
}

echo "::group::Tools, from the same day as the image"
echo "Server = https://archive.archlinux.org/repos/$day/\$repo/os/\$arch" > /etc/pacman.d/mirrorlist
again_if_download_lost pacman -Sy --noconfirm --disable-download-timeout archlinux-keyring
again_if_download_lost pacman -Syyuu --noconfirm --needed --disable-download-timeout \
  mkosi systemd-ukify erofs-utils dosfstools mtools btrfs-progs cpio iproute2 python-pillow \
  qemu-system-x86 qemu-hw-display-virtio-vga qemu-hw-display-virtio-gpu edk2-ovmf
mkosi --version
echo "::endgroup::"

cat > mkosi.local.conf <<C
[Build]
Incremental=no
PackageCacheDirectory=pkgcache
C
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
