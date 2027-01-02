#!/bin/bash
# test-secure-start.sh
# What /usr/lib/crumpet-os/secure-start answers and writes, in seconds and without a virtual machine: the firmware and mokutil are
# stand-ins, in a folder that is thrown away. The real ones are in the test "secure" of test-updates.sh.
set -uo pipefail
top=$(dirname "$(dirname "$(readlink -f "$0")")")
work=$(mktemp -d); trap 'rm -rf "$work"' EXIT
mkdir -p "$work"/{bin,ours,efivars,var}
failed=0
is() { if [ "$2" = "$3" ]; then echo "  ok: $1"; else echo "  FAILED: $1: \"$2\", not \"$3\""; failed=1; fi; }
sed "s|/usr/lib/crumpet-os/secure-boot|$work/ours|; s|/usr/lib/systemd/boot/efi/|$work/|; s|/var/lib/crumpet-os|$work/var|
  s|/sys/firmware/efi/efivars|$work/efivars|; s|/usr/lib/crumpet-os/on-trial|$work/bin/on-trial|" \
  "$top/mkosi.extra/usr/lib/crumpet-os/secure-start" > "$work/secure-start"
! grep -nE '(^|[ "=(])/(usr/lib|var|sys)/' "$work/secure-start" | grep -v '^[0-9]*:#' || { echo "A path of the real system is left."; exit 1; }
it() { PATH=$work/bin:$PATH bash "$work/secure-start" "$@" 2>&1; }
# As mokutil 0.7.2 does it: 1 for a key that is known, 0 for one that is not.
cat > "$work/bin/mokutil" <<M
#!/bin/bash
cd "$work"
name=\$(md5sum < "\${2:-/dev/null}" | head -c 10)
case \$1 in
  --test-key)
    [ ! -e broken ] || { echo "EFI variables are not supported on this system" >&2; exit 255; }
    if grep -qs \$name trusted; then echo "\$2 is already enrolled"; exit 1; fi
    if grep -qs \$name asked; then echo "\$2 is already in the enrollment request"; exit 1; fi
    echo "\$2 is not enrolled" ;;
  --list-new) cat asked 2>/dev/null ;;
  --revoke-import) rm asked ;;
  --import) read -r one; read -r two; [ "\$one" = "\$two" ] || exit 1; echo "\$one" > code; [ -e forgets ] || echo "\$name a key" >> asked ;;
  --timeout) echo "\$2" > timeout ;;
  *) exit 1 ;;
