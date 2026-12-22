# Linux, Performance & `boat.dev` Debugging Guide

Combate now builds and runs natively on **Ubuntu Linux** (both interactively on a 60 fps virtual desktop and completely headless via EGL/GLES3), includes a **Minecraft-style debugging suite** (`F3` telemetry & profiler HUD, `F3+B` hitboxes & physics vectors, `F3+G` arena grid & bounds, `/` in-game command bar, TCP/Unix RCON, and `combate-debug` CLI/GameTests), and supports **isolated parallel builds and `boat.dev` VM fleets**.

---

## 1. Fast Parallel Local Builds

All build outputs isolate cleanly via `BUILD` and `OUTPUT`, with automatic per-file header dependencies (`-MMD -MP`):

```sh
# Headless CLI debugger, GameTest suite, and benchmarks (macOS & Linux, ~1s incremental)
make -j$(nproc) debug test bench

# Native Linux X11 + OpenGL 4.3 Core client (or LINUX_GL=gles3)
make -j$(nproc) linux

# Pure headless Linux EGL/GLES3 offscreen PNG renderer (zero X11 needed)
make -j$(nproc) render

# Parallel frame-data regeneration (~0.5s on Apple Silicon, byte-exact)
make -j$(nproc) frame-data

# Isolated parallel worktree / agent build (zero shared-state collisions)
make -j8 BUILD=.build/agent-1 OUTPUT=dist/agent-1 debug linux
```

On a fresh Ubuntu Linux machine or `boat.dev` VM, run the one-shot bootstrap script:

```sh
bash tools/boat_setup.sh
```

---

## 2. Minecraft-Style Debugging Controls

Works in `dist/FightClub.app` (macOS), `dist/combate-linux` (Linux X11 / Boat virtual desktop), and `dist/combate-render` (headless EGL):

| Shortcut / Flag | Behavior |
| --- | --- |
| `F3` / `--f3` | Toggle translucent telemetry HUD (backend, FPS, avg/p95/max frame ms, **MSPT**, CPU phase breakdown, Sokol GPU draw/pass/UBO stats, fighter state, camera, deterministic hash) |
| `F3+B` or `F4` / `--hitboxes` | Toggle color-coded hurtboxes (cyan), guard zones (yellow), active strike hitboxes (red/orange), grip zones (magenta), Center-of-Mass plumb-line, support polygon, velocity & impulse vectors |
| `F3+G` or `F5` / `--grid` | Toggle 1 m world floor grid, ring boundary (`4.55 m`), dojo wall (`4.16 m`), world axes, and live P1–P2 distance ruler |
| `F3+P` | Toggle rolling 120-frame frame-time & MSPT bar graph |
| `F3+C` | Dump exact reproducible state JSON snapshot to `stderr` |
| `` ` `` or `/` | Open in-game Minecraft-style command prompt bar (Up/Down history, Enter to run, Esc to close) |

### Supported `/commands` (In-Game Prompt, Live RCON, and `combate-debug` CLI)

- **Tick control:** `/tick freeze`, `/tick unfreeze`, `/tick step [N]`, `/tick rewind [N]`, `/tick rate <hz>`, `/tick sprint <N>`, `/tick query`
- **Positioning & setup:** `/tp gap <meters>`, `/tp p1 <x> <z>`, `/tp p2 <x> <z>`, `/tp swap`, `/tp reset`
- **Inputs & scenarios:** `/input <p1|p2> <tokens> [ticks]` (e.g. `/input p1 forward+kick 1`, `/input p2 duck+guard 30`, `/input clear`), `/mode <training|versus|cpu>`, `/study <move|off> [gap]`, `/dummy <manual|highguard|lowguard|crouch|guardjab|repeatjab|repeatcross|spar|loop>`
- **State & save-states:** `/health <p1|p2> <0..100>`, `/stamina <p1|p2> <0..100>`, `/save <slot>`, `/load <slot>`
- **Camera & visual debug:** `/cam <match|pair|p1|p2> [az_deg] [el_deg] [range]`, `/debug <f3|hitboxes|grid|graph|clay|volumes|meter|reflections|shadows|privacy> [on|off]`, `/screenshot <path.png>`
- **Inspection & profiling:** `/state [json]`, `/pose <p1|p2>`, `/perf`, `/hash`, `/bench [ticks]`

---

## 3. Live RCON & Headless CLI (`combate-debug` / `tools/rcon.py`)

```sh
# Launch Linux client with F3 HUD + live RCON on Minecraft's classic port 25575
./dist/combate-linux --training --f3 --hitboxes --fast --rcon 25575

# Control the running game from another terminal or AI agent
python3 tools/rcon.py --port 25575 "/tp gap 1.22" "/tick freeze" "/input p1 kick 1" "/tick step 22" "/state json" "/screenshot /tmp/kick.png"

