# Arena CRT post-process

PP_Old_TV.uasset and PPI_Old_TV.uasset from EmbarrassingMoment's
ProceduralDrawingMaterialSamples (MIT), revision
5ca7042f14fad27753342941e8389447784a7f21.
Source: https://github.com/EmbarrassingMoment/ProceduralDrawingMaterialSamples
See LICENSE.txt for the original license.

Imported at their original package paths to retain the parent reference.
AWIsometricCamera configures a single dynamic instance on the arena scene
capture after tonemapping, with restrained curvature, chromatic aberration,
noise and per-theme channel gains. The HUD and simulation remain unaffected.

CRT settings (material, curvature, noise, scanlines and tint) are editable on each DA_Industrial, DA_Holographic and DA_Arcade Data Asset. Project Settings > Arena Themes selects the Data Assets. ConfigureCRT.py applies the default presets from the editor.