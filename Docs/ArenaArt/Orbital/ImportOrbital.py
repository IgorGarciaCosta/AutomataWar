"""Import the approved Orbital Utility meshes, retain gameplay/scene settings."""
from pathlib import Path
import unreal
ROOT=Path(__file__).parent
DEST="/Game/Art/ArenaThemes/Orbital"
BASE="/Game/Art/ArenaThemes"
lib=unreal.EditorAssetLibrary
assets=unreal.AssetToolsHelpers.get_asset_tools()
mats=unreal.MaterialEditingLibrary
lib.make_directory(DEST)
matpath=DEST+"/M_OrbitalCover"
mat=lib.load_asset(matpath) if lib.does_asset_exist(matpath) else assets.create_asset("M_OrbitalCover",DEST,unreal.Material,unreal.MaterialFactoryNew())
mats.delete_all_material_expressions(mat)
mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_OPAQUE)
vc=mats.create_material_expression(mat,unreal.MaterialExpressionVertexColor,-500,0)
gain=mats.create_material_expression(mat,unreal.MaterialExpressionScalarParameter,-500,200)
gain.set_editor_property("parameter_name","ArtIntensity")
gain.set_editor_property("default_value",.30)
mul=mats.create_material_expression(mat,unreal.MaterialExpressionMultiply,-150,0)
if not mats.connect_material_expressions(vc,"RGB",mul,"A"):
    if not mats.connect_material_expressions(vc,"",mul,"A"): raise RuntimeError("Vertex color link")
mats.connect_material_expressions(gain,"",mul,"B")
mats.connect_material_property(mul,"",unreal.MaterialProperty.MP_EMISSIVE_COLOR)
# Shader compilation is deferred until the actual game renders the material.
lib.save_loaded_asset(mat)
for theme in ["Industrial","Holographic","Arcade"]:
    imported=[]
    for label in ["Crate","Barricade"]:
        name="SM_Orbital_"+theme+"_"+label
        options=unreal.FbxImportUI()
        options.set_editor_property("import_mesh",True)
        options.set_editor_property("import_as_skeletal",False)
        options.set_editor_property("import_materials",False)
        options.set_editor_property("import_textures",False)
        options.set_editor_property("mesh_type_to_import",unreal.FBXImportType.FBXIT_STATIC_MESH)
        data=options.static_mesh_import_data
        data.set_editor_property("combine_meshes", True)
        data.set_editor_property("auto_generate_collision",False)
        data.set_editor_property("vertex_color_import_option",unreal.VertexColorImportOption.REPLACE)
        task=unreal.AssetImportTask()
        for k,v in dict(filename=str(ROOT/(name+".fbx")),destination_path=DEST,destination_name=name,automated=True,save=True,replace_existing=True,options=options).items():
            task.set_editor_property(k,v)
        assets.import_asset_tasks([task])
        sm=lib.load_asset(DEST+"/"+name)
        if not sm: raise RuntimeError("Missing "+name)
        sm.set_material(0,mat)
        if not lib.save_loaded_asset(sm): raise RuntimeError("Failed save "+name)
        imported.append(sm)
        unreal.log("ORBITAL_MESH_READY "+name+" "+str(sm.get_bounding_box()))
    da=lib.load_asset(BASE+"/DA_"+theme)
    da.set_editor_property("cover_mesh",imported[0])
    da.set_editor_property("cover_alternate_mesh",imported[1])
    da.set_editor_property("cover_material",mat)
    if not lib.save_loaded_asset(da): raise RuntimeError("Failed save "+theme)
    unreal.log("ORBITAL_THEME_READY "+theme)
unreal.log("ALL_ORBITAL_COVER_READY")