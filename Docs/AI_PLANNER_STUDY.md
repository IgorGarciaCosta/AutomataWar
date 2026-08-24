# AI Planner Architecture Study

Evaluated against Unreal Engine 5.5 and the current Automata War match model.

## Decision

Keep `AutomataAI::GenerateCommandQueue` as a stateless C++ planner. None of the native AI systems is a better replacement for the current one-shot, deterministic, AP-bounded command search.

The planner directly projects candidates through the authoritative `Automata::Simulation`. Replacing it would either lose tactical scoring or duplicate movement, firing, pickup, effect, and terminal-outcome rules in a second world model.

## Required Properties

- Consume a complete canonical `SimConfig` without reading Actors or a live `UWorld`.
- Produce the whole command queue before authoritative submission.
- Use the same simulation rules as replay and multiplayer validation.
- Remain deterministic for a state and seed.
- Compare damage, pickups, line of fire, distance, defense, wasted actions, AP reserve, and terminal outcomes.
- Scale for two combatants, not crowds or continuously ticking agents.

## UE 5.5 Options

| System                     | Fit                                  | Finding                                                                                                                                                                                                                                                                                                                                                                  |
| -------------------------- | ------------------------------------ | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------ |
| Behavior Tree + Blackboard | Low                                  | Executes reactive tasks through UObject/Brain infrastructure; it does not optimize a complete command sequence. It would restore world and controller coupling without replacing candidate projection.                                                                                                                                                                   |
| Environment Query System   | Low                                  | Scores generated spatial items, normally through a ticked `UEnvQueryManager`. It can help choose a location, but not evaluate ordered commands, AP reservation, firing, effects, and match outcomes.                                                                                                                                                                     |
| StateTree                  | Low                                  | Its UE 5.5 descriptor defines a general-purpose hierarchical state machine. It is suitable for long-lived behavior orchestration, not bounded tactical planning. There is currently only one planning call site and no orchestration problem to solve.                                                                                                                   |
| HTN Planner                | Medium conceptually, low in practice | This is the closest native model, but UE 5.5 ships version 0.01 as beta and experimental. Its implementation selects the first satisfied decomposition with backtracking; it has no cost or utility search, primitive-task conditions, or iteration limit. Encoding Automata War would duplicate canonical simulation effects and still lose the current score ordering. |
| `FGraphAStar`              | Partial                              | A stable generic shortest-path primitive in `AIModule`. It could solve movement to one chosen cell, but not cannon aim, attacks, pickups, temporary effects, AP survival, or multi-objective queue ranking. Adding it also adds `AIModule` and its NavigationSystem/GameplayTasks dependencies.                                                                          |
| Learning Agents            | Low today                            | UE 5.5 marks it experimental. Reinforcement or imitation learning adds training, model lifecycle, explainability, and reproducibility costs. It is not a drop-in replacement for exact rule projection.                                                                                                                                                                  |
| MassAI                     | None                                 | Experimental crowd-oriented infrastructure with MassGameplay, ZoneGraph, Smart Objects, and StateTree dependencies. Two turn-based tanks do not justify it.                                                                                                                                                                                                              |

## Evidence From This Installation

- `AIModule.Build.cs` publicly depends on GameplayTags, GameplayTasks, and NavigationSystem.
- `GraphAStar.h` is a generic graph shortest-path algorithm whose costs use `FVector::FReal`.
- `StateTree.uplugin` describes StateTree as a general-purpose hierarchical state machine.
- `HTNPlanner.uplugin` marks the plugin beta and experimental.
- `HTNPlanner.cpp` lists missing primitive-task conditions and an iteration limit, then returns the first successful decomposition rather than a minimum-cost plan.
- `LearningAgents.uplugin` and `MassAI.uplugin` mark both systems experimental.
- The project currently enables none of these plugins and has no `AIModule` dependency.

## Recommendation

Retain the pure planner and its current boundary:

1. `GetPlannerSettings` owns difficulty policy.
2. Candidate evaluation owns tactical scoring through the canonical simulation.
3. `FindBestPlan` owns bounded beam expansion.
4. `GenerateCommandQueue` validates input and exposes the stable API.

Do not add a native AI dependency without a measured problem. The focused DebugGame tactical test, which exercises several scenarios including a 32 x 32 Hard search, completed in about 3.4 seconds; that test is not a production benchmark. Profile a Development server build against an explicit setup-screen latency budget before optimizing.

If movement routing becomes the measured bottleneck, test a small grid pathfinder or `FGraphAStar` behind the existing planner rather than replacing it. Reconsider StateTree only if designer-authored, long-lived strategic modes appear; reconsider Learning Agents only if adaptive behavior becomes a product requirement and deterministic model deployment is explicitly designed.
