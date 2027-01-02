#!/bin/bash
# The steps of workflows/release.yml that are more than one line. "ready" needs gh, signed in.
# release.sh tests          checks that release.yml names every test of updates, which every pull
#                           request runs too
# release.sh list [TESTS]   the tests that updates.yml runs, as a JSON list: TESTS, which is like
#                           "own, full reset", or else those of release.yml
# release.sh ready          says which version comes next, or why there cannot be a release
# release.sh sign FOLDER    lists and signs what is in FOLDER with $UPDATE_SIGNING_KEY, and
#                           checks it the way a device does
set -euo pipefail
cd "$(dirname "$(readlink -f "$0")")/.."
fail() { echo "::error::$*"; exit 1; }

case ${1:-} in
  tests)
    # The tests are shared out by hand, so that they can run side by side. One that a release
    # does not run is named there as well, so that none is left out by mistake.
    for test in $(sed -n 's/^t_\([a-z]*\)().*/\1/p' tools/test-updates.sh); do
      grep -qE "^ *(tests: \[|# Not run here: ).*\b$test\b" .github/workflows/release.yml ||
        fail "The test \"$test\" of tools/test-updates.sh is not in release.yml."
    done ;;
  list)
    tests=${2:-$(sed -n 's/^ *tests: \[\(.*\)\]$/\1/p' .github/workflows/release.yml)}
    [ -n "$tests" ] || fail "Found no tests in release.yml."
    [[ $tests =~ ^[a-z,\ ]+$ ]] || fail "Not a list of tests: $tests"
    for test in ${tests//,/ }; do
      grep -q "^t_$test()" tools/test-updates.sh || fail "There is no test \"$test\" in tools/test-updates.sh."
    done
    jq -Rc 'split(",") | map(gsub("^ +| +$"; "") | select(. != ""))' <<< "$tests" ;;
  ready)
    [ "${HAVE_KEY:-}" = true ] ||
      fail "There is no secret UPDATE_SIGNING_KEY in the environment \"release\". See docs/UPDATES.md."
    ls keys/*.pgp > /dev/null 2>&1 ||
      fail "keys/ holds no public key, so devices could not take any later update. See docs/UPDATES.md."
    "$PWD/ci/release.sh" tests
    day=$(sed -n 's/^Snapshot=//p' mkosi.conf)
    version=${day//\//}.$GITHUB_RUN_NUMBER
    # A device never takes a number twice, nor a lower one. Drafts count too. A run that is
    # started again keeps its number, so that needs a new run.
    last=$(gh release list --limit 1000 --json tagName --jq '.[].tagName' | sort -V | tail -1)
    if [ "$last" = "$version" ] || [ "$(printf '%s\n' "$last" "$version" | sort -V | tail -1)" != "$version" ]; then
      fail "Version $version does not come after $last. Start a new run, with a Snapshot that is not older."
    fi
    echo "$version" ;;
  sign)
    top=$PWD
    cd "$2"
    for edition in tv phone desk; do
      for file in "crumpet-os-${edition}_$VERSION.root.raw.zst" "crumpet-os-${edition}_$VERSION.efi" \
        "install-crumpet-os-${edition}_$VERSION.raw.xz" "disk-crumpet-os-${edition}_$VERSION.raw.xz"; do
        [ -s "$file" ] || fail "$file is missing."
      done
    done
    [ "$(find . -type f | wc -l)" = 12 ] || fail "There is more here than one release: $(ls | tr '\n' ' ')"
    # Nothing of the key stays behind, whatever happens.
    home=$(mktemp -d) device=$(mktemp -d)
    trap 'gpgconf --homedir "$home" --kill all; rm -rf "$home" "$device"' EXIT
    gpg --homedir "$home" --batch --quiet --import <<< "$UPDATE_SIGNING_KEY"
    "$top/tools/release.sh" sign . "$home"
    # The options systemd uses (src/import/pull-common.c). "merge-only" matters: without it gpg
    # takes the key that comes with the signature, whoever made it.
    cat "$top"/keys/*.pgp > "$device/devices.pgp"
    gpg --no-options --no-default-keyring --no-auto-key-locate --no-auto-check-trustdb --batch \
      --trust-model=always --auto-key-import --import-options=merge-only,import-clean \
      --homedir="$device" --keyring="$device/devices.pgp" --verify SHA256SUMS.gpg SHA256SUMS ||
      fail "Devices would refuse this signature: the secret does not belong to the key in keys/."
    sha256sum --check SHA256SUMS
    # Market offers to go next to a running Linux only where this says that it works.
    jq -e '.beside_running == true and (.files | length) == 6' crumpet-os.json > /dev/null ||
      fail "crumpet-os.json does not say what Crumpet Market needs." ;;
  *) sed -n '3,9s/^# //p' "$0"; exit 2 ;;
esac
