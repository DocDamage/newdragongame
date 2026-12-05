# Surface verification

The Editor36 surface reports verify ten physical contact sections, seven boundaries, a continuous 20.71 m gravel walk and the loose volcanic slide. The verification workspace had Git base `fee0d4354e7d` plus the working implementation and UE build `5.9.0-60351404+++UE5+Release-5.9`. The [surface pilot inventory](../Surface%20Pilot.md) lists the source scans and these measurements. Use the same project build and generated packages for the comparisons below.

The original pack scenes are available locally as `/Game/PirateIsland/Levels/Pirate_Island` and `/Game/DynamicDesertSlide/Level/L_Overview`. Capture their original authored presentation in those editor maps. The fixed view pairs below show the original Scaleborn conversion and the current pilot in the same playable lighting. The supplied plans do not identify a specific advertising capture for these terrain examples.

## Editor setup

Run these commands in PowerShell with no other editor session or cook active. Each run gets a fresh profile. If the completed Tidemark verification profile is available, reuse only its asset registry caches to shorten startup.

```powershell
$project = 'F:/dev/Scaleborn - Dragon Rider Game/ScalebornUnreal'
$editor = 'C:/Program Files/Epic Games/UE_5.9/Engine/Binaries/Win64/UnrealEditor-Cmd.exe'
$verification = "$project/Saved/PlanVerification"
$registryCache = "$verification/ScalebornTidemarkVerification-6cda3f3c/Intermediate"

function Invoke-SurfaceEditor {
    param([string]$Script, [string]$Label, [string]$Rhi = '-d3d12')
    $token = [Guid]::NewGuid().ToString('N').Substring(0, 8)
    $profile = "$verification/ScalebornSurfaceVerification-$Label-$token"
    $intermediate = New-Item -Path "$profile/Intermediate" -ItemType Directory -Force
    foreach ($entry in 'CachedAssetRegistryDiscovery.bin', 'CachedAssetRegistry') {
        $source = Join-Path $registryCache $entry
        if (Test-Path -LiteralPath $source) {
            Copy-Item -LiteralPath $source -Destination $intermediate.FullName -Recurse
        }
    }
    $bootstrap = "$profile/RunSurfaceProbe.py"
    $env:SCALEBORN_SURFACE_SCRIPT = "$project/Scripts/$Script"
    @'
import os
import runpy
import unreal

unreal.EditorPythonScripting.set_keep_python_script_alive(True)
runpy.run_path(os.environ["SCALEBORN_SURFACE_SCRIPT"])
'@ | Set-Content -LiteralPath $bootstrap -Encoding UTF8
    $launchArgs = @(
        "`"$project/Scaleborn.uproject`""
        '/Engine/Maps/Entry'
        "-ExecutePythonScript=`"$bootstrap`""
        "-UserDir=`"$profile`""
        "-abslog=`"$verification/$Label-$token.log`""
        '-DDC=(InstalledProjectPak,InstalledEnginePak,InstalledLocal)'
        '-ini:Game:[/Script/CometforgeNPC.CometforgeSettings]:bAutoStart=False'
        '-unattended', '-nop4', '-nosplash', '-nosound', '-windowed', '-ResX=1280', '-ResY=720', $Rhi
    )
    $process = Start-Process -FilePath $editor -ArgumentList $launchArgs -PassThru -Wait -WindowStyle Hidden
    if ($process.ExitCode -ne 0) { throw "Editor exit $($process.ExitCode) for $Label" }
}
```

## Fixed views and slide effects

```powershell
$env:SCALEBORN_CAPTURE_SURFACE_PILOT = '1'
$env:SCALEBORN_SURFACE_EXPOSURE_EV = '0'
$env:SCALEBORN_SURFACE_SLIDE_REGION = 'all'
$env:SCALEBORN_WALK_VOLCANIC_APPROACH = '1'
Invoke-SurfaceEditor 'test_coast_surface_pilot.py' 'ExactSourceSurfaceRender'
```

Check `Saved/PlanVerification/surface_pilot_render_all.json` for a passing result and `Saved/PlanVerification/SurfacePilotViews` for each paired PNG. Both sides of each pair use the same camera transform, 70° FOV, 1280 × 720 capture, manual exposure and paused scene time. The comparison swaps the reference mesh, hides the added volcanic dressing for the original view and restores those scene changes before resuming play. The beach captures wet and dry sand at boot, walking, mounted and overhead camera heights, plus the edge where dune sand reaches vegetation. The volcanic views cover the gravel approach, burn dressing, ash and volcanic sand, and the edge of cooled lava. Slide views record the active spray material during traversal.

