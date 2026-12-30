"""Prepare curated static scenery from the original CC0 GLBs, baked to subtle theme palettes."""
from pathlib import Path
import bpy, json, shutil, os, tempfile
from mathutils import Vector
from hashlib import sha256

ROOT=Path(__file__).parent
STAGE = Path(os.environ.get('AW_DRESS_SOURCE', str(Path(tempfile.gettempdir()) / 'AW_DressSource')))
SOURCE=ROOT/'Sources'
SOURCE.mkdir(exist_ok=True)
PACKS={
 'city-kit-industrial':'https://kenney.nl/assets/city-kit-industrial',
 'factory-kit':'https://kenney.nl/assets/factory-kit',
 'nature-kit':'https://kenney.nl/assets/nature-kit',
 'survival-kit':'https://kenney.nl/assets/survival-kit',
 'city-kit-suburban':'https://kenney.nl/assets/city-kit-suburban',
 'mini-arcade':'https://kenney.nl/assets/mini-arcade',
 'space-station-kit':'https://kenney.nl/assets/space-station-kit',
}
POLY={
 'Station':'T7Ge6maWq4','Pod':'npP0RG1MR3','Module':'hedSWVZx9E','Crate':'bPeXlVjwCH',
 'AlienTree':'poFJzEWCk8','AlienPlant':'0X3fUj0uUF','Rock':'54jZKTAt5p'
}
ENTRIES={
 'Industrial':[
 ('Factory','city-kit-industrial','building-a'),('Tank','city-kit-industrial','detail-tank-large'),('Container','city-kit-industrial','shipping-container-a'),
 ('Crate','factory-kit','box-large'),('Barrel','survival-kit','barrel'),('Tree','nature-kit','tree_oak'),('Rock','survival-kit','rock-a'),
 ('House','city-kit-suburban','building-type-b')],
 'Holographic':[
 ('Station','poly','Station'),('Pod','poly','Pod'),('Module','poly','Module'),('Crate','poly','Crate'),
 ('AlienTree','poly','AlienTree'),('AlienPlant','poly','AlienPlant'),('Rock','poly','Rock'),('Container','space-station-kit','container-wide')],
 'Arcade':[
 ('Cabinet','mini-arcade','arcade-machine'),('House','city-kit-suburban','building-type-a'),('Tree','nature-kit','tree_blocks'),
 ('Rock','nature-kit','rock_largeB'),('Crate','survival-kit','box-large'),('Barrel','survival-kit','barrel-open'),
 ('Planter','city-kit-suburban','planter')]
}
# Midtones only: keep the original texture accents but blend with theme colors.
PALETTE={
 'Industrial':{'base':(.32,.28,.22),'light':(.51,.46,.36),'dark':(.095,.10,.11),'accent':(.55,.28,.10),'green':(.23,.31,.18),'blue':(.17,.29,.32)},
 'Holographic':{'base':(.16,.26,.34),'light':(.36,.51,.55),'dark':(.04,.08,.12),'accent':(.19,.39,.43),'green':(.11,.35,.33),'blue':(.14,.37,.46)},
 'Arcade':{'base':(.36,.25,.42),'light':(.56,.47,.53),'dark':(.12,.09,.19),'accent':(.53,.20,.36),'green':(.18,.43,.35),'blue':(.21,.37,.58)},
}
image_cache={}
def sample_material(mat, uv, poly):
    if mat and mat.use_nodes:
        nodes=mat.node_tree.nodes
        bsdf=next((n for n in nodes if n.type=='BSDF_PRINCIPLED'),None)
        if bsdf:
            inp=bsdf.inputs.get('Base Color')
            if inp and inp.is_linked:
                n=inp.links[0].from_node
                if n.type=='TEX_IMAGE' and n.image and uv:
                    im=n.image
                    if im.name not in image_cache:
                        image_cache[im.name]=(im.size[:],list(im.pixels[:]))
                    (w,h),pixels=image_cache[im.name]
                    if w and h:
                        u=sum(uv.data[i].uv.x for i in poly.loop_indices)/len(poly.loop_indices)
                        v=sum(uv.data[i].uv.y for i in poly.loop_indices)/len(poly.loop_indices)
                        x=min(w-1,max(0,int((u%1)*w))); y=min(h-1,max(0,int((v%1)*h)))
                        return tuple(pixels[4*(y*w+x)+k] for k in range(3))
            if inp and not inp.is_linked:
                return tuple(inp.default_value[:3])
    if mat:
        return tuple(mat.diffuse_color[:3])
    return (.35,.35,.35)
def toned(rgb, theme, kind, normal):
    r,g,b=rgb
    l=.2126*r+.7152*g+.0722*b
    spread=max(rgb)-min(rgb)
    p=PALETTE[theme]
    if spread<.065:
        key='light' if l>.52 else 'dark' if l<.13 else 'base'
    elif g>r*1.08 and g>b*1.03: key='green'
    elif b>r*1.15: key='blue'
    elif r>g*1.18: key='accent'
    else: key='base'
    if theme=='Holographic' and kind.startswith('Alien'):
        key='blue' if l>.25 else 'dark'
    t=p[key]
    shade=.76+.24*max(0.0,normal.dot(Vector((-.35,-.25,.90)).normalized()))
    keep=.28 if theme!='Holographic' else .14
    return tuple(max(.018,min(.65, (t[i]*(1-keep)+rgb[i]*keep)*shade)) for i in range(3))
