#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
out="$PWD/dist"
build="$(mktemp -d "/private/tmp/agent-controller.XXXXXX")"
app="$build/Agent Controller.app"
contents="$app/Contents"
mkdir -p "$out" "$contents"/{MacOS,Resources} .tools/mac/Dial.iconset
cp .tools/mac/AgentController "$contents/MacOS/"
cp mac/Info.plist "$contents/"
cp .pio/build/waveshare-round/firmware.bin "$contents/Resources/"
cp LICENSE licenses/bloub-MIT.txt licenses/Geist-OFL.txt "$contents/Resources/"
.venv/bin/python mac/notices.py "$contents/Resources"
ditto --norsrc .tools/mac/dist/DialService "$contents/Resources/DialService"
swift -module-cache-path "$PWD/.tools/mac/ModuleCache" mac/Icon.swift .tools/mac/Dial.iconset
iconutil -c icns .tools/mac/Dial.iconset -o "$contents/Resources/Dial.icns"
plutil -lint "$contents/Info.plist"
codesign --force --sign - "$app"
codesign --verify --strict --deep --verbose=2 "$app"
"$contents/Resources/DialService/DialService" selftest
ln -s /Applications "$build/Applications"
echo "$app" > .tools/mac/app-path
hdiutil create -quiet -ov -volname "Agent Controller" -srcfolder "$build" -format UDZO "$out/Agent-Controller-arm64.dmg"
hdiutil verify "$out/Agent-Controller-arm64.dmg"
(cd "$out" && shasum -a 256 Agent-Controller-arm64.dmg > Agent-Controller-arm64.dmg.sha256)
