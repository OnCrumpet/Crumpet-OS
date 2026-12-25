#!/bin/bash
# ci/in-arch.sh COMMAND...
# Runs something here on GitHub's machine, as root in an Arch container that is thrown away.
set -euo pipefail
df -h /
[ "$(df --output=avail -BG / | tail -1 | tr -dc 0-9)" -ge 40 ] ||
  sudo rm -rf /usr/local/lib/android /usr/share/dotnet /opt/ghc /usr/share/swift
df -h /
ls -l /dev/kvm || echo "No KVM: everything will be emulated."
mkdir -p "$RUNNER_TEMP/work"
image=docker.io/archlinux/archlinux:base more=()
if [ "$(uname -m)" = aarch64 ]; then
  # Arch has no ARM edition of its own. Arch Linux ARM is another project and offers a whole
  # system as an archive, over plain HTTP, so its signature is checked first.
  image=arch-linux-arm key=68B3537F39A313B3E574D06777193F152BDBE6A6
  system=ArchLinuxARM-aarch64-latest.tar.gz keys=$(mktemp -d)
  for file in $system $system.sig; do
    curl -fsSL --retry 5 --retry-all-errors "http://os.archlinuxarm.org/os/$file" -o "$RUNNER_TEMP/$file"
  done
  curl -fsSL --retry 5 https://raw.githubusercontent.com/archlinuxarm/PKGBUILDs/master/core/archlinuxarm-keyring/archlinuxarm.gpg |
    gpg --homedir "$keys" --batch --quiet --import
  gpg --homedir "$keys" --batch --status-fd 1 --verify "$RUNNER_TEMP/$system.sig" "$RUNNER_TEMP/$system" |
    grep -q "^\[GNUPG:\] VALIDSIG .*$key" || { echo "The signature of $system is not right."; exit 1; }
  # tools/vm.py says why.
  sudo apt-get install -y -q qemu-efi-aarch64
  more=(-v /usr/share/AAVMF:/usr/share/AAVMF:ro)
  docker import "$RUNNER_TEMP/$system" $image
  rm "$RUNNER_TEMP/$system"
fi
docker run --rm --privileged -v "$PWD:/src" -v "$RUNNER_TEMP/work:/var/tmp" -w /src \
  -e FROM_COPY -e KEEP "${more[@]}" "$image" "$@"
