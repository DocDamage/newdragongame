# Imported mud-track decal

The Windows SM6 cook and the rendered Lanternrock replay both reported a default-material fallback for `M_Decal_MudTrack_01`. The decal master calls `MF_RVT`, which contains `ObjectBounds`. UE 5.9 exposes that node to surface and volume materials. The decal uses the deferred decal domain.

The shared `PL_Village` map references `SM_Plane_01`. The plane links to `MI_Decal_MudTrack_01`, which uses the failing master. Northwest and Southwest stream the shared map. The native mine, forge, and expedition placement code uses other material paths. The package names and shader log identify the dependency and load. The live plane's position and visibility along those routes still need inspection.

## Inspect the source connections

Run `Scripts/repair_mud_track_decal.py` in the editor with `SCALEBORN_BUILD_MUD_TRACK_DECAL` unset. The script reads the exact material, instance, and shared function and writes `Saved/PlanVerification/mud_track_decal_graph.json`. It records the material's connected outputs, the expression and output at each input pin, the RVT call's consumers, the function graph, and resolved texture overrides. Open the same source decal in the material editor to review the UVs, height blend, and ORMH channel use.

For each consumed RVT output, select the authored expression and pin that supply that channel before the RVT blend. Trace opacity back to the existing alpha path and use the existing normal and packed-channel processing. The audit preserves expression names and pin names, including unnamed pins. A safe replacement needs a source path independent of the RVT call.

## Create new project packages

Set `SCALEBORN_BUILD_MUD_TRACK_DECAL` to the path of a JSON recipe. Set its `source_graph_sha256` to the value in the current audit. Its `outputs` object maps each consumed RVT output name to an object with `node` and `output` strings copied from the audited source graph.

The Editor40 audit found one consumed output. The `Result` pin feeds Material Attributes. Its incoming `In` pin is the unnamed output of `MaterialExpressionMakeMaterialAttributes_0`. The saved recipe in `Saved/PlanVerification/mud_track_decal_bypass_recipe.json` connects that existing Attributes output directly, leaving the upstream parallax, color, normal, packed channels and alpha connected.

The writer checks the current graph and the replacement pins before copying. It requires both destination packages to be new. In the copy it reconnects the RVT consumers to the selected sources, removes that call, and recompiles. The material retains its deferred decal domain and the instance retains the applicable texture overrides. The writer checks the active graph and overrides for the original base color, normal, ORMH, and alpha maps before saving the two packages under `/Game/Scaleborn/World/EnvironmentRepairs/MudTrack`. The imported master, instance, shared function, and maps remain available for comparison.

## Bind the confirmed live material slot

The Lanternrock PIE diagnostic found 75 visible `SM_Plane_01` components across 13 `BP_Spline` actors in the streamed `PL_Village`. Every component inherits the decal from slot 0, named `WorldGridMaterial`. All component material override arrays were empty. See `Saved/PlanVerification/routes/Lanternrock/OverheadDiagnostic/frame_candidates.json`.

Set `SCALEBORN_BIND_MUD_TRACK_DECAL=1` and leave the package-build flag unset. The binding mode verifies the repaired instance, graph textures, current material and slot before taking a checked backup of the imported plane package and its sidecars. It assigns the project material instance to the single default mesh slot. The Editor41 binding passed with a checked backup and the repaired instance on slot 0. See `Saved/PlanVerification/mud_track_decal_binding.json`.

Review the bound decal in SM6 at rider height. Check the alpha edges, texture scale, roughness, normal orientation and contact depth. The saved mesh slot and texture dependencies can then be confirmed in the cook.
