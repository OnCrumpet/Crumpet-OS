#!/bin/bash
# release.sh sign FOLDER [GNUPGHOME]       list and sign the update files in FOLDER
# release.sh make-key FOLDER               make the key devices trust; once, on your own computer
# release.sh new-signing-key KEEP-SAFE.asc FOLDER   replace the part that signs, see docs/UPDATES.md
# release.sh make-test-key                 a throwaway key in ./test-key, for images built with "test"
#
# "sign" wants crumpet-os-EDITION_VERSION.root.raw(.zst) and crumpet-os-EDITION_VERSION.efi in
# FOLDER, and lists install-* and disk-* too. A device takes nothing that is not in the signed list. Without GNUPGHOME the test key
# signs, which only "test" images accept.
set -euo pipefail
umask 077
top=$(dirname "$(dirname "$(readlink -f "$0")")")
home=
trap '[ -z "$home" ] || { gpgconf --homedir "$home" --kill all; rm -rf "$home"; }' EXIT
fresh_home() { home=$(mktemp -d); export GNUPGHOME=$home; }
fingerprints() { gpg --batch --list-keys --with-colons | awk -F: '/^fpr/ {print $10}'; }
# A main key that only vouches for others, and one below it that signs. Devices know the main
# key, and every signature brings along the main key's word for the one that made it. So the
# one that signs can be replaced, or moved to a hardware key, and a device that has missed
# every update since still accepts it. No end date: devices would not look at it.
make_key() {
  gpg --batch --quiet --passphrase '' --quick-gen-key "$1" ed25519 cert never
  add_signing_key
}
add_signing_key() { gpg --batch --quiet --passphrase '' --quick-add-key "$(fingerprints | head -1)" ed25519 sign never; }
signing_part() { gpg --batch --armor --export-secret-subkeys "$(fingerprints | tail -1)!"; }

case ${1:-} in
  sign)
    export GNUPGHOME=${3:-$top/test-key}
    cd "$2"
    rm -f SHA256SUMS SHA256SUMS.gpg
    sha256sum --binary crumpet-os-*.root.raw* crumpet-os-*.efi $(ls | grep -E '^(install|disk)-') > SHA256SUMS
    gpg --batch --include-key-block --detach-sign --output SHA256SUMS.gpg SHA256SUMS
    chmod 644 SHA256SUMS SHA256SUMS.gpg ;;
  make-key)
    mkdir "$2"; fresh_home
    make_key "Crumpet OS updates"
    gpg --batch --export > "$2/crumpet-os.pgp"
    signing_part > "$2/github-secret.asc"
    gpg --batch --armor --export-secret-keys > "$2/keep-safe.asc"
    echo "In $2:
  crumpet-os.pgp     public. Goes in the repository, in keys/.
  github-secret.asc  signs updates. Goes in the GitHub secret, then delete it here.
  keep-safe.asc      the main key. Keep it off GitHub, with a second copy somewhere else. Without
                     it, a lost or stolen signing key cannot be replaced." ;;
  new-signing-key)
    mkdir "$3"; fresh_home
    gpg --batch --quiet --import "$2"
    add_signing_key
    signing_part > "$3/github-secret.asc"
    gpg --batch --armor --export-secret-keys > "$3/keep-safe.asc"
    echo "In $3: github-secret.asc replaces the GitHub secret, and keep-safe.asc the one you keep." ;;
  make-test-key)
    new=$(mktemp -d "$top/test-key.XXXXXX"); export GNUPGHOME=$new
    make_key "Crumpet OS test, trust nothing signed by this"
    gpg --batch --export > "$new/public.pgp"
    gpgconf --homedir "$new" --kill all
    mv "$new" "$top/test-key" ;;
  *) sed -n '2,5s/^# //p' "$0"; exit 2 ;;
esac
