#!/bin/zsh
set -u
url='@URL@'
home="$HOME/Library/Application Support/Combate"
name=Combate
if [[ ! -d "$home/Combate.app" && -d "$home/FightClub.app" ]]; then
    name=FightClub
fi
app="$home/$name.app"
next="$home/next"
part="$home/part.gz"
state="$home/progress"
window=0
mkdir -p "$home"
fail() { hide; print -u2 -- "$1"; osascript -e "display alert \"Combate\" message \"$1\"" >/dev/null 2>&1; exit 1 }
warn() { hide; print -u2 -- "$1"; osascript -e "display alert \"Combate\" message \"$1\" giving up after 5" >/dev/null 2>&1 }
fetch() { curl -fsS --connect-timeout 5 --speed-limit 1024 --speed-time 20 --retry 3 "$@" }

show() {
    print -r -- "$1|$2|$3" > "$state.new" && mv "$state.new" "$state"
    (( window )) && return
    osascript -l JavaScript - "$state" "$part" >/dev/null 2>&1 <<'JXA' &
ObjC.import('Cocoa');
ObjC.bindFunction('getppid', ['int', []]);
function size(path) {
    const found = $.NSFileManager.defaultManager.attributesOfItemAtPathError(path, null);
    return found.isNil() ? 0 : Number(ObjC.unwrap(found.objectForKey('NSFileSize')));
}
function run([state, part]) {
    const parent = $.getppid(), app = $.NSApplication.sharedApplication;
    app.setActivationPolicy($.NSApplicationActivationPolicyAccessory);
    const window = $.NSWindow.alloc.initWithContentRectStyleMaskBackingDefer(
        $.NSMakeRect(0, 0, 400, 100), $.NSWindowStyleMaskTitled, $.NSBackingStoreBuffered, false);
    const label = (top, points) => {
        const text = $.NSTextField.labelWithString('');
        text.frame = $.NSMakeRect(20, top, 360, 20);
        text.font = $.NSFont.systemFontOfSize(points);
        window.contentView.addSubview(text);
        return text;
    };
    const title = label(66, 13), detail = label(14, 11);
    detail.textColor = $.NSColor.secondaryLabelColor;
    const bar = $.NSProgressIndicator.alloc.initWithFrame($.NSMakeRect(20, 40, 360, 20));
    window.contentView.addSubview(bar);
    window.title = 'Combate';
    window.level = $.NSFloatingWindowLevel;
    window.center;
    window.orderFrontRegardless;
    app.activateIgnoringOtherApps(true);
    bar.startAnimation(null);
    while ($.getppid() === parent) {
        const text = $.NSString.stringWithContentsOfFileEncodingError(state, $.NSUTF8StringEncoding, null);
        if (text.isNil()) break;
        const [name, done, total] = text.js.trim().split('|');
        const now = Math.min(Number(done) + size(part), Number(total));
        title.stringValue = name;
        bar.indeterminate = !(Number(total) > 0);
        bar.maxValue = Number(total) || 1;
        bar.doubleValue = now;
        detail.stringValue = Number(total) > 0
            ? `${Math.round(now / 1e6)} of ${Math.round(total / 1e6)} MB. The game opens when this is done.`
            : 'The game opens when this is done.';
        const until = $.NSDate.dateWithTimeIntervalSinceNow(0.2);
        let event;
        while (!(event = app.nextEventMatchingMaskUntilDateInModeDequeue(
            0xffffffff, until, $.NSDefaultRunLoopMode, true)).isNil()) app.sendEvent(event);
    }
}
JXA
    window=$!
}
hide() {
    rm -f "$state" "$state.new"
    (( window )) && wait $window 2>/dev/null
    window=0
}
trap 'hide; rm -f "$part"' EXIT

patched() {
    local steps from skip count
    fetch "$url/files/$1.gz" -o "$part" || { failed=$?; return 1 }
    gunzip -c "$part" | { read -r steps; cat > "$3.new" }
    for from skip count in ${=steps}; do
        [[ $from == old ]] && from="$2" || from="$3.new"
        dd if="$from" bs=65536 skip=$skip count=$count 2>/dev/null
    done > "$3"
    rm -f "$3.new"
    [[ "$(/usr/bin/openssl dgst -sha256 -r < "$3")" == "${1#*-} "* ]]
}