Check surface legibility at the recorded distances, projection at the decal edges, grass atlas contrast, normal strength, close tiling and distant mip appearance. Mounted and overhead camera heights are stationary reference views. Review actual mounted movement and footstep audio in separate gameplay runs.

Editor39 produced 20 matched fixed views and four slide captures on the RTX 3060. The render targets were 1280 × 720 and the active PIE viewport was 1010 × 310. All four slide trials entered and restored the original walking slope limit. The volcanic walk measured 20.77 m with 13 gravel-foot contacts, 20 dressing actors and six grass decals. The Cascade renderer rejected the ash material on the active particle proxy. The selected spray name therefore verifies the gameplay selection, and ash spray rendering remains open for that run. The archived report and images are `Saved/PlanVerification/surface_pilot_render_all_editor39.json` and `Saved/PlanVerification/SurfacePilotViewsEditor39`.

Editor40 repeated the beach pairs after the material refresh and captured one ash slide. The near walking view regained warm ripples and added visible grain and damp sheen. The ash slide peaked at 787 cm/s and restored the original 44.765° floor limit. The first renderer error did not recur. The same-camera spray mask used the actual active Cascade component and recorded some pixel changes by the boots and wake. A distinct plume is difficult to see in those images. The report is `Saved/PlanVerification/surface_pilot_render_VolcanoLand.json` and the images are in `Saved/PlanVerification/SurfacePilotViews`.

## Continuous shore walk

The rendered `TidemarkShore` runs under `Saved/PlanVerification/routes/TidemarkShore/GradeOn` followed the same start and destination. Both reached the hearth approach and stayed grounded. `SurfaceOff` reached 128.6 cm from the destination with 116 sampled frames. `SurfaceOn` reached 154.8 cm with 126 sampled frames. Their `contact_trace.json` files record the actual floor package, physical material, and FootstepKit events.

All 116 original floor probes returned the default physical material. The pilot reported 125 dry-sand probes and one wet-sand probe. FootstepKit classified 66 original and 53 pilot events as Sand. Both selected the installed Stone walking MetaSound, which is the fallback for an absent Sand walk cue in the owned set. The pilot run's first FootstepKit contact occurred after the rider reached dry sand.

The later bidirectional contact fixture traversed 7.30 m from wet to dry and 7.28 m from dry to wet. It observed a single live ScarlettFootsteps component with `bPlaySounds=true`. The UE WASAPI mixer initialized a 48 kHz device. The hidden editor started with application muting, then the process set and verified `au.DisableAppVolume=1` before either crossing. All 12 events used project cues.

| Walk | Observed action | Cue selection |
| --- | --- | --- |
| Wet to dry | 1 Land | 1 WetSand Run |
| Wet to dry | 2 Sneak | 2 WetSand Walk |
| Wet to dry | 4 Walk | 1 WetSand Walk, 3 Sand Walk |
| Dry to wet | 5 Walk | 2 WetSand Walk, 3 Sand Walk |

The original Stone aliases for landing and sneaking disappeared after the project sound-set asset began using its built-in same-surface action fallbacks. See `Saved/PlanVerification/surface_pilot_play_none_shore_footsteps_editor41.json`. The event log verifies selected cues. A later audio-enabled replay recorded all 14 contacts through the same owner during two 7.32 m crossings. It exercised Walk, Sneak, Land and Scuff. The corresponding Unreal game master recording is `Saved/PlanVerification/ScalebornSurfaceVerification-ShoreFootsteps-388b912d/Saved/BouncedWavFiles/ScalebornShoreFootsteps-2554d7a0.wav`. The recording is 5.973 seconds of non-silent stereo PCM at 48 kHz and 16 bits. It includes the other game sounds on the master mix. See `Saved/PlanVerification/surface_pilot_play_none_shore_footsteps.json` for the cue events and WAV metadata.

The original sand has more visible warm ripples in the gameplay views near the start of the walk. The Editor39 pilot has finer, paler grain that reads flatter in that framing. The dune closeup retains a charcoal ground and pale flecks in both versions. The volcanic pilot shows its gravel band and individual pebbles in the close views. The corrected beach material is covered by the material-only refresh in the [surface pilot inventory](../Surface%20Pilot.md).

