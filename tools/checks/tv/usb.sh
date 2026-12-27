# What people plug into a TV. The devices are pretend ones (tools/usb), but in a real USB port, and
# everything from the kernel to our apps does with them what it would do with others.
# usb_events MAKER:MODEL, usb_there MAKER:MODEL: as the kernel knows it
usb_events() {
  local f
  for f in /sys/class/input/event*/device/id; do
    [ "$(cat "$f/vendor"):$(cat "$f/product")" != "$1" ] || { f=${f%/device/id}; echo "/dev/input/${f##*/}"; }
  done
}
usb_all() { local f; [ -d /sys/bus/usb/devices/usb1 ] && for f in /sys/bus/usb/devices/*/idVendor; do echo "$(cat "$f"):$(cat "${f%Vendor}Product")"; done; }
usb_there() { usb_all | tee /dev/stderr | grep -qx "$1"; }
usb_gone() { local all; all=$(usb_all) && [ -n "$all" ] && echo "$all" && ! grep -qx "$1" <<< "$all"; }
may() { is "$(person sh -c "[ -$1 '$2' ] && echo yes || echo no")" "$3"; }

usb_shot() { echo "CHECK shot $1"; wait_for 60 curl -sf "http://10.0.2.2:8001/taken/$1" || echo "CHECK FAIL there is no picture $1"; }
usb_home=$(pgrep -u crumpet -x crumpet-home)

# Controllers. The home screen writes down which one was used last, once it has heard a button of it.
usb_home_has() {
  local home event
  home=$(pgrep -u crumpet -x crumpet-home) || return 1
  for event in $(usb_events "$1"); do ls -l "/proc/$home/fd" | grep "$event\$" && return; done
  return 1
}
usb_last_was() { is "$(person sed -n 's/^controller=//p' /home/crumpet/.config/crumpet-home/settings.conf)" "$1"; }
usb_pad() {
  usb plug "$1"
  check "the home screen takes a controller that is plugged in ($1)" wait_for 40 usb_home_has "$2"
  usb press "$1" down up
  check "it hears the buttons ($1)" wait_for 10 usb_last_was "$2"
}
# Cheap and old ones call themselves a joystick, and have their buttons under other numbers.
for usb_one in "xbox 045e:0b12" "xbox360 045e:028e" "ps4 054c:09cc" "switch 057e:2009" "8bitdo 2dc8:3106" "cheap-pad 1209:c301" "old-joystick 1209:c302"; do
  usb_pad $usb_one
  usb unplug "${usb_one% *}"
done

# The PlayStation 5's is a sound card as well. Nobody wants the film's sound in their controller.
usb_output() { person pactl get-default-sink; }
usb_before=$(usb_output)
usb_sink() { person pactl list short sinks | tee /dev/stderr | awk -v name="$1" '$2 ~ name { print $2; exit }'; }
usb_has_sink() { [ -n "$(usb_sink "$1")" ]; }
usb_still() { [ -n "$usb_before" ] && is "$(usb_output)" "$usb_before"; }
usb_pad ps5 054c:0ce6
check "the sound server knows the controller's speaker" wait_for 20 usb_has_sink DualSense
sleep $((2 * slower)) # It would move a moment later.
check "the sound stays where it was" usb_still
# Not what the TV plays, which programs are offered as well.
usb_listens() { person pactl get-default-source | tee /dev/stderr | grep '^alsa_input' | grep -q "$1"; }
check "without another microphone the controller's is used" wait_for 10 usb_listens DualSense
# Its middle button leads out of an app. With a loose cable it comes and goes, and still works afterwards:
# in between the home screen hears another one, so that its button has to be a new one.
as_user --unit=try-usb --setenv=LC_ALL=en_US.UTF-8 --setenv=LANGUAGE=en crumpet-help
check "an app is open" wait_for 60 has_window help
sleep $((5 * slower))
usb_shot usb-app
usb press ps5 ps
sleep $((5 * slower))
usb_shot usb-home
echo "CHECK differ usb-app usb-home"
systemctl --machine=crumpet@.host --user stop try-usb
usb unplug ps5
usb_pad xbox 045e:0b12
usb loose ps5 5
usb_pad ps5 054c:0ce6
usb unplug xbox
usb unplug ps5
# The buttons of an old one. OK leads to the questions of Help and Back out of them, so the app is still open: without
# OK, Back would have closed it, as the next one does.
usb plug old-joystick
as_user --unit=try-usb --setenv=LC_ALL=en_US.UTF-8 --setenv=LANGUAGE=en crumpet-help
check "an app is open again" wait_for 60 has_window help
sleep $((5 * slower))
usb press old-joystick 3 2
usb_shot usb-old # Once there is a picture, the buttons were pressed.
sleep $((3 * slower))
usb_app_is() { is "$(systemctl --machine=crumpet@.host --user is-active try-usb)" "$1"; }
check "OK on an old controller leads further into an app" usb_app_is active
usb press old-joystick 2
check "and Back out of it" wait_for 30 usb_app_is inactive
systemctl --machine=crumpet@.host --user stop try-usb
usb unplug old-joystick

# A headset. Whoever chooses it hears the film in it, and pulling it out brings the sound back.
usb_tone=/var/home/crumpet/check-tone.wav
person ffmpeg -v error -y -f lavfi -i sine=frequency=440:duration=8 -ar 48000 -ac 2 $usb_tone
usb_volume() { person pactl get-sink-volume @DEFAULT_SINK@ | grep -o '[0-9]*%' | head -1; }
usb plug headset
check "the sound server knows a headset" wait_for 20 usb_has_sink Headset
person pactl set-default-sink "$(usb_sink Headset 2> /dev/null)"
person pw-play $usb_tone &
usb did headset played
usb_loud=$(usb_volume)
usb press headset quieter quieter
usb_quieter() { local now; now=$(usb_volume); echo "$usb_loud, then $now"; [ -n "$usb_loud" ] && [ -n "$now" ] && [ "${now%\%}" -lt "${usb_loud%\%}" ]; }
check "the buttons of a headset change how loud it is" wait_for 10 usb_quieter
# While it plays, as somebody who gets up would.
usb unplug headset
check "without the headset the sound is back where it was" wait_for 20 usb_still
wait $!

# What can be heard and seen, by the person at the TV.
usb_source() { person pactl list short sources | awk -v name="$1" '$2 ~ name && $2 !~ /monitor/ { print $2; exit }'; }
usb_hears() {
  local from; from=$(usb_source "$1") && [ -n "$from" ] || return 1
  # Loudest sample of a second: silence is -91 dB.
  person ffmpeg -hide_banner -f pulse -i "$from" -t 1 -af volumedetect -f null - 2>&1 | tee /dev/stderr | grep -o 'max_volume: .*' | grep -vq -- '-91'
}
usb_sees() {
  local camera; camera=$(ls /dev/v4l/by-id/*Webcam*index0) || return 1
  person ffmpeg -v error -y -f v4l2 -i "$camera" -frames:v 3 -f null -
}
usb plug webcam
check "the picture of a webcam can be seen" wait_for 20 usb_sees
check "and its microphone hears" wait_for 20 usb_hears Webcam
usb unplug webcam
rm -f $usb_tone

# Sticks and disks, as other systems prepare them. Photos opens what is put in, and stays when it is pulled out.
as_user --unit=try-usb crumpet-photos
check "Crumpet Photos opens a window for them" wait_for 60 has_window photos
usb_opened() { findmnt -no TARGET,OPTIONS -S "LABEL=$1" | tee /dev/stderr | grep -q .; }
usb_closed() { findmnt / > /dev/null && ! grep -E "/run/media/crumpet/$1" /proc/self/mounts; }
for usb_kind in exfat ntfs ext4; do
  usb plug stick $usb_kind.img
  check "a stick made with $usb_kind opens" wait_for 30 usb_opened ${usb_kind^^}
  usb unplug stick
  check "and is gone when it was pulled out ($usb_kind)" wait_for 20 usb_closed ${usb_kind^^}
done
usb plug locked-stick exfat.img
check "a stick that is locked opens" wait_for 30 usb_opened EXFAT
usb unplug locked-stick
usb plug card-reader
check "a card reader without a card is there" wait_for 20 usb_there 1209:c603
check "Crumpet Photos is still open" has_window photos
usb unplug card-reader
systemctl --machine=crumpet@.host --user stop try-usb

# A second network. The first one keeps the way to the internet.
usb_route() { ip route show default | head -1; }
usb_first=$(usb_route)
usb_on_net() { nmcli -g GENERAL.STATE,IP4.ADDRESS device show "$(basename "$(ls -d /sys/bus/usb/devices/*/net/*)")" | tee /dev/stderr | grep -qF '10.77.0.2/24'; }
usb plug network
check "a network adapter connects by itself" wait_for 40 usb_on_net
usb_both_routes() { ip route show default | tee /dev/stderr | grep -q 'via 10.77.0.1'; }
check "it offers a second way to the internet" wait_for 20 usb_both_routes
usb_same_route() { [ -n "$usb_first" ] && is "$(usb_route)" "$usb_first"; }
check "the way to the internet stays the same" usb_same_route
usb unplug network

# Who may use what. A security key has to be open to the browser, and a keyboard to nobody, or an app could read along.
usb_raw() { local f; for f in /sys/class/hidraw/*/device; do ! grep -qi "HID_ID=0003:0000${1%:*}:0000${1#*:}" "$f/uevent" || { f=${f%/device}; echo "/dev/${f##*/}"; }; done; }
usb_may_raw() { local raw; raw=$(usb_raw "$1"); [ -n "$raw" ] && may r "$raw" "$2"; }
usb plug security-key
check "apps may use a key for signing in" wait_for 20 usb_may_raw 1209:c104 yes
usb unplug security-key
usb plug air-remote
usb_events_there() { [ -n "$(usb_events "$1")" ]; }
check "a remote with a stick of its own is there" wait_for 20 usb_events_there 1209:c102
udevadm settle
usb_no_reader() { local event; [ -n "$(usb_events "$1")" ] || return 1; for event in $(usb_events "$1"); do may r "$event" no || return 1; done; }
check "no app can read along what is typed" usb_no_reader 1209:c102
check "nor past the keyboard's driver" usb_may_raw 1209:c102 no
usb_loud=$(usb_volume)
usb press air-remote quieter quieter
check "its buttons for the volume work" wait_for 10 usb_quieter
usb press air-remote louder louder
usb unplug air-remote
usb plug bluetooth
usb_radio() { busctl --system tree --list org.bluez | grep -x '/org/bluez/hci[0-9]*'; }
check "a Bluetooth stick is taken" wait_for 30 usb_radio
usb unplug bluetooth

# Broken ones. The TV goes on, and takes the next one.
usb plug liar
usb unplug liar
usb vainly plug mute
usb did mute asked
usb unplug mute
usb plug odd-name
check "a controller with a strange name is taken" wait_for 40 usb_home_has 1209:c502
sleep $((2 * slower))
usb_shot usb-name
usb unplug odd-name
check "it is gone again" wait_for 20 usb_gone 1209:c502
usb_same_home() { [ -n "$usb_home" ] && is "$(pgrep -u crumpet -x crumpet-home)" "$usb_home"; }
check "the home screen went on through all of it" usb_same_home
usb_kernel_well() { local log; log=$(journalctl -b -k -o cat --no-pager) && [ -n "$log" ] && ! grep -E 'BUG:|Oops|Call Trace|general protection|refcount_t' <<< "$log"; }
check "and the kernel has nothing to complain about" usb_kernel_well
