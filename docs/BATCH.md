# Setting up many boxes

An install stick puts the same Crumpet OS on every box it is started from. It checks the box
first, checks the disk after, switches the box off, and adds a line about it to a list on the stick.
Nothing has to be typed and no network is needed.

> Tried in virtual machines only. Do the first real box by hand, and the whole list below with it,
> before a batch.

## Making the stick

On Linux, with `mtools`, `jq` and `binutils`:

```sh
tools/install-stick.sh disk-crumpet-os-tv_VERSION.raw.xz stick.raw \
  --batch --memory 8 --disk 250 --needs "wifi bluetooth"
sudo dd if=stick.raw of=/dev/STICK bs=4M conv=fsync status=progress
```

| Option | Does |
|---|---|
| `--batch` | Doesn't ask before it erases the disk. **Label that stick**: whatever starts from it is erased |
| `--memory`, `--disk` | Stops when the box has fewer GB than ordered |
| `--needs` | Stops when no Wi-Fi or Bluetooth chip is found. Whether it works shows in step 4 |

Without `--batch` it names the disk and waits for Enter. With none of the options at all, the stick is the same as
the `install-` file of a release: it starts into the [installer](INSTALLING.md), which is also for starting over a
box that no longer starts.

Use fast USB 3 sticks, all written from the same `stick.raw`. Two or three keep one person busy.
Each has a list of its own: put them together at the end, and look for board IDs that are there twice.

## Each box

1. In the firmware settings: **Secure Boot off**, USB before the disk (or use the key for its start menu), and
   **switch on when power comes back** to whatever the product should do.
2. Put the stick in and switch on. Blue is at work, **green is done**, **red is stopped** and says why.
3. When it has switched itself off, take out the stick and start the box once, up to the first setup.
4. Go through the first setup with the remote that comes with it, which tries the picture, Wi-Fi and sound over
   HDMI. Then check sleep and wake.
5. Settings > Erase this device, and switch off **after** the first setup is back. The buyer then
   starts with that. It destroys the key of whatever was saved ([ENCRYPTION.md](ENCRYPTION.md)).
6. Write the serial number on the box's own line in the list.

It stops, with nothing erased, when it finds no disk or more than one, or less than was asked
for. A second disk that needs more than ten seconds to show up can still be missed. It stops after
writing when what is on the disk is not what was written. Don't sell that box.

## The list

`boxes.csv`, in the first partition of the stick, which opens on Linux (Windows may keep that partition hidden): time, result, version,
serial number, board ID, network addresses, memory, disk, Wi-Fi, Bluetooth, Secure Boot, seconds
and a note. The time is that of the box, which nobody has set yet. It holds serial numbers of boxes people will own, so keep it like other customer records, and
delete it from the stick after the batch.

Look at the notes:

- **"its board id is not its own"** or **"another box has the same board id"**: the maker did not
  give each board its own number. Crumpet OS takes the machine ID from there, so two such boxes
  in one home look like one device to some routers and programs. Ask the maker to set it.
- **"the firmware did not take the start entry"**: it should still start from the ordinary start
  file. Make sure that it does with the stick out.

## What is the same and what is not

The system and the start files are the same to the last byte. Made on the box itself: the number of
each partition, the data partition and its key (on the first start), and the machine ID. No account, network or key
is on the stick or left behind by it.

## Only trying a device

`tools/try-stick.sh IMAGE stick.raw` makes a stick that starts Crumpet OS and leaves the device as it is: the
disks inside can only be read, nothing is kept, and erasing and updates are off. What the device has
and what works of it is in `crumpet-report.txt`, in the first partition of the stick, without
serial numbers, addresses, or names of networks and of what is connected by Bluetooth. The time in the
device's clock stays as it is, so with a wrong one, websites may not open.

`tools/test-sticks.sh IMAGE` tries all kinds in a virtual machine.
