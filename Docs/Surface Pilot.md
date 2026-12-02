# Reference coast surface pilot

The playable map is `/Game/Maps/PirateBeach/LV_PirateBeach`. Its reference-coast subsystem replaces streamed vendor Landscapes with project static meshes. The UE 5.9 asset audit found one material slot with an unset physical material on each of the three audited replacement meshes. Earlier passing sand-slide captures sampled the vendor Landscapes.

## Installed content

The separately supplied scans are in the launcher-configured cache at `F:/dev/VaultCache/FabLibrary`. The intake reads each extracted source manifest and its high-quality files. Set `SCALEBORN_SURFACE_VAULT` to use another local copy.

| Category from the plan | Verified source | Pilot use |
| --- | --- | --- |
| Beach sand | Beach Sand, `vletdha`, 2×2 m surface | The PirateIsland scan provides fine color, normal and roughness for the beach correction. The 335 cm ripple comes from the installed NativeAmericanVillage sand textures |
| Cooled lava stone | Lava Stone Ripple, `tbhofjmr`, 2×2 m surface | Cooled volcanic rock |
| Volcanic sand | Icelandic Fine Lava Sand, `smtrcjdp`, 2×2 m surface | Loose volcanic sand above the Coal Ash transition |
| Ash | Coal Ash, `rmqltsp0`, 36×36 cm surface | Low volcanic ground, dirt step sound and charcoal spray |
| Burnt firewood | Burnt Firewood Pack, `tkvmbanva`, source FBX and three PBR maps | Cold decorative firewood geometry |
| Burnt grass | Burnt Grass, `smkpiwn`, 2×2 m opacity decal atlas | Ground-projected grass patches with a 17 cm projection half-depth |
| Burnt forest floor | Burnt Forest Floor, `tijmbf3xa`, 2×2 m surface | Soil shoulders and forest clearing around the gravel approach |
| Gravel | Gravel Road, `vgxidjt`, 2×2 m surface | 2.8 m graded path. DwarvenCitadel gravel meshes dress the shoulders |

The audit and bake reports live at `Saved/PlanVerification/surface_asset_audit.json` and `Saved/PlanVerification/surface_pilot_build.json`. The bake report records the exact cache metadata paths, source texture paths, Unreal texture packages, and installed meshes. The original live beach uses NativeAmericanVillage `T_Sand_01_basecolor` and `T_Sand_01_normal` at a 335 cm repeat. The Editor39 pilot replaced those inputs with the PirateIsland scan at 200 cm. The gameplay captures showed finer, paler sand with subdued ripples. The material-only correction keeps the original textures and repeat, adds the supplied scan as signed fine color and reoriented normal detail at 200 cm, and retains the scan roughness and shoreline dampness. Set `SCALEBORN_REFRESH_BEACH_MATERIAL=1` on the existing build script to update the beach master and three instances. That mode reports to `Saved/PlanVerification/beach_material_refresh.json`. The applied refresh passed and recorded the original texture inputs and all three preserved physical material paths.

## Coverage and movement

The staged source positions are in centimetres in the reference world layout. UV0 remains the world atlas. The pilot records the terrain blend input in UV2 and splits each source face through that input's 50% contour. The section split keeps the source triangle planes, edge positions and normals. The beach adds a further cut at Z 235.5 cm, halfway through the wetness fade above the visual sea level of Z 178 cm. The common water-volume resolver takes precedence at immersed contact points. The snow physical override still requires more than 50% coverage for slide feedback.

| Contact | Physical material | Movement and feedback |
| --- | --- | --- |
| Dry sand | Vendor `PhyMat_Sand` | Vendor slide driver, sand footsteps, native vendor sand spray and bounded contact marks |
| Wet sand | `PM_SB_WetSand` | Regular traversal, damp FootstepKit sound and shore response |
| Volcanic ash | `PM_SB_Ash` | Explicitly listed in the vendor slide driver, dirt contact sound, soot spray and bounded contact marks |
| Volcanic sand | `PM_SB_VolcanicSand` | Explicitly listed in the vendor slide driver, sand contact sound, dark sand spray and bounded contact marks |
| Burnt soil | `PM_SB_BurntSoil` | Regular traversal and dirt contact sound |
| Gravel | `PM_SB_Gravel` | Regular traversal and gravel contact sound |
| Rock or grass | `PM_SB_Stone` or `PM_SB_Grass` | Regular traversal and corresponding FootstepKit sound |
| Snow | Existing `PM_SB_Snow` and the snow mask | Existing snow footprints, grooves and spray |

