"""Import approved UI artwork and author the difficulty-selection Widget Blueprint."""
from pathlib import Path
import unreal

source = Path(__file__).parent / "DifficultyArt"
destination = "/Game/UI/Textures/Difficulty"
assets = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
assets.make_directory(destination)

for difficulty in ("Easy", "Normal", "Hard"):
    name = f"T_Difficulty{difficulty}"
    task = unreal.AssetImportTask()
    task.filename = str(source / f"{difficulty}.png")
    task.destination_path = destination
    task.destination_name = name
    task.automated = True
    task.replace_existing = True
    task.save = True
    tools.import_asset_tasks([task])
    texture = assets.load_asset(f"{destination}/{name}")
    if not texture:
        raise RuntimeError(f"Could not import {name}")
    texture.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_BC7)
    texture.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
    texture.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_UI)
    texture.set_editor_property("never_stream", True)
    texture.set_editor_property("srgb", True)
    texture.set_editor_property("max_texture_size", 1024)
    if not assets.save_loaded_asset(texture):
        raise RuntimeError(f"Could not save {name}")

asset = assets.load_asset("/Game/UI/Screens/WBP_AWDifficultyScreen")
if not asset or not unreal.AWWidgetBlueprintLibrary.author_difficulty_selection(asset):
    raise RuntimeError("Difficulty selector authoring failed")
if not assets.save_loaded_asset(asset):
    raise RuntimeError("Could not save difficulty selection Widget Blueprint")
unreal.log("DIFFICULTY_SELECTOR_AUTHORED")