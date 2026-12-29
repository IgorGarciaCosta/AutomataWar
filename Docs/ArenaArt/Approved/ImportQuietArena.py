import unreal
from pathlib import Path
src=Path(__file__).parent
root='/Game/Art/ArenaThemes'
tools=unreal.AssetToolsHelpers.get_asset_tools();lib=unreal.EditorAssetLibrary;mats=unreal.MaterialEditingLibrary
folder=root+'/Quiet'
def new(name,sub,cls,factory):
    path=folder+'/'+sub+'/'+name
    return lib.load_asset(path) if lib.does_asset_exist(path) else tools.create_asset(name,folder+'/'+sub,cls,factory)
def texture(name,repeat=False,pixel=False):
    dest=folder+'/Textures'
    path=dest+'/'+name
    t=unreal.AssetImportTask()
    for k,v in dict(filename=str(src/(name+'.png')),destination_path=dest,destination_name=name,automated=True,save=True,replace_existing=True).items():
        t.set_editor_property(k,v)
    tools.import_asset_tasks([t]);a=lib.load_asset(path)
    if not a: raise RuntimeError('Import failed: '+path)
    a.set_editor_property('srgb',True)
    a.set_editor_property('address_x',unreal.TextureAddress.TA_WRAP if repeat else unreal.TextureAddress.TA_CLAMP)
    a.set_editor_property('address_y',unreal.TextureAddress.TA_WRAP if repeat else unreal.TextureAddress.TA_CLAMP)
    if pixel:a.set_editor_property('filter',unreal.TextureFilter.TF_NEAREST)
    lib.save_loaded_asset(a);return a
base=lib.load_asset(root+'/Materials/M_ArenaArtFloor')
decal=lib.load_asset(root+'/Materials/M_ArenaArtDecoration')
def instance(name,parent,tex,intensity):
    a=new(name,'Materials',unreal.MaterialInstanceConstant,unreal.MaterialInstanceConstantFactoryNew())
    mats.set_material_instance_parent(a,parent)
    mats.set_material_instance_texture_parameter_value(a,'ArtTexture',tex)
    mats.set_material_instance_scalar_parameter_value(a,'ArtIntensity',intensity)
    mats.update_material_instance(a);lib.save_loaded_asset(a);return a
themes={
'Industrial':dict(floor=(.049,.052,.055),surround=(.019,.022,.026),grid=(.28,.30,.33),border=(.84,.42,.11),accent=(.77,.48,.16),cover=(.085,.093,.10),fog=(.035,.038,.045),grid_intensity=.17,border_intensity=.50,grid_half_width=.55,floor_gain=.39,deck_gain=.23,decor_gain=.58,props=['Barrel','Workbench','Shelf','Forklift','Console']),
'Holographic':dict(floor=(.024,.041,.054),surround=(.012,.022,.029),grid=(.07,.33,.40),border=(.04,.59,.73),accent=(.17,.69,.82),cover=(.034,.078,.10),fog=(.01,.035,.065),grid_intensity=.15,border_intensity=.53,grid_half_width=.5,floor_gain=.34,deck_gain=.19,decor_gain=.50,props=['Generator','Console','Container','Barrel']),
'Arcade':dict(floor=(.037,.031,.053),surround=(.017,.016,.035),grid=(.25,.22,.42),border=(.66,.25,.43),accent=(.13,.71,.63),cover=(.073,.06,.12),fog=(.035,.02,.055),grid_intensity=.15,border_intensity=.51,grid_half_width=.5,floor_gain=.34,deck_gain=.19,decor_gain=.50,props=['RedCabinet','Pinball','BlueCabinet','Racer','Mini'])}
for theme, cfg in themes.items():
    tile=texture('T_Quiet_'+theme,repeat=True)
    floor=instance('MI_Quiet_'+theme+'_Floor',base,tile,cfg['floor_gain'])
    deck=instance('MI_Quiet_'+theme+'_Deck',base,tile,cfg['deck_gain'])
    props=[]
    for name in cfg['props']:
        tex=texture('T_'+theme+'_'+name,pixel=(theme=='Arcade' or (theme=='Industrial' and name!='Barrel')))
        props.append(instance('MI_Quiet_'+theme+'_'+name,decal,tex,cfg['decor_gain']))
    da=lib.load_asset(root+'/DA_'+theme)
    if not da:raise RuntimeError('Missing theme '+theme)
    st=unreal.AWArenaThemeStyle()
    for k,v in dict(floor_a=cfg['floor'],floor_b=cfg['floor'],surround=cfg['surround'],grid=cfg['grid'],border=cfg['border'],accent=cfg['accent'],cover=cfg['cover'],fog=cfg['fog'],grid_intensity=cfg['grid_intensity'],border_intensity=cfg['border_intensity'],grid_half_width=cfg['grid_half_width']).items():
        st.set_editor_property(k,unreal.LinearColor(*v,1.) if isinstance(v,tuple) else v)
    for k,v in dict(style=st,floor_material_a=floor,floor_material_b=floor,deck_material=deck,cover_material=None,cover_mesh=None,decoration_material=None,dressing_materials=props,preview_floor=tile,preview_cover=None).items():
        da.set_editor_property(k,v)
    lib.save_loaded_asset(da)
    unreal.log('QUIET_THEME_READY '+theme+' '+str(len(props)))
unreal.log('ALL_QUIET_ART_READY')

