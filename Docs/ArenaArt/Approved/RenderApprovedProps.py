import bpy, math
from pathlib import Path
from mathutils import Vector
root=Path(__file__).resolve().parents[3]
source=root/'Saved'/'ApprovedArenaAssets'
out=Path(__file__).parent
def tracking(obj, target):
    obj.rotation_euler=(Vector(target)-obj.location).to_track_quat('-Z','Y').to_euler()
def render(name, path, base=None, glow=None, tint=(1,1,1)):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    if path.suffix=='.gltf':
        bpy.ops.import_scene.gltf(filepath=str(path))
    else:
        bpy.ops.import_scene.fbx(filepath=str(path))
    objs=[o for o in bpy.context.scene.objects if o.type=='MESH']
    if not objs: raise RuntimeError('No mesh in '+str(path))
    if base:
        mat=bpy.data.materials.new('SpriteSurface')
        mat.use_nodes=True
        n=mat.node_tree.nodes
        p=n.get('Principled BSDF')
        tex=n.new('ShaderNodeTexImage'); tex.image=bpy.data.images.load(str(base))
        mix=n.new('ShaderNodeMixRGB');mix.blend_type='MULTIPLY';mix.inputs[0].default_value=1;mix.inputs[2].default_value=(*tint,1)
        mat.node_tree.links.new(tex.outputs['Color'],mix.inputs[1]);mat.node_tree.links.new(mix.outputs[0],p.inputs['Base Color'])
        p.inputs['Metallic'].default_value=.12;p.inputs['Roughness'].default_value=.68
        if glow and glow.exists():
            e=n.new('ShaderNodeTexImage');e.image=bpy.data.images.load(str(glow))
            mat.node_tree.links.new(e.outputs['Color'],p.inputs['Emission Color']);p.inputs['Emission Strength'].default_value=.35
        for o in objs:
            o.data.materials.clear();o.data.materials.append(mat)
    corners=[o.matrix_world@Vector(c) for o in objs for c in o.bound_box]
    lo=Vector(tuple(min(c[k] for c in corners)for k in range(3)))
    hi=Vector(tuple(max(c[k] for c in corners)for k in range(3)))
    center=(hi+lo)*.5; span=max(hi-lo)
    camdata=bpy.data.cameras.new('SpriteCamera');cam=bpy.data.objects.new('SpriteCamera',camdata);bpy.context.scene.collection.objects.link(cam)
    cam.location=center+Vector((3,-4,5))*span;tracking(cam,center);camdata.type='ORTHO';camdata.ortho_scale=span*1.52;camdata.clip_end=max(1000,span*20)
    scene=bpy.context.scene;scene.camera=cam
    for name2,pos,power,size,color in [('Key',(2,-3,5),420,3,(1,.91,.78)),('Fill',(-3,1,3),190,4,(.55,.77,1)),('Rim',(1,4,4),260,3,(.72,.9,1))]:
        l=bpy.data.lights.new(name2,'AREA');l.energy=power*span*span;l.shape='DISK';l.size=size*span;l.color=color
        o=bpy.data.objects.new(name2,l);scene.collection.objects.link(o);o.location=center+Vector(pos)*span;tracking(o,center)
    world=bpy.data.worlds.new('World');scene.world=world;world.use_nodes=True;world.node_tree.nodes.get('Background').inputs[0].default_value=(.23,.23,.23,1);world.node_tree.nodes.get('Background').inputs[1].default_value=.65
    scene.render.engine='CYCLES';scene.cycles.samples=16;scene.cycles.use_denoising=True;scene.render.film_transparent=True
    scene.render.resolution_x=256;scene.render.resolution_y=256;scene.render.resolution_percentage=100
    scene.render.image_settings.file_format='PNG';scene.render.image_settings.color_mode='RGBA';scene.render.filepath=str(out/(name+'.png'))
    scene.view_settings.view_transform='Standard'
    bpy.ops.render.render(write_still=True)
    print('SPRITE_READY',name)
render('T_Industrial_Barrel',source/'barrel'/'barrel_03.gltf')
h=source/'ScifiProps'
for suffix,folder,file,texture,emission in [
('Console','Control_Panel','Control_Panel','Control_Panel_Base_Color',None),
('Container','ScifiContainer','ScifiContainer','ScifiContainer_Base_Color',None),
('Generator','ScifiGenerator','ScifiGenerator','ScifiGenerator_Base_Color','ScifiGenerator_Emissive'),
('Barrel','ScifiBarrel','ScifiBarrel','ScifiBarrel_Base_Color',None)]:
    sub=h/folder
    render('T_Holographic_'+suffix,sub/(file+'.fbx'),sub/(texture+'.png'),sub/(emission+'.png') if emission else None,(.62,.88,1.0))

