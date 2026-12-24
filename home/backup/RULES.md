# What must always hold in Crumpet Backup

Written before the last repairs, to judge the code by. A change to `engine` that breaks one of these is wrong,
however useful it is. `tests/rules.py` stops and breaks every step below on purpose and checks them.

1. **Nothing is lost.** A person's file is never replaced or deleted. Before an app's settings are swapped the
   old ones are moved, not deleted, and where the new ones cannot take their place the old ones go back.
   What was moved away can be put back for 30 days. The drive's older backups go only after a newer one is complete.
2. **Nothing outside is touched.** On the drive, Backup writes and deletes only inside "Crumpet Backup", and follows
   no link there. What it puts back lands where it was in the home folder, and never on what belongs to the
   device: the PIN's lock, which home screen is used, Backup's own keys.
3. **Whatever failed or is unfinished is said,** in the app, until it is finished or the person does something else.
4. **A complete backup is never called failed, and an incomplete one never complete.** A drive on which the
   check afterwards finds damage is said to be damaged.
5. **Nothing stays in the way.** After any failure the next backup works, without the person doing anything.
6. **Words from a drive are only words.** They have a known shape and size before anything uses them, and
   can be neither an option nor a command.
7. **Secrets stay.** The code is shown once and kept nowhere. Wi-Fi passwords go only to a drive with a code.
8. **Every wait for another program ends by itself or with Stop.**

## The steps, and what happens if one is cut off or fails

"Cut off" is a power cut, Stop, or the drive pulled out. The engine does every step, as the person, without
administrator's rights. The step at the sign-in runs before any app.

| Backing up | Cut off | Fails |
|---|---|---|
| 1. Snapshot of the home folder | Emptied by the next one | The files are read as they are |
| 2. List of apps and networks, on the device | Written again | Said; no backup |
| 3. restic writes the backup | The next one uses what is there | Said; older backups stay |
| 4. Older backups go | Goes on next time | Noted; goes on next time. The backup counts |
| 5. 128 MB are read back | Not called complete | Said: the drive is damaged |
| 6. Names of the devices, on the drive | Written next time | Noted. The backup counts |
| 7. "Last backup" is noted | The next one comes sooner | The same |
| 8. The snapshot is emptied, the list deleted | Next time | Next time |

| Putting back | Cut off | Fails |
|---|---|---|
| 1. Everything is fetched beside the home folder | Used again if the same is asked for within a day | Said; nothing was touched |
| 2. `job.json` says: from here on, finish | | Said; nothing was touched |
| 3. Files move to their place, one by one | Goes on by itself within the hour, or in the app | A single file is counted and named. If all of it fails, that is said, what was fetched stays, and it is tried again each hour. Backups go on, and the person can put back something else instead |
| 4. Networks are added | Again | Said |
| 5. `pending.json` lists the settings to swap | Again | As in 3 |
| 6. The result is noted, `job.json` goes | Again; what is in its place already is recognised | As in 3 |
| 7. At the sign-in settings are swapped, one app after the other: old ones to `before`, new ones in | The next sign-in goes on in the middle | The old ones go back, the app is named, the others go on |
| 8. Undo: the same the other way round | The next sign-in goes on | Can be tried again |
| 9. After 30 days on which the device was on, `before` goes | Goes on | Goes on |
