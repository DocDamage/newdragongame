# Southeast arena assembly

The installed Harbor Plaza road reaches Arena Approach. Scarlett walked 27.04 m across all nine cobblestone footprints with 113 grounded samples on the persistent owner-5 terrain. The rendered continuation reached 22.33 cm from Arena Entry and confirmed the visual gate obstruction. The proposed arena fit belongs to Southeast map SHA `C1992ABF6536BE88624CF030DB8AEF18FAB6655802E8E3D3B0F8EB7FBFE69DF0`. [Road replay](../Saved/PlanVerification/ScalebornHarborArenaRoad-Replay-33af6441.json) · [Installed entry replay](../Saved/PlanVerification/ScalebornHarborArenaRoad-Replay-10aff429.json) · [Dry fit receipt](../Saved/PlanVerification/SoutheastArenaAssemblyDryFit.json)

## Installed entry replay

The installed D3D12 replay covered 27.22 m of the road to within 4.23 cm of Arena Approach. The same capsule took 24 grounded movement samples during the continuation, crossed the collisionless gate and reached 22.33 cm from Arena Entry. The 48 capsule sweeps found zero non-terrain Pawn blockers. The live gate footing lay 458.26 cm below the terrain and its visible triangles intersected 20 of 25 body-envelope projections. The source cobblestones read continuously in all three rendered views. [Harbor leg](../Saved/PlanVerification/ScalebornHarborArenaRoad-Replay-10aff429-frames/harbor_cobblestones.png) · [Turn](../Saved/PlanVerification/ScalebornHarborArenaRoad-Replay-10aff429-frames/turning_junction.png) · [Arena approach](../Saved/PlanVerification/ScalebornHarborArenaRoad-Replay-10aff429-frames/arena_approach.png)

To reproduce the installed baseline, run the read-only continuation and add `-Render` for the three raw images. The report captures actual floor ownership, capsule-width sweeps, the gate’s body-envelope projection and any blocker at the stopping point. [Replay launcher](../Scripts/verify_southeast_harbor_road.ps1) · [Continuation fixture](../Scripts/test_southeast_harbor_road.py)

```powershell
pwsh -NoProfile -File Scripts/verify_southeast_harbor_road.ps1 -Mode Replay `
    -ContinueArenaEntry -EditorExe $editor -WarmProfile $warmProfile `
    -ReadOnlyDdcRoot $sharedDdc `
    -ApprovedReport Saved/PlanVerification/ScalebornHarborArenaRoad-Apply-8a80a968.json
```

The approach and entry markers are at local XY `(6400, -1490)` and `(6400, -250)` cm. The 12.40 m route has 441 source probes at Z 1214.54–1216.00 cm with a maximum longitudinal grade of 0.40%. The replay checks the streamed gate and any props or walls at those coordinates. [Entrance terrain survey](../Saved/PlanVerification/SoutheastArenaEntranceSourceLane.json)

## Read-only authoring preflight

Run the preflight against the same installed map once the live continuation is recorded. It matches all 55 generated actors by exact label, source mesh or class, and authored anchor. It records material slots and collision, verifies the trial’s actual object references, and fingerprints every protected actor alongside the nine installed road poses. The report includes the inventory needed for a later protected-save comparison. [Preflight script](../Scripts/preflight_southeast_arena_assembly.py)

```powershell
pwsh -NoProfile -File Scripts/verify_southeast_harbor_road.ps1 -Mode ArenaPreflight `
    -EditorExe $editor -WarmProfile $warmProfile -ReadOnlyDdcRoot $sharedDdc `
    -ApprovedReport Saved/PlanVerification/ScalebornHarborArenaRoad-Apply-8a80a968.json `
    -ArenaPlan Saved/PlanVerification/SoutheastArenaAssemblyDryFit.json
```

Add `-PreviewArenaFit` to calculate the candidate in memory from the matched editor meshes. The report includes each role’s target position, actual wall-base support and adjoining radial seam overlap, the portal’s body-envelope projection, and the proposed floor reveal over the terrain. It checks the original scoped poses and the protected-actor fingerprint again after the calculation. The offline run of this calculation used the fingerprinted cooked buffers for ten assets. It returned 55 fitted roles, zero candidate body-envelope hits and 32 ring seams with at least 122.68 cm of projected radial overlap.

Editor58 repeated the fit in 14.55 seconds with all 55 live editor roles, 25 source asset fingerprints, the native trial references and 1,805 protected actors. All nine saved road poses matched exactly within the existing transform tolerances. The sand floor has a `WorldGridMaterial` placeholder in a spare asset slot. Its sole active LOD0 section uses the original `MI_Sand`. The candidate kept zero body-envelope intersections, 32 supported wall joins and every authored floor cutout. The fixture left the map fingerprint and scoped saves intact. [Editor preflight](../Saved/PlanVerification/ScalebornHarborArenaRoad-ArenaPreflight-52b9a1c2.json) · [Process and map receipt](../Saved/PlanVerification/ScalebornHarborArenaRoad-ArenaPreflight-52b9a1c2-receipt.json)

