"""Create the data-driven survival challenge preset."""
import unreal

folder = "/Game/Data"
path = folder + "/DA_Survival"
asset = unreal.load_asset(path) if unreal.EditorAssetLibrary.does_asset_exist(path) else None
if not asset:
    factory = unreal.DataAssetFactory()
    factory.set_editor_property("data_asset_class", unreal.AWChallengeDefinition)
    asset = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
        "DA_Survival", folder, unreal.AWChallengeDefinition, factory)
if not asset:
    raise RuntimeError("Could not create survival definition")
asset.set_editor_property("rule_type", unreal.AWMatchRuleType.SURVIVAL)
asset.set_editor_property("player_ap_percent", 100)
asset.set_editor_property("survival_rounds", 5)
if not unreal.EditorAssetLibrary.save_loaded_asset(asset):
    raise RuntimeError("Could not save survival definition")
unreal.log("SURVIVAL_DEFINITION_AUTHORED")
