# Visual Layer

C++ presentation-only visuals for Automata War. Reads simulation snapshots; never writes to Core.

## Structure

- `AWVisualTypes.h/cpp` — Log category, asset soft paths, visual config constants
- `AWArenaRenderer.h/cpp` — Arena layout, dynamic cover, tank references, and stable presentation façade
- `AWCombatEffectsComponent.h/cpp` — Ticking projectiles, shields, Niagara, lights, and spatial SFX
- `AWPlanProjectionComponent.h/cpp` — Local command ghosts, movement trails, aim lines, and preview shields
- `AWPlanVisualizationSubsystem.h/cpp` — Deterministic plan re-simulation and retained projection state
- `AWTankActor.h/cpp` — Level-authored tank mesh, snapshot interpolation, and active-turn ring
- `AWItem.h/cpp` — Shared pickup presentation used by four data-only Blueprint identities
- `AWIsometricCamera.h/cpp` — Fixed oblique scene capture (-60 degree pitch, 0 degree yaw); perspective (45 degree FOV) or orthographic, adaptive board framing with a dedicated render target and theme-specific CRT post-process
- `AWSpectatorPawn.h/cpp` — Minimal pawn (no movement, no collision)

## Design

- All collision disabled; no physics involved in gameplay
- Two `BP_TankActor` instances, derived from `AAWTankActor`, are placed in `L_AutomataArena` and referenced by the renderer
- Four data-only pickup Blueprints own color, effect, sound pitch, and inherited mesh defaults while native `AAWItem` retains shared behavior
- Three exterior scenery collections are authored in L_AutomataArena under Arena Environments. AWThemeScene and AWScene_Industrial/Holographic/Arcade tags select the active set; AWAnchorX/Y store each group anchor in authored board-local units. Exterior distances and prop dimensions stay fixed when the board resizes. Scene geometry is collision-free and not serialized into game state; the active low-poly terrain and seeded scenery provide the exterior.
- Arena boundary walls are map-authored; the renderer does not generate `CellType::Wall` cubes
- Player-color: cyan (P1) vs coral (P2) with emissive differentiation
- Cover variants chosen deterministically from cell index (3 visual styles)
- Muzzle feedback uses Kopo Study's packaged system with a hard 0.2-second lifetime cap
- Projectile impact uses UE's finite SimpleExplosion system for a lightweight explosion-and-smoke burst
- Audio: soft-path references; silent when assets absent
- Interpolation uses frame delta purely for visual smoothness
- `AAWArenaRenderer` does not tick; only its transient combat-effects component ticks while presentation is active
- Projectile gameplay resolves instantly in Core; presented tank and cover damage waits for the slower bolt, Niagara trail, and growing beam to reach the target
- Active shields use a state-owned emissive energy sphere and vanish on one-shot absorption or timed-effect expiry
- `NS_Destruction` supplies the larger destruction burst, layered with short-lived orange lights
- The active-tank annulus is procedural, collision-free, and follows the snapshot's sole active command

- Exterior low-poly terrain: three editable AWPolygonGround static meshes in the level; vertex colors preserve separate hand-directed palettes. The board's central flat basin is fitted to board dimensions + 5 cells; the original plane is retained as a fallback. No terrain collision or game state.
- AWArenaSceneryComponent.h/cpp owns theme-selected instanced meshes. It derives a standalone random seed from match seed, theme and grid size; calculates a bounded perimeter count from SceneryDensity; rejects overlapping footprints and keeps objects outside the walls. CPU terrain triangles provide height without enabling collision. The three DA theme assets expose each mesh, radius and maximum height, so artists can tune the result without altering gameplay.

- Theme asset references are configured in Project Settings > Arena Themes. Each theme owns the CRT material and tuning. Native obstacle and health-widget classes were renamed to TableObstacle and TableObstacleHealthWidget; Core Redirects preserve the original Blueprint assets.