# Apps for pictures, music and downloads look for these. Someone without them has their home instead.
has_folder() { local path; path=$(as_user --pipe --wait xdg-user-dir "$1") && echo "$path" && [ "$path" != /var/home/crumpet ] && [ -d "$path" ]; }
for folder in PICTURES MUSIC VIDEOS DOWNLOAD; do check "there is a folder for ${folder,,}" has_folder "$folder"; done
