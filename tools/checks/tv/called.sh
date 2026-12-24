# KWin takes a rule it does not understand without a word, and an app with another name does not match.
come_when_called() {
  local rules=/usr/share/crumpet-home/xdg/kwinrulesrc rule names app
  rule=$(kreadconfig6 --file $rules --group General --key rules)
  names=$(kreadconfig6 --file $rules --group "$rule" --key wmclass)
  [ -n "$names" ] && [ "$(kreadconfig6 --file $rules --group "$rule" --key fsplevelrule)" = 2 ] || return
  for app in browser market; do
    [ -e /usr/share/applications/io.github.oncrumpet.$app.desktop ] && grep -qE "$names" <<< "io.github.oncrumpet.$app" || return
  done
  ! grep -qE "$names" <<< org.kde.konsole
}
check "Browser and Market may come to the front when another app calls them" come_when_called
