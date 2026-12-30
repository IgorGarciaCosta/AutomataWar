"""Create the data-driven evacuation challenge preset."""
import unreal

folder = "/Game/Data"
if not unreal.EditorAssetLibrary.does_directory_exist(folder):
    unreal.EditorAssetLibrary.make_directory(folder)
path = folder + "/DA_Evacuation"
asset = unreal.load_asset(path) if unreal.EditorAssetLibrary.does_asset_exist(path) else None
if not asset:
    factory = unreal.DataAssetFactory()
    factory.set_editor_property("data_asset_class", unreal.AWChallengeDefinition)
    asset = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
        "DA_Evacuation", folder, unreal.AWChallengeDefinition, factory
    )
if not asset:
    raise RuntimeError("Could not create evacuation definition")
asset.set_editor_property("player_ap_percent", 80)
if not unreal.EditorAssetLibrary.save_loaded_asset(asset):
    raise RuntimeError("Could not save evacuation definition")
unreal.log("EVACUATION_DEFINITION_AUTHORED")
