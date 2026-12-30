"""Configure theme-specific procedural scenery and enable terrain geometry sampling.

Run after the curated CC0 meshes have been imported. Artist-facing bounds/density
live in the three theme data assets; no map actors or gameplay data are modified.
"""
import unreal as u

lib = u.EditorAssetLibrary
root = '/Game/Art/ArenaThemes'
props = root + '/Scene/Props'
# A material used by ISM components must have the instanced-mesh usage permutation.
material = lib.load_asset(props + '/M_DressVertexColor')
if not material:
    raise RuntimeError('Missing scenery material')
material.set_editor_property('used_with_instanced_static_meshes', True)
# Match the scene capture's elevated exposure: preserve the theme colors and
# prevent the low-poly props from turning into bright, washed-out silhouettes.
mats = u.MaterialEditingLibrary
mats.delete_all_material_expressions(material)
vc = mats.create_material_expression(material, u.MaterialExpressionVertexColor, -500, 0)
gain = mats.create_material_expression(material, u.MaterialExpressionScalarParameter, -500, 200)
gain.set_editor_property('parameter_name', 'ArtIntensity')
gain.set_editor_property('default_value', .14)
mul = mats.create_material_expression(material, u.MaterialExpressionMultiply, -150, 0)
if not mats.connect_material_expressions(vc, 'RGB', mul, 'A'):
    if not mats.connect_material_expressions(vc, '', mul, 'A'):
        raise RuntimeError('Scenery vertex color link failed')
mats.connect_material_expressions(gain, '', mul, 'B')
mats.connect_material_property(mul, '', u.MaterialProperty.MP_EMISSIVE_COLOR)
# Editing the usage flag invalidates shaders; they compile on the next rendering run.
if not lib.save_loaded_asset(material):
    raise RuntimeError('Could not save scenery material')
# (mesh suffix, footprint radius in cells, maximum height in cells)
palettes = {
    'Industrial': [
        ('Factory', .95, 1.75), ('Tank', .72, 1.30),
        ('Container', .69, .70), ('Crate', .36, .53),
        ('Barrel', .25, .62), ('Tree', .61, 1.85),
        ('Rock', .40, .55), ('House', .90, 1.50)],
    'Holographic': [
        ('Station', .95, 1.72), ('Pod', .78, 1.45),
        ('Module', .64, 1.85),
        ('Crate', .35, .52), ('Container', .60, .71),
        ('Rock', .43, .57), ('AlienTree', .58, 1.80), ('AlienPlant', .40, 1.05)],
    'Arcade': [
        ('Cabinet', .48, .95), ('House', .90, 1.50),
        ('Tree', .60, 1.75), ('Rock', .39, .48),
        ('Crate', .35, .51), ('Barrel', .25, .61),
        ('Planter', .49, .72)],
}
for theme, entries in palettes.items():
    da = lib.load_asset(root + '/DA_' + theme)
    if not da:
        raise RuntimeError('Missing theme data asset: ' + theme)
    selected = []
    for suffix, radius, height in entries:
        name = 'SM_Dress_' + theme + '_' + suffix
        path = props + '/' + name
        if not lib.does_asset_exist(path):
            u.log_warning('SCENERY_ENTRY_NOT_IMPORTED ' + name)
            continue
        mesh = lib.load_asset(path)
        if not isinstance(mesh, u.StaticMesh):
            raise RuntimeError('Not a static mesh: ' + path)
        entry = u.AWArenaSceneryEntry()
        entry.set_editor_property('mesh', mesh)
        entry.set_editor_property('radius_cells', radius)
        entry.set_editor_property('max_height_cells', height)
        selected.append(entry)
    if len(selected) < 4:
        raise RuntimeError('Insufficient curated meshes for ' + theme + ': ' + str(len(selected)))
    da.set_editor_property('scenery_entries', selected)
    da.set_editor_property('scenery_density', .65)
    da.set_editor_property('max_scenery_count', 40)
    if not lib.save_loaded_asset(da):
        raise RuntimeError('Failed to save ' + theme)
    # Retain position/index CPU data only for the small terrain meshes, enabling
    # barycentric height sampling even in a cooked build. Collision stays disabled.
    ground = lib.load_asset(root + '/Scene/Terrain/SM_PolygonGround_' + theme)
    if not ground:
        raise RuntimeError('Missing polygon ground: ' + theme)
    ground.set_editor_property('allow_cpu_access', True)
    if not lib.save_loaded_asset(ground):
        raise RuntimeError('Failed to save terrain CPU access for ' + theme)
    u.log('SCENERY_CONFIG_READY ' + theme + ' entries=' + str(len(selected)))
u.log('ALL_SCENERY_CONFIG_READY')