The wall kit uses `MI_Trim02_a` and adds `MI_Trim01` on the E variants. The gate uses both trim materials. The floor uses `MI_Sand`. The statues, torches, benches and flags keep their source material slots. Fit the new wall footings with the wall-base stone trim region and verify the atlas placement at the first seam before repeating it around both rings. Keep the foundation collision confined to the wall’s actual footprint. [Arena authoring](../Scripts/setup_southeast_coast.py)

Use a local floor copy built from the original Dynamic Mesh attributes and retain its authored cutouts. The cooked LOD0 has 21,256 triangles. A source terrain drape with a 1.5 cm bias and one quarter of the original scaled relief kept all 9,179 covered core samples 0.49–2.83 cm above the terrain. The original mesh has two cutout bands in the core. Its visible perimeter also varies around the circle. Review those edges and the inner footing in a live preview before choosing any extra infill. The original terrain remains the collision authority across the combat floor. [Drape source fit](../Saved/PlanVerification/SoutheastArenaSandDrapeSourceFit.json)

## Candidate fit by authored role

The map contains strings matching all 55 expected semantic actors. The source identifies each role, and the dry receipt includes the matching label, coordinates, collision policy and per-role support where applicable. Match duplicates by both asset and authored anchor. Cross-check actual actor identities and attachments in the live audit. [Arena authoring](../Scripts/setup_southeast_coast.py) · [Dry fit receipt](../Saved/PlanVerification/SoutheastArenaAssemblyDryFit.json)

| Group | Count | Candidate placement |
| --- | --- | --- |
| Outer and inner wall sectors | 34 | Retain the authored 20° rotations, source variants, scales and `BlockAll` collision. Keep sector 9 open. Use a common ring datum at Z 1216 cm and the existing −2 cm wall base offset. |
| Walk-in entrance | 1 | Keep `SM_MainEntrance`, local XY `(6400, -570)`, yaw 180°, scale `(0.37, 0.37, 0.55)` and `NoCollision`. Candidate root Z is 1213 cm. |
| Arena sand floor | 1 | Fit a local copy of the circular floor to the measured terrain. Carry over the original sand material and UVs and keep the floor collision disabled. |
| Statues, gate torches, sign, flags, benches and winner’s brazier | 10 | Ground the statues and benches individually. Keep the torches 138 cm and the sign 185 cm above their own ground. Preserve the wall-linked flag heights and original directions. Seat the brazier alongside its reward marker. |
| Opening sentries, trial, reinforcement posts, prize post and route markers | 9 | Keep the existing trial actor references and roles. Seat the trial and each post on its own terrain. Preserve the approach and entry XY and keep the sentries independent of static arena geometry. |

The actual cooked wall sectors occupy radii 14.57–16.10 m on the inner ring and 18.26–19.79 m on the outer ring. The sand floor spans approximately 29.5 m across and touches terrain at Z 1127.16–1216.00 cm. Its local conforming fit should retain the playfield outline and meet the inner wall footing. The original owner-5 mesh remains the walking and combat floor. The repaired road and its approach endpoint stay at their verified positions. [Source geometry and terrain measurements](../Saved/PlanVerification/SoutheastArenaAssemblyDryFit.json)

A wall base at Z 1214 cm needs up to 171 cm of outer-ring underfill and 110 cm of inner-ring underfill. The estimate uses 4,456 transformed wall-base vertex probes. Outer sector 16 varies by 97.17 cm within one segment. Keep the walls vertical and their seams at the original relative height. Use terrain-following stone plinths under the actual curved footprints with shared seam vertices and inspect sectors 13–16 first. The highest proposed embed is less than 3 cm. Keep the passage through sector 9 open through both rings and their footings. [Per-sector support receipt](../Saved/PlanVerification/SoutheastArenaAssemblyDryFit.json)

The gate footing is nearly level at Z 1215.04–1216.01 cm. Five capsule-width line projections through the cooked gate find the first intersecting triangle 55 cm above the measured walking floor at the old root Z 757 cm. With the candidate root at Z 1213 cm, the first intersection on each line moves to 511 cm above the floor. The measured approach supports the candidate at the existing grade. Verify that the actual streamed arch and its neighboring wall caps leave the body and camera clear. [Gate fit receipt](../Saved/PlanVerification/SoutheastArenaAssemblyDryFit.json)

## Reversible PIE preview

The opt-in preview verifies the saved map, source assets, scoped roles, trial links and protected actors against the passed editor preflight before it starts PIE. The temporary fit seats the original gate, preserves the authored wall sectors, fits two separate stone footings and keeps the open entrance sector. It drapes a copy of the original sand mesh, including its UVs and cutouts, with the original sand material and disabled collision. The trial and its route and round markers retain their native actor identities. The original opening sentries remain under native AI control.

The preview walks the same nine road tiles through the seated gate to the real Arena Entry marker. The report records the live trim collision witnesses, trial site floor ownership, unchanged protected actor fingerprint and the gate’s body clearance. Add `-Render` for the existing three road views plus two grounded arena views. Closing PIE discards the candidate. Headless Editor59 run `8121cf06` passed this preview: the original nine road meshes were crossed over 26.86 m, the rider passed the fitted gate to within 37.54 cm of Arena Entry, and all 25 body-envelope projections were clear. The outer footing registered five of six forward simple and complex collision witnesses; the inner footing registered six of six for both. All six trial and route sites resolved to the original owner-5 terrain. The protected editor and live actor fingerprints, map hash and isolated saves remained unchanged. A rendered visual review remains pending. [Headless preview](../Saved/PlanVerification/ScalebornHarborArenaRoad-ArenaPreview-8121cf06.json) · [Process receipt](../Saved/PlanVerification/ScalebornHarborArenaRoad-ArenaPreview-8121cf06-receipt.json). [Preview code](../Scripts/southeast_arena_authoring.py)

