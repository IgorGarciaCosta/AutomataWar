"""Author editable exterior scenery actors and shared theme colors in L_AutomataArena.
No gameplay actors, collision or procedural geometry are changed.
"""
import unreal as u
lib=u.EditorAssetLibrary
tools=u.AssetToolsHelpers.get_asset_tools()
matlib=u.MaterialEditingLibrary
level=u.get_editor_subsystem(u.LevelEditorSubsystem)
actors=u.get_editor_subsystem(u.EditorActorSubsystem)
if not level.load_level('/Game/Maps/L_AutomataArena'):
    raise RuntimeError('Cannot open arena level')
all_actors=actors.get_all_level_actors()
renderer=next(a for a in all_actors if 'BP_AWArenaRenderer' in a.get_class().get_name())
origin=renderer.get_actor_location()
W=1600.
base=lib.load_asset('/Game/Art/Materials/M_ArenaThemeDeck')
path='/Game/Art/ArenaThemes/Scene/Materials'
lib.make_directory(path)
mesh={k:lib.load_asset('/Engine/BasicShapes/'+k) for k in ('Cube','Cylinder','Cone')}
palettes={
 'Industrial':{'Ground':(.045,.057,.063),'Dark':(.035,.046,.052),'Steel':(.13,.17,.18),'Accent':(.65,.25,.045),'Rubber':(.016,.021,.023),'Light':(.60,.43,.15)},
 'Holographic':{'Ground':(.009,.027,.045),'Dark':(.009,.029,.054),'Steel':(.035,.12,.17),'Accent':(.02,.37,.50),'Rubber':(.008,.017,.027),'Light':(.025,.58,.72)},
 'Arcade':{'Ground':(.043,.017,.069),'Dark':(.045,.022,.075),'Steel':(.15,.07,.24),'Accent':(.50,.065,.27),'Rubber':(.018,.01,.032),'Light':(.025,.48,.43)}
}
existing={str(a.get_actor_label()):a for a in all_actors if 'AWThemeScene' in [str(t) for t in a.tags]}
def v(x,y,z): return u.Vector(x,y,z)
def material(theme,key):
    name='MI_Scene_'+theme+'_'+key
    obj=lib.load_asset(path+'/'+name) if lib.does_asset_exist(path+'/'+name) else tools.create_asset(name,path,u.MaterialInstanceConstant,u.MaterialInstanceConstantFactoryNew())
    matlib.set_material_instance_parent(obj,base)
    rgb=tuple(c*(.42 if key=='Light' else .32) for c in palettes[theme][key])
    matlib.set_material_instance_vector_parameter_value(obj,'BaseColor',u.LinearColor(*rgb,1.))
    glow=.12 if key=='Light' else (.035 if key=='Accent' else 0.)
    matlib.set_material_instance_vector_parameter_value(obj,'EmissiveColor',u.LinearColor(*(c*glow for c in rgb),1.))
    matlib.set_material_instance_scalar_parameter_value(obj,'Roughness',.72 if key=='Steel' else .92)
    matlib.set_material_instance_scalar_parameter_value(obj,'Metallic',.18 if key=='Steel' else 0.)
    matlib.update_material_instance(obj)
    lib.save_loaded_asset(obj)
    return obj
