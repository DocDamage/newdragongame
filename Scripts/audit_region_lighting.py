"""Read installed showcase lighting and the connected-world beach without saving levels."""

import json
from pathlib import Path
import traceback

import unreal


MAPS = (
    "/Game/Maps/PirateBeach/LV_PirateBeach",
    "/Game/PirateIsland/Levels/Pirate_Island",
    "/Game/CastleTown/Levels/SubLevels/SL_Lighting",
    "/Game/VolcanoLand/Levels/VolcanoLand",
    "/Game/JustBStudios/PostApo/Levels/PostApo",
)
SHOWCASE_TYPES = ("Sky", "Fog", "VolumetricCloud", "DirectionalLight", "WaterBodyOcean",
                  "WaterZone", "PostProcessVolume", "PlayerStart", "CineCamera", "LevelSequenceActor")
LIGHT_TYPES = ("DirectionalLight", "SkyLight", "PointLight", "SpotLight", "RectLight")
PROPERTIES = {
    "DirectionalLightComponent": ("intensity", "light_color", "temperature", "use_temperature",
                                  "atmosphere_sun_light", "volumetric_scattering_intensity"),
    "SkyLightComponent": ("intensity", "light_color", "source_type", "cubemap", "real_time_capture"),
    "PointLightComponent": ("intensity", "light_color", "attenuation_radius", "temperature"),
    "SpotLightComponent": ("intensity", "light_color", "attenuation_radius", "outer_cone_angle"),
    "RectLightComponent": ("intensity", "light_color", "attenuation_radius", "source_width", "source_height"),
    "ExponentialHeightFogComponent": ("fog_density", "fog_height_falloff", "start_distance",
                                     "enable_volumetric_fog", "volumetric_fog_extinction_scale"),
}


def value(item):
    if isinstance(item, unreal.Object):
        return item.get_path_name()
    if isinstance(item, (unreal.Color, unreal.LinearColor)):
        return [item.r, item.g, item.b, item.a]
    if isinstance(item, unreal.Vector4):
        return [item.x, item.y, item.z, item.w]
    if item is None or isinstance(item, (str, int, bool, float)):
        return item
    return str(item)


def properties(item, names):
    fields = set(dir(item))
    return {name: value(item.get_editor_property(name)) for name in names if name in fields}


def describe(actor, source_map):
    kind = actor.get_class().get_name()
    label = actor.get_actor_label()
    components = actor.get_components_by_class(unreal.SceneComponent)
    lighting = [component for component in components if component.get_class().get_name() in PROPERTIES]
    if (not lighting and not any(word in kind for word in SHOWCASE_TYPES + LIGHT_TYPES)
            and not any(word in (kind + label).lower() for word in ("water", "smoke", "sunbeam", "godray"))):
        return None
    entry = {"label": label, "class": kind, "location": actor.get_actor_location().to_tuple(),
             "rotation": str(actor.get_actor_rotation()), **properties(actor, ("hidden",)),
             "loads_in_connected_world": source_map not in (MAPS[1], MAPS[2]),
             "matches_streamed_suppression": any(word in kind for word in SHOWCASE_TYPES)}
    if lighting:
        entry["components"] = [{"class": component.get_class().get_name(),
                               **properties(component, PROPERTIES[component.get_class().get_name()])}
                              for component in lighting]
    if isinstance(actor, unreal.PostProcessVolume):
        settings = actor.get_editor_property("settings")
        entry.update(properties(actor, ("enabled", "unbound", "blend_weight", "blend_radius", "priority")))
        entry["overrides"] = {name[9:]: value(settings.get_editor_property(name[9:]))
                              for name in dir(settings) if name.startswith("override_")
                              and settings.get_editor_property(name)}
    return entry


def main():
    levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    project = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
    destination = project / "Saved/PlanVerification/region_lighting_source.json"
    destination.parent.mkdir(parents=True, exist_ok=True)
    report = {}
    for source_map in MAPS:
        try:
            assert levels.load_level(source_map), source_map
            entries = [entry for actor in actors.get_all_level_actors() if (entry := describe(actor, source_map))]
            assert entries, "No lighting, fog or water actors found"
            report[source_map] = sorted(entries, key=lambda entry: (entry["class"], entry["label"]))
            unreal.log(f"SCALEBORN LIGHTING INVENTORY {source_map} {len(entries)} actors")
        except Exception:
            report[source_map] = {"error": traceback.format_exc()}
            unreal.log_error(report[source_map]["error"])
        destination.write_text(json.dumps(report, indent=2), encoding="utf-8")
    unreal.SystemLibrary.quit_editor()


main()
