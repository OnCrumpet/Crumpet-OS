#!/bin/bash
# Which editions the workflow images.yml has to build, as a JSON list for GitHub.
# editions.sh from        reads the paths of changed files, one on each line
# editions.sh decide      looks at what started the workflow, and writes editions=... for it
# editions.sh test        checks "from"
#
# Only what plainly belongs to one edition is listed under it. Everything else counts for all
# three, and so does every change in the merge queue: that is the last look before main. Only when
# the very same files already passed everything are they not built again.
set -euo pipefail
all='["tv","phone","desk"]'

from() {
  local path edition tv='' phone='' desk=''
  while IFS= read -r path; do
    case $path in
      LICENSE | docs/LICENCES.md) tv=1 phone=1 desk=1 ;; # mkosi.postinst.chroot puts them into every image.
      *.md | docs/*) continue ;; # Not in any image.
      # Move in, which every edition has, uses these too.
      remote/src/decide.* | remote/src/picture.* | remote/src/seal.* | remote/src/words.h | remote/page/nacl.js) tv=1 phone=1 desk=1 ;;
      remote/* | cast/* | mkosi.profiles/tv/* | tools/checks/tv/*) tv=1 ;;
      # Also decides whether a desk's lock opens without a password (desk/CMakeLists.txt).
      phone/session/no-pin) phone=1 desk=1 ;;
      phone/* | mkosi.profiles/phone/* | tools/checks/phone/*) phone=1 ;;
      desk/* | mkosi.profiles/desk/* | tools/checks/desk/*) desk=1 ;;
      *) tv=1 phone=1 desk=1 ;;
    esac
  done
  for edition in tv phone desk; do [ -z "${!edition}" ] || echo "$edition"; done | jq -Rnc '[inputs]'
}

# Prints the paths that differ between two commits. A renamed file counts at both places.
changed() { git -c core.quotePath=false diff --name-only --no-renames "$1" "$2"; }

# Whether all images were already built from exactly these files and passed, documents aside. Besides
# this commit, that can be the pull request it merges, when that held all of main and all ahead of it.
# All in one run, and not in one started by hand: that may have tried another day's packages.
passed() {
  local commit run runs commits=(HEAD) names='["tv","phone","desk","phone (ARM)","ready to merge"]'
  local actions="repos/$GITHUB_REPOSITORY/actions"
  if git rev-parse -q --verify 'HEAD^2' > /dev/null && [ "$(changed 'HEAD^2' HEAD | from)" = '[]' ]; then commits+=('HEAD^2'); fi
  for commit in "${commits[@]}"; do
    runs=$(gh api "$actions/workflows/images.yml/runs?head_sha=$(git rev-parse "$commit")&per_page=100" --jq '.workflow_runs[] |
      select(.event == "pull_request" or .event == "merge_group") | .id') || continue
    for run in $runs; do
      gh api "$actions/runs/$run/jobs?filter=latest&per_page=100" |
        jq -e --argjson names "$names" '$names - [.jobs[] | select(.conclusion == "success").name] == []' > /dev/null && return
    done
  done
  return 1
}

decide() {
  local editions=$all why="everything, to be sure"
  case $GITHUB_EVENT_NAME in
    pull_request)
      # What is checked out is the pull request merged into its base, which is the first parent.
      editions=$(changed HEAD^1 HEAD | from) why="what this change can touch" ;;
    merge_group)
      if ! git cat-file -e "$BASE^{commit}" 2> /dev/null; then
        : # Without knowing what main was, nothing can be told apart.
      elif [ "$(changed "$BASE" HEAD | from)" = '[]' ]; then
        editions='[]' why="nothing: only documents changed"
      elif passed; then
        editions='[]' why="nothing: these very files already passed"
      fi ;;
    push)
      # What becomes main was already built, in the merge queue or before it. Once is enough, except
      # when the packages or what else is downloaded changed: only a build of main can keep downloads for all other builds.
      if ! git cat-file -e "$BASE^{commit}" 2> /dev/null; then
        :
      elif [ "$(changed "$BASE" HEAD | from)" = '[]' ]; then
        editions='[]' why="nothing: only documents changed"
      elif grep -qE '^(fetch-apps\.sh|mkosi\.(conf|conf\.d/.*|profiles/([^/]*/mkosi\.conf(\.d/.*)?|phone/calls/sources)))$' <<< "$(changed "$BASE" HEAD)"; then
        why="everything, because the packages or the apps changed"
      elif passed; then
        editions='[]' why="nothing: these very files already passed"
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
    expect '[]' README.md docs/UPDATES.md docs/merge-queue.json
    expect '["tv"]' mkosi.profiles/tv/mkosi.conf cast/src/main.cpp README.md
    expect '["phone"]' phone/ui/Main.qml tools/checks/phone/calls.sh
    expect '["tv","desk"]' mkosi.profiles/desk/mkosi.conf tools/checks/tv/remote.sh
    expect '["desk"]' desk/module.cpp
    expect '["phone","desk"]' phone/session/no-pin
    for path in mkosi.conf mkosi.profiles/test/mkosi.conf home/ui/Main.qml tools/check.py tools/checks/all/x.sh remote/src/seal.cpp \
      ci/image.sh .github/workflows/images.yml keys/crumpet-os.pgp LICENSE docs/LICENCES.md "a new/folder" mkosi.profiles/tvs/x; do
      expect "$all" mkosi.profiles/tv/mkosi.conf "$path"
    done ;;
  *) sed -n '2,5s/^# //p' "$0"; exit 2 ;;
esac
