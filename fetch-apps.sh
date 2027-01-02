#!/bin/bash
# Gets the released Crumpet apps that go into the image, and checks them against their known sums.
# With a FOLDER only what our own programs are compiled from, and into that one (tools/here.sh). A cloud session may not
# be allowed to reach all the places that the rest comes from.
set -euo pipefail
cd "$(dirname "$(readlink -f "$0")")"
new=$(mktemp -d ./apps.XXXXXX); trap 'rm -rf "$new"' EXIT
# GitHub sometimes answers nothing but errors for minutes. What came once stays in fetched/ under its sum, so that
# the next try, or the next build, asks only for what is still missing.
mkdir -p fetched
get() {
  if ! echo "$3  fetched/$3" | sha256sum -c --status 2> /dev/null; then
    curl -fsSL --retry 3 "https://$1" -o "$new/$2" || { echo "This did not come: https://$1" >&2; return 1; }
    echo "$3  $new/$2" | sha256sum -c --quiet || return 1
    mv "$new/$2" "fetched/$3"
  fi
  cp "fetched/$3" "$new/$2"
}
BROWSER=0.6.1 MARKET=0.11.0
case $(uname -m) in
  aarch64)
    browser=arm64 browser_sum=7b4672946a930e2417c57b17798689ec15bdbc292367fd32ec05083110b7d3b5
    market=aarch64 market_sum=5e927198f7649566a524e0480a67c8c6750328b335139ca1b2393c2c7256de80 ;;
  x86_64)
    browser=x64 browser_sum=7de8e130ce00bb6a068c5891c7a1fdceb53d2b73a5b12a151b2deb49ceefe832
    market=x86_64 market_sum=eabb94ff100469680ce236fdd04cd6539895469a7f0f24c052ff62e1da193a7c ;;
  *) echo "There are no Crumpet apps for this kind of processor."; exit 1 ;;
esac
if [ $# = 0 ]; then
  get github.com/OnCrumpet/Crumpet-Browser/releases/download/v$BROWSER/Crumpet-Browser-$browser.tar.gz crumpet-browser.tar.gz $browser_sum
  get github.com/OnCrumpet/Crumpet-Market/releases/download/v$MARKET/crumpet-market-v$MARKET-$market-unknown-linux-gnu.tar.gz crumpet-market.tar.gz $market_sum
  get raw.githubusercontent.com/OnCrumpet/Crumpet-Browser/v$BROWSER/assets/icon.svg browser.svg 2460718bd2da87884fdf12d2ff3c0b6785959385c938ab227a5350e184165188
  get raw.githubusercontent.com/OnCrumpet/Crumpet-Market/v$MARKET/packaging/crumpet-market.svg market.svg afdedff03b746d89880caeeff1a574ade3fbad219ce6d7e7d0c029c7eeadec56
  get raw.githubusercontent.com/OnCrumpet/Crumpet-Market/v$MARKET/packaging/linux/io.github.oncrumpet.market.desktop market.desktop 097555b07e62db64244acdaa80b085852ead6a2e30b0f272a0391f381976648b
fi
# Two small trained networks that make video sharper (docs/UPSCALER.md).
mkdir "$new/networks"
get github.com/igv/FSRCNN-TensorFlow/releases/download/1.1/FSRCNNX_x2_8-0-4-1.glsl networks/fsrcnnx.glsl e800dbc5c1c95185cc82216c597724533ff5f2880179f256eef600f03e8dc2ae
get raw.githubusercontent.com/bloc97/Anime4K/v4.0.1/glsl/Upscale/Anime4K_Upscale_CNN_x2_S.glsl networks/anime4k.glsl 4c53ec2e287908f7ee7bcb266b0170421626d663576468b7d7dafc62962649a4
# The first link of the chain for Secure Boot, which Microsoft signed for Debian, and what asks a person to confirm a key
# (docs/SECURE-BOOT.md). As Debian made them, from its archive of everything it ever published.
if [ $# = 0 ] && [ "$(uname -m)" = x86_64 ]; then
  mkdir "$new/shim" "$new/shim/parts"
  get snapshot.debian.org/file/622376cb844d11bbb2758011f48c6572564b6375 shim/shim.deb 3c802fa303c0e6bf126adee74028d1042e3120360d159c2c05181dc9b2f61005
  get snapshot.debian.org/file/5f224eaa14e6a4f3f6658e98f20349225abebabf shim/helpers.deb 7e950d75d5a40ecc0a99f727452ce35780b47a04d9a2cc3b1ff7c2bb316c033e
  for package in shim helpers; do
    bsdtar -xOf "$new/shim/$package.deb" 'data.tar.*' | bsdtar -xf - -C "$new/shim/parts"
    rm "$new/shim/$package.deb"
  done
  mv "$new/shim/parts/usr/lib/shim/shimx64.efi.signed" "$new/shim/shimx64.efi"
  mv "$new/shim/parts/usr/lib/shim/mmx64.efi.signed" "$new/shim/mmx64.efi"
  mv "$new/shim/parts/usr/share/doc/shim-signed/copyright" "$new/shim/LICENSE"
  rm -r "$new/shim/parts"
  # Another shim has another sum here and a number that is one higher: devices that go back a version keep the shim with
  # the higher number.
  echo "e103c5d02657879f141b086ed703584d28bb9e2721b423333be085ee1b4d397b  $new/shim/shimx64.efi" | sha256sum --check --quiet
  echo 1 > "$new/shim/number"
fi
# What the phone edition makes itself.
mkdir "$new/sources"
while read -r name what sum; do
  get "codeload.github.com/KDE/$name/tar.gz/$what" "sources/$name.tar.gz" "$sum"
done < <(grep -v '^#' mkosi.profiles/phone/calls/sources)
# Earlier versions would fill the cache on GitHub.
for old in fetched/*; do grep -qF "${old##*/}" fetch-apps.sh mkosi.profiles/phone/calls/sources || rm -f "$old"; done
chmod 755 "$new"; to=${1:-apps}; rm -rf "$to"; mv "$new" "$to"; trap - EXIT
