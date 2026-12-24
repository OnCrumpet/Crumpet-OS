# Plasma writes down the first language it starts in, and keeps to it from then on. So a language set
# for the whole device after that would never reach it. Whichever was chosen last counts: this file of
# Plasma's holds only the choices of its own page for region and language.
mine=${XDG_CONFIG_HOME:-$HOME/.config}/plasma-localerc
[ ! /etc/locale.conf -nt "$mine" ] || rm -f "$mine"
unset mine
