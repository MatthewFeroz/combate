#!/bin/zsh
set -eu
cd "${0:A:h}"
name=Combate
if [[ ! -d dist/Current/Combate.app && -d dist/Current/FightClub.app ]]; then
    name=FightClub
fi
game="$PWD/dist/Current/$name.app/Contents/MacOS/$name"
game="${game:A}"
tmp="$HOME/Library/Containers/com.YourCompany.FightClub/Data/tmp"
[[ -d "$tmp" ]] || tmp="${TMPDIR:-/tmp}"
userdir="$(mktemp -d "$tmp/combate.XXXXXXXX")"
trap 'rm -rf "$userdir"' EXIT
launch() {
    "$game" -ansimalloc -NoLLM -notraceserver -NoAnalytics -NoSendUnattendedBugReports "-UserDir=$userdir/" -windowed -ResX=1440 -ResY=810 "$@"
}
started=$SECONDS
launch "$@" || {
    failure=$?
    if (( failure != 139 || SECONDS - started >= 2 )); then
        exit "$failure"
    fi
    print -u2 "Unreal crashed during startup. Retrying once."
    launch "$@"
}
