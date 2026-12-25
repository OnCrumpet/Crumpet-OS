# The merge queue

GitHub tests each approved pull request together with `main` and with everything ahead of it in
line, and merges it only if that passes. One that fails, or that conflicts, leaves the line and
the rest goes on.

Nothing is built twice: when a pull request already holds `main` and all that is ahead of it, and
its own builds passed, the queue takes those results. So several that build on each other can go in
as one, by putting only the last of them in the queue. GitHub then marks the others as merged too.
Documents that only `main` has don't count, as they are in no image. Don't queue the last one while
another that it contains is still waiting there: GitHub throws it out (`INVALID_MERGE_COMMIT`).

## Turning it on

This takes someone with admin rights on the repository, once:

1. Merge the pull request that brought this file.
2. Under Settings, Rules, Rulesets, choose "New ruleset", then "Import a ruleset".
3. Choose [merge-queue.json](merge-queue.json), look it over and press "Create".

To turn it off, set the ruleset to "Disabled" on the same page.

## What the settings mean

| Setting | Value | Why |
|---|---|---|
| Required check | `ready to merge` | It stands for all others, so jobs can change without anyone changing settings |
| Merge method | Merge | Squashing makes new commits, which gives every branch built on that one conflicts that are not real. `git log --first-parent` still shows one line for each change |
| Build concurrency | 3 | GitHub gives [20 machines at once](https://docs.github.com/en/actions/reference/limits) on its free plan, and each build takes several |
| Every pull request must pass | Yes | `main` works at every commit, so a fault can be traced to one |
| Time limit | 180 minutes | Builds can wait for a machine on a busy day |
| Who may go around it | Nobody | In an emergency an admin can disable the ruleset |

The update tests are not part of the queue, because they take about two hours of machine time.
They run each night on `main` and before a release.
