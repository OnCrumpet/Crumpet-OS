# The first setup's voice, and the screen reader that goes on after it, but only for who wants it.
says() { as_user --pipe --wait espeak-ng -v "$1" --stdout "$2" | wc -c | tee /dev/stderr | { read -r bytes; [ "$bytes" -gt 20000 ]; }; }
check "a voice can read the setup aloud" says fr "Choisissez votre langue"
# Plasma starts it as a plain program, not as a service.
quiet_until_asked() { pgrep -u crumpet -x plasmashell && ! pgrep -a -u crumpet -f '(^|/)orca( |$)'; }
check "the screen reader is there" test -x /usr/bin/orca
check "it does not talk by itself" quiet_until_asked