The paired captures also exposed oversized skeletal geometry. In the paused Editor40 Tidemark view, hiding skeletal meshes removed both shapes. Component-specific masks identified the laced boot as the `Shepherd_Rigged` mesh on the Pirate Beach resident and the adjacent green shape as its local `Orc_Raider` mesh. Their active bounds measured approximately 148 × 125 × 189 m and 178 × 143 × 173 m. The rest of the route geometry stays in view across the mask comparisons. The movement and lighting evidence remains under `Saved/PlanVerification/routes/TidemarkShore/RenderOverheadOwners`.

A separate live replay recorded Tidemark's active `A_GatherIdle` at 2.1456 seconds and the local Orc's `A_Walking` at 0.8559 seconds at the boot checkpoint. The actor component scales were 97.78 and 107.65, respectively. At the path-center checkpoint the resident was still idling and the Orc had switched to its own `A_GatherIdle`. Both still had oversized animated bounds. A sequence audit found mismatched local `Hips` translation and scale on the affected tracks in raw and compressed poses. The grounded walk and animations are recorded under `Saved/PlanVerification/routes/TidemarkShore/RenderOverheadClips`.

The repair adjusted 25 sequence root tracks across those two rigs. The same rendered checkpoints showed the resident at 94.3 cm maximum half-extent and the Orc under 94.4 cm. Both retained their original component scales. The boot, green mesh and broad shadow disappeared. The replay stayed grounded and reached 162.9 cm from the hearth. See `Saved/PlanVerification/routes/TidemarkShore/RenderOverheadRegression` for the two views and exact active sequence paths.

## Lanternrock approach

The Editor41 headless route stayed grounded along the existing approach and reached 12.8 cm from the doorway after 2.718 game seconds. Twenty camera and collision samples showed no oversized live skeletal bounds. The final frame-center and upper-center hits reached the destination site geometry. Camera and rider upward rays were clear at the endpoint. Review the actual rendered approach when checking the earlier mid-route obstruction, since this run collects collision and bounds. See `Saved/PlanVerification/routes/Lanternrock/OverheadDiagnostic`.

## Footprints and slide tracks

Dry sand, ash and volcanic sand use projected contact decals. The game places each mark using the contact normal and world location. The implementation caps the decal list at 80 entries and configures an 18-second visible period, 9-second fade and destruction at 28 seconds. The coast terrain mesh and its collision remain fixed. The original gameplay target for physical deformation remains unresolved.

The contact fixture shares the shore, gravel and ash gameplay paths. Set `SCALEBORN_VERIFY_CONTACT_MARKS=1` and `SCALEBORN_SURFACE_SLIDE_REGION=VolcanoLand` for the full run. Use `SCALEBORN_CONTACT_MARKS_STAGE=shore` and `SCALEBORN_SURFACE_SLIDE_REGION=none` for the shore with expiry. Use `SCALEBORN_CONTACT_MARKS_STAGE=pair` with the same slide setting for the isolated dry pair, or `SCALEBORN_CONTACT_MARKS_STAGE=volcano` with the ash slide for gravel and regional unload. Each stage writes its own report and saves checkpoints. The fixture compares live decal projections and sizes with actual FootstepKit contacts, including a native same-tick left/right pair. It checks wet and gravel controls, waits for the fade and expiry, and records active ash marks before and after VolcanoLand fully unloads. Rendered evidence includes `Saved/PlanVerification/SurfacePilotContactMarks/dry_foot_contacts.png` and `Saved/PlanVerification/SurfacePilotViews/slide_VolcanoLand_Ash.png`.

The Editor43 shore case matched all nine eligible dry marks to their actual foot role, planted location and impact normal. It observed six wet contacts with zero marks. The native same-tick pair reproduced a dropped left print. Both contacts had world time 11.263296 seconds and separate planted points, and only the right stamp was created. The fresh stamp was still live near 27 seconds. All ten tracked marks had expired after 28.258 seconds. See `Saved/PlanVerification/surface_pilot_play_none_contact_marks_shore_before_bridge.json`.

The Win64 FootstepKit bridge delivers each planted event to the mark component. On Editor44, the rider's movement floor matched the dry sand trace at a 2.154 cm capsule floor gap. The native left and right contacts shared world time 5.207751 seconds. Both produced one correctly handed 5 × 7.2 × 14 cm mark at the exact planted position, with the projection axis opposite the floor normal. Both survived the 27-second fade check and were gone after 28.257 seconds. The report is `Saved/PlanVerification/surface_pilot_play_none_contact_marks_pair_editor44.json`. The Editor44 volcanic run walked 20.715 m on gravel, captured 13 gravel contacts and created zero marks. The actual ash slide lasted 1.765 seconds and peaked at 783.1 cm/s. All 23 grooves matched the ash hit position, normal, size and fade settings. VolcanoLand was already out of streaming range at the selected ash slope, so this run did not observe the level unloading. See `Saved/PlanVerification/surface_pilot_play_VolcanoLand_contact_marks_volcano_editor44.json`.