def put(theme,group,part,anchor,offset,size,key,shape='Cube',rotation=(0,0,0),orbital=None):
    name='Scene_'+theme+'_'+group+'_'+part
    ax,ay=anchor; x,y,z=offset
    rot=u.Rotator(*rotation)
    pos=origin+v(ax+x,ay+y,z)
    a=existing.get(name) or actors.spawn_actor_from_class(u.StaticMeshActor,pos,rot)
    a.set_actor_label(name)
    a.set_folder_path('Arena Environments/'+theme+'/'+group)
    a.set_editor_property('tags',[u.Name('AWThemeScene'),u.Name('AWScene_'+theme),u.Name('AWAnchorX='+str(ax)),u.Name('AWAnchorY='+str(ay))])
    comp=a.static_mesh_component
    comp.set_mobility(u.ComponentMobility.MOVABLE)
    if orbital:
        sm=lib.load_asset('/Game/Art/ArenaThemes/Orbital/SM_Orbital_'+theme+'_'+orbital)
        comp.set_static_mesh(sm)
        bounds=sm.get_bounding_box()
        # Scale to artist-specified maximum footprint and height.
        ext=bounds.max-bounds.min
        scale=min(size[0]/max(ext.x,1),size[1]/max(ext.y,1),size[2]/max(ext.z,1))
        a.set_actor_scale3d(v(scale,scale,scale))
        a.set_actor_location(origin+v(ax+x,ay+y,z-bounds.min.z*scale),False,False)
        comp.set_material(0,sm.get_material(0))
    else:
        comp.set_static_mesh(mesh[shape])
        a.set_actor_scale3d(v(size[0]/100.,size[1]/100.,size[2]/100.))
        a.set_actor_location(pos,False,False)
        comp.set_material(0,mats[theme][key])
    a.set_actor_rotation(rot,False)
    comp.set_collision_enabled(u.CollisionEnabled.NO_COLLISION)
    a.set_actor_enable_collision(False)
    a.set_actor_hidden_in_game(theme!='Industrial')
    return a
mats={t:{k:material(t,k) for k in ('Dark','Steel','Accent','Rubber','Light')} for t in palettes}
# Low, attached setpieces leave the center clear and never cross the playable edge.
I='Industrial'; H='Holographic'; A='Arcade'
def p(t,g,part,anchor,offset,size,key,shape='Cube',rotation=(0,0,0),orbital=None):
    return put(t,g,part,anchor,offset,size,key,shape,rotation,orbital)
def pad(t,g,a,dx=120,dy=160):
    p(t,g,'Pad',a,(0,0,1),(dx,dy,6),'Rubber')
    p(t,g,'PadTrim',a,(-dx/2+5,0,5),(4,dy-12,3),'Accent')
# Industrial workshop: low service bench, barrels, pipe manifold and the approved cargo crates.
a=(W+165,350)
pad(I,'MaintenanceBay',a,120,245)
for y in (-78,78):
    p(I,'MaintenanceBay','Leg'+str(y),a,(0,y,23),(75,14,45),'Dark')
p(I,'MaintenanceBay','Workbench',a,(0,0,50),(90,180,12),'Steel')
p(I,'MaintenanceBay','ToolChest',a,(13,-45,66),(48,65,20),'Accent')
p(I,'MaintenanceBay','ToolChestLatch',a,(-12,-45,66),(4,28,4),'Light')
p(I,'MaintenanceBay','BackPanel',a,(40,0,67),(10,165,40),'Dark')
for y in (-50,0,50):
    p(I,'MaintenanceBay','ToolStrip'+str(y),a,(32,y,76),(5,30,5),'Light')
a=(W+160,1190)
pad(I,'FuelStation',a,115,230)
for j,y in enumerate((-74,0,74)):
    p(I,'FuelStation','Drum'+str(j),a,(0,y,37),(52,52,67),'Steel','Cylinder')
    for k,z in enumerate((12,55)):
        p(I,'FuelStation',f'Drum{j}Band{k}',a,(0,y,z),(55,55,6),'Accent','Cylinder')
    p(I,'FuelStation','Cap'+str(j),a,(0,y,73),(23,23,5),'Rubber','Cylinder')
a=(1170,-165)
pad(I,'CargoStack',a,190,110)
p(I,'CargoStack','CrateA',a,(-46,0,5),(75,75,65),'Dark',orbital='Crate')
p(I,'CargoStack','CrateB',a,(42,8,5),(75,75,65),'Dark',orbital='Crate')
a=(430,W+160)
pad(I,'PipeManifold',a,185,100)
for j,x in enumerate((-65,0,65)):
    p(I,'PipeManifold','Valve'+str(j),a,(x,0,24),(40,40,45),'Steel','Cylinder')
    p(I,'PipeManifold','ValveTop'+str(j),a,(x,0,49),(30,30,5),'Accent','Cylinder')
