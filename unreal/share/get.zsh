#!/bin/zsh
set -eu
url='@URL@'
launcher="$HOME/Desktop/Combate.app"
[[ "$(uname -m)" == arm64 ]] || { print -u2 "Combate needs an Apple silicon Mac."; exit 1 }
if [[ -e "$launcher" || -L "$launcher" ]] && ! grep -qs "$url" "$launcher/Contents/MacOS/Combate"; then
    print -u2 "$launcher already exists and is something else. Move it first."
    exit 1
fi
mkdir -p "$launcher/Contents/MacOS" "$launcher/Contents/Resources"
curl -fsS "$url/Info.plist" -o "$launcher/Contents/Info.plist"
curl -fsS "$url/AppIcon.icns" -o "$launcher/Contents/Resources/AppIcon.icns"
curl -fsS "$url/play" -o "$launcher/Contents/MacOS/Combate"
chmod 755 "$launcher/Contents/MacOS/Combate"
"$launcher/Contents/MacOS/Combate" --install-only
print "Ready. Double-click Combate on the Desktop."