The isolated `SCALEBORN_CONTACT_MARKS_STAGE=lifecycle` variant uses the safe ash point that had already passed the active-encounter check. It requires the region and matching native movement floor to be present when the paired events occur. It checks for full stream removal before the mark lifetime ends and records the mark identities again at fade and expiry.

The lifecycle run confirmed live `PM_SB_Ash` and two exact planted decals with VolcanoLand visible. The level reached `out of range` 1.256 seconds after the fixture left. Both decals stayed on the persistent terrain through the unload and the 27-second fade observation. Both were gone 28.260 seconds after their native event. The coast keeps its bounded visual marks until expiry during regional scenery unload. See `Saved/PlanVerification/surface_pilot_play_none_contact_marks_lifecycle_verified.json`.

### Rendered dry-sand patch

`scaleborn.Surface.RenderedTrackPatch` enables a Win64 Development pilot on a single 2 × 2 m patch of the actual Pirate Beach start. It is disabled by default. The 6,561-vertex surface follows the shore sand's geometry and material. It accepts the existing planted left and right events within its bounds. The patch retains the original gameplay floor and has no collision of its own.

Editor52 captured the 128 × 128 scene depth at rest, after each planted foot, during fade, and at expiry on the RTX 3060 in DirectX 12. The resting patch covered all 16,384 samples. The first and second feet deepened 93 and 95 pixels for 188 combined, with 1.36 cm maximum depth. At 22.51 game seconds, 144 pixels had moved toward rest and 137 still retained some depth. At 28.08 seconds every pixel matched rest and the native live-stamp count was zero. The gameplay floor stayed at Z 691.510 cm on the exact same component, normal and sand physical material throughout. [Depth and collision report](../../Saved/PlanVerification/RenderedTrackPatch-af98c057/RenderedTrackPatch/render_depth_proof_af98c057.json) · [Editor fixture](../../Scripts/verify_rendered_track_patch.py)

The grazing-angle views show a faint patch edge. Diagnostic CPU update samples ranged from 1.9 to 22.9 ms while streaming. The observed depth and expiry qualify this opt-in rendering pilot. Its production frame budget and use beyond the measured patch remain open.

## Safe volcanic surfaces and active vent

```powershell
$env:SCALEBORN_CAPTURE_SURFACE_PILOT = '0'
$env:SCALEBORN_SURFACE_SLIDE_REGION = 'none'
$env:SCALEBORN_WALK_VOLCANIC_APPROACH = '1'
$env:SCALEBORN_VERIFY_SAFE_VOLCANIC_SURFACES = '1'
Invoke-SurfaceEditor 'test_coast_surface_pilot.py' 'SafeVolcanicGround' '-nullrhi'

$env:SCALEBORN_EXPEDITION_REGIONS = 'VolcanoLand'
$env:SCALEBORN_VERIFY_VENT_EDGE = '1'
$env:SCALEBORN_EXPEDITION_REPORT = 'PlanVerification/lava_vent_edge.json'
Invoke-SurfaceEditor 'test_expeditions.py' 'LavaVentHeatEdge' '-nullrhi'
```

The `safe_volcanic_surfaces` result in `Saved/PlanVerification/surface_pilot_play_none.json` compares health with damage enabled while the rider stands on classified gravel, ash and cooled stone. Each check spans at least one vent cycle. In `Saved/PlanVerification/lava_vent_edge.json`, confirm the rider enters through the authored cave access, stays unharmed 390 cm from the live middle vent through both pulse states, remains safe 335 cm from its center while the vent dims, takes one 20 HP hit from that vent when the pulse starts and returns to safety outside the edge.

The recorded exterior walk covered 20.75 m, and all three standing cases preserved 2,100 HP for 4.3 game seconds each. An earlier stationary gravel check lost 51.6 HP near the Infernal arena. The same point had no damage events in the instrumented run, leaving that earlier source unresolved. Both exterior reports are preserved.

The Editor37 cave result is `Saved/PlanVerification/lava_vent_edge_96b65c90.json`. Health stayed at 2,100 at 390 cm through both phases and at 335 cm during the inactive phase. The active middle vent produced one 20 HP damage callback at 335 cm, reducing health to 2,080. It stayed at 2,080 after the retreat and the fixture recorded the normal cave exit. The room floor matched the rider's movement floor at every placement.

