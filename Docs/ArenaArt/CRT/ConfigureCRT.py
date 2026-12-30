"""Set the approved CRT material and color presets on each arena Data Asset."""
import unreal

material = unreal.load_asset('/Game/Materials/PostProcess/PPI_Old_TV')
if not material:
    raise RuntimeError('CRT material missing')
tints = {
    'Industrial': (1.06, 1.01, 0.93, 0.0),
    'Holographic': (0.93, 1.035, 1.07, 0.0),
    'Arcade': (1.045, 0.94, 1.06, 0.0),
}
for theme, tint in tints.items():
    asset = unreal.load_asset(f'/Game/Art/ArenaThemes/DA_{theme}')
    if not asset:
        raise RuntimeError(f'No Data Asset for {theme}')
    settings = asset.get_editor_property('crt')
    settings.set_editor_property('material', material)
    settings.set_editor_property('chromatic_aberration_offset', 0.0015)
    settings.set_editor_property('curvature', 0.08)
    settings.set_editor_property('noise_amount', 0.008)
    settings.set_editor_property('scanlines', 480.0)
    settings.set_editor_property('scanline_speed', 2.0)
    settings.set_editor_property('tint', unreal.LinearColor(*tint))
    asset.set_editor_property('crt', settings)
    if not unreal.EditorAssetLibrary.save_loaded_asset(asset):
        raise RuntimeError(f'Could not save {theme}')
    unreal.log(f'CRT_CONFIGURED {theme}')
