#!/bin/bash
# Gets the released Crumpet apps that go into the image, and checks them against their known sums.
set -euo pipefail
cd "$(dirname "$(readlink -f "$0")")"
new=$(mktemp -d ./apps.XXXXXX); trap 'rm -rf "$new"' EXIT
get() { curl -fsSL "https://$1" -o "$new/$2"; echo "$3  $new/$2" | sha256sum -c --quiet; }
BROWSER=0.5.3 MARKET=0.10.4
case $(uname -m) in
  aarch64)
    browser=arm64 browser_sum=a410c2edcb99e8fbcb1384a6a4a59233ac0bba92136bb37edd81b12e880f3d36
    market=aarch64 market_sum=f76528345596a72c29b584bf88878b5e979700786fc7e7b2cfd801adc8c6963a ;;
  x86_64)
    browser=x64 browser_sum=3cbad4e497af08127992ad9f74425c6d4704f02f1282e109db946c72b988e644
    market=x86_64 market_sum=a94132735b2e6ecaa9aefd2999db17cc8f2f8dad9f27966575585d34138f1dea ;;
  *) echo "There are no Crumpet apps for this kind of processor."; exit 1 ;;
esac
get github.com/OnCrumpet/Crumpet-Browser/releases/download/v$BROWSER/Crumpet-Browser-$browser.tar.gz crumpet-browser.tar.gz $browser_sum
get github.com/OnCrumpet/Crumpet-Market/releases/download/v$MARKET/crumpet-market-v$MARKET-$market-unknown-linux-gnu.tar.gz crumpet-market.tar.gz $market_sum
get raw.githubusercontent.com/OnCrumpet/Crumpet-Browser/v$BROWSER/assets/icon.svg browser.svg 2460718bd2da87884fdf12d2ff3c0b6785959385c938ab227a5350e184165188
get raw.githubusercontent.com/OnCrumpet/Crumpet-Market/v$MARKET/packaging/crumpet-market.svg market.svg afdedff03b746d89880caeeff1a574ade3fbad219ce6d7e7d0c029c7eeadec56
get raw.githubusercontent.com/OnCrumpet/Crumpet-Market/v$MARKET/packaging/linux/io.github.oncrumpet.market.desktop market.desktop 097555b07e62db64244acdaa80b085852ead6a2e30b0f272a0391f381976648b
# Two small trained networks that make video sharper (docs/UPSCALER.md).
mkdir "$new/networks"
get github.com/igv/FSRCNN-TensorFlow/releases/download/1.1/FSRCNNX_x2_8-0-4-1.glsl networks/fsrcnnx.glsl e800dbc5c1c95185cc82216c597724533ff5f2880179f256eef600f03e8dc2ae
get raw.githubusercontent.com/bloc97/Anime4K/v4.0.1/glsl/Upscale/Anime4K_Upscale_CNN_x2_S.glsl networks/anime4k.glsl 4c53ec2e287908f7ee7bcb266b0170421626d663576468b7d7dafc62962649a4
# What the phone edition makes itself.
mkdir "$new/sources"
while read -r name what sum; do
  get "codeload.github.com/KDE/$name/tar.gz/$what" "sources/$name.tar.gz" "$sum"
done < <(grep -v '^#' mkosi.profiles/phone/calls/sources)
chmod 755 "$new"; rm -rf apps; mv "$new" apps; trap - EXIT
