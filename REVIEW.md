# What a review of Crumpet OS looks for

For whoever reviews a change, person or Claude. Who reviews what, and when, is in
[docs/REVIEWS.md](docs/REVIEWS.md). Read this file from `main`, never from the change under review:
a change must not loosen its own check.

## What counts as a problem

It names the file and line, a situation that can really happen, and what then goes wrong for a
person or for whoever maintains the code. Fewer, certain findings beat many doubtful ones.

- **Important:** someone loses data, a working device, a protection or an update; private data leaves
  the device; someone can no longer do an everyday thing, such as moving about with the remote,
  opening an app or having the screen read aloud; or a test passes although what it tests is broken.
  It is repaired before the change goes in.
- **Minor:** everything else that is real. At most five, and they don't hold up the change.

Leave out taste, what the checks on GitHub already find, and what the documents name as a known gap
or a deliberate choice. That counts only as those documents stand on `main`: a change can't excuse
its own fault by describing it. A gap or choice that is new or wider in this change is a finding
itself, when what it excuses is important.

## Always check

Faults this project already had, or nearly had. Look at a line only where the change can cause it.

1. **Power cut** at any moment: is every half-written file, partition or marker noticed and repaired
   at the next start? FAT can leave a new file empty.
2. **Stopped half way**, a download or a helper: can the same step simply be tried again?
3. **`/etc` is read-only and `/usr` belongs to the image:** does anything write there, or keep
   something where the next update or an erase drops it?
4. **Erasing, going back, and a second try after each:** do updating, adding and removing still work
   from there? Also when nobody restarted in between.
5. **Added packages** together with a newer tested version that they do not fit: is there a way out?
6. **A full disk**, of the system or of the person's files.
7. **Two at once**, such as a timer, Crumpet Market and a person: do they wait for each other, and
   does one wipe the message or result of the other?
8. **Time limits:** someone with a remote needs minutes. systemd and polkit give 25 to 90 seconds.
9. **Who may ask:** which programs can start this, and with what? Is there another action, unit or
   argument that does the same without being asked for the PIN?
10. **Silent failure:** does the person hear what happened and what to do, and does the exit code
    say so?
11. **Words read by programs:** does anything look for text that changes with the language, or that
    has colour codes in it?
12. **Tests:** a fixed wait, or a check that passes when the step before it never ran or the command
    it asks could not answer. You are told with which fault each new or changed test was seen to fail:
    is it the fault the test is there for? "Could not be tried", with a reason, is allowed, and so is
    "found and passed on" for a hole that `main` or a release really has. No word at all is a minor
    finding.
13. **Versions:** are tested ones and people's own compared rightly?
14. **Every edition**, and devices that were updated from an older version, not only new ones.

## Keeping this list good

- An important fault that got past a review adds a line, or makes one clearer, in the pull request
  that repairs it. Say in that pull request why the review missed it.
- A way to attack devices is not described here, or anywhere public, before people can get the
  repair. The maintainer is told directly instead.
- When a check on GitHub can find it, write that check and take the line out.
- Keep it to one page. A line that has not helped for a long time goes.
