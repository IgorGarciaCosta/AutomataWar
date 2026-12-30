"""Import faceted terrain and place three editable mesh actors in the level."""
import unreal as u
from pathlib import Path
src=Path(__file__).parent
dest='/Game/Art/ArenaThemes/Scene/Terrain'
lib=u.EditorAssetLibrary;tools=u.AssetToolsHelpers.get_asset_tools();mats=u.MaterialEditingLibrary
lib.make_directory(dest)
name='M_PolygonGround'
mat=lib.load_asset(dest+'/'+name) if lib.does_asset_exist(dest+'/'+name) else tools.create_asset(name,dest,u.Material,u.MaterialFactoryNew())
mats.delete_all_material_expressions(mat)
mat.set_editor_property('shading_model',u.MaterialShadingModel.MSM_UNLIT)
mat.set_editor_property('blend_mode',u.BlendMode.BLEND_OPAQUE)
vc=mats.create_material_expression(mat,u.MaterialExpressionVertexColor,-500,0)
gain=mats.create_material_expression(mat,u.MaterialExpressionScalarParameter,-500,200)
gain.set_editor_property('parameter_name','TerrainIntensity');gain.set_editor_property('default_value',.19)
mul=mats.create_material_expression(mat,u.MaterialExpressionMultiply,-150,0)
if not mats.connect_material_expressions(vc,'RGB',mul,'A'):
    if not mats.connect_material_expressions(vc,'',mul,'A'):raise RuntimeError('Vertex color link failed')
mats.connect_material_expressions(gain,'',mul,'B')
mats.connect_material_property(mul,'',u.MaterialProperty.MP_EMISSIVE_COLOR)
lib.save_loaded_asset(mat)
level=u.get_editor_subsystem(u.LevelEditorSubsystem);actors=u.get_editor_subsystem(u.EditorActorSubsystem)
if not level.load_level('/Game/Maps/L_AutomataArena'):raise RuntimeError('Cannot load arena')
existing={a.get_actor_label():a for a in actors.get_all_level_actors()}
renderer=next(a for a in actors.get_all_level_actors() if 'BP_AWArenaRenderer' in a.get_class().get_name())
origin=renderer.get_actor_location()
for theme in ('Industrial','Holographic','Arcade'):
    name='SM_PolygonGround_'+theme
    options=u.FbxImportUI()
    for k,v in dict(import_mesh=True,import_as_skeletal=False,import_materials=False,import_textures=False,mesh_type_to_import=u.FBXImportType.FBXIT_STATIC_MESH).items():options.set_editor_property(k,v)
    opts=options.static_mesh_import_data
    opts.set_editor_property('combine_meshes',True)
    opts.set_editor_property('auto_generate_collision',False)
    opts.set_editor_property('vertex_color_import_option',u.VertexColorImportOption.REPLACE)
    task=u.AssetImportTask()
    for k,v in dict(filename=str(src/(name+'.fbx')),destination_path=dest,destination_name=name,automated=True,save=True,replace_existing=True,options=options).items():task.set_editor_property(k,v)
    tools.import_asset_tasks([task])
    sm=lib.load_asset(dest+'/'+name)
    if not sm:raise RuntimeError('Import failed '+name)
    sm.set_editor_property("allow_cpu_access",True)
    sm.set_material(0,mat)
    if not lib.save_loaded_asset(sm):raise RuntimeError('Save failed '+name)
    b=sm.get_bounding_box()
    # Normalize the authored geometry to 64 m wide, leaving its relief proportional.
    span=b.max.x-b.min.x
    correction=6400./span
    label='PolygonGround_'+theme
    a=existing.get(label) or actors.spawn_actor_from_class(u.StaticMeshActor,origin+u.Vector(800,800,0),u.Rotator())
    a.set_actor_label(label)
    a.set_folder_path('Arena Environments/'+theme+'/Terrain')
    a.set_editor_property('tags',[u.Name('AWPolygonGround'),u.Name('AWScene_'+theme)])
    c=a.static_mesh_component;c.set_mobility(u.ComponentMobility.MOVABLE);c.set_static_mesh(sm);c.set_material(0,mat)
    a.set_actor_scale3d(u.Vector(correction,correction,correction))
    a.set_actor_location(origin+u.Vector(800,800,0),False,False)
    a.set_actor_rotation(u.Rotator(),False)
    c.set_collision_enabled(u.CollisionEnabled.NO_COLLISION)
    a.set_actor_enable_collision(False)
    a.set_actor_hidden_in_game(theme!='Industrial')
    u.log('POLYGON_GROUND_READY '+theme+' '+str(b)+' scale '+str(correction))
if not level.save_current_level():raise RuntimeError('Save level failed')
u.log('ALL_POLYGON_GROUNDS_READY')
