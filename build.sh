#!/bin/bash
# build.sh EDITION VERSION [test]
# EDITION is tv, phone or desk. "test" adds what a virtual machine needs, and must never be published.
# It is built for the kind of processor this runs on. On ARM the files are called EDITION-arm64.
set -euo pipefail
cd "$(dirname "$(readlink -f "$0")")"
[[ ${1:-} =~ ^(tv|phone|desk)$ && ${2:-} =~ ^[0-9][0-9.]*$ && ${3:-test} == test ]] || { sed -n '2,4p' "$0"; exit 2; }
[ -d apps ] || ./fetch-apps.sh
arch=; [ "$(uname -m)" != aarch64 ] || arch=-arm64
out=crumpet-os-$1${arch}_$2; profile=$1
sign=()
if [ $# -ge 3 ]; then
  out+=-test; profile+=,test; [ -s test-key/secure-boot.cer ] || tools/release.sh make-test-key
  # For Secure Boot (docs/SECURE-BOOT.md). Only PCs have it, and only tests do as long as there is no real key for it.
  # Left to itself, mkosi would also have the start menu put this key into the firmware of some devices.
  [ -n "$arch" ] || sign=(--secure-boot=yes --secure-boot-auto-enroll=no --sign-expected-pcr=no
    --secure-boot-key=test-key/secure-boot.key --secure-boot-certificate=test-key/secure-boot.crt)
fi
# systemd opens what it finds on the disk by its type, such as another Linux's swap, and that would throw away what
# the other one saved there when it was put to sleep. Only the start files are ours (docs/DUAL-BOOT.md).
only_ours=systemd.image_policy=esp=unprotected+absent:=unused+absent
exec mkosi --profile "$profile" --image-version "$2" --output "$out" "${sign[@]}" \
  --kernel-command-line="root=PARTLABEL=crumpet-os_$2 ro systemd.machine_id=firmware panic=10 systemd.crash_action=reboot quiet $only_ours" -f build
