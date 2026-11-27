"""Prepare the publisher's Martial Arts BVHs for Unreal's FBX importer.

Run with Blender in background mode and pass the pack's BVH directory and an
output directory after --. A weighted preview mesh supplies the source bind
pose. The clips keep their travel after removing the capture-space start offset.
"""

import argparse
import sys
from pathlib import Path
from tempfile import TemporaryDirectory

import bpy
from mathutils import Vector


def prepare_bvh(source, destination):
    hierarchy, motion = source.read_text(encoding="utf-8").split("\nMOTION\n", 1)
    joints = hierarchy.splitlines()
    if joints[1].strip() != "ROOT Hips":
        raise ValueError(f"Unexpected skeleton in {source.name}")
    joints[1:4] = [
        "ROOT root", "{", "\tOFFSET 0 0 0",
        "\tCHANNELS 6 Xposition Yposition Zposition Zrotation Yrotation Xrotation",
        "\tJOINT Hips", "\t{", "\t\tOFFSET 0 100 0",
    ]
    frames, frame_time, *rows = motion.splitlines()
    start = rows[0].split()
    origin_x, origin_z = float(start[0]), float(start[2])
    keys = []
    for row in rows:
        values = row.split()
        if values:
            x, z = float(values[0]) - origin_x, float(values[2]) - origin_z
            values[0] = values[2] = "0"
            keys.append(f"{x:.6f} 0 {z:.6f} 0 0 0 " + " ".join(values))
    destination.write_text("\n".join(joints + ["}", "MOTION", frames, frame_time, *keys, ""]), encoding="utf-8")
    return len(keys)


def add_preview_mesh(armature):
    vertices = []
    faces = []
    for bone in armature.data.bones:
        index = len(vertices)
        head = bone.head_local
        vertices.extend((head, head + Vector((0.6, 0, 0)), head + Vector((0, 0.6, 0.6))))
        faces.append((index, index + 1, index + 2))
    mesh = bpy.data.meshes.new("MotifectPreview")
    mesh.from_pydata(vertices, [], faces)
    mesh.update()
    preview = bpy.data.objects.new("MotifectPreview", mesh)
    bpy.context.collection.objects.link(preview)
    preview.matrix_world = armature.matrix_world.copy()
    modifier = preview.modifiers.new("Armature", "ARMATURE")
    modifier.object = armature
    for i, bone in enumerate(armature.data.bones):
        preview.vertex_groups.new(name=bone.name).add([3 * i, 3 * i + 1, 3 * i + 2], 1.0, "REPLACE")
    preview.select_set(True)


def export(source, output, staging_bvh, reference):
    key_count = prepare_bvh(source, staging_bvh)
    bpy.ops.wm.read_factory_settings(use_empty=True)
    context = bpy.context
    context.scene.render.fps = 30
    context.scene.frame_start = 1
    context.scene.frame_end = key_count
    # The BVH and the unitless FBX scene both use centimeters.
    bpy.ops.import_anim.bvh(filepath=str(staging_bvh), global_scale=1.0, rotate_mode="QUATERNION", axis_forward="-Z", axis_up="Y")
    armature = context.object
    armature.name = "Armature"
    armature.data.name = "MotifectSkeleton"
    armature.animation_data.action.name = source.stem
    settings = dict(use_selection=True, add_leaf_bones=False, axis_forward="-Y", axis_up="Z",
                    bake_anim_use_all_actions=False, bake_anim_use_nla_strips=False, bake_anim_simplify_factor=0)
    if reference:
        armature.data.pose_position = "REST"
        add_preview_mesh(armature)
        bpy.ops.export_scene.fbx(filepath=str(output / "SK_MotifectSource.fbx"), bake_anim=False, **settings)
        armature.data.pose_position = "POSE"
        for obj in context.selected_objects:
            obj.select_set(obj == armature)
    bpy.ops.export_scene.fbx(filepath=str(output / (source.stem + ".fbx")), bake_anim=True, **settings)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("bvh_dir", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args(sys.argv[sys.argv.index("--") + 1:])
    sources = sorted(args.bvh_dir.glob("*.bvh"))
    if len(sources) != 40:
        raise ValueError(f"Expected 40 Motifect Martial Arts clips, found {len(sources)}")
    args.output.mkdir(parents=True, exist_ok=True)
    with TemporaryDirectory(prefix="motifect-bvh-") as temporary:
        staging_bvh = Path(temporary) / "normalized.bvh"
        for i, source in enumerate(sources):
            export(source, args.output, staging_bvh, reference=i == 0)


if __name__ == "__main__":
    main()
