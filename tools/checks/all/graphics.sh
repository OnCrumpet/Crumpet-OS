# What draws and plays video on graphics that this machine does not have, so only that each is there
# and has all that it is made of.
whole() { local missing; missing=$(ldd "$1" 2>&1) || { echo "$missing"; return 1; }; ! grep "not found" <<< "$missing"; }
if [ "$(uname -m)" = x86_64 ]; then
  for driver in libvulkan_intel.so libvulkan_radeon.so dri/iHD_drv_video.so; do
    check "the graphics driver $driver is whole" whole /usr/lib/$driver
  done
fi
emoji() { fc-match -f '%{family}\n' 'emoji:charset=1f600' | tee /dev/stderr | grep -qx "Noto Color Emoji"; }
check "there is a font for emoji" emoji
