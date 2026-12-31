# Automata War

Automata War is a turn-based 1v1 tank tactics game built in C++ with Unreal Engine 5.9. Instead of controlling a tank in real time, players queue commands, submit their plans, and watch the round resolve.

Play against a deterministic AI opponent, locally against another player, or use the experimental LAN mode. The same simulation drives validation, AI planning and replay.

![Industrial Hangar gameplay](Docs/Screenshots/Industrial.jpg)

| Holographic Terminal | Arcade Arena |
| --- | --- |
| ![Holographic Terminal gameplay](Docs/Screenshots/Holographic.jpg) | ![Arcade Arena gameplay](Docs/Screenshots/Arcade.jpg) |

## Commands

Each turn is an AP-budgeted queue built from nine commands. Movement follows the chassis, while firing follows the cannon's independent facing:

| Command             |  AP | Effect                                                                  |
| ------------------- | --: | ----------------------------------------------------------------------- |
| `MOVE`              |  10 | Move one cell forward. Walls, cover, and the other tank block movement. |
| `FIRE`              |  20 | Fire along the cannon's facing. The first tank or obstacle is hit.      |
| `TURN LEFT`         |   5 | Rotate the chassis and cannon 90 degrees counterclockwise.              |
| `TURN RIGHT`        |   5 | Rotate the chassis and cannon 90 degrees clockwise.                     |
| `TURN CANNON LEFT`  |   5 | Rotate only the cannon 90 degrees counterclockwise.                     |
| `TURN CANNON RIGHT` |   5 | Rotate only the cannon 90 degrees clockwise.                            |
| `WAIT`              |   0 | Hold position for one command step.                                     |
| `CHARGE SHIELD`     |  20 | Reduce the next incoming hit by 50%.                                    |
| `ACCELERATE`        |  30 | Make the next move cross up to two cells.                               |

Commands run once, in order, with exactly one tank acting per replay step. The round starter executes its entire queue without yielding; then the other tank executes its entire queue. After both turns finish, a player loses when their remaining AP is below the cheapest positive-cost command. If both players reach that state together, higher HP wins. Destroying a tank ends the match immediately.

## Turn Initiative

- Round 1 chooses the starting tank randomly on the server.
- Later rounds start with the player who owned more AP before programming began.
- Equal AP uses a new server-side random tie-break.
- The selected starter is replicated and stored in replay files.
- A turn means one tank's complete command queue; a round contains both turns.

## Programming Screen

Both players use the same `WBP_AWProgrammingPanel` layout. It has:

- A scrollable action queue at the top of each player panel.
- A scrollable **Available Commands** list below the queue.
- A red **Remove Action** button above the queue when at least one action exists.
- A **Submit** button that collapses the panel like a CRT powering off.
- A **Return to Planning** button that cancels a submission without clearing the queue.

Commands are selected with buttons rather than typed as free-form text.

Single Player and Local Versus start with Easy, Normal or Hard difficulty, followed by board size (8x8, 16x16 or 32x32) and visual theme. Difficulty gives both combatants 750, 500 or 375 starting AP respectively. In single player it also sets the budget and depth of the bounded beam-search planner, which evaluates candidate command queues using the actual deterministic simulation. The server submits the opponent's chosen queue through the same validation path as human players.

## Arena presentation

Choose from Industrial Hangar, Holographic Terminal and Arcade Arena. Each has its own floor, cover meshes, low-poly terrain, scenery and color palette. The board and its decorative perimeter fit the selected dimensions; the exterior scenery is seeded and distributed outside the playable area without collision.

A fixed perspective camera frames the board at a -60-degree pitch and renders to a 1024x1024 texture. A CRT post-process adds scanlines, a little analog noise and theme-specific color tint to this feed only; the surrounding HUD stays sharp. All art is presentation-only and has no effect on the rules.

## Pickups

- AP pickups add 10-20 action points.
- Extra ammo adds 10 shot damage for two rounds.
- Temporary shields reduce incoming damage by 50% for two rounds.
- Accelerators make moves cross up to two cells for two rounds.

Pickup state is canonical and included in replay inputs. Timed effects count the collection round as their first active round.