# Standalone headless REPL / one-liners / GameTests / benchmarks / sharded sweeps
./dist/combate-debug test
./dist/combate-debug bench --ticks 1200
./dist/combate-debug repl
./dist/combate-debug exec "/tp gap 1.05; /save s0; /input p1 jab 1; /tick step 15; /state; /pose p1; /load s0"
./dist/combate-debug sweep --shard 0/4 --min-gap 62 --max-gap 190
```

---

## 4. `boat.dev` Linux VM & Parallel Fleet Workflow (`tools/boat_dev.py`)

```sh
# 1. Create & bootstrap a Combate Ubuntu VM on boat.dev
python3 tools/boat_dev.py up --name combate-dev --type default

# 2. Launch the graphical game on the VM's 60fps virtual desktop with F3 + RCON
python3 tools/boat_dev.py play <sandbox-id> --f3 --hitboxes --grid --rcon 25575

# 3. Drive & inspect the live VM game with Minecraft-style /commands
python3 tools/boat_dev.py rcon <sandbox-id> "/study kick 1.22" "/tick freeze" "/tick step 22" "/state json" "/perf"

# 4. Render headless EGL PNGs (multi-angle supported!) straight to your local machine
python3 tools/boat_dev.py render <sandbox-id> --study 6 --ticks 22 --f3 --hitboxes --grid --angles 0,32 --out /tmp/kick.png

# 5. Fast incremental sync + rebuild (~1-2s) after local edits
python3 tools/boat_dev.py sync <sandbox-id>

# 6. Fork N parallel Boat VMs to run a sharded combat sweep across all moves/gaps/guards
python3 tools/boat_dev.py sweep --workers 2 --source <sandbox-id>

# 7. List or clean up all Combate-labeled sandboxes
python3 tools/boat_dev.py list
python3 tools/boat_dev.py clean
```

## 5. Data-Driven Move Engine, Explicit FSM & 15-Frame Input Buffer

Every move's frame data, hitbox tip radius, tracking window, evade/crush window, cancel window, hitstun/blockstun, counter-hit stagger, and reaction profile lives in `assets/moves.json` (loaded into `fl::moveTable()` with automatic in-memory fallback for embedded Web/Lakebed and Unreal builds).

### Live Tuning & Inspection Commands (`/` console, RCON, or `combate-debug exec`)

| Command | Effect |
| --- | --- |
| `/move <name>` | Print full JSON definition for a move (`jab`, `cross`, `body-cross`, `hook`, `low`, `kick`, `push`, `knee`, `trip`, `turn`, `clinch`, ...) |
| `/move set <move> <field> <value>` | Live-edit any frame/combat field (`startup`, `active`, `recovery`, `tipRadius`, `hitstun`, `blockstun`, `counterBonusStun`, `hitstopHit`, `hitstopCounter`, `pushbackHit`, `trackRate`, `trackingWindow`, `evadeWindow`, `cancelWindow`, `homing`, `high_crush`, `low_crush`, `counter_stagger`, `dash_cancel`, `sidestep_cancel`, `hitReaction`, `counterReaction`) |
| `/moves save [path]` | Write the active `MoveTable` back to JSON (default `assets/moves.json`) |
| `/reload [path]` | Hot-reload `assets/moves.json` live with zero restart (increments `MoveTable vN` in `F3`) |
| `/fsm` | Dump explicit `FighterState` (`Neutral`, `DashFwd`, `DashBack`, `Sidestep`, `Startup`, `Active`, `Recovery`, `Blockstun`, `Hitstun`, `CounterStagger`, `GuardCrush`, `Clinch`, `Throw`, `Knockdown`, `Wakeup`, `Pin`, `KO`), active frame-window flags, and 15-frame input ring history |

### AAA Mechanics Built Into the Simulation
- **15-frame Input Ring Buffer (`engine/InputBuffer.*`)**: 3-frame fresh-edge directional chord leniency, 12-frame attack buffering out of blockstun/hitstun/recovery, and double-tap `6-5-6` / `4-5-4` dash & `8-5-8` / `2-5-2` 3D sidestep recognition.
- **Dash & Sidestep Cancels**: Physically grounded velocity-driven forward/back dashes and 3D orbital sidesteps (zero teleporting; limb segment error `< 0.05 mm`), cancelable from tagged recovery windows (`MF_DashCancel`, `MF_SidestepCancel`).
- **Homing vs Linear Tracking**: Per-move `trackingWindow` + `trackRate` + `MF_Homing` (e.g., `Lead hook` and `Body kick` track 3D sidesteps while linear strikes like `Push kick` whiff).
- **High-Crush / Low-Crush Windows**: `evadeWindow` + `MF_HighCrush` (`Body cross` ducks under high jabs) / `MF_LowCrush` (`Short knee`, `Push kick` evade low kicks).
- **Counter-Hit Stagger**: Moves with `MF_CounterStagger` inflict `FighterState::CounterStagger`, extra hitstop, and `counterBonusStun` when interrupting an opponent's startup.
- **16 Parallel GameTests (`dist/combate-debug test`)**: Runs all 16 deterministic checks in ~6 ms across CPU threads (including JSON hot-reload roundtrip, chord/12F buffering, dash/backdash FSM, sidestep vs homing, high/low crush, and counter-hit stagger).