manifest=[]
for theme,items in ENTRIES.items():
    for label,pack,filename in items:
        name='SM_Dress_'+theme+'_'+label
        ext='.glb'
        stored=SOURCE/pack/(filename+'.glb')
        src=stored if stored.exists() else ((STAGE/('poly-'+filename+'.glb')) if pack=='poly' else next((STAGE/pack).rglob(filename+'.glb')))
        stored.parent.mkdir(exist_ok=True)
        if not stored.exists():
            previous=SOURCE/(pack+'_'+filename+'.glb')
            shutil.move(str(previous),str(stored)) if previous.exists() else shutil.copy2(src,stored)
        if pack!='poly':
            tex=src.parent/'Textures'/'colormap.png'
            if tex.exists():
                target=stored.parent/'Textures'/'colormap.png'
                target.parent.mkdir(exist_ok=True)
                if not target.exists(): shutil.copy2(tex,target)
        if pack=='poly':
            url='https://poly.pizza/m/'+POLY[filename]
            credit='Quaternius'
        else:
            url=PACKS[pack]
            credit='Kenney'
            lic=ROOT/('LICENSE_'+pack+'.txt')
            if not lic.exists(): shutil.copy2(STAGE/pack/'License.txt',lic)
        bpy.ops.wm.read_factory_settings(use_empty=True)
        image_cache.clear()
        bpy.ops.import_scene.gltf(filepath=str(stored))
        objects=[o for o in bpy.context.scene.objects if o.type=='MESH']
        if not objects: raise ValueError(name+' has no mesh')
        bpy.ops.object.select_all(action='DESELECT')
        for o in objects: o.select_set(True)
        bpy.context.view_layer.objects.active=objects[0]
        if len(objects)>1: bpy.ops.object.join()
        obj=bpy.context.view_layer.objects.active
        # Bake transforms before modifying vertex coordinates; ground origin at base center.
        bpy.ops.object.transform_apply(location=True,rotation=True,scale=True)
        mesh=obj.data
        vs=[v.co.copy() for v in mesh.vertices]
        mins=Vector(tuple(min(v[i] for v in vs) for i in range(3)))
        maxs=Vector(tuple(max(v[i] for v in vs) for i in range(3)))
        size=maxs-mins
        factor=1/max(size)
        pivot=Vector(((mins.x+maxs.x)/2,(mins.y+maxs.y)/2,mins.z))
        for v in mesh.vertices: v.co=(v.co-pivot)*factor
        mesh.update()
        # Bake source regions and texture to CORNER color; preserve their original facets.
        existing=mesh.color_attributes.active_color
        origcolors=None
        if existing and existing.domain=='CORNER':
            origcolors=[tuple(c.color[:3]) for c in existing.data]
        colors=mesh.color_attributes.new(name='DressColor',type='FLOAT_COLOR',domain='CORNER')
        uv=mesh.uv_layers.active
        for p in mesh.polygons:
            mat=mesh.materials[p.material_index] if len(mesh.materials)>p.material_index else None
            rgb=sample_material(mat,uv,p)
            for i in p.loop_indices:
                old=origcolors[i] if origcolors else rgb
                colors.data[i].color=(*toned(old,theme,label,p.normal.normalized()),1)
        mesh.color_attributes.active_color=colors
        # Remove existing color attributes to ensure the FBX contains exactly one usable vertex-color layer.
        for c in list(mesh.color_attributes):
            if c.name!='DressColor': mesh.color_attributes.remove(c)
        mesh.materials.clear()
        m=bpy.data.materials.new('DressVertexColor')
        mesh.materials.append(m)
        for p in mesh.polygons: p.material_index=0
        obj.name=name
        bpy.context.view_layer.update()
        bpy.ops.export_scene.fbx(filepath=str(ROOT/(name+'.fbx')),use_selection=True,axis_forward='-Y',axis_up='Z',apply_unit_scale=True,add_leaf_bones=False,colors_type='LINEAR')
        bounds=[round(float(v*factor*100),2) for v in size]
        manifest.append(dict(asset=name,source_file=str(stored.relative_to(ROOT)),license='CC0-1.0',author=credit,source_url=url,sha256=sha256(stored.read_bytes()).hexdigest(),nominal_bounds_cm=bounds,pivot='base center',triangles=sum(max(1,len(p.vertices)-2) for p in mesh.polygons)))
        print('EXPORTED',name,bounds, len(mesh.polygons),flush=True)
(ROOT/'SourceManifest.json').write_text(json.dumps(manifest,indent=2),encoding='utf-8')
(ROOT/'LICENSE_Quaternius.txt').write_text('Quaternius creator-owned models, Public Domain (CC0 1.0). https://creativecommons.org/publicdomain/zero/1.0/\nSource pages for each model and its creator are listed in SourceManifest.json. Ultimate Space Kit https://quaternius.com/packs/ultimatespacekit.html and https://poly.pizza/bundle/Ultimate-Space-Kit-YWh743lqGX; Ultimate Modular Sci-Fi https://quaternius.com/packs/ultimatemodularscifi.html. Source geometries are unmodified except pivot/scale and palette; credit is optional.\n',encoding='utf-8')
print("ALL_DRESS_EXPORTS_READY",len(manifest),flush=True)
