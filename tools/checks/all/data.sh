# Erasing only destroys a key, so everything has to be locked with it. See docs/ENCRYPTION.md.
check "files, apps and settings are encrypted" is "$(findmnt -no SOURCE /var) $(blkid -o value -s TYPE /dev/disk/by-partlabel/crumpet-data)" "/dev/mapper/crumpet-data crypto_LUKS"
check "the disk hears which parts are empty" grep -q allow-discards <(cryptsetup luksDump /dev/disk/by-partlabel/crumpet-data)
keys() { [ "$(cryptsetup luksDump --dump-json-metadata /dev/disk/by-partlabel/crumpet-data | jq '.keyslots | length')" = 2 ]; }
check "there are two copies of the key" keys
check "processors without AES can encrypt too" modprobe -a adiantum
