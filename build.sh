#!/bin/bash
# build.sh EDITION VERSION [test]
# EDITION is tv, phone or desk. "test" adds what a virtual machine needs, and must never be published.
set -euo pipefail
cd "$(dirname "$(readlink -f "$0")")"
[[ ${1:-} =~ ^(tv|phone|desk)$ && ${2:-} =~ ^[0-9][0-9.]*$ && ${3:-test} == test ]] || { sed -n '2,3p' "$0"; exit 2; }
[ -d apps ] || ./fetch-apps.sh
out=crumpet-os-$1_$2; profile=$1
[ $# -lt 3 ] || { out+=-test; profile+=,test; [ -d test-key ] || tools/release.sh make-test-key; }
exec mkosi --profile "$profile" --image-version "$2" --output "$out" \
  --kernel-command-line="root=PARTLABEL=crumpet-os_$2 ro systemd.machine_id=firmware panic=10 systemd.crash_action=reboot quiet" -f build
