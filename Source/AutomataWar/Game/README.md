# Game Module

Unreal-facing match orchestration layer:

- **AWMatchTypes**: Shared command/phase enums, persistent effect state, result structs, and log categories.
- **AWGameMode**: Server-authoritative phase state machine (Programming→Submission→Simulation→ReplayAutopsy). Single `HandleSubmission` path for both local and RPC calls.
- **AWGameState**: Replicated phase, timer, live AP/effects, and one atomic resolved-round record for replay and outcome data.
- **AWPlayerState**: Replicated per-player command-slot assignment.
- **AWPlayerController**: Sole command submission/withdrawal gateway for local slots and network RPCs.
- **AWGameSubsystem**: Persistent API for local match setup, LAN sessions, and replay CRUD.
- **AWReplayService**: Disk-backed replay save/load/list/delete/import/export with filename sanitization.

Single-player planning lives under `Source/AutomataWar/AI`. The stateless planner never mutates match state. `IAIBehaviorStrategy` selects the ranking policy from the match rules: Classic preserves its existing order, while Survival prioritizes pursuit over pickup detours without changing the shared beam search; `AAWGameMode` submits its queue through `HandleSubmission` after slot 0 submits.

## Challenge rules

The live GameMode, planning previews and replay reconstruct the same deterministic simulation. `IMatchRules` in `Core/Sim/AutomataMatchRules.h` defines arena preparation, starting AP, step termination and terminal outcomes. Classic, Evacuation and Survival are separate strategies. The selected rule, extraction coordinates and remaining survival rounds travel with each replicated round and v12 replay; v11 preserves Evacuation and v9/v10 remain classic.

Evacuation uses `/Game/Data/DA_Evacuation` for starting AP percentage and AI difficulty. The native fallback starts the player at 400 AP (80% of normal), removes AP pickups and chooses a reachable extraction cell within a conservative movement budget. The match stops on extraction or player destruction; AP depletion is evaluated after paid-for commands finish. The renderer owns the theme-coloured marker and abduction sequence, and the HUD waits until it completes before showing victory.

Survival uses /Game/Data/DA_Survival for the round count (five by default) and normal AI difficulty. The strategy decrements the target when advancing a completed round, and evaluates death before victory on the last round. AP exhaustion does not terminate Survival: WAIT is free. The HUD presents remaining rounds in its tactical header.
