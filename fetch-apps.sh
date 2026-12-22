#!/bin/bash
# Gets the released Crumpet apps that go into the image, and checks them against their known sums.
set -euo pipefail
cd "$(dirname "$(readlink -f "$0")")"
new=$(mktemp -d ./apps.XXXXXX); trap 'rm -rf "$new"' EXIT
get() { curl -fsSL "https://$1" -o "$new/$2"; echo "$3  $new/$2" | sha256sum -c --quiet; }
BROWSER=0.5.1 MARKET=0.10.2
get github.com/OnCrumpet/Crumpet-Browser/releases/download/v$BROWSER/Crumpet-Browser-x64.tar.gz Crumpet-Browser-x64.tar.gz 585137d2fb81dd8b4c8add2c6a7cb7345cdc5ed9d8208ebcdadf0d8b9c3b38f2
get github.com/OnCrumpet/Crumpet-Market/releases/download/v$MARKET/crumpet-market-v$MARKET-x86_64-unknown-linux-gnu.tar.gz crumpet-market.tar.gz adf6c119ef10f5ec9705eaf0d18ad4eeb87a9d961746094097d6bd84119d88da
get raw.githubusercontent.com/OnCrumpet/Crumpet-Browser/v$BROWSER/assets/icon.svg browser.svg 2460718bd2da87884fdf12d2ff3c0b6785959385c938ab227a5350e184165188
get raw.githubusercontent.com/OnCrumpet/Crumpet-Market/v$MARKET/packaging/crumpet-market.svg market.svg afdedff03b746d89880caeeff1a574ade3fbad219ce6d7e7d0c029c7eeadec56
get raw.githubusercontent.com/OnCrumpet/Crumpet-Market/v$MARKET/packaging/linux/io.github.oncrumpet.market.desktop market.desktop 097555b07e62db64244acdaa80b085852ead6a2e30b0f272a0391f381976648b
chmod 755 "$new"; rm -rf apps; mv "$new" apps; trap - EXIT
