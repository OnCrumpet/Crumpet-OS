# KWin takes a rule it does not understand without a word. Without wmclassmatch=3 it would even be
# for every app.
come_when_called() {
  local rules=/usr/share/crumpet-home/xdg/kwinrulesrc rule names app
  rule=$(kreadconfig6 --file $rules --group General --key rules) || return
  of_rule() { kreadconfig6 --file $rules --group "$rule" --key "$1" --default "${2-}"; }
  [ "$(of_rule wmclassmatch) $(of_rule types) $(of_rule fsplevel) $(of_rule fsplevelrule) $(of_rule Enabled true)" = "3 1 0 2 true" ] || return
  names=$(of_rule wmclass)
  for app in browser market; do
    [ -e /usr/share/applications/io.github.oncrumpet.$app.desktop ] && grep -qE "$names" <<< "io.github.oncrumpet.$app" || return
  done
  for app in org.kde.konsole io.github.oncrumpet.browserx x.io.github.oncrumpet.market; do
    if grep -qE "$names" <<< $app; then return 1; fi
  done
}
check "Browser and Market may come to the front when another app calls them, and no others" come_when_called
