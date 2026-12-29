# Quiet arena art — approved assets

The playable dimensions and arrangement still come from the match simulation. These files are presentation only. The surface uses continuous world-space UVs and the decoration rectangles are wholly outside the playable bounds. No collisions, gameplay RNG or simulation changes.

## Original sources (CC0)
- Concrete Floor Worn 001 — Dimitrios Savva and Rico Cilliers, Poly Haven: https://polyhaven.com/a/concrete_floor_worn_001 (2K diffuse, tinted/resampled per theme).
- Barrel 03 — Serhii Khromov, Poly Haven: https://polyhaven.com/a/barrel_03 (1K glTF, rendered as a static sprite).
- Pixel Factory Interior Props — Syntaxes of Play: https://synofplay.itch.io/pixel-factory-props-pack-free (selected workbench, shelving, forklift and console sprites).
- Free CC0 3D Sci-fi Props — 3dmodelscc0: https://3dmodelscc0.itch.io/free-cc0-scifi-props (control panel, container, generator and barrel; rendered as static sprites).
- 2D Arcade & Consoles Sprites – 93 Pack — Polyy.AI: https://polyyai.itch.io/2d-arcade-consoles-sprites-93-pack (five selected 96px 16-bit angles, AI-assisted according to author).

License: https://creativecommons.org/publicdomain/zero/1.0/ . Derived sprites and floor textures are stored here; full downloaded archives are not included. Preparation scripts expect the source packs in Saved/ApprovedArenaAssets, with selected archive members extracted. ImportQuietArena.py creates material instances and updates the theme Data Assets in Unreal. Existing legacy prototype files are not referenced by the quiet arena except for shared parent materials.

