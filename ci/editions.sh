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
      *.md | docs/* | LICENSE) continue ;; # Not in any image.
      # Move in, which every edition has, uses these too.
      remote/src/decide.* | remote/src/picture.* | remote/src/seal.* | remote/src/words.h | remote/page/nacl.js) tv=1 phone=1 desk=1 ;;
      remote/* | mkosi.profiles/tv/* | tools/checks/tv/*) tv=1 ;;
      phone/* | mkosi.profiles/phone/* | tools/checks/phone/*) phone=1 ;;
      mkosi.profiles/desk/* | tools/checks/desk/*) desk=1 ;;
      *) tv=1 phone=1 desk=1 ;;
    esac
  done
  for edition in tv phone desk; do [ -z "${!edition}" ] || echo "$edition"; done | jq -Rnc '[inputs]'
}

# Prints the paths that differ between two commits. A renamed file counts at both places.
changed() { git -c core.quotePath=false diff --name-only --no-renames "$1" "$2"; }

# Whether all images were already built from exactly these files and passed. Besides this commit,
# that can be the pull request it merges, when that held all of main and all ahead of it.
passed() {
  local commit commits=(HEAD) names='["tv","phone","desk","phone (ARM)","ready to merge"]'
  if [ "$(git rev-parse -q --verify 'HEAD^2^{tree}')" = "$(git rev-parse 'HEAD^{tree}')" ]; then commits+=('HEAD^2'); fi
  for commit in "${commits[@]}"; do
    gh api "repos/$GITHUB_REPOSITORY/commits/$(git rev-parse "$commit")/check-runs?filter=latest&per_page=100" |
      jq -e --argjson names "$names" '$names - [.check_runs[] |
        select(.app.slug == "github-actions" and .conclusion == "success").name] == []' > /dev/null && return
  done
  return 1
}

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
      if [ "$(changed "$BASE" HEAD | from)" = '[]' ]; then
        editions='[]' why="nothing: only documents changed"
      elif passed; then
        editions='[]' why="nothing: these very files already passed"
      fi ;;
    push)
      # What becomes main was already built, in the merge queue or before it. Once is enough, except
      # when the packages changed: only a build of main can keep downloads for all other builds.
      if ! git cat-file -e "$BASE^{commit}" 2> /dev/null; then
        :
      elif [ "$(changed "$BASE" HEAD | from)" = '[]' ]; then
        editions='[]' why="nothing: only documents changed"
      elif grep -qE '^mkosi\.(conf|conf\.d/.*|profiles/[^/]*/mkosi\.conf(\.d/.*)?)$' <<< "$(changed "$BASE" HEAD)"; then
        why="everything, because the packages changed"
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
    expect '[]' README.md docs/UPDATES.md docs/merge-queue.json LICENSE
    expect '["tv"]' mkosi.profiles/tv/mkosi.conf README.md
    expect '["phone"]' phone/ui/Main.qml tools/checks/phone/calls.sh
    expect '["tv","desk"]' mkosi.profiles/desk/mkosi.conf tools/checks/tv/remote.sh
    for path in mkosi.conf mkosi.profiles/test/mkosi.conf home/ui/Main.qml tools/check.py tools/checks/all/x.sh remote/src/seal.cpp \
      ci/image.sh .github/workflows/images.yml keys/crumpet-os.pgp "a new/folder" mkosi.profiles/tvs/x; do
      expect "$all" mkosi.profiles/tv/mkosi.conf "$path"
    done ;;
  *) sed -n '2,5s/^# //p' "$0"; exit 2 ;;
esac
