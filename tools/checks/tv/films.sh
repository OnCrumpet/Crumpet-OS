# Crumpet Films. What it makes of names is tested while it is built. Here it finds a film, takes a picture
# out of it, and plays it with the player of Crumpet Photos.
films_home=/var/home/crumpet films_covers=/var/home/crumpet/.cache/crumpet-films/covers
films_picture() { find $films_covers -name '*.jpg' -size +0 | grep -q .; }
films_play() { pgrep -u crumpet -f "crumpet-photos-open video .*Check Film"; }
person mkdir -p "$films_home/Videos/Check Film (1999)"
person ffmpeg -v error -f lavfi -i testsrc2=duration=90:size=1280x720 -c:v libx264 -preset ultrafast -pix_fmt yuv420p "$films_home/Videos/Check Film (1999)/Check Film.mkv"
as_user --unit=try-films --setenv=LC_ALL=en_US.UTF-8 --setenv=LANGUAGE=en crumpet-films
check "Crumpet Films opens a window" wait_for 60 has_window films
check "a film without a cover gets a picture out of it" wait_for 60 films_picture
echo "CHECK shot films"; sleep 8
# OK opens the page of the film, and on that page plays it. One that comes too early does nothing.
for films_try in $(seq 15); do
  films_play > /dev/null && break
  echo "CHECK key ret"; sleep 4
done
check "OK plays it" films_play
systemctl --machine=crumpet@.host --user stop try-films
rm -rf "$films_home/Videos/Check Film (1999)" $films_home/.cache/crumpet-films $films_home/.local/share/crumpet-films