```powershell
pwsh -NoProfile -File Scripts/verify_southeast_harbor_road.ps1 -Mode ArenaPreview `
    -EditorExe $editor -WarmProfile $warmProfile -ReadOnlyDdcRoot $sharedDdc `
    -ApprovedReport Saved/PlanVerification/ScalebornHarborArenaRoad-Apply-8a80a968.json `
    -ArenaPlan Saved/PlanVerification/SoutheastArenaAssemblyDryFit.json `
    -ArenaPreflightReceipt Saved/PlanVerification/ScalebornHarborArenaRoad-ArenaPreflight-52b9a1c2.json
```

## Road and trial acceptance

1. Preserve the same nine paving meshes, material, collision state and saved poses. Repeat the 27 m walk, then reach within 40 cm of the actual Arena Entry marker with continuous native grounding and no staging move between the routes. Confirm visible clearance through the gate across the capsule envelope. Review the wall and footing seams and the readable sign from the grounded approach.
2. Confirm that all three original sentries remain on walkable support with their Shield, Charger and Archer roles. The trial uses a 1,750 cm three-dimensional proximity check and waits for all opening guards to be defeated. Keep its own ground datum at approximately Z 1209.83 cm. Exercise the opening round from ordinary player entry.
3. Confirm exactly two successful second-round spawns, one Shield and one Charger, at the existing posts with the native 96 cm spawn offset. Proposed post heights are Z 1215.49 cm and 1189.30 cm. At the original marker heights, the two intended spawn centers are about 359 and 333 cm below the measured terrain. Confirm both reinforcement capsules settle on the real floor before considering the round transition verified.
4. Confirm a single winners’ hearth appears at the actual prize post after both rounds, with the same resupply interaction and award. Seat the prize marker and its brazier at approximately Z 1205.25 cm. Check the current instance for duplicate rewards and repeat the approach after streaming out and back to verify geometry and references. Record any round-state behavior across reload directly from the game. [Native trial flow](../Source/Scaleborn/ScalebornArenaTrial.cpp)

Run the dedicated native reward fixture after the trial, posts and prize marker are seated. Provide the road-preservation receipt for the installed map fingerprint. This run seeds a fresh disposable PIE slot through native save and load, reproduces the same road and gate input, and checks the trial sites against the actual terrain before combat. It uses the normal rifle, reload, roll, movement and hearth keys. The report verifies +150 currency after the three opening sentries, two grounded reinforcement roles, +300 total after trial completion, and one hearth that restores health and the rifle magazine. The launcher verifies the final fixture save, the protected save hashes and the map fingerprint. [Arena reward driver](../Scripts/southeast_arena_reward.py)

```powershell
pwsh -NoProfile -File Scripts/verify_southeast_harbor_road.ps1 -Mode ArenaReward `
    -EditorExe $editor -WarmProfile $warmProfile -ReadOnlyDdcRoot $sharedDdc `
    -ApprovedReport $installedRoadReceipt
```

Use the installed continuation as the baseline for the candidate. Any later map save needs a fresh map fingerprint and a protected-actor comparison covering the road, harbor inn, pier and the rest of Southeast Coast.

For later authoring, save a verified copy of the exact original Southeast map under `Saved/PlanVerification/AssemblyOriginals` first. Give any generated floor and footing assets unique names under an arena-scoped project folder and retain their before-and-after digests. Preview the candidate using the preflight identities and the existing terrain and material packages. Require the same trial references and protected-actor fingerprints before saving the single Southeast map. A subsequent replay needs a receipt for the new map SHA that also verifies the preserved road poses.

## Prepared installation transaction

`Scripts/southeast_arena_apply.py` is a guarded authoring helper, not an installed change. Its entry point requires absolute paths in `SCALEBORN_ARENA_APPLY_ROAD`, `_DRY`, `_PREFLIGHT`, `_HEADLESS`, `_RENDERED`, `_REVIEW` and `_MANIFEST` (each name uses the full `SCALEBORN_ARENA_APPLY_` prefix). The manifest must be a fresh `SoutheastArenaApply-*.json` directly under `Saved/PlanVerification`. It requires the exact approved road, dry fit and preflight, both a passing headless preview and a passing five-view rendered preview, followed by visual review of those views. The review JSON contains `reviewed: true`, a nonempty `reviewed_by`, `rendered_receipt_sha256`, and `image_sha256` mapping all five view stems to their SHA-256 values. Both receipts must match the same current script digests. It reserves three new arena-scoped mesh packages, verifies that they did not previously exist, and makes a SHA-verified copy of the original map. It builds the sand from the original attributed mesh and both stone footings from the same preview geometry, checks their UV channels and source materials, then records each saved asset hash. Before saving the map it compares the 1,805 protected actors, nine road poses and native trial references. A transaction manifest records progress and identifies generated files if a write fails; recovery is an explicit inspection of that manifest and backup. The transaction is not exposed by the launcher and has not been exercised in Unreal. The pure guard passes offline negative tests for wrong receipts, preflight, assets, screenshot provenance and code. Installed replay, native rounds, reward and reload remain required after any future save.


