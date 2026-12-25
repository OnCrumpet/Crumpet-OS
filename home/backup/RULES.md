# What must always hold in Crumpet Backup

A change to `engine` that breaks one of these is wrong, however useful it is. `tests/rules.py` stops and
breaks the steps below on purpose and checks them.

0. **Nothing is saved before the person was asked.** What, where and how often is filled in beforehand, and only
   "Back up" writes it down. Until then no timer and no drive that is plugged in starts anything. What the person
   turned off is in no later backup.
1. **Nothing is lost.** A person's file is never replaced or deleted. The drive's older backups go only
   when a newer one is complete, or when the drive is full. The newest three always stay, by their time and by
   the order in which they were made, as a clock can be wrong.
2. **Nothing outside is touched.** On the drive, Backup writes and deletes only inside "Crumpet Backup", and follows
   no link there. What it puts back lands in one new folder that is not hidden, never among settings, where a program
   or a way round the PIN could hide.
3. **Whatever failed, is unfinished or is not in the backup is said,** in the app, until the person
   has seen it or does something else. When the device is too full to write that down, it is remembered until a restart.
4. **A complete backup is never called failed, and an incomplete one never complete.** All that a backup
   wrote is read back from the drive itself, not from the device's memory, before it counts. A drive on which
   that or the check finds damage is said to be damaged, and one that could not be checked is not.
5. **Nothing stays in the way.** After any failure the next backup works, without the person doing anything,
   unless the drive itself is damaged.
6. **Words from a drive are only words.** They have a known shape and size before anything uses them, and
   can be neither an option nor a command.
7. **What is private stays so.** The code is shown once and never written to a disk or a drive. An
   old one works until the person has kept the new one. Only a drive that the
   person chose for it gets a backup.
8. **Every wait for another program ends by itself or with Stop.**
9. **Reading needs no writing.** A drive that is full or can only be read still gives everything back.

On a place on the network (a Nextcloud, a network drive, another computer, rented storage) these hold as well:

10. **Each device has a folder of its own there** and writes, locks and tidies up only in that. Another device's
    folder is only read.
11. **What leaves the device is always locked with a code,** and the way there is encrypted (https, or SSH with
    the key that the person saw) or a network drive that the person typed in.
12. **The password for the place** is encrypted with a key of this device, is on no command line, and goes only to
    the address that the person typed, and to another computer only if it shows the key it had before. If it cannot be encrypted, the place is not connected.
13. **A place that does not answer is like a drive that is not plugged in.** One that no longer lets us in is said.
14. **What was sent is fetched again over a new connection** before the backup counts as complete.

## The steps, and what happens if one is cut off or fails

"Cut off" is a power cut, Stop, or the drive pulled out. The engine does every step, as the person, without
administrator's rights.

| Backing up | Cut off | Fails |
|---|---|---|
| 1. Snapshot of the home folder | Emptied by the next one | The files are read as they are |
| 2. restic writes the backup | The next one uses what is there | Said; older backups stay. Full: older ones make room, once. For that 64 MB on the drive are kept free by a file, as making room takes some, too |
| 3. What is not in it is listed: unreadable files, what is on another disk or in a subvolume, links to hidden folders | The next one | Unreadable files are still named |
| 4. All that is new on the drive is read back, and 128 MB of the rest | Not called complete. The next one reads it back too | Said: the drive is damaged. On the network, what never came while the rest did is first "no answer", and damaged only if it does not come the next time either |
| 5. Older backups go | Goes on next time | Noted; goes on next time. The backup counts |
| 6. Names of the devices, on the drive | Written next time | Noted. The backup counts |
| 7. "Last backup" is noted | The next one comes sooner | The same |
| 8. The snapshot is emptied | Next time | Next time |

| Putting back | Cut off | Fails |
|---|---|---|
| 1. Everything is fetched into a hidden folder beside the others | Said. Used again if the same is asked for within two days on which the device is on, then deleted | Said; nothing was touched. What cannot be read is named in a text file, and the rest goes on |
| 2. That folder gets its name, "From the backup of" and the day | It is there whole or not at all | Said; as in 1 |
| 3. The result is noted | The folder is there, the app does not say so | The same |
