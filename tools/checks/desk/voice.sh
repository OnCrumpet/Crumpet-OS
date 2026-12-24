# The first setup's voice, and the screen reader that goes on after it, but only for who wants it.
says() { as_user --pipe --wait espeak-ng -v "$1" --stdout "$2" | wc -c | tee /dev/stderr | { read -r bytes; [ "$bytes" -gt 20000 ]; }; }
check "a voice can read the setup aloud" says fr "Choisissez votre langue"
quiet_until_asked() { ! systemctl --machine=crumpet@.host --user is-active orca.service; }
check "the screen reader is there" test -x /usr/bin/orca
check "it does not talk by itself" quiet_until_asked
