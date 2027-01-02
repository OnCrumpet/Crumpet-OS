# Saver, balanced and performance. A virtual machine has the first two, which is enough to see that Plasma can choose.
power_bus=(org.freedesktop.UPower.PowerProfiles /org/freedesktop/UPower/PowerProfiles org.freedesktop.UPower.PowerProfiles ActiveProfile)
power_is() { is "$(busctl get-property "${power_bus[@]}")" "s \"$1\""; }
power_choose() { person busctl set-property "${power_bus[@]}" s "$1" && power_is "$1"; }
check "the power modes start with the computer" systemctl is-enabled power-profiles-daemon.service
check "Plasma knows them" wait_for 30 eval 'bus call org.kde.Solid.PowerManagement /org/kde/Solid/PowerManagement/Actions/PowerProfile org.kde.Solid.PowerManagement.Actions.PowerProfile profileChoices | tee /dev/stderr | grep -q power-saver'
check "the saver can be chosen without a password" power_choose power-saver
check "and balanced again" power_choose balanced
# No virtual machine has a battery whose charging can be stopped, so only who may do it is asked.
# systemd-run would make one $ of the two.
power_charge() { person --expand-environment=no sh -c 'pkcheck --action-id org.kde.powerdevil.chargethresholdhelper.setthreshold --process $$'; }
check "where charging stops can be chosen without a password" power_charge
# 1 and 2 are pkcheck's own ways to say no.
power_refused() { runuser -u nobody -- sh -c 'pkcheck --action-id org.kde.powerdevil.chargethresholdhelper.setthreshold --process $$'; case $? in 1 | 2) ;; *) return 1 ;; esac; }
check "but not by somebody who is not at the computer" power_refused
