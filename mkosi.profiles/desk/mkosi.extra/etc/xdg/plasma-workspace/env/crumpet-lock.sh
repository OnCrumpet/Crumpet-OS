# The computer signs in by itself, and is then locked at once (/etc/xdg/kscreenlockerrc). Without a
# password that would only be one more button to press, so those settings come first then. Always set, as
# systemd remembers it from one sign-in to the next.
open=/usr/share/crumpet-desk/open
dirs=:${XDG_CONFIG_DIRS:-/etc/xdg}:
dirs=${dirs//:$open:/:}
dirs=${dirs#:} dirs=${dirs%:}
! /usr/lib/crumpet-desk/no-password || dirs=$open:$dirs
export XDG_CONFIG_DIRS=${dirs:-/etc/xdg}
unset open dirs
