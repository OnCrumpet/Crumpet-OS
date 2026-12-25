# Crumpet Photos. check.py put a stick with photos in, and nothing may be written to it.
stick_opened() { findmnt -no OPTIONS -S LABEL=HOLIDAYS | tee /dev/stderr | grep -qE '(^|,)ro(,|$)'; }
stick_closed() { ! findmnt -S LABEL=HOLIDAYS; }
video_plays() { pgrep -u crumpet -f "crumpet-photos-open video"; }
opens_heic() {
  local plugin=/usr/lib/qt6/plugins/imageformats/kimg_heif.so
  [ -e $plugin ] && ldd $plugin | tee /dev/stderr | { ! grep "not found"; }
}
as_user --unit=try-photos crumpet-photos
check "Crumpet Photos opens a window" wait_for 60 has_window photos
check "it opens a USB stick, for reading only" wait_for 30 stick_opened
sleep $((5 * slower))
echo "CHECK shot photos"; sleep 8
video=/var/home/crumpet/check.mp4
person ffmpeg -v error -f lavfi -i testsrc2=duration=60:size=1280x720 -c:v libx264 -preset ultrafast -pix_fmt yuv420p $video
as_user crumpet-photos $video
check "it starts a video" wait_for 30 video_plays
# One that cannot be played would have been closed by then.
sleep $((8 * slower))
check "the video goes on" video_plays
echo "CHECK shot video"; sleep 8
check "what opens photos of iPhones is complete" opens_heic
systemctl --machine=crumpet@.host --user stop try-photos
check "it lets go of the stick when it closes" wait_for 20 stick_closed
rm -f $video
