# Plasma Bigscreen with nothing but a remote.
# KDE's clean-up of the first sign-in says in the journal which buttons it takes from whom. Looking at
# the buttons themselves says nothing here: Bigscreen has started again since, and took them back.
# A later part has to be done, or it may still be coming to the one that does this.
has_tidied() { person cat /home/crumpet/.config/kconf_updaterc | grep -F '[plasma6.8-remove-action-menu-shortcut.upd]'; }
buttons_kept() {
  local taken
  wait_for 60 has_tidied && taken=$(journalctl -b -q --no-pager -o cat -t plasma6.0-remove-old-shortcuts) || return 1
  is "$taken" ""
}
# In case KDE stops saying so, or gives that part another name.
told_not_to() {
  local part
  part=$(sed -n 's/^Id=//p' /usr/share/kconf_update/plasma6.0-remove-old-shortcuts.upd) && [ -n "$part" ] &&
    is "$(person env XDG_CONFIG_HOME=/nowhere kreadconfig6 --file kconf_updaterc --group plasma6.0-remove-old-shortcuts.upd --key done)" "$part"
}
check "KDE is told that its clean-up is done" told_not_to
check "KDE leaves the Home button to Bigscreen on the first start" buttons_kept
# Only what the settings say. Going to sleep here, even for pretend, cuts off this report.
locks_itself() { person kreadconfig6 --file kscreenlockerrc --group Daemon --key "$1" --default true; }
never_locks() { for when in Autolock LockOnResume RequirePassword; do is "$(locks_itself $when)" false || return 1; done; }
check "the screen does not lock itself" never_locks
# The kernel can make up a USB adapter for the TV's own remote. usb_serial MAKER MODEL
no_serial() { [ -d /dev ] && [ ! -e /dev/ttyACM0 ]; }
usb_serial() {
  modprobe -r g_serial
  wait_for 20 no_serial && modprobe -a dummy_hcd && modprobe g_serial idVendor="$1" idProduct="$2" &&
    wait_for 20 test -c /dev/ttyACM0 && udevadm settle
}
may_use_serial() { is "$(person sh -c '[ -r /dev/ttyACM0 ] && [ -w /dev/ttyACM0 ] && echo yes || echo no')" "$1"; }
for model in 0x1001 0x1002; do
  tv_adapter() { usb_serial 0x2548 $model && wait_for 10 may_use_serial yes; }
  check "Bigscreen may use the USB adapter $model for the TV's own remote" tv_adapter
done
not_another() { usb_serial 0x2549 0x1002 && may_use_serial no; }
check "but no other device like it" not_another
modprobe -r g_serial dummy_hcd
