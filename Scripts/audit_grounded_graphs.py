"""Read the animation graph and asset relationships used by the grounded locomotion audit."""

import json
from collections import defaultdict
from pathlib import Path

import unreal


PATHS = (
    "/Game/Characters/Mannequins/Anims/Unarmed/ABP_Unarmed",
    "/Game/Dragon/Animations/ABP_Dragon_Locomotion",
    "/Game/Dragon/Animations/ABP_Dragon_PostProcess",
)
OUTPUT = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())) / "Saved/PlanVerification/animation_graphs.json"


def read(obj, name, fallback=None):
    try:
        return obj.get_editor_property(name)
    except Exception:
        return fallback


def describe_blend_space(asset):
    samples = []
    for sample in read(asset, "sample_data", ()):
        animation = read(sample, "animation")
        point = read(sample, "sample_value")
        samples.append({"animation": animation.get_path_name() if animation else None,
                        "position": point.to_tuple() if point is not None else None,
                        "rate": read(sample, "rate_scale")})
    return samples


def graph_data(graph, graph_nodes, blend_spaces):
    nodes = []
    for node in graph_nodes.get(graph.get_path_name(), []):
        if not node:
            continue
        entry = {"type": node.get_class().get_name(), "name": node.get_name()}
        state = read(node, "node")
        for field in ("slot_name", "sequence", "blend_space", "control_rig_class", "group_name", "play_rate"):
            value = read(state, field)
            if value is not None:
                entry[field] = value.get_path_name() if isinstance(value, unreal.Object) else str(value)
                if field == "blend_space" and isinstance(value, unreal.BlendSpace):
                    blend_spaces[entry[field]] = describe_blend_space(value)
        nodes.append(entry)
    return {"graph": graph.get_path_name(), "nodes": sorted(nodes, key=lambda entry: entry["name"])}


registry = unreal.AssetRegistryHelpers.get_asset_registry()
registry.search_all_assets(True)
assets = {path: unreal.load_asset(path) for path in PATHS}
graph_type = unreal.load_class(None, "/Script/Engine.EdGraph")
node_type = unreal.load_class(None, "/Script/Engine.EdGraphNode")
graph_nodes = defaultdict(list)
for node in unreal.ObjectIterator(node_type):
    outer = node.get_outer()
    if outer:
        graph_nodes[outer.get_path_name()].append(node)
all_graphs = list(unreal.ObjectIterator(graph_type))
result = {}
for path, obj in assets.items():
    if not obj:
        result[path] = {"error": "Asset missing"}
        continue
    deps = registry.get_dependencies(path, unreal.AssetRegistryDependencyOptions())
    prefix = obj.get_path_name() + ":"
    blend_spaces = {}
    graphs = [graph_data(graph, graph_nodes, blend_spaces) for graph in all_graphs if graph.get_path_name().startswith(prefix)]
    asset = read(obj, "target_skeleton")
    parent = read(obj, "parent_class")
    result[path] = {
        "skeleton": asset.get_path_name() if asset else None,
        "parent": parent.get_path_name() if parent else None,
        "graphs": sorted(graphs, key=lambda entry: entry["graph"]),
        "blend_spaces": blend_spaces,
        "asset_dependencies": sorted(map(str, deps or [])),
    }
OUTPUT.parent.mkdir(parents=True, exist_ok=True)
OUTPUT.write_text(json.dumps(result, indent=2), encoding="utf-8")
