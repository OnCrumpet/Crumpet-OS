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
signed() { echo shim > "$work/ours/shimx64.efi"; echo mok > "$work/ours/mmx64.efi"; echo cer > "$work/ours/crumpet-os.cer"; menu 263-2-arch new; }
disk() { rm -rf "$work/esp"; mkdir -p "$work"/esp/EFI/{BOOT,systemd}; echo start menu | tee "$work/esp/EFI/BOOT/BOOTX64.EFI" > "$work/esp/EFI/systemd/systemd-bootx64.efi"; }

echo "Asking"
is "without UEFI nobody asks" "$(it ask)" off
secure 0; is "nor with Secure Boot off" "$(it ask)" off
is "  and no key is made" "$(it ask own; ls "$work/var")" off
secure 1; [[ $(it ask) == *"is not signed for it"* ]]; is "an image that is not signed says so" $? 0
signed; said=$(it ask); [[ $said =~ ^code\ [1-9][0-9]{3}$ ]]; is "a new key is asked for" "$? $said" "0 code $(cat "$work/code")"
is "  with a minute to answer" "$(cat "$work/timeout")" 60
said=$(it ask); is "asked again there is a code that is known" "$said $(wc -l < "$work/asked")" "code $(cat "$work/code") 1"
echo "0123456789 of somebody else" > "$work/asked"; it ask > "$work/said"; is "the request of somebody else stays" "$? $(cat "$work/asked")" "1 0123456789 of somebody else"
rm "$work/asked"; touch "$work/forgets"; it ask > /dev/null; is "firmware that keeps nothing is no success" $? 1; rm "$work/forgets"
touch "$work/broken"; it ask > /dev/null; is "nor is a mokutil that does not work" $? 1; rm "$work/broken"; rm -f "$work/asked"
trust "$work/ours/crumpet-os.cer"; is "a key that is known" "$(it ask)" trusted
said=$(it ask own); [[ $said == code\ * ]]; is "the device's own is another one" $? 0
is "  that only root can read" "$(stat -c %a "$work/var/start-key" "$work/var/start-key/key.pem" | xargs)" "700 600"
key=$(md5sum < "$work/var/start-key/key.pem"); trust "$work/var/start-key/key.cer"
is "  and that stays" "$(it ask own) $(md5sum < "$work/var/start-key/key.pem")" "trusted $key"
rm "$work/var/start-key/key.cer"; it ask own > /dev/null; openssl x509 -in "$work/var/start-key/key.crt" -noout -pubkey | cmp -s - <(openssl pkey -in "$work/var/start-key/key.pem" -pubout)
is "one that a power cut left half made is made anew" $? 0

echo "Putting it there"
chain() { (cd "$work/esp" && for f in EFI/BOOT/{BOOTX64.EFI,grubx64.efi,mmx64.efi} EFI/systemd/{systemd-bootx64.efi,grubx64.efi,mmx64.efi} crumpet-os.cer; do cut -d' ' -f1 "$f" 2>/dev/null || echo none; done | xargs); }
disk; it put "$work/esp"; is "the whole chain" "$(chain)" "shim new mok shim new mok cer"
is "  and nothing left behind" "$(find "$work/esp" -name '*.new')" ""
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
menu 263-2-arch older; is "never an older one" "$(update)" "0 shim newer mok shim newer mok cer"
menu 265-1-arch newest; echo nothing > "$work/trusted"; secure 0; is "with Secure Boot off nobody has to trust it" "$(update)" "0 shim newest mok shim newest mok cer"
exit $failed
