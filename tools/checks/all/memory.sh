# Without it an added app can fail to open while others are: docs/MEMORY.md.
compressed() {
  local size
  size=$(swapon --show=NAME,SIZE --bytes --noheadings | tee /dev/stderr | awk '$1 == "/dev/zram0" { print $2 }')
  # Half of the memory, less a little for what the kernel keeps.
  [ "${size:-0}" -gt "$(awk '$1 == "MemTotal:" { print int($2 * 1024 * 0.45) }' /proc/meminfo)" ] || [ "${size:-0}" -ge 4000000000 ]
}
check "half as much memory again, compressed" compressed
# The kernel may not know it, and then takes another one that saves less.
check "the memory is compressed with zstd" grep -F "[zstd]" /sys/block/zram0/comp_algorithm
# A kernel without zswap has nothing to turn off.
zswap=/sys/module/zswap/parameters/enabled
[ ! -e $zswap ] || check "only one of the kernel's compressors runs" is "$(cat $zswap)" N
check "waiting apps are compressed before programs are dropped" is "$(sysctl -n vm.swappiness)" 150
