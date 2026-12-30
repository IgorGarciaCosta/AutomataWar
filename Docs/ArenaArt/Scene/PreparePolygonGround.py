"""Create original hand-directed low-poly terrain meshes with flat triangle shading.
Units are meters; the central 21 m square stays level below the platform.
"""
from pathlib import Path
import bpy, random, math
from mathutils import Vector
ROOT=Path(__file__).parent
# Restrained, related tones rather than a randomly colored triangle mosaic.
# Two neighboring hues blend across broad geographical regions.
themes={
 'Industrial':[(.155,.17,.18),(.19,.185,.16)],
 'Holographic':[(.065,.14,.205),(.075,.175,.225)],
 'Arcade':[(.145,.095,.205),(.185,.12,.225)]
}
coords=[-32,-25,-19,-15.5,-13.2,-11.4,-10.5,-7,-3.5,0,3.5,7,10.5,11.4,13.2,15.5,19,25,32]
for theme,palette in themes.items():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    rng=random.Random(20261229)
    verts=[]
    for raw_y in coords:
        for raw_x in coords:
            outer=max(abs(raw_x),abs(raw_y))-10.5
            if outer<=0:
                x,y,z=raw_x,raw_y,-.035
            else:
                x=raw_x+rng.uniform(-.6,.6)
                y=raw_y+rng.uniform(-.6,.6)
                fade=min(1.,outer/5); fade=fade*fade*(3-2*fade)
                ridge=(.53+.25*math.sin(x*.24+y*.13)+.20*math.cos(y*.31-x*.12)+.10*math.sin((x-y)*.38))
                z=-.035-fade*(.18+2.85*max(0.,ridge))
            verts.append((x,y,z))
    n=len(coords)
    faces=[]
    for iy in range(n-1):
        for ix in range(n-1):
            a=iy*n+ix;b=a+1;c=a+n;d=c+1
            if rng.random()<.5:faces.extend([(a,b,d),(a,d,c)])
            else:faces.extend([(a,b,c),(b,d,c)])
    mesh=bpy.data.meshes.new('FacetedTerrain')
    mesh.from_pydata(verts,[],faces);mesh.update()
    obj=bpy.data.objects.new('SM_PolygonGround_'+theme,mesh);bpy.context.collection.objects.link(obj)
    bpy.context.view_layer.objects.active=obj;obj.select_set(True)
    colors=mesh.color_attributes.new(name='TerrainColor',type='FLOAT_COLOR',domain='CORNER')
    for face in mesh.polygons:
        face.use_smooth=False
        normal=face.normal.normalized()
        # Consistent sunlight and very gentle hue shifts reveal the actual geometry.
        # A coherent spatial field avoids harsh independent triangle colors.
        shade=.77+.28*max(0.,normal.dot(Vector((-.60,-.34,.62)).normalized()))
        x,y,z=face.center
        blend=.5+.19*math.sin(x*.12+y*.09)+.17*math.cos(y*.14-x*.07)
        base=tuple(a+(b-a)*blend for a,b in zip(palette[0],palette[1]))
        gain=shade
        rgb=tuple(max(.003,min(.5,c*gain)) for c in base)
        for i in face.loop_indices: colors.data[i].color=(*rgb,1.)
    mesh.color_attributes.active_color=colors
    obj.data.materials.append(bpy.data.materials.new('TerrainVertexColor'))
    bpy.ops.export_scene.fbx(filepath=str(ROOT/(obj.name+'.fbx')),use_selection=True,axis_forward='-Y',axis_up='Z',apply_unit_scale=True,add_leaf_bones=False,colors_type='LINEAR')
    print('TERRAIN_EXPORTED',theme,len(mesh.polygons),obj.dimensions[:])
