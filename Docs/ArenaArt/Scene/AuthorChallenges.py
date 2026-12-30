"""Author the challenge selection screen and attach it to the modular HUD."""
import unreal

path = "/Game/UI/Screens/WBP_AWChallengeSelectionScreen"
asset = unreal.load_asset(path) if unreal.EditorAssetLibrary.does_asset_exist(path) else None
if not asset:
    factory = unreal.WidgetBlueprintFactory()
    factory.set_editor_property("parent_class", unreal.AWChallengeSelectionScreen)
    asset = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
        "WBP_AWChallengeSelectionScreen", "/Game/UI/Screens", unreal.WidgetBlueprint, factory
    )
main = unreal.load_asset("/Game/UI/Screens/WBP_AWMainMenuScreen")
hud = unreal.load_asset("/Game/UI/WBP_AWHUD")
if not asset or not unreal.AWWidgetBlueprintLibrary.author_challenges(main, asset, hud):
    raise RuntimeError("Could not author challenge screen")
for widget in (asset, main, hud):
    if not unreal.EditorAssetLibrary.save_loaded_asset(widget):
        raise RuntimeError("Could not save " + widget.get_name())
unreal.log("CHALLENGES_AUTHORED")