update() {
    local -A have size
    local sum mode file bytes title pair
    local -i got=0 total=0 failed=0
    title='Downloading Combate'
    [[ -d "$app" ]] && title='Downloading update'
    title+="$(fetch --max-time 8 "$url/versions" 2>/dev/null | awk -v live="$(shasum -a 256 < "$home/manifest.new" | cut -c1-64)" '$4==live {print " " $1}')"
    show "$title" 0 0
    while read -r sum bytes; do size[$sum]=$bytes; done < <(fetch --max-time 8 "$url/sizes" 2>/dev/null)
    [[ -d "$app" ]] && while read -r sum mode file; do have[$file]=$sum; done < "$home/manifest"
    while read -r sum mode file; do
        [[ "${have[$file]:-}" == "$sum" ]] || (( total += ${size[${have[$file]:-}-$sum]:-${size[$sum]:-0}} ))
    done < "$home/manifest.new"
    rm -rf "$next"
    while read -r sum mode file; do
        mkdir -p "$next/${file:h}"
        if [[ "${have[$file]:-}" == "$sum" ]] && cp -c "$app/$file" "$next/$file" 2>/dev/null; then
            continue
        fi
        rm -f "$part"
        show "$title" $got $total
        pair="${have[$file]:-}-$sum"
        bytes=${size[$pair]:-${size[$sum]:-0}}
        if [[ -z "${size[$pair]:-}" ]] || ! patched "$pair" "$app/$file" "$next/$file"; then
            (( failed == 28 )) && return 1
            (( total += ${size[$sum]:-0} - bytes ))
            bytes=${size[$sum]:-0}
            show "$title" $got $total
            fetch "$url/files/$sum.gz" -o "$part" && gunzip -c "$part" > "$next/$file" || return 1
            [[ "$(shasum -a 256 < "$next/$file")" == "$sum "* ]] || return 1
        fi
        chmod "$mode" "$next/$file"
        rm -f "$part"
        (( got += bytes ))
        show "$title" $got $total
    done < "$home/manifest.new"
    codesign --verify --deep --strict "$next" || return 1
    local target=Combate
    [[ -x "$next/Contents/MacOS/Combate" ]] || target=FightClub
    [[ -x "$next/Contents/MacOS/$target" ]] || return 1
    if [[ "$target" == "$name" ]]; then
        rm -rf "$app" && mv "$next" "$app" || return 1
    else
        [[ ! -e "$home/$target.app" ]] && mv "$next" "$home/$target.app" || return 1
        rm -rf "$app"
        name="$target"
        app="$home/$name.app"
    fi
    mv "$home/manifest.new" "$home/manifest"
}

self="${0:A}"
if answer=$(curl -fsS --connect-timeout 3 --max-time 8 -w '%{http_code}' "$url/play" -o "$home/play.new" 2>/dev/null) \
    && ! cmp -s "$home/play.new" "$self" && zsh -n "$home/play.new"; then
    chmod 755 "$home/play.new" && mv "$home/play.new" "$self" && exec "$self" "$@"
fi
rm -f "$home/play.new"

touch "$home/manifest"
if [[ "$answer" != 000 || ! -d "$app" ]] && curl -fsS --connect-timeout 3 --max-time 8 "$url/manifest" -o "$home/manifest.new" 2>/dev/null \
    && ! { [[ -d "$app" ]] && cmp -s "$home/manifest" "$home/manifest.new" }; then
    pgrep -qf "$app/Contents/MacOS/$name" && fail "Close the open game first, then start Combate again to update."
    update || { rm -rf "$next"; [[ -d "$app" ]] && warn "The update did not finish. Starting the version you have." }
    hide
fi
rm -f "$home/manifest.new" "$part"
[[ -d "$app" ]] || fail "Could not download the game. Turn on Tailscale and check that the main Mac is awake."
[[ "${1:-}" == --install-only ]] && exit 0

flags=(-ansimalloc -NoLLM -notraceserver -NoAnalytics -NoSendUnattendedBugReports -windowed -ResX=1440 -ResY=810)
started=$SECONDS
"$app/Contents/MacOS/$name" $flags "$@"
result=$?
if (( result == 139 && SECONDS - started < 2 )); then
    exec "$app/Contents/MacOS/$name" $flags "$@"
fi
exit $result
