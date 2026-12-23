#!/bin/bash
# ci/updates.sh EDITION [TEST...]
# Builds two versions with "test" and has a virtual machine update from one to the other, go
# back, lose power and so on (tools/test-updates.sh). All tests together take about two hours, so
# only a release waits for them, and runs them side by side. Runs as root in an Arch container
# that can be thrown away.
set -euo pipefail
cd "$(dirname "$(readlink -f "$0")")/.."
edition=$1; shift
. ci/tools.sh
for version in 1 2; do
  echo "::group::Build version $version"
  again_if_download_lost ./build.sh "$edition" "$version" test
  echo "::endgroup::"
done
df -h /src
tools/test-updates.sh "out/crumpet-os-${edition}_1-test" "out/crumpet-os-${edition}_2-test" "$@"