p(I,'PipeManifold','Header',a,(0,0,19),(170,26,25),'Dark')
# Holographic research lab: glass-like cyan projectors and upright terminal panels.
a=(W+165,350)
pad(H,'ProjectorArray',a,115,235)
for j,y in enumerate((-75,0,75)):
    p(H,'ProjectorArray','Pedestal'+str(j),a,(0,y,14),(60,60,24),'Dark','Cylinder')
    p(H,'ProjectorArray','Ring'+str(j),a,(0,y,28),(54,54,6),'Accent','Cylinder')
    p(H,'ProjectorArray','Core'+str(j),a,(0,y,45),(31,31,29),'Steel','Cylinder')
    p(H,'ProjectorArray','Lens'+str(j),a,(0,y,62),(45,45,7),'Light','Cylinder')
a=(W+165,1200)
pad(H,'ServerRoom',a,120,225)
for j,y in enumerate((-68,0,68)):
    p(H,'ServerRoom','Rack'+str(j),a,(10,y,47),(64,52,88),'Dark')
    p(H,'ServerRoom','Face'+str(j),a,(-24,y,48),(6,45,72),'Steel')
    for k,z in enumerate((22,36,50,64)):
        p(H,'ServerRoom',f'LED{j}_{k}',a,(-28,y,z),(3,32,4),'Light')
a=(1120,-155)
pad(H,'DataConsole',a,175,95)
p(H,'DataConsole','Desk',a,(0,0,28),(145,65,50),'Dark')
p(H,'DataConsole','Controls',a,(0,0,55),(135,61,7),'Steel')
for x in (-40,40):
    p(H,'DataConsole','Display'+str(x),a,(x,10,73),(60,5,40),'Light')
a=(420,W+155)
pad(H,'EnergyCell',a,120,105)
p(H,'EnergyCell','Base',a,(0,0,12),(82,82,20),'Dark','Cylinder')
p(H,'EnergyCell','Core',a,(0,0,43),(52,52,55),'Steel','Cylinder')
for z in (24,50,70):
    p(H,'EnergyCell','Ring'+str(z),a,(0,0,z),(60,60,5),'Light','Cylinder')
# Arcade gallery: cabinets, a pinball table, and a small illuminated prize console.
a=(W+165,375)
pad(A,'ArcadeGallery',a,120,255)
for j,y in enumerate((-79,0,79)):
    color='Accent' if j!=1 else 'Steel'
    p(A,'ArcadeGallery','Cabinet'+str(j),a,(11,y,47),(72,62,88),'Dark')
    p(A,'ArcadeGallery','SideTrim'+str(j),a,(11,y,47),(73,64,86),color)
    p(A,'ArcadeGallery','ScreenFrame'+str(j),a,(-28,y,59),(9,56,47),'Rubber')
    p(A,'ArcadeGallery','Screen'+str(j),a,(-34,y,60),(5,44,31),'Light')
    p(A,'ArcadeGallery','Marquee'+str(j),a,(-26,y,83),(12,55,10),'Accent')
    p(A,'ArcadeGallery','ControlDeck'+str(j),a,(-38,y,38),(25,56,8),'Steel')
    p(A,'ArcadeGallery','Joystick'+str(j),a,(-42,y-12,47),(8,8,12),'Light','Cylinder')
a=(W+165,1190)
pad(A,'PinballCorner',a,120,220)
for j,y in enumerate((-45,45)):
    p(A,'PinballCorner','Cabinet'+str(j),a,(0,y,27),(80,68,30),'Dark')
    p(A,'PinballCorner','Playfield'+str(j),a,(0,y,47),(78,62,8),'Accent')
    p(A,'PinballCorner','Backglass'+str(j),a,(34,y,60),(10,60,32),'Light')
    for x in (-27,27):
        p(A,'PinballCorner',f'Leg{j}_{x}',a,(x,y,10),(7,45,16),'Steel')
