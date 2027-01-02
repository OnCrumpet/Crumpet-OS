# Sourced by the scripts here, in the top folder of the repository. Gets what they need, in an
# Arch container that can be thrown away: it changes the system it runs on.
day=$(sed -n 's/^Snapshot=//p' mkosi.conf)

# Building takes minutes, so only a lost download is worth another try.
again_if_download_lost() {
  local try
  for try in 1 2 3 4 5; do
    "$@" 2>&1 | tee /tmp/last.log && return
    # What we compile and test in the image gets no network, but some tests ask for addresses that do not exist and
    # say so. Tried again, a test that fails now and then went by unseen and the build ran out of time.
    ! grep -qF '"/work/build-script" returned non-zero' /tmp/last.log || return 1
    grep -qE "failed retrieving file|failed to retrieve|failed to synchronize|Could not resolve|curl: \(" /tmp/last.log || return 1
    echo "A download was lost (try $try). Going on from there."
    sleep $((try * 15))
  done
  return 1
}

echo "::group::Tools, from the same day as the image"
machine=(mkosi qemu-system-x86 qemu-hw-display-virtio-vga qemu-hw-usb-redirect edk2-ovmf virt-firmware exfatprogs ntfsprogs e2fsprogs)
if [ "$(uname -m)" = aarch64 ]; then
  # Arch Linux ARM keeps no earlier days: its container already asks for the newest.
  pacman-key --init
  pacman-key --populate archlinuxarm
  machine=(qemu-system-aarch64 qemu-hw-display-virtio-gpu-pci)
else
  echo "Server = https://archive.archlinux.org/repos/$day/\$repo/os/\$arch" > /etc/pacman.d/mirrorlist
fi
again_if_download_lost pacman -Sy --noconfirm --disable-download-timeout $(pacman -Qq | grep '^archlinux.*-keyring$')
again_if_download_lost pacman -Syyuu --noconfirm --needed --disable-download-timeout \
  systemd-ukify erofs-utils dosfstools mtools btrfs-progs cpio iproute2 python-pillow binutils diffutils jq xz zstd \
  qemu-hw-display-virtio-gpu "${machine[@]}"
if [ "$(uname -m)" = aarch64 ]; then
  # The mkosi in Arch Linux ARM is years old.
  curl -fsSL --retry 5 https://codeload.github.com/systemd/mkosi/tar.gz/refs/tags/v27 -o /tmp/mkosi.tar.gz
  echo "f85d81da7bea87f98eabd5753935fbf81501ca83d8c40f5f90dca2d29bbf2827  /tmp/mkosi.tar.gz" | sha256sum -c --quiet
  mkdir /opt/mkosi
  tar xzf /tmp/mkosi.tar.gz -C /opt/mkosi --strip-components=1
  ln -s /opt/mkosi/bin/mkosi /usr/local/bin/mkosi
fi
mkosi --version
echo "::endgroup::"

cat > mkosi.local.conf <<C
[Build]
Incremental=no
PackageCacheDirectory=pkgcache
C
