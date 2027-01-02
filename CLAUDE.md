# Crumpet OS: how to work here

Several people and Claude sessions change this repository at the same time. These rules keep them
out of each other's way. What the system is and how it is built is in [README.md](README.md).

## What needs the maintainer

- Every merge into `main`, unless the maintainer has said that changes go in without asking for now.
  A passing check alone is not a yes.
- Publishing a release, always.
- Changing repository settings, secrets or the signing key.

## One change, from start to merge

1. Start from the newest `main`, on a branch of its own. Make one change that can be judged alone.
2. Open the pull request as a **draft** while you work. A draft builds nothing on GitHub.
3. Test what you can without GitHub first: `tools/here.sh tv`, `phone` or `desk` builds our programs
   with the images' own packages and runs their tests, in minutes. Push when a piece is finished, not
   after every commit: each push to a pull request that is ready starts all of its builds again.
4. Have it reviewed by someone who did not write it. [docs/REVIEWS.md](docs/REVIEWS.md) says by whom,
   and what needs no review.
5. Mark it ready when you would merge it yourself. That builds the editions it can touch.
6. Once it may be merged it goes into the [merge queue](docs/MERGE-QUEUE.md). Do not merge
   `main` into your branch just to be up to date: the queue tests the combination. Do it only when
   GitHub shows a conflict or the queue sent the change back.

Do not build a pull request on top of another one that is still open, unless it cannot work
without it. Then say so in its first line, keep it a draft, and once the first is merged, point it
at `main` and merge `main` into it. For the same reason use the method "merge", never "squash":
squashing gives the branches built on yours conflicts that are not real.

## Files that everyone touches

Most conflicts come from a few shared files. Put new things in a file of their own instead:

| Instead of | Add |
|---|---|
| `tools/check-inside.sh` | a file in `tools/checks/` ([how](tools/checks/README.md)) |
| the package list in `mkosi.conf` or a profile's | a file in `mkosi.conf.d/` beside it |
| `00-crumpet.preset` | a preset file named after your feature |
| `README.md` | a file in `docs/` |

## Tests

- Never wait a fixed time for something to happen: wait for the thing itself, with a limit. GitHub's
  machines can be several times faster or slower than yours. A fixed wait has already stopped a
  release here.
- See a new or changed test fail before you trust it: put the fault it is there for into your copy, run
  the test, take the fault out again. Several tests here passed whatever happened. Where that would take
  a whole image, run the test's own lines against a stand-in that gives the wrong answer. Try it too
  with the command it asks missing or unable to answer: that is never a pass. "No" and "nothing found"
  are answers, and can be the good ones. Write in the pull request which fault you put in and what the
  test then said, or that you could not try it and why. Only if `main` or a release really has that
  fault, and devices could be attacked with it, write "found and passed on" instead, tell the
  maintainer, and keep the test out of public until people can get the repair.
- A check that fails now and then is a fault to repair. Do not just run it again.
- Why a build on GitHub failed: `tools/why-red.py NUMBER`. Do not print a whole log, most of it is
  pictures.
- When a change touches updates, going back, erasing or added packages, run those tests on your
  branch with the workflow "Updates". Its first lines say how. Do not add a workflow of your own.
- A new test in `tools/test-updates.sh` also goes in the list in `release.yml`. A pull request that
  forgets it fails.
- Images never become workflow artifacts: on a public repository anyone signed in could take them.

## Commits and pull requests

- The subject says what is different for someone who uses or builds Crumpet OS.
- No links to chats or sessions, in commits, pull requests or files.
- Say what was tried and what was not.
