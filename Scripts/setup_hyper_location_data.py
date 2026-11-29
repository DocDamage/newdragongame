"""Prepare the UE 5.9 data tables and fix the installed Hyper mesh templates."""

import csv
import io
import re
from pathlib import Path

import unreal


PROJECT = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
LOCATIONS = "/Game/Scaleborn/World/Locations"
BUILDABLES = "/Game/Hyper/Core/BuildingSystem/Datamodel/Datatables/DT_Buildables"
FARMABLES = "/Game/Hyper/Core/FarmingSystem/Datamodel/Datatables/DT_Farmables"
INVENTORY = "/Game/Hyper/Core/Inventory/Datamodel/Datatables/DT_Items"
SNAPPABLE = "/Game/Hyper/BuildingSystem/Blueprints_Buildables/Base/BP_Buildable_Snappable"


def csv_rows(source):
    table = unreal.load_asset(source)
    assert isinstance(table, unreal.DataTable), source
    reader = csv.DictReader(io.StringIO(unreal.DataTableFunctionLibrary.export_data_table_to_csv_string(table)))
    return reader.fieldnames, {row["---"]: row for row in reader}


def export_csv(header, rows):
    output = io.StringIO(newline="")
    writer = csv.DictWriter(output, fieldnames=header, extrasaction="ignore", lineterminator="\n")
    writer.writeheader()
    writer.writerows(rows)
    return output.getvalue()


def save_table(source, name, header, rows):
    destination = f"{LOCATIONS}/{name}"
    table = unreal.load_asset(destination) if unreal.EditorAssetLibrary.does_asset_exist(destination) else None
    if not table:
        table = unreal.EditorAssetLibrary.duplicate_asset(source, destination)
    assert table, destination
    assert unreal.DataTableFunctionLibrary.fill_data_table_from_csv_string(table, export_csv(header, rows)), destination
    assert unreal.EditorAssetLibrary.save_loaded_asset(table), destination


def buildables():
    header, rows = csv_rows(BUILDABLES)
    source = csv.DictReader((PROJECT / "Saved/HyperVendorBuildables.csv").open(encoding="utf-8-sig"))
    vendor_rows = {row["---"]: row for row in source}
    selected = [dict(rows["Farm_Plot_Small"])]
    for suffix in ("Foundation", "Railing"):
        selected.append(dict(vendor_rows[f"Wooden_{suffix}"], **{"---": f"Home_{suffix}"}))
    for row in selected:
        # Each yard bay receives supplies from Scarlett's workshop.
        row["Required Resources to Build"] = "()"
    save_table(BUILDABLES, "DT_HomeBuildables", header, selected)


def farmables():
    header, rows = csv_rows(FARMABLES)
    selected = [dict(rows[name]) for name in ("Strawberry", "Blackberry")]
    for row in selected:
        row["Growing"] = re.sub(r"Growth_Time_to_Mature=[\d.]+", "Growth_Time_to_Mature=18.0", row["Growing"])
        row["Growing"] = re.sub(r"Regrow_time=[\d.]+", "Regrow_time=12.0", row["Growing"])
        row["Seasons"] = "(Only able to grow in these seasons=(Spring,Summer,Autumn,Winter),Decay when in these seasons=())"
        for key in ("Requires Oxygen to grow ", "Requires UV to grow", "Requires oxygen to regrow", "Requires UV to regrow",
                    "If requirement not met decay plant"):
            row["Requirements"] = row["Requirements"].replace(f"{key}=True", f"{key}=False")
    save_table(FARMABLES, "DT_HomeCrops", header, selected)


def inventory():
    header, rows = csv_rows(INVENTORY)
    with (PROJECT / "Saved/HyperVendorLockItems.csv").open(encoding="utf-8-sig") as stream:
        lockpick = next(row for row in csv.DictReader(stream) if row["---"] == "Lockpick")
    assert any("Items.Tool.Lockpick" in value for value in lockpick.values()), "Lockpick is missing its inventory tag"
    if lockpick["---"] in rows:
        return
    rows[lockpick["---"]] = lockpick
    table = unreal.load_asset(INVENTORY)
    assert unreal.DataTableFunctionLibrary.fill_data_table_from_csv_string(table, export_csv(header, rows.values()))
    assert unreal.EditorAssetLibrary.save_loaded_asset(table)


world = unreal.EditorLoadingAndSavingUtils.new_blank_map(False)
unreal.SystemLibrary.execute_console_command(world, "Scaleborn.FixHyperBuildableReplication")
assert unreal.EditorAssetLibrary.save_asset(SNAPPABLE, only_if_is_dirty=False), SNAPPABLE
buildables()
farmables()
inventory()
unreal.log("SCALEBORN HYPER LOCATION DATA READY")
