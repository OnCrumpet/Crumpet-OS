# Saver, balanced and performance. A virtual machine has no such modes of its own, and then Plasma rightly shows none.
# So power-profiles-daemon plays a computer that has all three for a moment: it can do that by itself, for tests.
power_bus=(org.freedesktop.UPower.PowerProfiles /org/freedesktop/UPower/PowerProfiles org.freedesktop.UPower.PowerProfiles ActiveProfile)
power_is() { is "$(busctl get-property "${power_bus[@]}")" "s \"$1\""; }
power_plasma() { bus call org.kde.Solid.PowerManagement /org/kde/Solid/PowerManagement/Actions/PowerProfile org.kde.Solid.PowerManagement.Actions.PowerProfile "$@"; }
power_choices() { is "$(power_plasma profileChoices)" "$1"; }
power_choose() { power_plasma setProfile s "$1" && power_is "$1"; }
power_pretend=/run/systemd/system/power-profiles-daemon.service.d
power_again() { systemctl daemon-reload && systemctl restart power-profiles-daemon.service; }
power_play() { mkdir -p $power_pretend && printf '[Service]\nEnvironment=POWER_PROFILE_DAEMON_FAKE_DRIVER=1\n' > $power_pretend/pretend.conf && power_again; }
power_real() { rm -r $power_pretend && power_again; }
check "the power modes start with the computer" systemctl is-enabled power-profiles-daemon.service
# Asked before it is started anew below, which would hide that it never came up.
check "and are there" wait_for 30 systemctl is-active power-profiles-daemon.service
check "a computer with power modes can be played" power_play
check "Plasma knows all three" wait_for 30 power_choices 'as 3 "power-saver" "balanced" "performance"'
check "the saver can be chosen without a password" power_choose power-saver
check "and performance" power_choose performance
check "and balanced again" power_choose balanced
check "the computer is itself again" power_real
# No virtual machine has a battery whose charging can be stopped, so only who may do it is asked.
# systemd-run would make one $ of the two.
power_charge() { person --expand-environment=no sh -c 'pkcheck --action-id org.kde.powerdevil.chargethresholdhelper.setthreshold --process $$'; }
check "where charging stops can be chosen without a password" power_charge
# 1 and 2 are pkcheck's own ways to say no.
power_refused() { runuser -u nobody -- sh -c 'pkcheck --action-id org.kde.powerdevil.chargethresholdhelper.setthreshold --process $$'; case $? in 1 | 2) ;; *) return 1 ;; esac; }
check "but not by somebody who is not at the computer" power_refused
