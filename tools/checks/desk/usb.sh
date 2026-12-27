# What people plug into a desk. The devices are pretend ones (tools/usb), but in a real USB port, and
# everything from the kernel to our apps does with them what it would do with others.
usb plug printer
usb_printer() { person lpinfo -v | tee /dev/stderr | grep -om1 'usb://Crumpet/[^ ]*'; }
usb_has_printer() { [ -n "$(usb_printer)" ]; }
check "a printer that is plugged in is found" wait_for 40 usb_has_printer
usb_prints() {
  person lpadmin -p plugged -E -v "$(usb_printer)" -m raw && person sh -c 'echo Hello | lp -d plugged -o raw'
}
check "something can be sent to it" usb_prints
usb_printed() { person lpstat -W completed -o plugged | tee /dev/stderr | grep -q '^plugged-'; }
check "it leaves the queue" wait_for 40 usb_printed
usb did printer printed
person lpadmin -x plugged
usb unplug printer

# A phone's pictures, as Dolphin reads them: a list of what is on it.
usb plug phone photos
usb_phone() { person kioclient --noninteractive ls 'mtp:/' | tee /dev/stderr | grep -q 'Pretend Phone'; }
check "a phone that is plugged in can be opened" wait_for 40 usb_phone
usb_picture() { person kioclient --noninteractive ls 'mtp:/Pretend Phone/Internal storage/DCIM' | tee /dev/stderr | grep -qx 'holiday.jpg'; }
check "its pictures are there" usb_picture
usb_copied() { person kioclient --noninteractive cat 'mtp:/Pretend Phone/Internal storage/DCIM/holiday.jpg' | wc -c | tee /dev/stderr | { read -r bytes; [ "$bytes" -gt 1000 ]; }; }
check "and can be copied" usb_copied
usb did phone fetched
usb unplug phone

# Nobody may read along what is typed, and signing in with a key has to work for the browser.
usb_raw() { local f; for f in /sys/class/hidraw/*/device; do ! grep -qi "HID_ID=0003:0000${1%:*}:0000${1#*:}" "$f/uevent" || { f=${f%/device}; echo "/dev/${f##*/}"; }; done; }
may_read() { local file; [ $# -gt 1 ] || return 1; for file in "${@:2}"; do is "$(person sh -c "[ -r '$file' ] && echo yes || echo no")" "$1" || return 1; done; }
usb_events() { local f; for f in /sys/class/input/event*/device/id; do [ "$(cat "$f/vendor"):$(cat "$f/product")" != "$1" ] || { f=${f%/device/id}; echo "/dev/input/${f##*/}"; }; done; }
usb_there() { [ -n "$(usb_raw "$1")" ]; }
usb plug security-key
usb_key() { may_read yes $(usb_raw 1209:c104); }
check "apps may use a key for signing in" wait_for 20 usb_key
usb unplug security-key
usb plug keyboard
check "a keyboard is there" wait_for 20 usb_there 1209:c101
udevadm settle # Before, its files belong to nobody else yet.
check "no app can read along what is typed" may_read no $(usb_events 1209:c101)
check "nor past the keyboard's driver" may_read no $(usb_raw 1209:c101)
usb unplug keyboard
