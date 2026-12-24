# What must always hold in Crumpet Backup

A change to `engine` that breaks one of these is wrong, however useful it is. `tests/rules.py` stops and
breaks the steps below on purpose and checks them.

1. **Nothing is lost.** A person's file is never replaced or deleted. The drive's older backups go only
   when a newer one is complete, or when the drive is full, and then the newest three stay.
2. **Nothing outside is touched.** On the drive, Backup writes and deletes only inside "Crumpet Backup", and follows
   no link there. What it puts back lands among the person's own files, contacts and fonts, never among settings,
   where a program or a way round the PIN could hide.
3. **Whatever failed, is unfinished or is not in the backup is said,** in the app, until it is finished or the
   person does something else.
4. **A complete backup is never called failed, and an incomplete one never complete.** A drive on which the
   check finds damage is said to be damaged.
5. **Nothing stays in the way.** After any failure the next backup works, without the person doing anything,
   unless the drive itself is damaged.
6. **Words from a drive are only words.** They have a known shape and size before anything uses them, and
   can be neither an option nor a command.
7. **What is private stays so.** The code is shown once and never written to a disk or a drive. Only a drive that the
   person chose for it gets a backup.
8. **Every wait for another program ends by itself or with Stop.**
9. **Reading needs no writing.** A drive that is full or can only be read still gives everything back.

## The steps, and what happens if one is cut off or fails

"Cut off" is a power cut, Stop, or the drive pulled out. The engine does every step, as the person, without
administrator's rights.

| Backing up | Cut off | Fails |
|---|---|---|
| 1. Snapshot of the home folder | Emptied by the next one | The files are read as they are |
| 2. restic writes the backup | The next one uses what is there | Said; older backups stay. Full: older ones make room, once |
| 3. What is not in it is listed: unreadable files, folders on another disk or in a subvolume | The next one | Unreadable files are still named |
| 4. 128 MB are read back | Not called complete | Said: the drive is damaged |
| 5. Older backups go | Goes on next time | Noted; goes on next time. The backup counts |
| 6. Names of the devices, on the drive | Written next time | Noted. The backup counts |
| 7. "Last backup" is noted | The next one comes sooner | The same |
| 8. The snapshot is emptied | Next time | Next time |

| Putting back | Cut off | Fails |
|---|---|---|
| 1. Everything is fetched beside the home folder | Said. Used again if the same is asked for on that day or the next | Said; nothing was touched |
| 2. `job.json` says: from here on, finish | As in 1 | As in 1 |
| 3. Files move to their place, one by one | Goes on within the hour, or in the app | A single file is counted and named. If all of it fails, that is said, what was fetched stays for 30 days on which the device is on, and it is tried again each hour. Backups go on, and the person can put back something else instead |
| 4. The result is noted, `job.json` goes | Again. Files that are in their place already then count as "already here" | As in 3 |
