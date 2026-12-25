#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
engine="${UE_ROOT:-/Users/Shared/Epic Games/UE_5.9}/Engine"
mkdir -p .build
out="$(mktemp -d "$PWD/.build/package.XXXXXXXX")"
trap 'test -x "$out/Mac/FightClub.app/Contents/MacOS/FightClub" || rm -rf "$out"' EXIT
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
low_power="${COMBATE_LOW_POWER:-0}"
clean_cook="${COMBATE_CLEAN_COOK:-0}"
skip_cook="${COMBATE_SKIP_COOK:-0}"
for arg in "$@"; do
    case "$arg" in
        --low-power) low_power=1 ;;
        --clean-cook) clean_cook=1 ;;
        --skip-cook) skip_cook=1 ;;
        *) echo "Unknown option: $arg (supported: --low-power, --clean-cook, --skip-cook)" >&2; exit 2 ;;
    esac
done
cpus="$(sysctl -n hw.logicalcpu 2>/dev/null || echo 8)"
if [[ "$low_power" == "1" ]]; then
    jobs="${COMBATE_BUILD_JOBS:-2}"
    cook_cores="${COMBATE_COOK_CORES:-3}"
    nice_prefix=(nice -n 15)
else
    default_jobs=$(( cpus / 2 ))
    (( default_jobs > 8 )) && default_jobs=8
    (( default_jobs < 4 )) && default_jobs=4
    jobs="${COMBATE_BUILD_JOBS:-$default_jobs}"
    cook_cores="${COMBATE_COOK_CORES:-6}"
    nice_prefix=()
fi
cook_flags=(-cook)
if [[ "$skip_cook" == "1" ]]; then
    cook_flags=(-skipcook)
elif [[ "$clean_cook" != "1" ]]; then
    cook_flags=(-cook -iterativecooking)
fi
echo "Building Mac package (jobs=$jobs, cook_cores=$cook_cores, flags=${cook_flags[*]})"
"${nice_prefix[@]+"${nice_prefix[@]}"}" bash "$engine/Build/BatchFiles/RunUAT.sh" -WaitForUATMutex BuildCookRun -project="$PWD/unreal/FightClub.uproject" \
    -ubtargs="-WaitMutex -MaxParallelActions=$jobs" -noP4 -platform=Mac -clientconfig=Development -build "${cook_flags[@]}" -stage -pak -package \
    -archive -archivedirectory="$out" -map=/Engine/Maps/Entry -unattended -utf8output -NoCodeSign \
    -AdditionalCookerOptions="-corelimit=$cook_cores -ini:Engine:[DevOptions.Shaders]:NumUnusedShaderCompilingThreads=12 -ansimalloc -NoLLM -notraceserver -NoAnalytics -NoSendUnattendedBugReports -UserDir=$out/user/"
test -x "$out/Mac/FightClub.app/Contents/MacOS/FightClub"
game_sources | cmp -s "$out/inputs.sha256" - && mv "$out/inputs.sha256" "$out/Mac/studio-sources.sha256" || {
    echo "Game sources changed while packaging. Check the candidate before use." >&2
    exit 1
}
echo "Test the candidate at $out/Mac/FightClub.app before switching dist/Current."
