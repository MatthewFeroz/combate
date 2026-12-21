#!/bin/zsh
set -u
url='@URL@'
home="$HOME/Library/Application Support/Combate"
app="$home/FightClub.app"
next="$home/next"
mkdir -p "$home"
say() { print -- "$1"; osascript -e "display notification \"$1\" with title \"Combate\"" >/dev/null 2>&1 }
fail() { print -u2 -- "$1"; osascript -e "display alert \"Combate\" message \"$1\"" >/dev/null 2>&1; exit 1 }

update() {
    local -A have
    local sum mode file
    [[ -d "$app" ]] && while read -r sum mode file; do have[$file]=$sum; done < "$home/manifest"
    rm -rf "$next"
    while read -r sum mode file; do
        mkdir -p "$next/${file:h}"
        if [[ "${have[$file]:-}" == "$sum" ]] && cp -c "$app/$file" "$next/$file" 2>/dev/null; then
            continue
        fi
        curl -fsS --retry 3 "$url/files/$sum.gz" | gunzip > "$next/$file" || return 1
        [[ "$(shasum -a 256 < "$next/$file")" == "$sum "* ]] || return 1
        chmod "$mode" "$next/$file"
    done < "$home/manifest.new"
    codesign --verify --deep --strict "$next" || return 1
    rm -rf "$app" && mv "$next" "$app" && mv "$home/manifest.new" "$home/manifest"
}

self="${0:A}"
if curl -fsS --connect-timeout 3 --max-time 8 "$url/play" -o "$home/play.new" 2>/dev/null \
    && ! cmp -s "$home/play.new" "$self" && zsh -n "$home/play.new"; then
    chmod 755 "$home/play.new" && mv "$home/play.new" "$self" && exec "$self" "$@"
fi
rm -f "$home/play.new"

touch "$home/manifest"
if curl -fsS --connect-timeout 3 --max-time 8 "$url/manifest" -o "$home/manifest.new" 2>/dev/null \
    && ! { [[ -d "$app" ]] && cmp -s "$home/manifest" "$home/manifest.new" }; then
    pgrep -qf "$app/Contents/MacOS/FightClub" && fail "Close the open game first, then start Combate again to update."
    say "Getting the newest build. The game opens when it is ready."
    update || { rm -rf "$next"; [[ -d "$app" ]] && say "Update failed. Starting the last build." }
fi
rm -f "$home/manifest.new"
[[ -d "$app" ]] || fail "Could not download the game. Turn on Tailscale and check that the main Mac is awake."
[[ "${1:-}" == --install-only ]] && exit 0

flags=(-ansimalloc -NoLLM -notraceserver -NoAnalytics -NoSendUnattendedBugReports -windowed -ResX=1440 -ResY=810)
started=$SECONDS
"$app/Contents/MacOS/FightClub" $flags "$@"
result=$?
if (( result == 139 && SECONDS - started < 2 )); then
    exec "$app/Contents/MacOS/FightClub" $flags "$@"
fi
exit $result