FootstepKit owns the footstep events and sound. Loose terrain marks use the planted foot and hit from each individual FootstepKit event. The slide adapter places grooves 40 cm apart on its traced ground and limits projection to 5–7 cm of depth. It destroys old marks at a cap of 80, fades each after 18 seconds over 9 seconds, and clears all owned marks when the rider component ends play. These marks supply a local color and normal response to loose terrain contact. Geometric displacement and runtime cost measurement are separate acceptance items.

Marks on the persistent coast floor keep their timed lifetime while nearby scenery streams out. In the Editor44 ash replay, both planted marks survived complete Volcano Land unload 1.26 game seconds after contact, remained at the fade checkpoint, and were gone by 28.26 seconds. See `Saved/PlanVerification/surface_pilot_play_none_contact_marks_lifecycle.json`.

## Reproduction and verification

Generate the original surface Foley from the project directory with `python Scripts/synthesize_surface_steps.py SourceArt/Audio/SurfaceFootsteps`. The verified render used NumPy 2.2.6 and SciPy 1.15.3. It reproduced the SHA-256 hash of all 30 source WAVs in a fresh output directory. Run `Scripts/import_surface_foley.py` in the editor with `SCALEBORN_SURFACE_FOLEY_MODE=all` to author the wave assets, random cues and surface sound set. Use `audit` to check the source manifest and hashes before importing.

Run `Scripts/build_coast_surface_pilot.py` with the editor Python commandlet. The default run audits installed materials. Set `SCALEBORN_BUILD_SURFACE_PILOT=1` to generate assets in `/Game/Scaleborn/World/ReferenceCoast/SurfacePilot` from `Saved/ReferenceCoast`. The original build writes the surveyed source data. Regenerate the pilot after a change to the underlying surveyed terrain or its blend parameters. The runtime falls back to the original installed coast mesh when a pilot mesh is absent or its expected collision sections are unavailable.

Run `Scripts/test_coast_surface_pilot.py` in PIE with `SCALEBORN_SURFACE_SLIDE_REGION=none` for physical-section traces. Use `PirateBeach`, `VolcanoLand` or `PostApocalypticDesert` to add a continuous downhill movement test. The test locates the route from current survey geometry, compares simple and complex collision, and inspects both sides of each surface boundary. See [Surface Verification](AssetFidelity/Surface%20Verification.md) for the matched view, heat hazard and rendered frame-time commands.

The first live surface pass used UE 5.9 Editor31 and the prepared Pirate Beach map. All 21 samples returned the expected physical material through both simple and complex traces across seven contact sections. Both sides of all four boundaries passed. The live rider's FootstepKit set resolved the corresponding sound categories. Slide entry, animation and restoration of the walking slope limit passed on beach sand, volcanic ash and desert sand. Peak speed and measured duration were 802 cm/s over 1.25 seconds, 799 cm/s over 1.89 seconds, and 1,230 cm/s over 3.67 seconds. See `Saved/PlanVerification/surface_pilot_floor_and_slides_editor31.json`. Headless PIE intentionally supplies no Cascade emitter. The rendered review checks the vendor emitter and its spray material.

The surveyed plateau outside the Roman Volcanic Temple has slopes of approximately 0° to 7° on the approach side. The gravel recipe occupies a 2.8 m by 22.5 m corridor in the existing terrain and supplies the material mask through UV3. Offline geometry verification measured exactly 63 m² of gravel and a total area change under 0.000000001%. The layout includes VolcanoLand burned bark on six owned trees, cold firewood from Roman Volcanic Temple, and DwarvenCitadel gravel at the shoulders. Loose decorative pieces use visual-only placement. The trees use their own collision outside the walking corridor. The dressing data uses the survey marker and preserves the temple and encounter layout. Set `SCALEBORN_WALK_VOLCANIC_APPROACH=1` to verify streaming, scenery placement, floor contact, and a continuous walk using gravel footsteps.

