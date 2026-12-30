"""Import only CC0 scenery meshes and a shared non-emissive-look vertex-color material."""
from pathlib import Path
import json, unreal
ROOT=Path(__file__).parent
DEST="/Game/Art/ArenaThemes/Scene/Props"
lib=unreal.EditorAssetLibrary
assets=unreal.AssetToolsHelpers.get_asset_tools()
mats=unreal.MaterialEditingLibrary
lib.make_directory(DEST)
matpath=DEST+"/M_DressVertexColor"
mat=lib.load_asset(matpath) if lib.does_asset_exist(matpath) else assets.create_asset("M_DressVertexColor",DEST,unreal.Material,unreal.MaterialFactoryNew())
mats.delete_all_material_expressions(mat)
# A very restrained flat-shaded material. No bloom-level emissive values or light sources.
mat.set_editor_property("shading_model",unreal.MaterialShadingModel.MSM_UNLIT)
mat.set_editor_property("blend_mode",unreal.BlendMode.BLEND_OPAQUE)
mat.set_editor_property("used_with_instanced_static_meshes",True)
vc=mats.create_material_expression(mat,unreal.MaterialExpressionVertexColor,-500,0)
gain=mats.create_material_expression(mat,unreal.MaterialExpressionScalarParameter,-500,200)
gain.set_editor_property("parameter_name","ArtIntensity")
gain.set_editor_property("default_value",.14)
mul=mats.create_material_expression(mat,unreal.MaterialExpressionMultiply,-150,0)
if not mats.connect_material_expressions(vc,"RGB",mul,"A"):
    if not mats.connect_material_expressions(vc,"",mul,"A"): raise RuntimeError("Vertex color link")
mats.connect_material_expressions(gain,"",mul,"B")
mats.connect_material_property(mul,"",unreal.MaterialProperty.MP_EMISSIVE_COLOR)
if not lib.save_loaded_asset(mat): raise RuntimeError("Failed save material")
rows=json.loads((ROOT/'SourceManifest.json').read_text(encoding='utf-8'))
for row in rows:
    name=row['asset']
    opt=unreal.FbxImportUI()
    opt.set_editor_property("import_mesh",True)
    opt.set_editor_property("import_as_skeletal",False)
    opt.set_editor_property("import_materials",False)
    opt.set_editor_property("import_textures",False)
    opt.set_editor_property("mesh_type_to_import",unreal.FBXImportType.FBXIT_STATIC_MESH)
    opt.static_mesh_import_data.set_editor_property("combine_meshes",True)
    opt.static_mesh_import_data.set_editor_property("auto_generate_collision",False)
    opt.static_mesh_import_data.set_editor_property("vertex_color_import_option",unreal.VertexColorImportOption.REPLACE)
    task=unreal.AssetImportTask()
    for k,v in dict(filename=str(ROOT/(name+".fbx")),destination_path=DEST,destination_name=name,automated=True,save=True,replace_existing=True,options=opt).items(): task.set_editor_property(k,v)
    assets.import_asset_tasks([task])
    sm=lib.load_asset(DEST+"/"+name)
    if not sm or not isinstance(sm,unreal.StaticMesh): raise RuntimeError("Missing "+name)
    sm.set_material(0,mat)
    if not lib.save_loaded_asset(sm): raise RuntimeError("Failed save "+name)
    box=sm.get_bounding_box()
    row['unreal_box']=str(box)
    unreal.log("DRESS_READY "+name+" "+str(box))
(ROOT/'VerifiedImportManifest.json').write_text(json.dumps(rows,indent=2),encoding='utf-8')
unreal.log("ALL_DRESS_MESHES_READY "+str(len(rows)))
