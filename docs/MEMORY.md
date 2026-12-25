# Memory

Crumpet OS has no swap on the disk. Instead, every edition keeps what open apps don't use at the
moment compressed in memory (zram, set up by
[zram-generator](https://github.com/systemd/zram-generator)): up to half of the memory, 4 GB at most.
That is zram-generator's own default. Nothing of it is written to the disk, so it wears nothing
out and leaves nothing behind when the device is switched off.

## Why

On a virtual TV with 3.5 GB of memory, somebody had Crumpet Market, two websites and casting open, and
the app Recipes never opened: no window, no message. GNOME's library for pictures, glycin, limits each of
its helpers to 80% of the free memory, less 200 MB (`calculate_memory_limit` in `src/sandbox.rs` of
glycin 3.0.4). That left 80 MB, the helper stopped answering, and the app waited for it for good.
glycin counts free swap as free memory, so with zram the limit was 1.4 GB, and the app opened.

## The other two settings

- **`vm.swappiness` is 150.** With 60, the kernel's default, it rather drops pieces of programs and reads
  them from the disk again. The [kernel's documentation](https://docs.kernel.org/admin-guide/sysctl/vm.html)
  names values above 100 for swap in memory. In the same virtual TV, full to the brim, opening
  Recipes read about 28,000 such pieces with 150 and without zswap, and hundreds of thousands before. That was one try
  each, the second right after the first, so take it as a direction, not as a measurement.
- **zswap is off.** Arch's kernel turns it on, and it then compresses everything before zram gets it.

## Known limits

- An app that needs more than there is still ends, or never opens.
- `MemoryMax=` in a service counts only what is not compressed. A service that has to stay below its limit
  gets `MemorySwapMax=0` too, as the last page of the first setup does.
- Not measured: a real device, a phone, and what compressing costs in time or battery there.
