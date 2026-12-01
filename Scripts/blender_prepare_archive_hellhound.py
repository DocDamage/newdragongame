"""Extract the alternate Hellhound's neutral geometry at gameplay scale."""

from pathlib import Path
import sys

import bpy
from mathutils import Vector


def main(source, target):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.gltf(filepath=str(source), merge_vertices=True)
    objects = bpy.context.scene.objects
    mesh, = (obj for obj in objects if obj.type == "MESH" and any(mod.type == "ARMATURE" for mod in obj.modifiers))
    if not bpy.data.actions:
        raise RuntimeError("The archive hellhound did not load its motion")

    bpy.context.scene.frame_set(1)
    evaluated = mesh.evaluated_get(bpy.context.evaluated_depsgraph_get())
    heights = [(evaluated.matrix_world @ Vector(corner)).z for corner in evaluated.bound_box]
    factor = 1.35 / (max(heights) - min(heights))
    data = bpy.data.meshes.new_from_object(evaluated)
    data.transform(evaluated.matrix_world)
    center = (Vector(tuple(min(v.co[i] for v in data.vertices) for i in range(3))) +
              Vector(tuple(max(v.co[i] for v in data.vertices) for i in range(3)))) * .5
    for vertex in data.vertices:
        vertex.co = (vertex.co - center) * factor
    neutral = bpy.data.objects.new("Cinder Hellhound", data)
    bpy.context.scene.collection.objects.link(neutral)
    bpy.context.view_layer.objects.active = neutral
    reduction = neutral.modifiers.new("Simplify alternate hellhound", "DECIMATE")
    reduction.ratio = min(1.0, 36000.0 / len(data.polygons))
    bpy.ops.object.modifier_apply(modifier=reduction.name)
    bpy.ops.object.select_all(action="DESELECT")
    neutral.select_set(True)
    bpy.ops.export_scene.gltf(filepath=str(target), export_format="GLB", export_animations=False, use_selection=True)


if __name__ == "__main__":
    main(*map(Path, sys.argv[sys.argv.index("--") + 1:]))