The AW-80 terminal UI uses Oxanium for headings, Share Tech Mono for telemetry, and DSEG7 Classic for the Survival counter (SIL OFL 1.1). The contextual synthwave soundtrack by Newc42 (CC0) crossfades between menus, planning, combat and replay. Terminal ambience and UI sound effects remain independent of the music.

Terminal results use reason-specific messages stored in `/Game/UI/Data/E_MatchResultMessage`. Local multiplayer displays one result popup for each player's viewpoint.

## Challenges

- **Evacuation:** reach the extraction tile before running out of AP or health.
- **Survival:** stay alive for five complete rounds against the existing AI. Running out of AP does not end the challenge; waiting remains available.
- **Recovery:** recover a seeded, reachable artifact before running out of AP or health.
- **Efficiency:** defeat the opponent while conserving AP; an opponent running out of AP does not grant victory.

## Replays

A replay stores the two command arrays, round starter, initial round state and effects, a 64-bit seed, arena theme, format version, ruleset hash and CRC-32. It does not store playback snapshots, transforms, animation, or video; playback re-simulates the commands from the recorded initial state.

Each player's queue is limited to 256 commands. Replay format v13 adds Recovery and Efficiency; v12 preserves challenge round progress; v11 stores match rules and extraction coordinates, v10 preserves the visual theme, and v9 defaults to Industrial. The ruleset hash and checksum detect incompatible or corrupted data.

## Architecture

```mermaid
flowchart LR
    Buttons[Command buttons] --> Lists[Two command arrays]
    Lists --> Authority[Server validation]
    Authority --> Sim[Deterministic simulation]
    Sim --> History[Step snapshots and events]
    History --> Presentation[UMG, tanks, VFX, audio]
    Lists --> Replay[Compact replay]
    Replay --> Sim
```

- `Core/Sim`: Runs the nine commands and owns canonical integer state and pickup effects.
- `Core/Replay`: Stores command bytes and handles step-by-step replay navigation.
- `Core/AutomataDomainTypes`: Owns canonical command, effect, and terminal-reason types shared by simulation adapters.
- `AI/`: Generates deterministic, AP-budgeted single-player command queues.
- `Audio/`: Owns persistent terminal ambience and context-driven music crossfades.
- `Game/` and `Net/`: Handle submission state, atomic resolved-round replication, sessions, replay storage, and client desync checks.
- `UI/` and `Visual/`: Contain UMG screens, arena layout, and composed plan/combat presentation components.

Local and network play both go through `AAWGameMode::HandleSubmission()`. The server validates the commands, runs the simulation, and replicates the accepted commands, seed, outcome, and final hash.

## Determinism

- Canonical positions, directions, HP, cover health, and command indices are integers.
- Gameplay arena generation uses an explicitly seeded xorshift generator. Exterior decoration uses its own seeded stream and cannot affect simulation.
- Exactly one tank acts per step; the starter's full queue runs before the opponent's full queue.
- Rendering interpolation never writes back to simulation state.
- A canonical hash includes grid, cover, tanks, and command positions.

## Build

The project targets Unreal Engine 5.9 (validated on 5.9.0, CL 61469031). On Windows, install Visual Studio with C++ game development support, MSVC and the Windows SDK. Git LFS is required for Unreal assets.

After cloning, run `git lfs pull`. Open `AutomataWar.uproject` in Unreal Editor, or build from PowerShell:

```powershell
$UE59 = "C:\Program Files\Epic Games\UE_5.9"
$Project = "$PWD\AutomataWar.uproject"
& "$UE59\Engine\Build\BatchFiles\Build.bat" AutomataWarEditor Win64 Development "-Project=$Project" -WaitMutex
```

## Tests

```powershell
& "$UE59\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" $Project `
  -ExecCmds="Automation RunTests AutomataWar" `
  -TestExit="Automation Test Queue Empty" -unattended -nop4 -nosplash -nullrhi
```

The latest local run passed 42 Unreal Automation tests, covering the simulation, AI planner, submission state, replay codec, desync verification, UI and plan projection, camera framing, arena themes and seeded scenery placement.

## Credits

Third-party assets and their licenses are listed in [Docs/CREDITS.md](Docs/CREDITS.md).
