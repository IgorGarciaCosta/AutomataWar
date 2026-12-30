# UI Layer

Designer-authored UMG presentation for Automata War with native C++ behavior.

## Structure

- `AWUITypes.h/cpp` — Log category, color palette, asset soft paths
- `AWScreenWidget.h` - Shared screen contracts and semantic UI events
- `AWMainMenuScreen.cpp`, `AWArenaSelectionScreen.cpp`, `AWProgrammingWidgets.cpp`, `AWSimulationWidgets.cpp`, `AWReplayBrowserScreen.cpp`, `AWMatchResultPopup.cpp` - Screen-specific implementations
- `AWHUDWidget.h/cpp` - Root widget lifecycle, rendering and shared services
- `AWHUDNavigation.cpp`, `AWHUDProgramming.cpp`, `AWHUDReplay.cpp`, `AWHUDReplayBrowser.cpp` - Navigation, match flow, playback and replay storage interactions
- `Audio/AWAudioSubsystem.h/cpp` — Persistent owner of music assets, components, gain staging, and crossfades
- `WBP_AWHUD` — Responsive shell, status bar, and seven-screen switcher
- `Content/UI/Screens` — Independently editable screen Widget Blueprints and reusable simulation dock

## Screens

1. **Main Menu** — Single Player, Local Versus, LAN, replays, command reference, quit
2. **Difficulty** — Easy, Normal, or Hard AI planning depth
3. **Arena Selection** — Compact, standard or expanded procedural grid; Industrial, Holographic or Arcade visual theme
4. **Replay Autopsy** — Persistent arena viewport with programming bays, replay docks, playback controls, and next round
5. **Replay Browser** — Lists Saved/Replays, load/watch, base64 export/import
6. **Command Reference** — Describes all nine available commands
7. **Challenges** — Select Evacuation, Recovery, Survival, or Efficiency; Evacuation and Survival open arena setup and start playable challenges; Recovery and Efficiency remain previews.

Main Menu, setup, Replay Browser, and Language Reference use opaque full-screen backdrops. Replay Autopsy exposes the arena only through its central framed viewport while both planning and playback remain on that screen.

The arena selection layout is stored in WBP_AWArenaSelectionScreen and editable in the UMG designer. Native C++ binds named controls and updates selection state and fonts; the editor-only authoring script is available under Docs/ArenaArt/Scene.