The first two headless preview attempts both preserved the installed map and isolated saves. Run `b3d3d941` reached the streamed arena but found that `clear_material_ids` is not reflected in this editor. Run `04d1d92e` passed that step with the project’s reflected material-ID fallback, built the transient geometry, and then found that `get_root_component` is not reflected on `StaticMeshActor`. The authoring code now uses the existing `root_component` property. The subsequent headless run `8121cf06` passed the walking and collision acceptance gates described above. [First attempt](../Saved/PlanVerification/ScalebornHarborArenaRoad-ArenaPreview-b3d3d941.json) · [Second attempt](../Saved/PlanVerification/ScalebornHarborArenaRoad-ArenaPreview-04d1d92e.json)


The transaction records each reserved asset path before asking Unreal to create or save it. If a save raises an error, the journal records the current file presence and SHA-256 of all three reserved assets, the original map and its backup. Three injected partial-write tests exercised those branches against the installed script without running Unreal. The actual installation still needs a fresh headless replay, five matching Editor captures and their visual review.

## Targeted rail and compact rendered replay

The headless preview `8121cf06` found one missed footing ray at exactly 363°, on a generated shared rail; the other five outer and all six inner rays hit. The rendered attempt `29597d8a` reproduced that result and crossed the gate but the memory guard stopped the process after one frame. Both attempts preserved the map and isolated saves. The revised fixture tests the two sides of that rail with forward simple rays at 362.8° and 363.2°, and sweeps the rider-sized capsule across the rail. The sweep isolates the footing from the overlapping original wall and reports the ignored actor count; all three checks must hit the footing without initial overlap. These additional probes have not yet run.

The following commands use the same installed map, approved road and preflight as the earlier attempt. The second command uses normal D3D12 shading and camera at 960 × 540 through the opt-in compact preview; the ordinary 1280 × 720 behavior remains the default. Both commands retain the existing 24/28 GiB startup and 11/15 GiB runtime memory floors. The launcher now records sampled minimum and last physical and commit headroom, including the terminating sample. Capture size and the new probes require fresh passing headless and rendered receipts against the same current fixture hashes.

```powershell
pwsh -NoProfile -File Scripts/verify_southeast_harbor_road.ps1 -Mode ArenaPreview `
    -EditorExe $editor -WarmProfile $warmProfile -ReadOnlyDdcRoot $sharedDdc `
    -ApprovedReport Saved/PlanVerification/ScalebornHarborArenaRoad-Apply-8a80a968.json `
    -ArenaPlan Saved/PlanVerification/SoutheastArenaAssemblyDryFit.json `
    -ArenaPreflightReceipt Saved/PlanVerification/ScalebornHarborArenaRoad-ArenaPreflight-52b9a1c2.json

pwsh -NoProfile -File Scripts/verify_southeast_harbor_road.ps1 -Mode ArenaPreview -Render -CompactArenaPreview `
    -EditorExe $editor -WarmProfile $warmProfile -ReadOnlyDdcRoot $sharedDdc `
    -ApprovedReport Saved/PlanVerification/ScalebornHarborArenaRoad-Apply-8a80a968.json `
    -ArenaPlan Saved/PlanVerification/SoutheastArenaAssemblyDryFit.json `
    -ArenaPreflightReceipt Saved/PlanVerification/ScalebornHarborArenaRoad-ArenaPreflight-52b9a1c2.json
```

UE 5.9 source accepts `-asyncstaticmeshcompilationmaxconcurrency=1` and `-asynctexturecompilationmaxconcurrency=1`. These limit editor compilation concurrency without directly changing authored mesh or texture quality, but they have not been tested in this replay. The failed rendered run reached frame capture after streaming, so it is unknown whether compilation concurrency caused its memory pressure; restricting it may increase load time without reducing the later resident working set. The commands above leave these switches off.

## Post-save road preservation audit

The prepared read-only post-apply auditor is `Scripts/verify_southeast_arena_post_apply.ps1`. It requires the actual `SoutheastArenaApply-*.json` transaction from a later completed save, the exact original road, dry-fit and preflight receipts, and a fresh editor process. It checks the saved map and verified original-map backup, the original source assets and terrain, the 55 arena identities and trial links, the 1,805 protected actors, all nine road poses, and the three new static-mesh packages. It records asset hashes, triangle counts, material, UV-channel presence and collision settings. Its host receipt checks the process exit, map hash, inputs and isolated saves. This auditor and its future output have not yet been exercised in Unreal; UV-channel presence does not by itself prove that the saved UV coordinates match the transient preview.

After a successful audit, the existing `Replay` and `ArenaReward` modes accept its `ArenaRoadPreservation` report only when the linked host receipt and provenance validate. The original road Apply receipt remains tied to its original map hash and cannot authorize a changed map. Offline negative tests cover changed maps, reports, transactions, source assets and generated assets. An installed W passage, native two-round reward test, and streaming/reload checks remain necessary.