Editor34 verified the first gravel and woodland pass in the live streamed level. Scarlett traversed 20.77 m continuously on gravel and produced FootstepKit Gravel events while the slide driver remained inactive. All 14 dressing actors loaded. The supplied-scan recipe keeps the same route, uses the Burnt Firewood source geometry and adds Burnt Grass decals over the 574.2 m² of scanned soil around it. The volcanic sand and ash boundary follows the same surveyed height mask in collision and materials. New scan imports keep the 4K source and cap their runtime size at 2K.

The owned-scan bake imported five Burnt Firewood meshes. Editor36 confirmed 30 contact samples across ten sections and both sides of all seven surface boundaries. The FootstepKit sound set resolved sand, damp earth, vegetation, ash, stone, burnt soil and gravel to their configured categories. All 54 cross-section readings hit the reference floor after the region streamed. Its measured grade ranged from 0° to 8.07°. The rider walked 20.71 m continuously across gravel, with 35 grounded samples and 14 gravel foot events. All 20 dressing actors streamed, including the six Burnt Grass decals. See `Saved/PlanVerification/surface_pilot_build.json` and `Saved/PlanVerification/surface_pilot_play_all.json`.

Beach sand, Coal Ash and desert sand slides passed in the exact-source session. Volcanic sand entered and animated. The combined script took its floor-angle reference after staging on the slope and returned a failed comparison. The targeted rerun measured the prior angle before staging and held the capsule above the floor for the exit tick. It recorded 44.7651° before staging and after exit, with an active slide montage and 7.16 seconds of travel at a peak of 1,198 cm/s. See `Saved/PlanVerification/surface_pilot_play_VolcanoLand.json`.

Set `scaleborn.ReferenceCoast.SurfacePilot=0` before starting the world to select the original coast floor meshes and skip the volcanic pilot dressing. The world reads the setting when it installs terrain. This keeps the same level, camera route and geometry footprint available for matched frame-time measurements.

A Development Win64 executable accepts `scaleborn.TestPackagedSurface` through `-ExecCmds`. Match `-UserDir` and `-ScalebornFixtureRoot` to an isolated directory named `ScalebornPackagedSurfaceVerification-*`. The smoke probe uses the runtime ground query on the actual installed beach mesh and records one dry and one wet hit in `Saved/packaged_surface_smoke.json` inside that directory. Editor control runs require `-ScalebornFixtureAllowEditor`.

The native editor control returned wet sand at world Z 193.44 cm and dry sand at 273.49 cm. The staged Win64 Development executable reproduced both samples with `cooked=true` on the installed pilot mesh. Its report is `Saved/PlanVerification/ScalebornPackagedSurfaceVerification-dfd29617/Saved/packaged_surface_smoke.json`. This smoke covers collision and surface selection at those two positions.

The cooled ground and heated vent checks use separate live interactions. In `Saved/PlanVerification/surface_pilot_play_none.json`, Scarlett walked 20.75 m on gravel with damage enabled and held each classified gravel, ash and cooled stone position for 4.3 game seconds. Her health stayed at 2,100 and the three standing checks recorded zero damage callbacks. An earlier run walked 20.74 m without injury, then lost 51.6 HP while stationary at the same gravel point near the Infernal arena. The instrumented run kept the same position and recorded no recurrence. The source of the earlier hit remains unresolved. Its result is preserved in `Saved/PlanVerification/safe_volcanic_ground_attempt_2499f4f6.json`.

Editor37 entered the live Lava Vents cave through the normal interaction and verified its actual floor at three placements. Scarlett held 2,100 HP at 390 cm through both pulse phases, then stayed at 2,100 HP at 335 cm while the middle vent was inactive. The same vent dealt exactly one 20 HP hit when it activated. After returning to 390 cm Scarlett remained at 2,080 HP, then exited the cave through the normal interaction. Her capsule center stayed 92.2 cm above the vent datum at both distances. See `Saved/PlanVerification/lava_vent_edge_96b65c90.json`.
