"""Audit the imported mud-track decal and optionally create a project-owned repair."""

from hashlib import sha256
import json
import os
from pathlib import Path
from shutil import copy2
import traceback

import unreal


PROJECT = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
REPORT_PATH = PROJECT / "Saved/PlanVerification/mud_track_decal_graph.json"
PACK = "/Game/NativeAmericanVillage"
PLANE = f"{PACK}/StaticMesh/Building_Kit/SM_Plane_01"
MASTER = f"{PACK}/Materials/Masters/M_Decal_MudTrack_01"
INSTANCE = f"{PACK}/Materials/Instances/MI_Decal_MudTrack_01"
RVT = f"{PACK}/Materials/MaterialFunctions/MF_RVT"
REPAIR_FOLDER = "/Game/Scaleborn/World/EnvironmentRepairs/MudTrack"
REPAIRED_MASTER = f"{REPAIR_FOLDER}/M_SB_MudTrackDecal"
REPAIRED_INSTANCE = f"{REPAIR_FOLDER}/MI_SB_MudTrackDecal"
TEXTURES = {f"T_MudTrack_{suffix}" for suffix in ("basecolor", "normal", "ORMH", "Alpha")}
PROPERTY_NAMES = (
    "MP_BASE_COLOR", "MP_NORMAL", "MP_ROUGHNESS", "MP_METALLIC", "MP_SPECULAR", "MP_AMBIENT_OCCLUSION",
    "MP_OPACITY", "MP_OPACITY_MASK", "MP_EMISSIVE_COLOR", "MP_MATERIAL_ATTRIBUTES", "MP_ANISOTROPY", "MP_TANGENT",
    "MP_WORLD_POSITION_OFFSET", "MP_PIXEL_DEPTH_OFFSET", "MP_REFRACTION", "MP_DISPLACEMENT", "MP_SUBSURFACE_COLOR",
    *(f"MP_CUSTOMIZED_UV{index}" for index in range(8)),
)
ASSETS = unreal.EditorAssetLibrary
EDIT = unreal.MaterialEditingLibrary


def path(obj):
    return obj.get_path_name() if obj else None


def graph(asset, function=False):
    expressions = EDIT.get_material_function_expressions(asset) if function else EDIT.get_material_expressions(asset)
    inputs = EDIT.get_inputs_for_material_function_expression if function else EDIT.get_inputs_for_material_expression
    nodes = {node.get_name(): node for node in expressions}
    rows = {}
    for name, node in nodes.items():
        row = {"class": node.get_class().get_name(), "description": str(node.get_editor_property("desc")),
               "outputs": list(EDIT.get_material_expression_output_names(node)), "inputs": []}
        if isinstance(node, unreal.MaterialExpressionMaterialFunctionCall):
            row["function"] = path(node.get_editor_property("material_function"))
        if isinstance(node, unreal.MaterialExpressionTextureBase):
            row["texture"] = path(node.get_editor_property("texture"))
        if isinstance(node, unreal.MaterialExpressionFunctionInput):
            row["function_input"] = str(node.get_editor_property("input_name"))
        if isinstance(node, unreal.MaterialExpressionFunctionOutput):
            row["function_output"] = str(node.get_editor_property("output_name"))
        names = list(EDIT.get_material_expression_input_names(node))
        sources = list(inputs(asset, node))
        outputs = list(EDIT.get_input_node_output_names_for_material_expression(node))
        assert len(names) == len(sources) == len(outputs), f"Could not align pins for {name}"
        row["inputs"] = [{"pin": pin, "node": source.get_name() if source else None, "output": output}
                         for pin, source, output in zip(names, sources, outputs)]
        rows[name] = row
    roots = {}
    if not function:
        for key in PROPERTY_NAMES:
            prop = getattr(unreal.MaterialProperty, key, None)
            node = EDIT.get_material_property_input_node(asset, prop) if prop is not None else None
            if node:
                roots[key] = {"node": node.get_name(),
                              "output": EDIT.get_material_property_input_node_output_name(asset, prop)}
    return nodes, {"nodes": rows, "roots": roots}


def ancestors(graph_data, roots):
    seen = set()
    pending = list(roots)
    while pending:
        key = pending.pop()
        if key not in seen:
            seen.add(key)
            pending.extend(link["node"] for link in graph_data["nodes"][key]["inputs"] if link["node"])
    return seen