```powershell
pwsh -NoProfile -File Scripts/verify_southeast_arena_post_apply.ps1 `
    -EditorExe $editor -WarmProfile $warmProfile -ReadOnlyDdcRoot $sharedDdc `
    -TransactionManifest $arenaApplyManifest
```

## Normal-resolution split capture

A rendered preview may request exactly one of the five views with `-ArenaCaptureView`. Each invocation is still a full independent road, gate, grounding, protected-actor and 363° footing test, followed by one normal 1280 × 720 D3D12 capture. This option does not change default five-frame behavior or any watchdog threshold. It is intended to exit after one image instead of retaining resources across all five; it has not yet been run and may still hit the memory guard.

Use a fresh headless receipt and five successful individual rendered reports from the same unchanged editor binary, project module, map and script hashes. Under the F: scoped environment, run the ordinary headless command above, then invoke the same command with `-Render -ArenaCaptureView` and each of these names: `harbor_cobblestones`, `turning_junction`, `arena_approach`, `arena_portal`, and `arena_sand_and_inner_trim`. Do not pass `-CompactArenaPreview` for this aggregate. Preserve each printed report path.

```powershell
& 'F:/ScalebornWork/Invoke-ScalebornWork.ps1' {
    pwsh -NoProfile -File Scripts/verify_southeast_harbor_road.ps1 `
        -Mode ArenaPreview -Render -ArenaCaptureView arena_portal `
        -EditorExe $editor -WarmProfile 'F:/ScalebornWork/Temp/ScalebornSoutheastPierReload-595a6a5f' `
        -ReadOnlyDdcRoot 'F:/ScalebornDDC' `
        -ApprovedReport Saved/PlanVerification/ScalebornHarborArenaRoad-Apply-8a80a968.json `
        -ArenaPlan Saved/PlanVerification/SoutheastArenaAssemblyDryFit.json `
        -ArenaPreflightReceipt Saved/PlanVerification/ScalebornHarborArenaRoad-ArenaPreflight-52b9a1c2.json
}
```

After all five pass, run `Scripts/southeast_arena_capture_aggregate.py --project <absolute-project> --headless <headless-report> --report <view-report>` with five separate `--report` arguments and a new `--output` path named `SoutheastArenaPreviewAggregate-*.json` directly under `Saved/PlanVerification`. It revalidates every process receipt, protected snapshot, staged pose, source asset, script and binary hash, native passage and collision evidence, grounded camera, and PNG chunk integrity. It records both file and decoded-pixel hashes. The apply guard repeats that validation when consuming the aggregate and still requires a separate visual review record bound to the aggregate and all five image file hashes. Synthetic tests reject missing views, altered reports or pixels, changed candidates or binaries, failed host receipts and lower-resolution frames. The historical partial images are not aggregate evidence.

## Serial asset-compilation experiment

`-ArenaSerialAssetCompilation` is an opt-in for `ArenaPreview` only. It requests static-mesh and texture compilation concurrency of one and explicitly sets `Editor.AsyncStaticMeshPlayInEditorMode` to zero. The fixture confirmed all three settings in the headless run, which passed its real road walk, gate, and footing checks. The normal DirectX 12 portal pass stopped at 14.69 GiB of free commit while CastleTown was streaming. The host recorded up to 19.16 GiB of editor-process private memory, and the run produced no portal image. Texture mip readiness and rendered acceptance remain open. [Headless receipt](../Saved/PlanVerification/ScalebornHarborArenaRoad-ArenaPreview-8e5f3630-receipt.json) · [Rendered memory samples](../Saved/PlanVerification/ScalebornHarborArenaRoad-ArenaPreview-90afa1b8-receipt.json)

Use the same option and unchanged script/binary inputs for the fresh headless run and every split rendered view. The aggregator rejects mixed settings. Exact F-scoped first two commands, with the renderer executable and warm profile used for the prior run:

```powershell
& 'F:/ScalebornWork/Invoke-ScalebornWork.ps1' {
    pwsh -NoProfile -File Scripts/verify_southeast_harbor_road.ps1 `
        -Mode ArenaPreview -ArenaSerialAssetCompilation `
        -EditorExe 'C:/Program Files/Epic Games/UE_5.9/Engine/Binaries/Win64/UnrealEditor.exe' `
        -WarmProfile 'F:/ScalebornWork/Temp/ScalebornSoutheastPierReload-595a6a5f' `
        -ReadOnlyDdcRoot 'F:/ScalebornDDC' `
        -ApprovedReport Saved/PlanVerification/ScalebornHarborArenaRoad-Apply-8a80a968.json `
        -ArenaPlan Saved/PlanVerification/SoutheastArenaAssemblyDryFit.json `
        -ArenaPreflightReceipt Saved/PlanVerification/ScalebornHarborArenaRoad-ArenaPreflight-52b9a1c2.json
}
& 'F:/ScalebornWork/Invoke-ScalebornWork.ps1' {
    pwsh -NoProfile -File Scripts/verify_southeast_harbor_road.ps1 `
        -Mode ArenaPreview -Render -ArenaCaptureView arena_portal -ArenaSerialAssetCompilation `
        -EditorExe 'C:/Program Files/Epic Games/UE_5.9/Engine/Binaries/Win64/UnrealEditor.exe' `
        -WarmProfile 'F:/ScalebornWork/Temp/ScalebornSoutheastPierReload-595a6a5f' `
        -ReadOnlyDdcRoot 'F:/ScalebornDDC' `
        -ApprovedReport Saved/PlanVerification/ScalebornHarborArenaRoad-Apply-8a80a968.json `
        -ArenaPlan Saved/PlanVerification/SoutheastArenaAssemblyDryFit.json `
        -ArenaPreflightReceipt Saved/PlanVerification/ScalebornHarborArenaRoad-ArenaPreflight-52b9a1c2.json
}
```

## Disposable candidate map

An isolated Editor process mounted the external F: content plugin and saved `/ScalebornArenaCandidate/Maps/LV_SoutheastCandidate`. The transaction verified 51 fitted actors, three generated mesh packages, the same-level trial references, all nine road panels, and the original signatures for 1,805 protected actors. The production map and 25 checked source assets retained their fingerprints. [Candidate authoring receipt](F:/ScalebornWork/Temp/ScalebornArenaCandidateDraft/candidate-authoring.json) · [Host receipt](F:/ScalebornWork/Temp/ScalebornArenaCandidateDraft/candidate-authoring-host.json)

A fresh Editor process reopened the saved map and passed the actor, trial, road and mesh metadata audit. The original digest differed for all three generated meshes. A follow-up matched all 26,704 source-model triangles one-to-one, with identical UV0 and winding and at most 0.00049 cm of vertex position difference. This check covers the three saved generated mesh packages. Cooking, packaged collision and normal DirectX 12 views remain open. Both audits preserved the production map and candidate packages. [Triangle comparison](F:/ScalebornWork/Temp/ScalebornArenaColdAuditV4/run-f008c340188749a1b5a1c66bc17c4d8c/audit.json) · [Host receipt](F:/ScalebornWork/Temp/ScalebornArenaColdAuditV4/run-f008c340188749a1b5a1c66bc17c4d8c/host.json)

The candidate add-on needs a release development registry from its exact base cook. The available development registries differ from the checksum in the earlier integrated cook log. A separate F: release cook reached 686 of 17,118 packages before the host stopped it at 14.23 GiB of free commit. The attempted cook included SM5 shader variants. The prior successful DirectX 12 cook excluded those variants. The production map, original save and existing staged executable and container index matched their pre-run fingerprints. [Cook log](F:/ScalebornWork/Temp/ScalebornArenaRelease-dfd3ee48/Logs/Cook-commandlet.log) · [Memory receipt](F:/ScalebornWork/Temp/ScalebornArenaRelease-dfd3ee48/watchdog-result.json) · [Protection checks](F:/ScalebornWork/Temp/ScalebornArenaCookDraft/fresh-release-host-dfd3ee48.json)

The retry uses fresh release outputs, copies the closed discovery cache, and reads the previous run's derived-data cache without writing to it. It limits static mesh and texture compilation to one task at a time and restores the prior DirectX 12 shader-format selection. Unreal's commandlet log and writable cache are both inside the retry workspace. The candidate add-on cook will verify the retry's release registry checksum and staged containers before using them. [Retry workspace](F:/ScalebornWork/Temp/ScalebornArenaRelease-bea0829e)

The second release attempt reached 17,364 of 17,365 cooked packages. The host stopped its processes when remaining commit fell to 14.81 GiB. The terminal workspace has partial cooked data and shader cache files. The release registries, package-store manifest, and staged container are still required. The host receipt verified the production map, save, and prior staged executable and index. [Second cook log](F:/ScalebornWork/Temp/ScalebornArenaRelease-bea0829e/Env/AutomationToolSaved/Cook-2026.12.02-15.41.52.txt) · [Memory receipt](F:/ScalebornWork/Temp/ScalebornArenaRelease-bea0829e/watchdog-result.json) · [Protection checks](F:/ScalebornWork/Temp/ScalebornArenaCookDraft/fresh-release-host-bea0829e.json)

NTFS compression reduced the second attempt's closed cooked output from 49.71 GiB to 34.62 GiB allocated, recovering 15.09 GiB on F:. All 41,815 files retained their relative paths and lengths, and the sampled SHA-256 values matched. The retry still needs a completed cook and its registry. [Compression receipt](F:/ScalebornWork/Temp/ScalebornCookCompression-9c1ae3f1/compression-receipt.json)

In the first scoped candidate cook, Unreal mounted the external plugin and built the sand and both fitted footing meshes. The last logged count was 4,210 of 15,537 packages. The host stopped the process after a transient drop in C drive free space and the final registry was absent. A four-package follow-up completed with zero errors and five warnings. Its lowest sampled C drive reading was 15.14 MiB below baseline. Unreal wrote the four cooked packages and their sidecars into the disposable external plugin clone. The original candidate assets matched their earlier hashes. The recovery receipt locates the cooked files and matches the script-object file to the earlier base cook. The package-store manifest contains empty file paths for these four entries, so the runtime container needs a cook whose output paths fall inside its sandbox. [Four-package cook receipt](F:/ScalebornWork/Temp/ScalebornArenaTargetCook-3a5a661e/scoped-cook-receipt.json) · [Cooked payload recovery](F:/ScalebornWork/Temp/ScalebornArenaCookDraft/payload-recovery-evidence.json) [Scoped watchdog receipt](F:/ScalebornWork/Temp/ScalebornArenaScopedCook-7e49df15/watchdog-result.json)

A new cook with a temporary project-local plugin finished all four packages with zero errors and six warnings. The engine Compact Binary reader mapped all four headers and three bulk chunks to their actual cooked files. The source clone was archived on F, and sampled free space on C stayed within 23.23 MiB of its starting value at its lowest reading. The diagnostic IoStore stage listed four export chunks, three bulk chunks, and a container header. Its map has package ID 0x43E975651337C09F. [Cook receipt](F:/ScalebornWork/Temp/ScalebornArenaTargetCook-74e891d3/scoped-cook-receipt.json) · [Typed manifest](F:/ScalebornWork/Temp/ScalebornArenaTargetCook-74e891d3/packagestore-typed-check.json) · [Container listing](F:/ScalebornWork/Temp/ScalebornArenaPayloadStage-6a9b2fd3/container-list.csv)

Win64 DirectX 12 mounted that container with the protected base and streamed the candidate by its plugin path. The loaded map matched all 55 roles and the arena trial references. It passed all 48 entry capsule sweeps and had zero gate intersections across 25 body-envelope rays. The static outer-footing check stopped the replay before walking or screenshot capture. Its point of failure within the footing check still needs a trace. [Native map receipt](F:/ScalebornWork/Temp/ScalebornPackagedArenaCandidate-e2bd84c1/Saved/PlanVerification/ArenaCandidate/arena-candidate.json) · [Mount and protection receipt](F:/ScalebornWork/Temp/ScalebornPackagedArenaCandidate-e2bd84c1/host.json)

The follow-up rail trace found that both inner height probes hit outer wall 14 at Z 1832.37 cm. A direct trace against the exact persistent terrain returned Z 1094.17 and 1092.03 cm with an upward normal Z of 0.9869. These heights matched the editor survey. The fixture now uses the terrain component to measure rail height and records both hits for diagnosis. Its rail rays, capsule sweep, entry survey, and real walking checks retain their scene collision. [Native rail trace](F:/ScalebornWork/Temp/ScalebornPackagedArenaCandidate-6e5932b0/Saved/PlanVerification/ArenaCandidate/arena-candidate.json)

The next packaged replay passed both rail ray tests and the capsule sweep. The capsule hit at radius 1961.49 cm with a radial normal dot of 0.999962. Scarlett walked 39.30 m with 183 grounded samples and all five native camera views saved at 1280 × 720. The portal opening and interior sand are visible. The packaged cobblestones appear angular and expose more grass than the same approach in the earlier editor replay. A nearby statue also shows faceted geometry. The packaged run used D3D12 SM6. Mesh-specific render data, installed-map parity, and the two-round reward remain open. [Packaged geometry and views](F:/ScalebornWork/Temp/ScalebornPackagedArenaCandidate-89ac6d21/Saved/PlanVerification/ArenaCandidate/arena-candidate.json) · [Packaged road](F:/ScalebornWork/Temp/ScalebornPackagedArenaCandidate-89ac6d21/Saved/PlanVerification/ArenaCandidate/harbor_cobblestones.png) · [Earlier editor road](../Saved/PlanVerification/ScalebornHarborArenaRoad-Replay-10aff429-frames/harbor_cobblestones.png)

A second cold Win64 run repeated the walk and all five views with a render-state probe. At each view, all 120 surveyed cobblestone components had valid Nanite data and active Nanite scene proxies. Two Demonic Village statues also used Nanite proxies. The surveyed Arena and Messenger statues used ordinary static-mesh proxies. The coarse appearance of the cobbles cannot be attributed to a fallback proxy on these components. The probe records the configured cobblestone material and static-mesh LOD residency. Nanite clusters drawn in each frame and a matched editor proxy record remain open. [Packaged render survey](F:/ScalebornWork/Temp/ScalebornPackagedArenaCandidate-5a2bad45/Saved/PlanVerification/ArenaCandidate/arena-candidate.json) · [Host and protection receipt](F:/ScalebornWork/Temp/ScalebornPackagedArenaCandidate-5a2bad45/host.json)

The Win64 Development target compiled and linked the packaged Arena candidate selector and two-resident replay into the same executable. The build archived this binary and the previous native executable separately and verified the protected staged executable by SHA-256. The build records native code availability. The current mounted replay and remaining outer-footing check are recorded above. [Win64 build receipt](F:/ScalebornWork/Temp/ScalebornArenaCarrierBuild-6fcc0b7d/carrier-build.json)

The combat-enabled Win64 replay repeated the geometry checks, walked 39.31 m on the candidate, and saved all five views. It found the isolated campaign and initialized the currency baseline. The first Period input did not leave the rifle equipped before the readiness window closed. No shot or trial round was verified. The next fixture revision will record input readiness before the key press and retain real equip input. [First combat replay](F:/ScalebornWork/Temp/ScalebornPackagedArenaCandidate-243e5418/Saved/PlanVerification/ArenaCandidate/arena-candidate.json) · [Host and protection receipt](F:/ScalebornWork/Temp/ScalebornPackagedArenaCandidate-243e5418/host.json)

The next Win64 run loaded the expected Lever Rifle with five rounds and 25 in reserve. The first Period input equipped it. Eight normal fire attempts consumed five rounds, and four attempts recorded lower opponent health. Scarlett also took damage. The run then stopped while waiting for the rifle to reload in round one. The report cannot distinguish an interrupted or rejected reload from an animation fault. The next fixture records readiness, ammunition and active animation during bounded normal R retries. Neither round completion, the reward, nor the grounded return was verified. [Combat replay](F:/ScalebornWork/Temp/ScalebornPackagedArenaCandidate-34539e6b/Saved/PlanVerification/ArenaCandidate/arena-candidate.json) [Host and protection receipt](F:/ScalebornWork/Temp/ScalebornPackagedArenaCandidate-34539e6b/host.json)

The next packaged replay observed three complete reloads from normal R input. Each started on the first press, played the authored rifle reload, and transferred five rounds. The three ready times were 2.221, 2.209, and 2.237 seconds. Scarlett fired 12 rounds with 10 recorded hits in round one, and the queued save carried the +150 currency reward. Two grounded reinforcements appeared. Round two had eight shots with a recorded reduction in enemy health, then the fixture stopped because it had no qualifying enemy animation witness. Recovering that witness, the round-two reward, the hearth and the grounded return remain open. The packaged road image still shows angular paving and gaps where the earlier Editor image shows rounded cobbles. [Native combat report](F:/ScalebornWork/Temp/ScalebornPackagedArenaCandidate-ed1dd4a3/Saved/PlanVerification/ArenaCandidate/arena-candidate.json) [Host receipt](F:/ScalebornWork/Temp/ScalebornPackagedArenaCandidate-ed1dd4a3/host.json) [Packaged road image](F:/ScalebornWork/Temp/ScalebornPackagedArenaCandidate-ed1dd4a3/Saved/PlanVerification/ArenaCandidate/harbor_cobblestones.png)

The next reinforcement-instrumented build stopped earlier in round one. The rifle had zero loaded rounds and 25 in reserve. The first two R presses started the rifle reload, then incoming hits moved Scarlett into hit and knockdown animations before the ammunition transfer. The third press was followed immediately by a punch reaction. All three attempts left the reserve unchanged. The report preserves the input, animation, ammunition and health timeline, with protected inputs verified by the host. This run did not reach the reinforcement observation. [Native reload sequence](F:/ScalebornWork/Temp/ScalebornPackagedArenaCandidate-9789e5bb/Saved/PlanVerification/ArenaCandidate/arena-candidate.json) [Host receipt](F:/ScalebornWork/Temp/ScalebornPackagedArenaCandidate-9789e5bb/host.json)

The following Win64 replay used normal movement to make room for the next reload. The rifle transferred five rounds from reserve through the authored reload. The candidate retained all five views and 39.30 m of grounded approach. Round one registered ten hits and a saved +150 reward, then spawned two grounded reinforcements. Round two registered nine hits and brought the saved total to +300. The arena recorded the Shield guard deploying its shield. The nearby prize hearth prompt and E interaction restored health from 1,858 to 2,100 and the magazine from two to five; the queued save retained the restoration. Scarlett then crossed the gate and returned grounded in the same world. The isolated host verified its protected inputs. The five views still need matched Editor review, and the installed and cold-reload replays remain open. [Native two-round report](F:/ScalebornWork/Temp/ScalebornPackagedArenaCandidate-3ea6c0a4/Saved/PlanVerification/ArenaCandidate/arena-candidate.json) · [Diagnostic evidence and frame hashes](F:/ScalebornWork/Temp/ScalebornPackagedArenaCandidate-3ea6c0a4/combat-evidence.json) · [Host receipt](F:/ScalebornWork/Temp/ScalebornPackagedArenaCandidate-3ea6c0a4/host.json)

The V7 harbor image still shows broad grass gaps and angular cobblestone faces in the foreground. The earlier Editor image shows rounder paving and more continuous coverage. The two 1280 × 720 frames have effectively the same recorded camera position and rotation. The packaged report records a 90° FOV, and the Editor report does not record FOV or exposure. The visual gap remains unresolved. [Earlier Editor image](../Saved/PlanVerification/ScalebornHarborArenaRoad-Replay-10aff429-frames/harbor_cobblestones.png) · [V7 packaged image](F:/ScalebornWork/Temp/ScalebornPackagedArenaCandidate-3ea6c0a4/Saved/PlanVerification/ArenaCandidate/harbor_cobblestones.png)

The fresh single-view Editor preview reproduced the continuous rounded paving at 1280 × 720. Its memory guard stopped the process during shutdown after the screenshot and quit command. This frame establishes the visible difference for the current source and the older package. It cannot qualify the installation transaction. The render survey now records Nanite source triangle counts, cluster and page counts, bulk payload presence and relevant console settings. These fields identify the loaded resource alongside the active proxy. [Fresh Editor frame](../Saved/PlanVerification/ScalebornHarborArenaRoad-ArenaPreview-9e4cf1b4-frames/harbor_cobblestones.png) · [Host receipt](../Saved/PlanVerification/ScalebornHarborArenaRoad-ArenaPreview-9e4cf1b4-receipt.json)
