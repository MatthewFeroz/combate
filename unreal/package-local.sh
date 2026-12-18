#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
engine="${UE_ROOT:-/Users/Shared/Epic Games/UE_5.9}/Engine"
mkdir -p .build
out="$(mktemp -d "$PWD/.build/package.XXXXXXXX")"
echo "Staging the Mac app in $out"
mkdir -p "$out/user"
bash "$engine/Build/BatchFiles/RunUAT.sh" BuildCookRun -project="$PWD/unreal/FightClub.uproject" \
    -ubtargs="-WaitMutex" -noP4 -platform=Mac -clientconfig=Development -build -cook -stage -pak -package \
    -archive -archivedirectory="$out" -map=/Engine/Maps/Entry -unattended -utf8output -NoCodeSign \
    -AdditionalCookerOptions="-ansimalloc -notraceserver -NoAnalytics -NoSendUnattendedBugReports -UserDir=$out/user/"
test -x "$out/Mac/FightClub.app/Contents/MacOS/FightClub"
echo "Test the candidate at $out/Mac/FightClub.app before switching dist/Current."
