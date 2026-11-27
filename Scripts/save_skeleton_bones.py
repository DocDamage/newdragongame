"""Loading a mesh whose skeleton lacks some of its bones adds them in memory; save the skeleton so it sticks."""
import unreal
eal = unreal.EditorAssetLibrary
for mesh_path in ["/Game/Characters/Scarlett/Scarlett"]:
    m = eal.load_asset(mesh_path)
    sk = m.get_editor_property("skeleton")
    eal.save_loaded_asset(sk, only_if_is_dirty=False)
    unreal.log(f"SKELETON SAVED {sk.get_path_name()}")