def texture_parameters(instance):
    return {str(name): path(EDIT.get_material_instance_texture_parameter_value(instance, name))
            for name in EDIT.get_texture_parameter_names(instance)}


def active_textures(graph_data, instance_textures):
    used = ancestors(graph_data, [root["node"] for root in graph_data["roots"].values()])
    texture_paths = {graph_data["nodes"][node].get("texture") for node in used} | set(instance_textures.values())
    return {value.rsplit(".", 1)[-1] for value in texture_paths if value}


def connections_from(graph_data, call):
    consumers = [(target, link["pin"], link["output"])
                 for target, row in graph_data["nodes"].items()
                 for link in row["inputs"] if link["node"] == call]
    properties = [(prop, link["output"]) for prop, link in graph_data["roots"].items() if link["node"] == call]
    return consumers, properties


def make_repair(master, instance, source_graph, call, report, recipe):
    assert recipe["source_graph_sha256"] == report["source_graph_sha256"], "Audit the current source graph again"
    outputs = recipe["outputs"]
    consumers, properties = connections_from(source_graph, call)
    expected = {output for _, _, output in consumers} | {output for _, output in properties}
    assert expected and set(outputs) == expected, f"Provide an exact replacement for each RVT output {sorted(expected)}"
    for output, link in outputs.items():
        node = source_graph["nodes"][link["node"]]
        assert link["output"] in node["outputs"], f"Invalid pin for RVT output {output}"
        assert call not in ancestors(source_graph, [link["node"]]), f"Replacement for {output} depends on RVT"
    assert not any(ASSETS.does_asset_exist(dst) for dst in (REPAIRED_MASTER, REPAIRED_INSTANCE)), (
        "Repair destinations must both be new. Existing packages are preserved."
    )

    repaired = ASSETS.duplicate_asset(path(master), REPAIRED_MASTER)
    assert isinstance(repaired, unreal.Material), REPAIRED_MASTER
    nodes, duplicate_graph = graph(repaired)
    assert duplicate_graph == source_graph, "The duplicate graph did not preserve the source connections"
    for target, pin, output in consumers:
        replacement = outputs[output]
        assert EDIT.connect_material_expressions(nodes[replacement["node"]], replacement["output"], nodes[target], pin)
    for prop, output in properties:
        replacement = outputs[output]
        assert EDIT.connect_material_property(nodes[replacement["node"]], replacement["output"],
                                               getattr(unreal.MaterialProperty, prop))
    EDIT.delete_material_expression(repaired, nodes[call])
    _, repaired_graph = graph(repaired)
    assert not any((node.get("function") or "").split(".", 1)[0] == RVT for node in repaired_graph["nodes"].values())
    report["compile_messages"] = list(EDIT.recompile_material(repaired))
    assert not report["compile_messages"], report["compile_messages"]

    repaired_instance = ASSETS.duplicate_asset(path(instance), REPAIRED_INSTANCE)
    assert isinstance(repaired_instance, unreal.MaterialInstanceConstant), REPAIRED_INSTANCE
    EDIT.set_material_instance_parent(repaired_instance, repaired)
    EDIT.update_material_instance(repaired_instance)
    effective = texture_parameters(repaired_instance)
    assert all(effective.get(name) == texture for name, texture in report["instance_textures"].items()
               if texture and texture.rsplit(".", 1)[-1] in TEXTURES), "Copied texture override changed"
    assert TEXTURES <= active_textures(repaired_graph, effective), "The repaired decal lost an authored texture input"
    assert ASSETS.save_loaded_assets([repaired, repaired_instance], False), "Could not save both project repair packages"
    report["repair"] = {"master": path(repaired), "instance": path(repaired_instance),
                        "instance_textures": effective, "graph": repaired_graph, "saved": True}


