# Sourced by the scripts here, in the top folder of the repository. Gets what they need, in an
# Arch container that can be thrown away: it changes the system it runs on.
day=$(sed -n 's/^Snapshot=//p' mkosi.conf)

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
  mkosi systemd-ukify erofs-utils dosfstools mtools btrfs-progs cpio iproute2 python-pillow binutils diffutils jq xz zstd \
  qemu-system-x86 qemu-hw-display-virtio-vga qemu-hw-display-virtio-gpu edk2-ovmf
mkosi --version
echo "::endgroup::"

cat > mkosi.local.conf <<C
[Build]
Incremental=no
PackageCacheDirectory=pkgcache
C
