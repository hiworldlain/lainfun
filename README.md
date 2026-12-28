# LainFun — eFootball 2027 Inspired 11v11 Football Vertical Slice

**LainFun** is an open-source 11v11 football vertical slice inspired by **eFootball 2027 (v6.2)** on PC/Console. It prioritizes authentic pitch physics, center-of-mass inertia, modern eFootball micro-controls, Match-up defense, v6.2 goalkeeper realism, and 11v11 tactical AI—built with a decoupled **Pure C++20 deterministic simulation core** (`LainFunSimCore`) paired with a **zero-`.uasset` Unreal Engine 5.7 C++ presentation layer** (`LainFun`).

---

## Architecture Highlights

- **Decoupled Pure C++20 Simulation Core (`Source/LainFunSimCore/`)**
  - Zero Unreal Engine header dependencies inside physics/AI code; compiles identically with **CMake + GCC/Clang/MSVC** and **Unreal Engine 5.7 UBT (`BuildSettingsVersion.V6`, `Unreal5_7`)**.
  - **120Hz ball dynamics sub-stepping + 60Hz kinematics & AI tick** with bit-level deterministic `xorshift64*` PRNG.
  - Real-world FIFA ball aerodynamics: quadratic air drag, Magnus side-spin curl & topspin dip, turf restitution, spin-coupled bounce grip, rolling friction, and goalpost/crossbar physics.
  - **PES/eFootball Feel**: velocity-coupled turning radius (cannot U-turn at full sprint), CoM lean, first-touch trapping scaled by incoming pace + Ball Control + posture + fatigue, 3-gear PC keyboard speed + angular steering smoothing, Knock-On double-tap sprint, PA2 passing assist cone, **Stunning Pass/Shot** (blue-violet charge bar), **Finesse Curl**, **Dynamic Volley** (v6.0 airborne strike window), and **Super Cancel**.
  - **Match-Up Defense & Physicality**: directional passing-lane interception cones, hip/back Shielding hold-up play, shoulder-to-shoulder imbalance contests, 2nd-man press, manual/smart Offside Trap, and ball-first vs foul/card slide tackles.
  - **eFootball 2027 v6.2 Goalkeeper Realism**: visual reaction latency, sightline occlusion delay, realistic 1v1 close-range conversion (no supernatural pre-kick teleportation), parry rebounds creating tap-in second balls, and manual GK rush out.
  - **11v11 Tactical AI**: 3 formations (`4-3-3`, `4-2-3-1`, `3-5-2`) × 3 team playstyles (**Possession**, **Quick Counter**, **High Press**) × 3 AI difficulties (`Beginner`, `Standard`, `Superstar`).
  - **Complete Match Rules**: 5-min default real halves mapped to `45' + 45'` + stoppage, IFAB Law 11 offside snapshots, fouls & yellow/red cards, and all 6 restarts (Kick-off, Throw-in, Corner, Goal Kick, Free Kick with wall, Penalty).
- **Zero-Binary-Asset Unreal Engine 5.7 Layer (`Source/LainFun/`)**
  - Procedurally spawns stadium lighting, striped `105m × 68m` pitch with chalk lines and goal frames, 22 geometric players (capsule torso, CoM tilt, facing arrow, dominant-foot kick indicator, overhead cursor/stamina/charge gauges), quaternion-spinning soccer ball, classic **Dynamic Wide** broadcast camera, toggleable 3D tactical overlays (`F1`), HUD with 2D radar minimap, and Pure C++ **Slate** pre-match & pause tactical menu (`P` / `Tab`).
- **Cloud Verification & Browser 2D Tactical Replay Viewer (`Tools/replay_viewer/`)**
  - 7 `CTest` suites + `sim_cli` headless 11v11 telemetry runner + standalone Canvas 2D Replay Viewer (`Tools/replay_viewer/index.html`) visualizing offside lines, PA2 cones, Match-up wedges, ball flight arcs, formation anchors, and AI run vectors.

---

## Controls (PC Keyboard First-Class + Modern eFootball 2027 Gamepad)

