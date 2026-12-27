# Checks of one feature

Each feature brings a file of its own, so that two people adding checks never change the same
lines: `all/NAME.sh` runs in every edition, `tv/NAME.sh`, `phone/NAME.sh` and `desk/NAME.sh` in one.

`tools/check.py` puts them into `tools/check-inside.sh`, after the shell and the apps were checked
and before the look at what failed to start. They run in the order of their names, first those in
`all`, and can use what is defined above them there: `check`, `wait_for`, `has_window`, `as_user`,
`person`, and on a TV or a desk `usb`, which plugs in a pretend USB device ([how](../usb/README.md)).
Leave the device as you found it, because other checks come after yours.

```bash
# What a person would notice if this broke.
check "Bluetooth starts with the TV" systemctl is-enabled bluetooth.service
```
