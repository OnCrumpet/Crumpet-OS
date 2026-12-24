# The PIN before the system is changed. The first setup was told not to ask, and so it ends here too.
# tools/test-updates.sh tries what it asks for.
pin() { as_user --pipe --wait crumpet-os-protect "${@:2}" < <(printf "$1"); }
not_the_pin() { pin "$1" "${@:2}" 2>&1 | tee /dev/stderr | grep -q "not the PIN"; }
kept() { is "$(pin "" status)" "{\"mode\": \"$1\"}"; }
check "a PIN can be chosen" pin '2580\n' choose ask
check "it is kept" kept ask
check "a wrong PIN does not switch it off" not_the_pin '1111\n' choose open
check "the PIN does" pin '2580\n' choose open
check "it does not ask any more" kept open
