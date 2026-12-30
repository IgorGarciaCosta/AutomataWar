"""Author the layout of the arena-selection Widget Blueprint in the editor."""
import unreal

asset = unreal.load_asset('/Game/UI/Screens/WBP_AWArenaSelectionScreen')
if not asset or not unreal.AWWidgetBlueprintLibrary.author_arena_selection(asset):
    raise RuntimeError('Arena selector authoring failed')
if not unreal.EditorAssetLibrary.save_loaded_asset(asset):
    raise RuntimeError('Could not save arena selection Widget Blueprint')
unreal.log('ARENA_SELECTOR_AUTHORED')
