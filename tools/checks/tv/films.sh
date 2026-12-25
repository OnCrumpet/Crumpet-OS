# Crumpet Films. What it makes of names is tested while it is built. Here it finds a film, takes a picture
# out of it, and plays it with the player of Crumpet Photos.
films_home=/var/home/crumpet films_covers=/var/home/crumpet/.cache/crumpet-films/covers
# The folder is called something else in the language of the TV, which is French by now.
films_dir=$(person xdg-user-dir VIDEOS)
films_folder() { echo "$films_dir"; [ -n "$films_dir" ] && [ "$films_dir" != $films_home ] && [ -d "$films_dir" ]; }
films_picture() { find $films_covers -name '*.jpg' -size +0 | grep -q .; }
films_started() { pgrep -u crumpet -f "crumpet-photos-open video .*Check Film"; }
films_plays() {
  local name
  name=$(bus list --full --acquired --no-legend | grep -o 'org\.mpris\.MediaPlayer2\.crumpetphotos\.instance[0-9]*' | head -n 1)
  [ -n "$name" ] && bus get-property "$name" /org/mpris/MediaPlayer2 org.mpris.MediaPlayer2 DesktopEntry | tee /dev/stderr | grep -q oncrumpet.films \
    && bus get-property "$name" /org/mpris/MediaPlayer2 org.mpris.MediaPlayer2.Player PlaybackStatus | tee /dev/stderr | grep -q Playing
}
check "there is a folder for films" films_folder
if films_folder > /dev/null; then
  films_one="$films_dir/Check Film (1999)"
  person mkdir -p "$films_one"
  person ffmpeg -v error -f lavfi -i testsrc2=duration=90:size=1280x720 -c:v libx264 -preset ultrafast -pix_fmt yuv420p "$films_one/Check Film.mkv"
  # No picture is kept of a film that may still be on its way here, so this one came a while ago.
  person touch -d '10 minutes ago' "$films_one/Check Film.mkv"
  as_user --unit=try-films --setenv=LC_ALL=en_US.UTF-8 --setenv=LANGUAGE=en crumpet-films
  check "Crumpet Films opens a window" wait_for 60 has_window films
  check "a film without a cover gets a picture out of it" wait_for 60 films_picture
  echo "CHECK shot films"; sleep 8
  # OK opens the page of the film, and on that page plays it. One that comes too early does nothing.
  for films_try in $(seq 15); do
    films_started > /dev/null && break
    echo "CHECK key ret"; sleep 4
  done
  check "OK plays it" wait_for 30 films_plays
  systemctl --machine=crumpet@.host --user stop try-films
  rm -rf "$films_one" $films_home/.cache/crumpet-films $films_home/.local/share/crumpet-films
fi