### 1P PC Keyboard (Default — Left Hand Move, Right Hand Actions)
| Action | On-Ball | Off-Ball | Key |
| :--- | :--- | :--- | :--- |
| **Move / Aim** | 360° Smooth Steer | 360° Smooth Steer | `W A S D` |
| **Short Pass / Press** | Ground Pass (PA2) | Standing Pressure / Tackle | `J` |
| **Shoot / Clear** | Shoot / Dynamic Volley | Clearance | `K` |
| **Lofted / Slide** | Lofted Pass / Cross | Slide Tackle | `L` |
| **Through / GK Rush** | Through Ball | Hold: Manual GK Rush Out | `I` |
| **Sprint / Stunning** | Sprint (Double-tap: Knock-On); Hold + Pass/Shoot = **Stunning Kick** | Sprint | `Left Shift` |
| **Match-Up / Shield** | Physical Shielding | **Match-Up** Jockey & Intercept Cone | `Space` |
| **Finesse / 2nd Press** | Finesse Dribble; `E + K` = **Finesse Curl Shot** | Call **2nd-Man Press** | `E` |
| **Switch Cursor** | — | Switch Controlled Defender | `Q` |
| **Super Cancel** | Abort Charge & Free Move | Break Rail Lock | `Left Shift + E` |
| **Offside Trap** | — | Push Defensive Line Up | `T` |
| **Debug Overlays** | Cycle `Full / Minimal / Off` 3D Overlays | — | `F1` |
| **Pause & Tactics** | Open Live Formation/Style Menu | — | `P` / `Tab` / `Esc` |

### Local 2P Same-Screen Support
- **Split-Keyboard 2P (Zero overlap with 1P)**:
  - Move: `Arrow Keys` | Pass/Shoot/Lofted/Through: `Num 1 / Num 2 / Num 3 / Num 5`
  - Sprint/Stunning: `Right Shift` (or `Num 0`) | Match-Up/Shield: `Right Ctrl`
  - Finesse/2nd Press: `Num 4` | Switch: `Num 6` | Super Cancel: `Right Shift + Num 4` | Offside Trap: `Num 8`
- **Modern eFootball 2027 Gamepad (Xbox / PlayStation)**:
  - Left Stick: 360° Move | `R2/RT`: Analog Sprint + Stunning Modifier | `L2/LT`: Match-Up / Shield
  - `R1/RB`: Finesse Dribble / Finesse Shot / 2nd-Man Press | `R1 + R2`: Super Cancel
  - `A / ×`: Short Pass | `X / □`: Shoot / Dynamic Volley | `B / ○`: Lofted / Slide Tackle | `Y / △`: Through / GK Rush | `L1/LB`: Switch | `D-Pad Right`: Offside Trap

---

## Quick Start (Windows 11 + Visual Studio 2022 + Unreal Engine 5.7)

### Prerequisites
- **Unreal Engine 5.7** (installed via Epic Games Launcher)
- **Visual Studio 2022 (17.14+)** with *Game Development with C++* workload and MSVC 14.4x toolset

### Build & Play in UE 5.7
```powershell
git clone https://github.com/hiworldlain/lainfun.git
cd lainfun
```
1. Right-click **`LainFun.uproject`** → **Generate Visual Studio project files**.
2. Open **`LainFun.sln`** in Visual Studio 2022, select **`Development Editor | Win64`**, and build (`Ctrl+Shift+B`).
3. Double-click **`LainFun.uproject`** to open Unreal Engine 5.7 Editor (it opens on the default template map automatically).
4. Press **Play (`Alt+P`)** — `ALainFunGameMode` automatically spawns the 105×68m stadium pitch, 22 geometric players, broadcast camera, and Pre-Match Setup Menu. Choose your clubs/formation/playstyle and click **KICK OFF**!

---

## Standalone C++20 Build, Tests & 2D Tactical Replay Viewer (Linux / Windows)

You can compile and verify the entire `LainFunSimCore` physics/AI engine without launching Unreal Editor:

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
ctest --test-dir build --output-on-failure

# Run 6 headless 11v11 matches and export a 2D tactical replay JSON
./build/sim_cli --data Data --matches 6 --half-sec 180 --replay Tools/replay_viewer/sample_replay.json

# View the 2D Tactical Replay in any browser
python3 -m http.server 8080 -d Tools/replay_viewer
# Open http://localhost:8080 in your browser (or open Tools/replay_viewer/index.html and load sample_replay.json)
```

---

## Data-Driven Customization (`Data/`)

- **`Data/physics_config.json`**: Tune aerodynamic drag, Magnus curve, turf friction, velocity-coupled turn rates, PA2 cone angle, Match-up reach, v6.2 GK reaction latency, and offside trap push without recompiling.
- **`Data/teams.json`**: Ships with 4 contrasting clubs (*Aurelia FC*, *Nordstern Press*, *Veloce Counter*, *Valoria United*). Add your own clubs or customize all 14 player attributes (`speed`, `accel`, `ball_control`, `tight_possession`, `low_pass`, `lofted_pass`, `finishing`, `curl`, `physical`, `balance`, `def_awareness`, `tackling`, `gk_reflex`, `stamina`), `foot`, `role`, and `archetype`.
