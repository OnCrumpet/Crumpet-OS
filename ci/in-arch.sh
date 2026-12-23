#!/bin/bash
# ci/in-arch.sh COMMAND...
# Runs something here on GitHub's machine, as root in an Arch container that is thrown away.
set -euo pipefail
df -h /
[ "$(df --output=avail -BG / | tail -1 | tr -dc 0-9)" -ge 40 ] ||
  sudo rm -rf /usr/local/lib/android /usr/share/dotnet /opt/ghc /usr/share/swift
df -h /
ls -l /dev/kvm
mkdir -p "$RUNNER_TEMP/work"
docker run --rm --privileged -v "$PWD:/src" -v "$RUNNER_TEMP/work:/var/tmp" -w /src \
  -e FROM_COPY -e KEEP docker.io/archlinux/archlinux:base "$@"