## Matched shore-route profile

```powershell
$env:SCALEBORN_ROUTE_PILOT = 'TidemarkShore'
$env:SCALEBORN_ROUTE_PROFILE = '1'
$env:SCALEBORN_WALK_ONLY = '1'
$env:SCALEBORN_ROUTE_COLOR_GRADE = '1'
foreach ($mode in '0', '1') {
    $env:SCALEBORN_ROUTE_SURFACE_PILOT = $mode
    Invoke-SurfaceEditor 'record_surface_route_profile.py' "TidemarkShoreSurface$mode"
}

$reports = "$verification/routes/TidemarkShore/GradeOn"
python "$project/Scripts/summarize_surface_route_csv.py" "$reports/SurfaceOff" "$reports/SurfaceOn" `
    --output "$verification/tidemark_surface_profile.json"
```

Both runs use the normal PIE renderer. The route report's `rendered` field describes the additional scene-capture pass, which is disabled for profiling. Confirm the renderer, adapter and capture settings in the launch logs and CSV metadata. Keep effective resolution, quality, frame cap and streaming pool fixed across runs. The command requests 1280 × 720. Engine CSV resolution metadata can describe the system resolution, so also verify the actual PIE viewport if it differs.

The summary reports valid sample counts, median and nearest-rank P95/P99 for frame, CPU thread and GPU time where the engine emitted those counters. It also records available texture streaming and GPU memory statistics. `TextureStreaming/StreamingPool` is a streaming demand measurement from the engine. `StreamingPoolSizeMB` in the CSV footer gives the configured limit when emitted.

The Editor41 pair ran serially on Windows using D3D12 SM6 and an RTX 3060 with driver 610.88. Both runs used a 1010 × 310 PIE viewport and a 1,000 MiB texture pool. They walked continuously to within 159.8 cm and 162.5 cm of the hearth. The profile begins after the initial region stream and includes the village levels that appear during the walk.

| Metric | Original | Surface pilot |
| --- | ---: | ---: |
| Frames captured | 620 | 416 |
| Frame time median | 65.332 ms | 65.353 ms |
| Frame time P95 | 121.003 ms | 113.658 ms |
| Frame time P99 | 484.404 ms | 219.278 ms |
| GPU time median | 22.217 ms | 22.018 ms |
| GPU time P95 | 32.795 ms | 34.027 ms |
| Peak texture pool demand | 793.6 MiB | 777.6 MiB |
| Median desired texture data loaded | 94.75% | 87.05% |
| Median draw calls | 940 | 954 |

Both runs had two frame times above one second. The longest was 7.015 seconds in the original and 6.676 seconds with the pilot. Both recorded 42,056 median GPU scene instances. The two windows represent about 34.5 and 25.8 seconds of route game time, respectively. The long-frame percentiles and residency differences describe this pair. See `Saved/PlanVerification/tidemark_surface_profile_editor41.json` for the raw CSV locations and matching conditions. A project frame-time target is unresolved. Initial area streaming, active resident inference, volcanic dressing performance and packaged GPU timing require their own matched observations.

## Packaged surface comparison

The Win64 Development verifier ran the same grounded Pirate Beach segment four times with pilot states 0, 1, 1, and 0. Each run used a fresh F: profile, the same staged executable and a 960 × 540 DirectX 12 viewport at noon. The native reports confirmed the requested startup setting, the active original or pilot mesh, and matching start and end points. Every run recorded 35–38 grounded samples. [Native build log](../../Saved/PlanVerification/Win64SurfacePerformanceUnity.log) · [Stage receipt](F:/ScalebornWork/Temp/Win64SurfacePerformanceFixtureStage-fbb418f9.json) · [Matched Beach reports](F:/ScalebornWork/Temp/SurfacePerformancePair-4f5090583aee43d1a197cab292d4b151/pair.json)

| Pilot state | Median settled tick intervals | Median GPU0 unit times |
| --- | ---: | ---: |
| Off, two runs | 30.741 / 32.057 ms | 9.259 / 9.509 ms |
| On, two runs | 30.385 / 30.151 ms | 9.380 / 9.116 ms |

The same executable and controls completed all four volcanic route runs with 28–33 grounded samples each. The endpoints matched within 0.001 cm. The original mesh returned `DefaultPhysicalMaterial`, and the pilot mesh returned `PM_SB_Gravel`. [Matched Volcano reports](F:/ScalebornWork/Temp/SurfacePerformancePair-95e5dda497cd43afb089f37d22c98778/pair.json)

| Volcano state | Median settled tick intervals | Median GPU0 unit times |
| --- | ---: | ---: |
| Off, two runs | 34.503 / 38.636 ms | 9.906 / 10.682 ms |
| On, two runs | 35.354 / 37.939 ms | 10.926 / 10.884 ms |

The fixture first observed Volcano visibility 7.58–8.15 seconds after registering its ticker. Pirate Beach's initial persistent terrain load precedes registration. The separate arrival timeline records first observations and global queue counts. It leaves earlier startup and individual asset loading times unresolved. The short settled windows and repeat variation also leave the performance impact unresolved. CPU and GPU unit counters can lag their game tick. Longer camera-matched walks, shader and texture residency, and resident inference during traversal remain open.

The first full Editor normal control reached the live DirectX 12 deferred render path. Its float readback returned three components of −0.577148, consistent with decoding a cleared GBuffer normal. It did not reach the DrySand identity check. Revisiting the test fixture found that the two triangles used the reverse of Unreal GeometryCore's front-facing winding. The corrected control uses the engine's winding, verifies the geometric normal on construction, and checks center-pixel depth before judging the signed normal. [Failed control receipt](F:/ScalebornWork/Temp/ScalebornSignedNormalRig-4e395c0a/Saved/PlanVerification/signed_normal_geometric_control.json)

The corrected DirectX 12 deferred replay measured the signed geometric normal as (−0.447, −0.001, 0.895), close to the analytic (−0.447, 0.000, 0.894). The center pixel measured 503.75 cm depth against a 500 cm optical-axis prediction, establishing coverage of the rig. The same run traced the installed Pirate Beach pilot to collision face 1411, section 1 and slot 1, with the live DrySand material. The 85 pinned source assets retained their hashes. The geometric result establishes signed readback and live material identity. The tangent-space sign of the live texture still needs its own calibrated material comparison. [Passing geometric and live-material identity receipt](F:/ScalebornWork/Temp/ScalebornSignedNormalRig-95e96bc2/Saved/PlanVerification/signed_normal_geometric_control.json) · [Asset protection receipt](F:/ScalebornWork/Temp/ScalebornSignedNormalRig-95e96bc2/Saved/PlanVerification/signed_normal_host.json)

## Whitevein mine approach

A rendered DirectX 12 replay stayed grounded and reached the mine within 27.1 cm. All 209 sampled points had snow amount 1.0. On the reference terrain, simple and complex probes each matched the exact movement-floor component and returned `PM_SB_Snow` for 206 samples. Three samples at the constructed approach were outside the component or point tolerance. Two of those traces hit the same mine mesh but returned the default physical material. The tread trace passed through to the terrain beneath it. The walk did not cross the snow boundary. [Route and floor report](F:/ScalebornWork/Temp/ScalebornWhiteveinSnow-a1990cf376fe463fae60db1d0e59ca9e/Route/walk.json) · [Physical-material counts](F:/ScalebornWork/Temp/ScalebornWhiteveinSnow-a1990cf376fe463fae60db1d0e59ca9e/floor-trace-summary.json)

The early gameplay-camera frames show continuous snow cover and readable surface relief. The last walk frame shows Scarlett partially hidden behind broad angular surfaces around the mine entrance. The walk passes grounding while the final frames fail visual review. [Plaza frame](F:/ScalebornWork/Temp/ScalebornWhiteveinSnow-a1990cf376fe463fae60db1d0e59ca9e/Route/walk_0000.png) · [Last walk frame](F:/ScalebornWork/Temp/ScalebornWhiteveinSnow-a1990cf376fe463fae60db1d0e59ca9e/Route/walk_0008.png)

The fixed-camera comparison reached the mine grounded and stopped 9.9 cm from the target. The dark angular overhang stayed visible when the capture hid all 55 snow overlays and when it hid the mine mesh in a separate view. Scarlett was more visible at this endpoint than in the earlier walk frame. The exact component obscuring the earlier pose remains unresolved. [Matched camera report](F:/ScalebornWork/Temp/ScalebornWhiteveinOcclusion-033913a2d456416486ae3e630ddce942/Saved_WhiteveinOcclusion033913a2d4564164/PlanVerification/WhiteveinOcclusion-33c0fd88/walk.json)

The terrain-isolation run reached the mine grounded within 30.7 cm. Its baseline confirmed the relocated vendor mountain was already hidden. Hiding `SM_SouthwestIsland` and its attached snow layer removed the ground and revealed the ocean, while substantial angular overhead geometry remained visible. The remaining geometry needs component-level identification before authoring a fix. [Terrain-isolation report](F:/ScalebornWork/Temp/ScalebornWhiteveinOcclusion-31ab2422ddf745d7b25cc6edc8902a31/Saved_WhiteveinOcclusion31ab2422ddf745d7/PlanVerification/WhiteveinOcclusion-edb05975/walk.json)

## Remaining acceptance checks

- Review the supplied scan demo scene alongside the installed renders to judge near detail, scale, distance falloff and tile repetition.
- Walk and slide across the wet and dry boundary in both directions. Inspect actual surface audio, spray, planted foot marks and cleanup after expiry or region unload.
- Repeat the volcanic approach after leaving its streaming area and returning. Confirm dressing placement, collision clearance and actor counts in both states.
- Review snow, icy or wet terrain, mountain terrain, armed clothing and mounted travel for their respective movement and rendering cases.
- Measure the packaged environment with the selected inference model idle and producing a reply. Add a recorded arrival window for the streamed region.


A paused skeletal comparison identified three oversized population meshes. Two used Bearded_Giant_Rigged with A_GatherIdle or A_GatherWalk, and the Whitevein resident used Peasant_Woman_Rigged with A_GatherIdle. Their measured half extents reached 142 m. Hiding just these three components from the capture removed the large overhead geometry and its shadows while leaving the mine and snowy terrain visible. The route reached the mine grounded within 7.2 cm. This identifies the affected rigs and leaves their animation repair and the constructed-floor physical-material checks open. [Skeletal-isolation report](F:/ScalebornWork/Temp/ScalebornWhiteveinOcclusion-5e2a1b0bdfae46dc97ac65086bce3baf/Saved_WhiteveinOcclusion5e2a1b0bdfae46dc/PlanVerification/WhiteveinOcclusion-f6de4a85/walk.json)


The guarded repair normalized 23 clips across both rigs. The 23 backups matched their original hashes and 29 other packages were byte-identical. After repair, Scarlett reached 20.9 cm from the mine opening while grounded. The unmasked paused view showed the mine without the oversized overhead geometry. Five oversized rigs elsewhere made no visible difference in this view. The two repaired rigs are now included in the normalizer's import list. The material checks and fresh-package verification remain open. [Repair receipt](F:/ScalebornWork/Temp/ScalebornWhiteveinRootApply-981ff93f68a040d2b34e1fcc8fb29ae1/Saved/PlanVerification/whitevein_population_units.json) · [Post-repair view](F:/ScalebornWork/Temp/ScalebornWhiteveinOcclusion-4b9e79aac0ea47a6b01826982a80d3ff/Saved_WhiteveinOcclusion4b9e79aac0ea47a6/PlanVerification/WhiteveinOcclusion-dcee38f7/occlusion_skeletal_baseline.png)


The same-frame approach replay stayed grounded and reached 44.5 cm from the opening. Three tread and seven mine-mesh samples matched the live movement floor component in both simple and complex Pawn-profile sweeps. The maximum impact difference was about 0.01 cm, and every matched probe returned `DefaultPhysicalMaterial`. The approach uses authored construction surfaces, while the previously verified terrain contacts use `PM_SB_Snow`. The probes match the sampled floor geometry and use the Pawn preset while Scarlett's movement uses a Custom profile. [Approach material report](F:/ScalebornWork/Temp/ScalebornWhiteveinOcclusion-65bf935f824d4cca9d3c3d25ef5ddee2/Saved_WhiteveinOcclusion65bf935f824d4cca/PlanVerification/WhiteveinApproachMaterial-b2fc8a4e/walk_headless.json)

A DirectX 12 Editor replay walked 17.7 m across the cove on Whitevein's Southwest Island. Scarlett stayed grounded on `SM_SouthwestIsland` for all 95 samples. The native character-ground trace hit the same terrain component in every sample, within 16.9 cm of the live capsule floor point. The snow mask rose from 0.087 to 0.910. All traces returned `PM_SB_Snow`, the terrain's component-wide physical override. The runtime classifier reported Unknown on the clear side (53 samples) and Snow on the covered side (42 samples). The gameplay-camera captures show bare ground, a mottled edge, and continuous snow with a visible footprint. The replay covers the cove crossing in Editor. Snow slide, re-streaming, cold reload and the fresh package still need verification. [Replay](F:/ScalebornWork/Temp/ScalebornWhiteveinBoundary-a7c4be19/boundary.json) · [Clear ground](F:/ScalebornWork/Temp/ScalebornWhiteveinBoundary-a7c4be19/01-clear.png) · [Transition](F:/ScalebornWork/Temp/ScalebornWhiteveinBoundary-a7c4be19/02-transition.png) · [Snow cover](F:/ScalebornWork/Temp/ScalebornWhiteveinBoundary-a7c4be19/03-covered.png)

The packaged Whitevein check passed with cook 9ef1c740 and the isolated fixture executable ec4e1f72. The fixture stage used the original cooked files. One cold process recorded 128 grounded samples. A second recorded 142 samples before the village streamed out and 139 after all five region-tracked levels returned as new instances. The same persistent terrain component carried both crossings, with physical material PM_SB_Snow and coverage changing from 0.087 to 0.911. The native trace stayed within 16.9 cm of the movement-floor point. The post-reload images show bare ground and then snow with visible footprints. Snow slide and a packaged visual return to the repaired mine still need verification. [Cold walk](F:/ScalebornWork/Temp/ScalebornPackagedWhitevein-c14d55e4/Saved/WhiteveinBoundary/boundary.json) · [Unload and re-stream](F:/ScalebornWork/Temp/ScalebornPackagedWhitevein-44f2c61c/Saved/WhiteveinBoundary/boundary.json) · [Clear ground](F:/ScalebornWork/Temp/ScalebornPackagedWhitevein-44f2c61c/Saved/WhiteveinBoundary/02-clear.png) · [Snow cover](F:/ScalebornWork/Temp/ScalebornPackagedWhitevein-44f2c61c/Saved/WhiteveinBoundary/02-covered.png) · [Fixture stage provenance](F:/ScalebornWork/Temp/ScalebornWhiteveinFixtureStage-ec4e1f72/FixtureStage.json) [Standard package-mount re-stream control](F:/ScalebornWork/Temp/ScalebornPackagedWhitevein-c3dc1ebf/Saved/WhiteveinBoundary/boundary.json)

The Whitevein snow-slide fixture ran in a native Win64 build with the qualified cfdf7d1a cooked content. Ordinary downhill input entered the slide on a surveyed 28.12-degree snowy slope. It recorded 0.53 seconds of continuous grounded sliding on the Southwest terrain, 322.45 cm of qualifying travel, a peak downhill speed of 689.54 cm/s, the assigned snow spray material, and three new snow tracks. Releasing the input restored grounded walking and the original walkable angle. The screenshot confirms the pose and shows foreground clipping on the slope. The slide camera needs a separate clearance check. [Native report](F:/ScalebornWork/Temp/ScalebornPackagedWhitevein-0e92e3d0/Saved/WhiteveinBoundary/boundary.json) [Slide capture](F:/ScalebornWork/Temp/ScalebornPackagedWhitevein-0e92e3d0/Saved/WhiteveinBoundary/01-snow-slide.png)

The packaged Whitevein mine replay followed the surveyed approach from the plaza with all 546 samples grounded. The selector distinguished the pawn-blocking mine mesh from its non-colliding snow layer. Scarlett reached the constructed mine floor, 40.84 cm from the opening target. The packaged views show the snow-covered plaza and the mine lift tower and stairs at normal exposure. Nearby structures still have awkward terrain intersections, and an actor crosses the lower foreground of the entrance frame. [Native route](F:/ScalebornWork/Temp/ScalebornPackagedWhitevein-51b7cfb7/Saved/WhiteveinBoundary/boundary.json) [Plaza](F:/ScalebornWork/Temp/ScalebornPackagedWhitevein-51b7cfb7/Saved/WhiteveinBoundary/01-mine-plaza.png) [Mine entrance](F:/ScalebornWork/Temp/ScalebornPackagedWhitevein-51b7cfb7/Saved/WhiteveinBoundary/01-mine-entrance.png)

The later 694-sample replay shows the barrel seated in snow and the mine stairs visible. The plaza view still reads the Whitevein label in reverse, and an actor occupies the lower mine foreground. The label is a runtime text component created by the expedition plaza builder. A matched visual replay should cover the ordinary plaza approach and return, plus an entrance frame with the mine threshold visible. Use the same-support material trace to qualify the snow separately. [Plaza](F:/ScalebornWork/Temp/ScalebornPackagedWhitevein-8650d308/Saved/WhiteveinBoundary/01-mine-plaza.png) · [Entrance](F:/ScalebornWork/Temp/ScalebornPackagedWhitevein-8650d308/Saved/WhiteveinBoundary/01-mine-entrance.png) · [Plaza builder](../../Source/Scaleborn/ScalebornExpedition.cpp)