esac
M
printf '#!/bin/bash\n[ -e "%s/trial" ]\n' "$work" > "$work/bin/on-trial"
printf '#!/bin/bash\nif [ "$1" = -x ]; then echo "%s/esp"; else echo "$*" > "%s/bootctl"; fi\n' "$work" "$work" > "$work/bin/bootctl"
chmod +x "$work"/bin/*
secure() { printf "\\x06\\x00\\x00\\x00\\x0$1" > "$work/efivars/SecureBoot-8be4df61-93ca-11d2-aa0d-00e098032b8c"; }
trust() { md5sum < "$1" | head -c 10 > "$work/trusted"; }
menu() { echo "$2 #### LoaderInfo: systemd-boot $1 ####" > "$work/systemd-bootx64.efi.signed"; }
signed() { echo shim > "$work/ours/shimx64.efi"; echo mok > "$work/ours/mmx64.efi"; echo cer > "$work/ours/crumpet-os.cer"; echo 1 > "$work/ours/number"; menu 263-2-arch new; }
disk() { rm -rf "$work/esp"; mkdir -p "$work"/esp/EFI/{BOOT,systemd}; echo start menu | tee "$work/esp/EFI/BOOT/BOOTX64.EFI" > "$work/esp/EFI/systemd/systemd-bootx64.efi"; }

# What the TV edition does not have.
printf '#!/bin/bash\ntouch "%s/missing"; exit 127\n' "$work" > "$work/bin/cmp"; cp "$work/bin/cmp" "$work/bin/diff"; chmod +x "$work/bin/"{cmp,diff}

echo "Asking"
it ask > /dev/null; is "when no variable of the firmware can be seen, nobody knows" $? 1
echo > "$work/efivars/Other"; is "firmware without Secure Boot" "$(it ask)" off
secure 0; is "nor with Secure Boot off" "$(it ask)" off
is "  and no key is made in an image that is not signed" "$(it ask own; ls "$work/var")" off
secure 1; [[ $(it ask) == *"is not signed for it"* ]]; is "an image that is not signed says so" $? 0
signed; said=$(it ask); [[ $said =~ ^code\ [1-9][0-9]{3}$ ]]; is "a new key is asked for" "$? $said" "0 code $(cat "$work/code")"
is "  with a minute to answer" "$(cat "$work/timeout")" 60
said=$(it ask); is "asked again there is a code that is known" "$said $(wc -l < "$work/asked")" "code $(cat "$work/code") 1"
echo "0123456789 of somebody else" > "$work/asked"; it ask > "$work/said"; is "the request of somebody else stays" "$? $(cat "$work/asked")" "1 0123456789 of somebody else"
rm "$work/asked"; touch "$work/forgets"; it ask > /dev/null; is "firmware that keeps nothing is no success" $? 1; rm "$work/forgets"
touch "$work/broken"; it ask > /dev/null; is "nor is a mokutil that does not work" $? 1; rm "$work/broken"; rm -f "$work/asked"
printf 1234 > "$work/efivars/SecureBoot-8be4df61-93ca-11d2-aa0d-00e098032b8c"; it ask > /dev/null; is "a variable without a value is not \"off\"" $? 1; secure 1
trust "$work/ours/crumpet-os.cer"; is "a key that is known" "$(it ask)" trusted
said=$(it ask own); [[ $said == code\ * ]]; is "the device's own is another one" $? 0
is "  that only root can read" "$(stat -c %a "$work/var/start-key" "$work/var/start-key/key.pem" | xargs)" "700 600"
key=$(md5sum < "$work/var/start-key/key.pem"); trust "$work/var/start-key/key.cer"
is "  and that stays" "$(it ask own) $(md5sum < "$work/var/start-key/key.pem")" "trusted $key"
rm "$work/var/start-key/key.cer"; it ask own > /dev/null; openssl x509 -in "$work/var/start-key/key.crt" -noout -pubkey | cmp -s - <(openssl pkey -in "$work/var/start-key/key.pem" -pubout)
is "one that a power cut left half made is made anew" $? 0

secure 0; mkdir "$work/esp"; echo cer > "$work/esp/crumpet-os.cer"
is "with Secure Boot off the key is there too, to be confirmed later" "$(it ask own; cmp "$work/var/start-key/key.cer" "$work/esp/this-device.cer" && echo same)" "off
same"
printf '#!/bin/bash\nexit 1\n' > "$work/bin/cp"; chmod +x "$work/bin/cp"; rm "$work/esp/this-device.cer"
is "  but a full start partition is no reason to refuse" "$(it ask own)" off; rm "$work/bin/cp"; secure 1

echo "Putting it there"
chain() { (cd "$work/esp" && for f in EFI/BOOT/{BOOTX64.EFI,grubx64.efi,mmx64.efi} EFI/systemd/{systemd-bootx64.efi,grubx64.efi,mmx64.efi} crumpet-os.cer; do cut -d' ' -f1 "$f" 2>/dev/null || echo none; done | xargs); }
disk; it put "$work/esp"; is "the whole chain" "$(chain)" "shim new mok shim new mok cer"
is "  and nothing left behind" "$(find "$work/esp" -name '*.new')" ""
# The power goes in the middle of the Nth file, or just before it gets its name.
breaks() { # cp or mv
  printf '#!/bin/bash\necho >> "%s/calls"\nif [ "$(wc -l < "%s/calls")" = "$(cat "%s/cut")" ]; then [ %s = mv ] || echo -n ha > "${@: -1}"; kill -9 $PPID; exit; fi\nexec /usr/bin/%s "$@"\n' \
    "$work" "$work" "$work" $1 $1 > "$work/bin/$1"; chmod +x "$work/bin/$1"
}
for what in cp mv; do
  breaks $what
  for cut in 1 2 3 4 5 6 7 8 9; do
    disk; echo $cut > "$work/cut"; rm -f "$work/calls"; it put "$work/esp" 2> /dev/null
    now=$(chain); ok=no
    # Each file is the old one, the new one or not there. A shim is only there with what it starts.
    [[ $now =~ ^(start|shim)\ (none|new)\ (none|mok)\ (start|shim)\ (none|new)\ (none|mok)\ (none|cer)$ && ! $now =~ shim\ none && ! $now =~ new\ none && ! $now =~ ^(shim|start\ new).*start ]] && ok=yes
    is "  cut off in $what number $cut" "$ok $now" "yes $now"
    echo 0 > "$work/cut"; it put "$work/esp"; is "    and the next time all of it" "$(chain)$(find "$work/esp" -name '*.new')" "shim new mok shim new mok cer"
  done
  rm "$work/bin/$what"
done
# The same when a device gets a newer menu and shim. Whatever it was, the next start of it repairs that.
cutting() {
  rm -rf "$work/before"; cp -r "$work/esp" "$work/before"; breaks $1
  for cut in 1 2 3 4; do
    rm -r "$work/esp"; cp -r "$work/before" "$work/esp"; echo $cut > "$work/cut"; rm -f "$work/calls"; update > /dev/null 2>&1
    [[ $(chain) =~ ^(repaired|third)\ newer\ mok\ (repaired|third)\ newer\ mok\ cer$ ]]; is "  an update cut off in $1 number $cut" "$? $(chain)" "0 $(chain)"
    # Whoever goes back then keeps each file that is already the newer one.
    now=$(chain); mv "$work/ours" "$work/third"; cp -r "$work/third" "$work/ours"; echo repaired > "$work/ours/shimx64.efi"; echo 2 > "$work/ours/number"
    echo 0 > "$work/cut"; update > /dev/null; gone=$(comm -12 <(tr ' ' '\n' <<< "$now" | grep -n third | sort) <(chain | tr ' ' '\n' | grep -n repaired | sed s/repaired/third/ | sort))
    is "    and then going back" "$gone" ""; rm -r "$work/ours"; mv "$work/third" "$work/ours"
    is "    and the next time all of it" "$(update)" "0 third newer mok third newer mok cer"
  done
  rm "$work/bin/$1"
}
rm -r "$work/esp/EFI/systemd"; it put "$work/esp"; is "without the folder of the firmware's list" "$(chain)" "shim new mok none none none cer"
it put "$work/nowhere" > /dev/null; is "a folder without start files" $? 1
mv "$work/ours" "$work/away"; disk; it put "$work/esp" > /dev/null; is "not signed, with Secure Boot on" "$? $(chain)" "1 start none none start none none none"
secure 0; it put "$work/esp"; is "not signed, with Secure Boot off" "$? $(chain)" "0 start none none start none none none"
mv "$work/away" "$work/ours"

echo "A newer start menu"
update() { rm -f "$work/bootctl"; it update > "$work/said"; echo "$? $(chain)"; }
secure 1; trust "$work/ours/crumpet-os.cer"; disk
update > /dev/null; is "without a shim, systemd does it" "$(cat "$work/bootctl")" "--variables=no --graceful update"
it put "$work/esp"; menu 264-1-arch newer; touch "$work/trial"; is "not while a version is on trial" "$(update)" "0 shim new mok shim new mok cer"; rm "$work/trial"
echo nothing > "$work/trusted"; is "not with a key that is not trusted" "$(update)" "0 shim new mok shim new mok cer"
trust "$work/ours/crumpet-os.cer"; is "but otherwise" "$(update)" "0 shim newer mok shim newer mok cer"
echo repaired > "$work/ours/shimx64.efi"; echo 2 > "$work/ours/number"; is "a repaired shim with the same menu" "$(update)" "0 repaired newer mok repaired newer mok cer"
touch -d 2020-01-01 "$work"/esp/EFI/*/*; update > /dev/null; is "  and only once" "$(find "$work/esp/EFI" -type f -newermt 2021-01-01)" ""
echo shim > "$work/ours/shimx64.efi"; echo 1 > "$work/ours/number"; is "but not the one before it, after going back" "$(update)" "0 repaired newer mok repaired newer mok cer"
echo third > "$work/ours/shimx64.efi"; echo 3 > "$work/ours/number"
cutting cp; cutting mv
# What is left of a damaged number. Going back is tried each time.
older() { mv "$work/ours" "$work/third"; cp -r "$work/third" "$work/ours"; echo older > "$work/ours/shimx64.efi"; echo 2 > "$work/ours/number"; update; rm -r "$work/ours"; mv "$work/third" "$work/ours"; }
update > /dev/null; kept="third newer mok third newer mok cer"
: > "$work/esp/EFI/BOOT/shim-number"; is "one number is empty" "$(older) $(update)" "0 $kept 0 $kept"
is "  and is mended" "$(cat "$work/esp/EFI/BOOT/shim-number")" 3
echo ab > "$work/esp/EFI/BOOT/shim-number"; : > "$work/esp/EFI/systemd/shim-number"; is "both are damaged" "$(older) $(cat "$work/said")" "1 $kept It cannot be seen which shim is on the start partition, so it stays."
rm "$work"/esp/EFI/*/shim-number; echo from before > "$work/esp/EFI/BOOT/BOOTX64.EFI"; is "a shim from before there were numbers" "$(update)" "0 $kept"
mv "$work/ours/number" "$work/"; is "an image without a number is not signed" "$(it put "$work/esp" | cut -d. -f1)" "Secure Boot is on, and this version of Crumpet OS is not signed for it"; mv "$work/number" "$work/ours/"
menu 263-2-arch older; is "never an older one" "$(update)" "0 third newer mok third newer mok cer"
menu 265-1-arch newest; echo nothing > "$work/trusted"; secure 0; is "with Secure Boot off nobody has to trust it" "$(update)" "0 third newest mok third newest mok cer"
rm "$work"/efivars/*; rm -r "$work/esp"; mkdir -p "$work/esp/EFI/BOOT"; is "a start partition without a shim needs no variables of the firmware" "$(update | cut -d" " -f1) $(cat "$work/bootctl")" "0 --variables=no --graceful update"
[ ! -e "$work/missing" ]; is "all of it without a program that the TV edition does not have" $? 0
exit $failed
