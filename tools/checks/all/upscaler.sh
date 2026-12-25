# Made for a 4K screen and a graphics chip, so here it is told that this small one will do. A
# virtual machine draws without a chip: that it finds itself too slow is as good an answer.
upscaler() { bus call org.kde.KWin /Effects org.kde.kwin.Effects "$1" s crumpet_upscaler; }
upscaler_says() { bus call org.kde.KWin /Upscaler io.github.oncrumpet.Upscaler state | tee /dev/stderr | grep -q "$1"; }
if [ "$edition" != phone ] && shell_up > /dev/null; then
  check "the upscaler is off until someone wants it" is "$(upscaler isEffectLoaded)" "b false"
  as_user --wait kwriteconfig6 --file kwinrc --group Effect-crumpet_upscaler --key SmallestScreen 100
  as_user --wait kwriteconfig6 --file kwinrc --group Effect-crumpet_upscaler --key SideBySide true
  # The settings of Crumpet's own home screen show the switch only then.
  check "the upscaler says that it can work here" is "$(upscaler isEffectSupported)" "b true"
  check "the upscaler can be switched on" is "$(upscaler loadEffect)" "b true"
  check "the upscaler is on then" is "$(upscaler isEffectLoaded)" "b true"
  upscaler reconfigureEffect # KWin reads the two settings above again only when told to.
  as_user --unit=try-video crumpet-browser --url=http://10.0.2.2:8001/video.html
  check "the upscaler notices a video" wait_for 90 upscaler_says 'video\\":true'
  # GitHub's machines have no graphics chip, so there it may be right to give up.
  check "the upscaler measures its filters, or gives up" wait_for 60 upscaler_says 'milliseconds\\":[0-9]\|tooSlow\\":true'
  echo "The upscaler: $(bus call org.kde.KWin /Upscaler io.github.oncrumpet.Upscaler state)"
  # Each filter on a picture that stands still, next to the same one without: nearly the same, and
  # not quite. Here they may take as long as they like, or a slow machine would never draw them.
  host() { curl -sf "http://10.0.2.2:8001/$1"; }
  setting() { as_user --wait kwriteconfig6 --file kwinrc --group Effect-crumpet_upscaler --key "$1" "$2"; }
  asked() { host "say/draw-$1"; host "said/drawn-$1"; }
  drawn() { wait_for 60 asked "$1"; }
  check "the video stands still" drawn 0
  setting SideBySide false; setting Share 1000000
  times=0
  for filter in fsrcnnx anime4k lanczos; do
    setting Filters no-such-filter,$filter # One that cannot start makes room for the next.
    upscaler reconfigureEffect
    check "the upscaler draws with $filter" wait_for 60 upscaler_says "enlarging\\\\\":true.*filter\\\\\":\\\\\"$filter"
    check "it is on the screen" drawn $((++times))
    echo "CHECK shot video-$filter"
    check "there is a picture of $filter" wait_for 60 host taken/video-$filter
  done
  upscaler unloadEffect
  check "the upscaler can be switched off" is "$(upscaler isEffectLoaded)" "b false"
  check "the plain video is on the screen" drawn $((++times))
  echo "CHECK shot video-plain"
  check "there is a picture without a filter" wait_for 60 host taken/video-plain
  for filter in fsrcnnx anime4k lanczos; do echo "CHECK sharpened video-$filter video-plain"; done
  systemctl --machine=crumpet@.host --user stop try-video
  if [ "$edition" = tv ]; then
    as_user --unit=try-page plasma-bigscreen-settings -m kcm_mediacenter_crumpet_upscaler
    upscaler_page() { cat /proc/$(pgrep -u crumpet -f plasma-bigscreen-settings | head -1)/maps | grep -q kcm_mediacenter_crumpet_upscaler.so; }
    check "the upscaler's page in the settings opens" wait_for 60 upscaler_page
    sleep 8 # For it to be drawn, for the picture. No check depends on this.
    echo "CHECK shot upscaler-settings"; sleep 8
    systemctl --machine=crumpet@.host --user stop try-page
  fi
fi
