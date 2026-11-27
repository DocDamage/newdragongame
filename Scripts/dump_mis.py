"""Write each Scarlett material slot's instance and texture parameters to Saved/dump_mis.txt."""
import unreal
eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
OUT = open(unreal.Paths.project_saved_dir() + "dump_mis.txt", "w")
m = eal.load_asset("/Game/Characters/Scarlett/Scarlett")
mats = m.get_editor_property("materials")
OUT.write(f"COUNT {len(mats)}\n")
for sm in mats:
    mi = sm.get_editor_property("material_interface")
    slot = str(sm.get_editor_property("material_slot_name"))
    if not isinstance(mi, unreal.MaterialInstanceConstant):
        OUT.write(f"{slot}: {mi.get_path_name() if mi else None}\n"); continue
    tex = {}
    for n in ("BaseColor", "Normal", "ORM", "Opacity"):
        t = mel.get_material_instance_texture_parameter_value(mi, n)
        tex[n] = t.get_path_name() if t else None
    parent = mi.get_editor_property("parent")
    OUT.write(f"{slot}: {mi.get_name()} parent={parent.get_name() if parent else None} {tex} "
              f"tint={mel.get_material_instance_scalar_parameter_value(mi, 'TintAmount')}\n")
OUT.close()