a=(1100,-155)
pad(A,'PrizeConsole',a,180,98)
p(A,'PrizeConsole','Body',a,(0,0,32),(140,70,60),'Dark')
p(A,'PrizeConsole','Face',a,(0,34,34),(130,5,47),'Accent')
p(A,'PrizeConsole','Top',a,(0,0,65),(140,74,7),'Light')
a=(420,W+155)
pad(A,'NeonPlinth',a,140,105)
p(A,'NeonPlinth','Plinth',a,(0,0,18),(105,75,32),'Steel')
p(A,'NeonPlinth','Top',a,(0,0,36),(110,80,5),'Accent')
p(A,'NeonPlinth','Sign',a,(0,0,52),(75,48,19),'Dark')
p(A,'NeonPlinth','Logo',a,(0,0,66),(55,30,7),'Light')
# Continuous architectural shell: the rear and side walls, walkways and
# foreground threshold are authored separately from the board. Span metadata
# stretches only structural pieces, not the props or their geometry.
def shell(t,part,a,offset,size,key,span=None,shape='Cube'):
    obj=p(t,'RoomShell',part,a,offset,size,key,shape)
    if span: obj.set_editor_property('tags',list(obj.tags)+[u.Name('AWSceneSpan'+span)])
    return obj
for t in palettes:
    # Broad floor landing connects all decorative clusters to the same room.
    for y,name in ((-205,'Left'),(W+205,'Right')):
        shell(t,name+'Aisle',(800,y),(0,0,-1),(1800,82,5),'Dark','X')
        shell(t,name+'Wall',(800,y+(29 if y>0 else -29)),(0,0,23),(1800,21,44),'Steel','X')
        shell(t,name+'Rail',(800,y+(29 if y>0 else -29)),(0,0,48),(1800,25,5),'Accent','X')
        shell(t,name+'FloorLine',(800,y),(0,0,3),(1800,3,3),'Accent','X')
    shell(t,'RearPlatform',(W+201,800),(0,0,-1),(91,1800,5),'Dark','Y')
    shell(t,'RearWall',(W+235,800),(0,0,38),(20,1800,74),'Steel','Y')
    shell(t,'RearCap',(W+235,800),(0,0,78),(24,1800,5),'Accent','Y')
    shell(t,'RearLowerTrim',(W+224,800),(0,0,15),(4,1800,6),'Dark','Y')
    shell(t,'EntryPlatform',(-200,800),(0,0,-1),(86,1800,5),'Dark','Y')
    shell(t,'EntryThreshold',(-224,800),(0,0,5),(14,1800,6),'Steel','Y')
    shell(t,'EntryLine',(-214,800),(0,0,9),(3,1800,3),'Accent','Y')
    # Distinct wall surface treatment: service bands, blue monitor bar, or arcade marquee.
    if t==I:
        for j,y in enumerate((200,600,1000,1400)):
            shell(t,'RearSupport'+str(j),(W+232,y),(0,0,40),(25,30,80),'Dark')
            shell(t,'RearWarning'+str(j),(W+220,y),(0,0,55),(4,20,12),'Accent')
    elif t==H:
        shell(t,'DataRibbon',(W+220,800),(0,0,52),(4,1750,12),'Dark','Y')
        shell(t,'DataRibbonLight',(W+216,800),(0,0,52),(3,1750,4),'Light','Y')
        for j,y in enumerate((300,800,1300)):
            shell(t,'DataNode'+str(j),(W+218,y),(0,0,52),(5,32,25),'Light')
    else:
        shell(t,'Marquee',(W+218,800),(0,0,55),(6,1750,24),'Dark','Y')
        shell(t,'MarqueeTop',(W+214,800),(0,0,68),(3,1750,4),'Accent','Y')
        shell(t,'MarqueeBottom',(W+214,800),(0,0,42),(3,1750,4),'Light','Y')
        for j,y in enumerate((250,650,1050,1450)):
            shell(t,'Sign'+str(j),(W+211,y),(0,0,54),(5,55,13),'Accent' if j%2==0 else 'Light')

# Theme-specific ground owned by the existing Data Assets.
for theme, colors in palettes.items():
    da=lib.load_asset('/Game/Art/ArenaThemes/DA_'+theme)
    style=da.get_editor_property('style')
    style.set_editor_property('surround',u.LinearColor(*(c*.16 for c in colors['Ground']),1.))
    da.set_editor_property('style',style)
    lib.save_loaded_asset(da)
if not level.save_current_level(): raise RuntimeError('Could not save arena level')
u.log('THEME_SCENES_READY '+str(len([a for a in actors.get_all_level_actors() if 'AWThemeScene' in [str(t) for t in a.tags]])))
