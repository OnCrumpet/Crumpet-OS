# The device's own firmware lists us and its own tools, and none of them is another system.
firmware_lists() { ls /sys/firmware/efi/efivars | tee /dev/stderr | grep -q '^Boot[0-9A-F]\{4\}-'; }
none_found() { is "$(person crumpet-os-switch list)" "[]"; }
check "the firmware has a list of what it can start" firmware_lists
check "nothing in it is taken for another system" none_found
