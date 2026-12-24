#!/bin/bash
# Which editions the workflow images.yml has to build, as a JSON list for GitHub.
# editions.sh from        reads the paths of changed files, one on each line
# editions.sh decide      looks at what started the workflow, and writes editions=... for it
# editions.sh test        checks "from"
#
# Only what plainly belongs to one edition is listed under it. Everything else counts for all
# three, and so does every change in the merge queue: that is the last look before main.
set -euo pipefail
all='["tv","phone","desk"]'

from() {
  local path edition tv='' phone='' desk=''
  while IFS= read -r path; do
    case $path in
      *.md | docs/* | LICENSE) continue ;; # Not in any image.
      mkosi.profiles/tv/* | tools/checks/tv/*) tv=1 ;;
      phone/* | mkosi.profiles/phone/* | tools/checks/phone/*) phone=1 ;;
      mkosi.profiles/desk/* | tools/checks/desk/*) desk=1 ;;
      *) tv=1 phone=1 desk=1 ;;
    esac
  done
  for edition in tv phone desk; do [ -z "${!edition}" ] || echo "$edition"; done | jq -Rnc '[inputs]'
}

# Prints the paths that differ between two commits. A renamed file counts at both places.
changed() { git -c core.quotePath=false diff --name-only --no-renames "$1" "$2"; }

decide() {
  local editions=$all why="everything, to be sure"
  case $GITHUB_EVENT_NAME in
    pull_request)
      if [ "$DRAFT" = true ]; then
        editions='[]' why="nothing: this is a draft. Marking it ready for review builds it"
      else
        # What is checked out is the pull request merged into its base, which is the first parent.
        editions=$(changed HEAD^1 HEAD | from) why="what this change can touch"
      fi ;;
    merge_group)
      [ "$(changed "$BASE" HEAD | from)" != '[]' ] || editions='[]' why="nothing: only documents changed" ;;
    push)
      # The merge queue builds the very commit that becomes main. Once is enough, except when the
      # packages changed: only a build of main can keep downloads for all other builds.
      if ! git cat-file -e "$BASE^{commit}" 2> /dev/null; then
        :
      elif [ "$(changed "$BASE" HEAD | from)" = '[]' ]; then
        editions='[]' why="nothing: only documents changed"
      elif grep -qE '^mkosi\.(conf|conf\.d/.*|profiles/[^/]*/mkosi\.conf(\.d/.*)?)$' <<< "$(changed "$BASE" HEAD)"; then
        why="everything, because the packages changed"
      elif [ "$(gh api "repos/$GITHUB_REPOSITORY/commits/$GITHUB_SHA/check-runs?filter=latest&per_page=100" --jq \
        '[.check_runs[] | select(.app.slug == "github-actions" and .conclusion == "success").name | select(. == "tv" or . == "phone" or . == "desk")] | unique | length')" = 3 ]; then
        editions='[]' why="nothing: the merge queue already built this commit"
      fi ;;
  esac
  echo "Building $why: $editions" | tee -a "$GITHUB_STEP_SUMMARY"
  echo "editions=$editions" >> "$GITHUB_OUTPUT"
}

case ${1:-} in
  from) from ;;
  decide) decide ;;
  test)
    expect() {
      local want=$1 got; shift
      got=$([ $# = 0 ] || printf '%s\n' "$@" | from)
      [ "$got" = "$want" ] || { echo "::error::$*: $got instead of $want"; exit 1; }
    }
    expect '[]' README.md docs/UPDATES.md docs/merge-queue.json LICENSE
    expect '["tv"]' mkosi.profiles/tv/mkosi.conf README.md
    expect '["phone"]' phone/ui/Main.qml tools/checks/phone/calls.sh
    expect '["tv","desk"]' mkosi.profiles/desk/mkosi.conf tools/checks/tv/remote.sh
    for path in mkosi.conf mkosi.profiles/test/mkosi.conf home/ui/Main.qml tools/check.py tools/checks/all/x.sh \
      ci/image.sh .github/workflows/images.yml keys/crumpet-os.pgp "a new/folder" mkosi.profiles/tvs/x; do
      expect "$all" mkosi.profiles/tv/mkosi.conf "$path"
    done ;;
  *) sed -n '2,5s/^# //p' "$0"; exit 2 ;;
esac
