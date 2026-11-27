"""Turn Scarlett's cape section into Chaos Cloth (uses the ScalebornTools editor plugin).

Pins the collar and shoulders to the skinned pose and frees the cape progressively below the shoulder
blades. Uses the fitted cape collision asset when available. Writes Saved/cape_cloth.txt.
"""
import unreal

MESH = "/Game/Characters/Scarlett/Scarlett"
CAPE_SLOT = "M_SB_Cape"
CAPE_PHYSICS = "/Game/Characters/Scarlett/Scarlett_CapePhysics"
PIN_TOP_Z = 150.0     # cm: the collar and top edge follow the skin exactly
FADE = 41.0           # cm over which the freedom ramps up through the back
MAX_DISTANCE = 26.0   # cm: how far the free hem may travel from its skinned position
BACKSTOP_RADIUS = 42.0
BACKSTOP_DISTANCE = 0.6

out = open(unreal.Paths.project_saved_dir() + "cape_cloth.txt", "w")
eal = unreal.EditorAssetLibrary
lib = unreal.ScalebornClothLibrary
mesh = eal.load_asset(MESH)
sections = lib.describe_sections(mesh, 0)
out.write("sections " + " | ".join(sections) + "\n")
cape_section = next((i for i, s in enumerate(sections) if s.split(":")[1] == CAPE_SLOT), None)
if cape_section is None:
    raise RuntimeError("No cape section on Scarlett")
physics = eal.load_asset(CAPE_PHYSICS) if eal.does_asset_exist(CAPE_PHYSICS) else mesh.get_editor_property("physics_asset")
if not physics:
    raise RuntimeError("Missing Scarlett cape collision asset")
clothing = mesh.get_editor_property("mesh_clothing_assets")
if any(asset.get_name().split("_")[0] != "Cape" for asset in clothing):
    raise RuntimeError("Scarlett has clothing assets outside the cape setup")
out.write(f"removed {lib.remove_all_cloth(mesh)} old cape cloth assets\n")
error = lib.create_section_cloth(
    mesh, 0, cape_section, "Cape", physics, PIN_TOP_Z, FADE, MAX_DISTANCE,
    BACKSTOP_RADIUS, BACKSTOP_DISTANCE,
)
if error:
    raise RuntimeError(error)
out.write(f"create_section_cloth section={cape_section} physics={physics.get_name()}\n")
tuning = lib.tune_chaos_cloth(mesh, 0.36, 0.05, True, 0.28, 0.055, False, 1.2, True, 0.45, 0.50, 0.06)
if "density" not in tuning:
    raise RuntimeError(tuning)
out.write(tuning + "\n")
configs = mesh.get_editor_property("mesh_clothing_assets")[0].get_editor_property("cloth_configs")
configs.get("ChaosClothConfig").set_editor_property("FrictionCoefficient", 0.12)
solver = configs.get("ChaosClothSharedSimConfig")
solver.set_editor_property("SubdivisionCount", 3)
solver.set_editor_property("IterationCount", 2)
if not eal.save_loaded_asset(mesh, only_if_is_dirty=False):
    raise RuntimeError("Could not save Scarlett's cape")
out.close()
