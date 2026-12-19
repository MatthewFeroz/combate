#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
engine="${UE_ROOT:-/Users/Shared/Epic Games/UE_5.9}/Engine"
mkdir -p .build
out="$(mktemp -d "$PWD/.build/package.XXXXXXXX")"
echo "Staging the Mac app in $out"
mkdir -p "$out/user"
game_sources() {
    local source files=()
    for source in engine/* unreal/Source/FightClub/Private/* assets/*.rig assets/*.surface unreal/Content/Arena/*.uasset unreal/Content/CombatData/* \
        unreal/Content/FightGear/*.uasset unreal/tailoring_source.py unreal/tailor.py unreal/gear.py; do
        case "$source" in
            *.cpp|*.inl|*.h|*.hpp|*.rig|*.surface|*.uasset|*.sole|*.py) files+=("$source") ;;
        esac
    done
    shasum -a 256 "${files[@]}"
}
game_sources > "$out/inputs.sha256"
nice -n 15 bash "$engine/Build/BatchFiles/RunUAT.sh" BuildCookRun -project="$PWD/unreal/FightClub.uproject" \
    -ubtargs="-WaitMutex -MaxParallelActions=2" -noP4 -platform=Mac -clientconfig=Development -build -cook -stage -pak -package \
    -archive -archivedirectory="$out" -map=/Engine/Maps/Entry -unattended -utf8output -NoCodeSign \
    -AdditionalCookerOptions="-corelimit=3 -ini:Engine:[DevOptions.Shaders]:NumUnusedShaderCompilingThreads=16 -ansimalloc -NoLLM -notraceserver -NoAnalytics -NoSendUnattendedBugReports -UserDir=$out/user/"
test -x "$out/Mac/FightClub.app/Contents/MacOS/FightClub"
game_sources | cmp -s "$out/inputs.sha256" - && mv "$out/inputs.sha256" "$out/Mac/studio-sources.sha256" || {
    echo "Game sources changed while packaging. Check the candidate before use." >&2
    exit 1
}
echo "Test the candidate at $out/Mac/FightClub.app before switching dist/Current."