def bind_plane(original, function, report):
    mesh = ASSETS.load_asset(PLANE)
    instance = ASSETS.load_asset(REPAIRED_INSTANCE)
    master = ASSETS.load_asset(REPAIRED_MASTER)
    assert isinstance(mesh, unreal.StaticMesh) and isinstance(instance, unreal.MaterialInstanceConstant)
    assert isinstance(master, unreal.Material) and instance.get_editor_property("parent") == master
    assert master.get_editor_property("material_domain") == unreal.MaterialDomain.MD_DEFERRED_DECAL
    _, repaired = graph(master)
    assert TEXTURES <= active_textures(repaired, texture_parameters(instance))
    assert not any(node.get("function") == path(function) for node in repaired["nodes"].values())
    slots = mesh.get_editor_property("static_materials")
    assert len(slots) == 1 and str(slots[0].get_editor_property("material_slot_name")) == "WorldGridMaterial", PLANE
    current = mesh.get_material(0)
    assert current in (original, instance), f"Unexpected existing material {path(current)}"
    result = {"mesh": path(mesh), "slot_index": 0, "slot_name": "WorldGridMaterial", "old_material": path(current),
              "new_material": path(instance), "updated": False, "backups": []}
    report["binding"] = result
    if current == instance:
        return

    package_file = PROJECT / "Content" / (PLANE.removeprefix("/Game/") + ".uasset")
    assert package_file.is_file(), package_file
    snapshot = sha256(package_file.read_bytes()).hexdigest()
    backup_dir = PROJECT / "Saved/PlanVerification/Backups/MudTrack" / snapshot
    backup_dir.mkdir(parents=True, exist_ok=True)
    for source in package_file.parent.glob(f"{package_file.stem}.*"):
        if source.is_file() and source.suffix in (".uasset", ".uexp", ".ubulk", ".uptnl"):
            destination = backup_dir / source.name
            if not destination.exists():
                copy2(source, destination)
            assert sha256(source.read_bytes()).digest() == sha256(destination.read_bytes()).digest(), destination
            result["backups"].append(str(destination))
    assert any(Path(filename).suffix == ".uasset" for filename in result["backups"])
    mesh.set_material(0, instance)
    assert mesh.get_material(0) == instance and ASSETS.save_loaded_asset(mesh, only_if_is_dirty=True)
    result["updated"] = True


def main(report):
    master, instance, function = (ASSETS.load_asset(asset) for asset in (MASTER, INSTANCE, RVT))
    assert isinstance(master, unreal.Material) and isinstance(instance, unreal.MaterialInstanceConstant)
    assert instance.get_editor_property("parent") == master and isinstance(function, unreal.MaterialFunction)
    assert master.get_editor_property("material_domain") == unreal.MaterialDomain.MD_DEFERRED_DECAL, MASTER
    _, source = graph(master)
    _, rvt = graph(function, function=True)
    calls = [name for name, row in source["nodes"].items() if row.get("function") == path(function)]
    assert len(calls) == 1, f"Expected one direct RVT call, got {calls}"
    call = calls[0]
    assert any(row["class"] == "MaterialExpressionObjectBounds" for row in rvt["nodes"].values()), RVT
    inputs = texture_parameters(instance)
    assert TEXTURES <= active_textures(source, inputs), "Could not verify all authored mud-track textures"
    consumers, properties = connections_from(source, call)
    report.update(master=path(master), instance=path(instance), shared_function=path(function),
                  blend_mode=str(master.get_editor_property("blend_mode")), source_graph=source, rvt_graph=rvt,
                  source_graph_sha256=sha256(json.dumps(source, sort_keys=True).encode("utf-8")).hexdigest(),
                  rvt_call=call, rvt_consumers=consumers, rvt_material_properties=properties, instance_textures=inputs)
    recipe = os.getenv("SCALEBORN_BUILD_MUD_TRACK_DECAL")
    if recipe:
        make_repair(master, instance, source, call, report, json.loads(Path(recipe).read_text(encoding="utf-8-sig")))
    if BIND_PLANE:
        bind_plane(instance, function, report)


BIND_PLANE = os.getenv("SCALEBORN_BIND_MUD_TRACK_DECAL") == "1"
if BIND_PLANE:
    REPORT_PATH = REPORT_PATH.with_name("mud_track_decal_binding.json")
report = {"passed": False}
try:
    main(report)
    report["passed"] = True
except Exception:
    report["error"] = traceback.format_exc()
    unreal.log_error(report["error"])
finally:
    REPORT_PATH.parent.mkdir(parents=True, exist_ok=True)
    REPORT_PATH.write_text(json.dumps(report, indent=2), encoding="utf-8")
