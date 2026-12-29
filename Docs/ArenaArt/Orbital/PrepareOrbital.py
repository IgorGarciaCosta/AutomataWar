"""Prepare ONLY the approved CC0 meshes; no pack scripts are executed."""
from pathlib import Path
import bpy
from mathutils import Vector

ROOT = Path(__file__).parent
# Original shapes and slots; subdued palette variations matched to the arena.
PALETTES = {
    "Industrial": {"orange":(.54,.23,.075), "navy":(.055,.08,.095), "steel":(.22,.28,.30), "light":(.63,.66,.60), "cyan":(.18,.48,.50), "dark":(.035,.045,.05)},
    "Holographic": {"orange":(.065,.25,.37), "navy":(.025,.055,.09), "steel":(.18,.36,.43), "light":(.48,.66,.70), "cyan":(.12,.64,.75), "dark":(.028,.055,.07)},
    "Arcade": {"orange":(.42,.12,.34), "navy":(.075,.04,.16), "steel":(.27,.23,.40), "light":(.58,.57,.68), "cyan":(.10,.55,.57), "dark":(.055,.026,.10)},
}
for theme,palette in PALETTES.items():
    for file, label in [("cargo_crate","Crate"),("safety_barricade","Barricade")]:
        bpy.ops.wm.read_factory_settings(use_empty=True)
        bpy.ops.import_scene.gltf(filepath=str(ROOT/(file+".glb")))
        objects=[o for o in bpy.context.scene.objects if o.type=="MESH"]
        if not objects: raise ValueError(file)
        bpy.ops.object.select_all(action="DESELECT")
        for o in objects: o.select_set(True)
        bpy.context.view_layer.objects.active=objects[0]
        if len(objects)>1: bpy.ops.object.join()
        obj=bpy.context.object
        bpy.ops.object.transform_apply(location=True,rotation=True,scale=True)
        mesh=obj.data
        # Bake individual original material regions to vertex colors. Subtle
        # face-normal shade preserves bevel readability in the top-down camera.
        colors=mesh.color_attributes.new(name="Color",type="FLOAT_COLOR",domain="CORNER")
        for p in mesh.polygons:
            key=mesh.materials[p.material_index].name.lower().split(".")[0]
            if key not in palette: raise ValueError("Unknown source region "+key)
            rgb=palette[key]
            normal=p.normal.normalized()
            shade=0.76+0.24*max(0.0,normal.dot(Vector((-.35,-.25,.90)).normalized()))
            for i in p.loop_indices: colors.data[i].color=(*[c*shade for c in rgb],1)
        mesh.color_attributes.active_color=colors
        mesh.materials.clear()
        mat=bpy.data.materials.new("OrbitalVertexColor")
        mesh.materials.append(mat)
        for p in mesh.polygons: p.material_index=0
        obj.name="SM_Orbital_"+theme+"_"+label
        bpy.ops.export_scene.fbx(filepath=str(ROOT/(obj.name+".fbx")),use_selection=True,axis_forward="-Y",axis_up="Z",apply_unit_scale=True,add_leaf_bones=False,colors_type="LINEAR")
        print("EXPORTED",obj.name,len(mesh.polygons),obj.dimensions[:])