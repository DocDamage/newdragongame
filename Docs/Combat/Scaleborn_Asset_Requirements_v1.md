# Scaleborn — asset gap audit and delivery checklist

**First request: export the current Unreal asset registry, plugin inventory and target-package dependency list. Then restore the existing project content needed by the first route. This is a recovery and verification request, not a new shopping list.**

Audit revision: `03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca`. The source, scripts, documentation and uploaded voxel ZIP were inspected directly. No Unreal build/import, binary asset conversion, source modification or storefront search was performed. Every new visual specification below is a delivery proposal; a source reference does not prove that the user lacks an asset or its license.

## Findings that change the delivery plan

- Git tracks **7 Content packages**: one rider weapon-animation DataAsset, one cow mesh and five cow materials. None is materialized in this scratch checkout. The game’s editable maps, characters, generated animations and most vendor content must come from the existing workstation/backup. A tracked animation library still has external clip dependencies. [E01, E04]
- The project has **11 required external vendor-plugin descriptors** outside the tracked plugin source, plus **ClothSetupKit marked optional**. KawaiiPhysics and the project’s ScalebornTools source are tracked; engine plugins do not need separate art purchases. [E02–E04]
- Two explicit content gaps are documented: **6 matched katana execution pairs = 12 animation halves**, and **4 original Royal Dress JPG maps**. Neither is needed to get basic combat and the Tidemark quest loop running. [E05–E08]
- **Onyx’s active dragon is `/Game/Dragon/Blueprints/BP_DragonCharacter` using `/Game/Dragon/Meshes/SK_Dragon`.** Its original mesh, rig, animation graphs, saddle hierarchy and clips should be restored. The newly supplied voxel dragons have animations but are not a drop-in replacement. [E09–E11, E26, E29]
- The three settlement packets have **9 named speaker roles: 4 existing identities and 5 proposed additions**. Bessa, Orven, Pellan, Jeren and Issen can use the existing shared villager rigs; no new unique character model is a first-loop prerequisite. Voice acting is optional for the subtitle implementation. [E12, E14–E15, E22, E24]
- A distinct final-antagonist model was **not identified in the inspected boss registry**. This does not establish that no suitable model exists in the workstation library. Confirm the intended visual asset before commissioning one; the story finale still requires new authored staging. [E23–E24]

## What to provide first

1. **`asset_registry.csv`**: package/object path, class, skeleton, imported source filename, engine/plugin version and available hash.
2. **`asset_dependencies.json`**: hard/soft dependency closure for `LV_PirateBeach`, Dani’s player/visible character bundle, canonical Onyx, the four shared villager appearances, the first camp/cave enemies, **Abyssal Reaper**, existing beacon/cave props and the representative starter equipment.
3. **`plugin_inventory.json`**: descriptor name, version, location and source/runtime availability for the enabled plugins.
4. **Editable target content** from the existing project backup or an Unreal migration with all dependencies. Include relevant external actor/object folders and plugin-mounted content when present. A complete project content snapshot is convenient if already available; it is not necessary to upload every source pack before inventorying the first route.

Keep exact Unreal paths and source archive names. Use the same engine patch and plugin versions as the source project, or explicitly record the difference. Do not supply only screenshots, preview videos or cooked containers when editable meshes, animations and materials must be recovered. Restore already-held source before considering new authoring. [E01–E03, E09]

**First-loop equipment scope:** Katana, CurvedDagger, AnimalSkinBow, Staff_Goblin_Tinker_Staff, KnightShield, Warrior and PlateArmor. The complete 142-record catalog and 27 reviewed camp fittings are later recovery/validation work; they are not prerequisites for this representative pilot. **Abyssal Reaper is a first-route dependency**; the other six original PolyReady boss bundles can follow in P2.

### Required external plugin descriptors

`CMC_PLUS`, `EasyDisplayCustomNotificationWidget`, `AdvancedInteractionSystem`, `SolidCompassSystem`, `RadialWeaponWheel`, `DynamicRope`, `AdvancedInventorySystem`, `CometforgeNPC`, `VolumetricSuperStorm`, `FootstepKitLite`, `GmSimpleFishMovementTemplate`. `ClothSetupKit` is separately optional. Restore these from the current installation/cache; preserve required Cometforge LlamaCpp source-distributed libraries and model metadata. Regenerate engine-version-specific Binaries/Intermediate. [E01–E03]

## Prioritized checklist

The CSV is the action checklist and the JSON contains exact paths, evidence, acceptance criteria and format requirements. Rows are **work batches**, not independent asset purchases; overlapping packages and generated retarget copies are not additive source requests.

### P0 — build and start the current game

| ID | Delivery/work batch | Status | Minimum |
| --- | --- | --- | --- |
| A01 | First handoff: workstation asset and dependency inventory | Expected on workstation | 1 asset-registry export + 1 dependency manifest + 1 plugin inventory; then one dependency-complete target-content snapshot |
| A02 | Engine and build environment | Code/data only | 0 art assets; existing UE 5.9 + VS 2022 C++ toolchain and build receipt |
| A03 | Enabled external vendor plugin code | Expected on workstation | 11 required external plugin descriptors; 1 separately optional descriptor |
| A04 | Tracked plugin source and sparse Content exceptions | Accessible here | 2 tracked plugin source trees + 7 tracked Content packages |
| A05 | Dani’s current Scarlett-based playable character | Expected on workstation | 1 complete existing character/driver bundle; preserve all currently used modular pieces |
| A06 | Canonical Onyx dragon bundle | Expected on workstation | 1 existing Content/Dragon bundle; README records 62 source animations |
| A07 | Pirate Beach starter map and base environment | Expected on workstation | 1 starter map with dependency closure; preserve its existing streamed-region setup |
| A08 | Tidemark’s existing settlement/cave scenery | Expected on workstation | Existing dependency closure for Viking settlement props and Cave kit; 0 newly bought scene packs required |
| A14 | Existing rider combat, traversal and mounting libraries | Expected on workstation | Existing generated libraries and all dependencies for enabled first-loop actions |

### P1 — first playable loop

| ID | Delivery/work batch | Status | Minimum |
| --- | --- | --- | --- |
| A09 | Shared resident rigs for three settlement scene packets | Expected on workstation | 4 existing shared villager appearance packages; 9 named speaker identities reuse them |
| A10 | Wreckers’ salvage-yard first combat roster | Expected on workstation | 3 existing camp model families + existing Manny sentry rig for cave guards |
| A12 | Abyssal Reaper first; six remaining PolyReady bosses later | Expected on workstation | 1 Reaper bundle for the first loop; the other 6 existing boss bundles are later P2 recovery |
| A15 | Current weapon/shield meshes and held/stowed grip fits | Expected on workstation | First-loop representative set only: Katana, CurvedDagger, AnimalSkinBow, Staff_Goblin_Tinker_Staff, KnightShield; Warrior/PlateArmor covered in A16. Full 142-record recovery is later. |
| A16 | Reviewed fitted armor source and generated packages | Expected on workstation | First loop: Warrior base outfit + PlateArmor only. Existing 27 reviewed camp fittings are later full-catalog recovery. |
| A18 | Existing unarmed execution and population retarget outputs | Expected on workstation | 9 already-sourced unarmed moves; restore generated sentry/compatible-rig outputs |
| A20 | Ability visuals: Ward, Portal, NoiseCharm and ShieldDive | New authoring | Minimum 1 reusable Ward effect; reuse existing props/materials for the other three initial routes |
| A21 | Detached Onyx fireball behavior | Code/data only | 0 new purchased assets; 1 projectile behavior if the revised ability requires it |
| A22 | Enemy/ability/equipment statistics, statuses and reward rules | Code/data only | 0 art purchases or user-supplied meshes |
| A23 | Functional combat and economy UI | Code/data only | 4 status-meter states + shared cooldown/first-action marker + transaction view; 0 mandatory custom art files |
| A25 | Dialogue and settlement scene integration | Code/data only | 3 authored settlement packets; 5 proposed additional NPC identities; 0 mandatory voice recordings |
| A26 | Existing Cometforge local conversational model | Expected on workstation | 1 existing GGUF + its bundled llama runtime if generated dialogue is enabled |
| A32 | Footsteps and existing environment/combat sound sources | Expected on workstation | Existing 30 surface-footstep WAVs + manifest; other current cues recovered through dependency closure |
| A33 | Modular armor slots, UI bindings and cosmetics separation | Code/data only | 0 purchased art assets; slot/visibility integration and possible existing-mesh refits |
| A34 | Wardrobe material/LOD/collision acceptance | Code/data only | 0 new assets unless a specific inspected defect needs a replacement source |

### P2 — full catalog, advanced combat and finale

| ID | Delivery/work batch | Status | Minimum |
| --- | --- | --- | --- |
| A11 | Full regional enemy and resident source archives | Expected on workstation | 3 referenced existing GLB archives: 20 villagers, 29 enemies, 14 monsters/characters |
| A13 | Five Paragon optional encounter bundles | Expected on workstation | 5 existing native rig/clip bundles |
| K01 | Katana single: impale → kick off blade | Documented gap | 1 matched pair = 2 source animation halves |
| K02 | Katana single: iaido draw-cut past enemy | Documented gap | 1 matched pair = 2 source animation halves |
| K03 | Katana single: overhead split from guard break | Documented gap | 1 matched pair = 2 source animation halves |
| K04 | Katana dual: X-cross cut | Documented gap | 1 matched pair = 2 source animation halves |
| K05 | Katana dual: twin impale and lift | Documented gap | 1 matched pair = 2 source animation halves |
| K06 | Katana dual: spinning cut-through behind | Documented gap | 1 matched pair = 2 source animation halves |
| A19 | New nonhuman or highly disproportionate execution staging | New authoring | 0 required for first loop; author only per newly approved incompatible body family |
| A28 | Final-antagonist visual selection | New authoring | 1 approved model/rig selection; minimum 0 newly commissioned meshes if an existing licensed character fits |
| A29 | Finale choreography and final Shattered Oath strike | New authoring | At least 1 authored final-hit beat + 1 recovery/exit beat; exact source clip count depends on approved storyboard |

### P3 — optional polish and alternate creatures

| ID | Delivery/work batch | Status | Minimum |
| --- | --- | --- | --- |
| A17 | Royal Dress source texture recovery | Documented gap | Exactly 4 JPG maps |
| A24 | Status and equipment icon polish | Optional polish | 4 status icons for a polished pass; 1 reusable equipment-card template; thumbnails generated from existing meshes |
| A27 | Journal, boat-lantern, quiet-pipe and blackglass-mould close-up props | Optional polish | 0 required new props for the first loop; up to 3 new/reworked hero props after checking the existing library |
| A30 | Voice, facial animation and final music pass | Optional polish | 0 recordings needed for a subtitle prototype; final line/shot counts wait for text lock |
| A31 | Shared-rig identity and cinematic animation polish | Optional polish | 0 mandatory new hero heads; optional differentiated looks for up to 9 settlement speakers |
| A35 | Uploaded voxel dragon sources | Accessible here | 10 variants already supplied in 1 archive |
| A36 | Voxel-to-Unreal conversion if an optional creature is approved | New authoring | 1 representative converted variant first; expand to the other 9 only after acceptance |

## The six missing katana pairs

The current design specifies the six moves below. Its current builder contains the unarmed pairs but no runtime IDs for these six, so the keys below are **proposed handoff keys**. Each requires an attacker and victim half: **12 source animations total**. A reusable common source rig is also needed if it is not already installed; no new rig purchase is implied. [E05–E06]

| Proposed key | Move | Style / trigger |
| --- | --- | --- |
| `KatanaSingle_ImpaleKick` | Katana single: impale → kick off blade | `BLADE_SINGLE` / `AUTO` |
| `KatanaSingle_IaidoPass` | Katana single: iaido draw-cut past enemy | `BLADE_SINGLE` / `AUTO` |
| `KatanaSingle_OverheadSplit` | Katana single: overhead split from guard break | `BLADE_SINGLE` / `PROMPTED` |
| `KatanaDual_CrossCut` | Katana dual: X-cross cut | `BLADE_DUAL` / `AUTO` |
| `KatanaDual_TwinImpaleLift` | Katana dual: twin impale and lift | `BLADE_DUAL` / `AUTO` |
| `KatanaDual_SpinBehind` | Katana dual: spinning cut-through behind | `BLADE_DUAL` / `PROMPTED` |

Use filenames such as `KatanaSingle_ImpaleKick_Attacker.fbx` and `KatanaSingle_ImpaleKick_Victim.fbx`. Both halves must share frame rate, timeline, coherent scene origin and the same declared source skeleton. Supply contact/impact frames, normalized impacts, fatal hit, duration, spacing/yaw, weapon-tip tracking, victim impact bone and any shared-scene window. The current importer takes a single `source_mesh` for both halves. Distinct source skeletons must be reconciled deliberately before this path can import them.

Retargeting the victim halves for the sentry and 15 documented compatible upright population rigs is derived integration work; it is not a request for 30 new original clips per move. Very large, crouched, quadruped or multi-arm creatures may need separate staging or remain ineligible. Existing boss final-hit cameras are not paired boss choreography. [E05–E06]

## The four missing Royal Dress maps

- `Dress_Linker_Royal_Bzone.jpg`
- `Dress_Linker_Royal_Bzone_Normal.jpg`
- `Dress_Linker_Royal_Bzone_Roughness.jpg`
- `Dress_Linker_Royal_Bzone_Metallic.jpg`

The documented source is `Avatall Eve Lniker Royal Dress/dress_lniker_royal_ex.fbx`. The wardrobe audit found all four maps absent from the local delivery and Fab cache; a later workstation recovery may change that. Put exactly one copy of each beneath the FBX’s folder/subfolders. Base/normal must be valid JPEGs; roughness/metallic must be grayscale with matching dimensions. Preserve the fitted UVs. The existing material code packs white R, roughness G and metallic B and keeps the burgundy fallback until valid maps exist. This is a fidelity repair, not a startup blocker. [E07–E08, E31]

## Tidemark and the three settlement scenes

Tidemark already has source references for a Viking boat, wooden table, fish container, a Cave brazier, `NS_Braziers_Flame` and the project FireJet material. A usable lantern mesh is already referenced by the expedition code. Restore those dependencies before ordering new props. The tide journal and blackglass mould are established quest labels, but the present reward actor uses the generic chamber-seal sculpt. The quiet pipe is an authored landmark clue; a dedicated inspectable pipe mesh was not established by that clue alone. A readable journal/pipe/mould close-up can be authored later if the local prop library cannot supply one. [E14–E15]

The first scene pass can use shared villager appearances and existing talk/idle/walk motion for Mara, Eren and Bessa; Inga, Orven and Pellan; and Branka, Jeren and Issen. Keep separate stable identities even when meshes are shared. Eren still returns only after the existing journal/beacon condition. The mould remains an optional local reward, never an extra sword component. Text, state gates and interaction staging are the required work; unique heads, rowing performances and final voice recordings are optional polish. [E12, E14–E15, E22, E24]

## Ability, economy and UI asset needs

Existing animation routes already cover cast/hold/release, portal and dragon Ward actions. Several visuals are prototypes: Ward uses a debug circle; PortalFocus and NoiseCharm reuse a bobber; ShieldDive can use an engine cylinder. A compact production VFX pass can reuse existing material/prop libraries. Onyx’s named Fireball currently fires a short breath burst; a detached projectile is a gameplay/collision implementation task, not evidence that another casting pack is needed. [E25–E26]

The first functional interface needs the four supported buildup states—Bleed, Burn, Frost and Venom—plus cooldown/first-action feedback and clear reinforcement/reward transactions. Default fonts and existing icon/widget assets are enough to implement those states. Storm and Corruption remain damage types without added buildup meters. The existing currencies are sufficient: Mastery is the proposed UI name for UpgradeCurrency, and TradeCredits already exists. Bespoke status icons, equipment cards and generated thumbnails belong after the data/interaction behavior is verified. [E27, E32–E33; concurrent combat/economy design]

## Finale and Dani–Onyx dialogue

Ask for the intended final-antagonist model reference before asking for a new model. The inspected boss enum contains the existing 12 profiles and does not identify a dedicated finale antagonist. A suitable existing licensed humanoid may be enough once the look is approved. Regardless of model reuse, the final confrontation needs authored choreography and timing: at minimum a decisive matched final-hit beat and a recovery/exit beat, with exact shot/clip count determined by the storyboard. The restored Shattered Oath must deliver the killing blow; Dani and Onyx both survive. [E23–E24]

Dani–Onyx exchanges and local scenes can ship through authored subtitles first. The Cometforge model is for generated local conversation; it should not be asked to invent essential revelations or finale state. The existing model can be restored from the workstation when that feature is tested, but its roughly 2.15 GB delivery is unnecessary just to stage authored text. Final VO, lip sync and score are optional until line/shot lock. Supply any already-approved recordings; new delivery can use dry mono 48 kHz/24-bit WAV with line IDs and take metadata. [E22, E24]

## What is actually inside the uploaded voxel dragon ZIP

`01-Voxel-Dragons-Pack-Upload.zip` is 28,469,560 bytes compressed and has **689 files**, totaling 273,681,337 uncompressed bytes. Its SHA-256 is `846c640bc8abe21ad68a6a748210b598cc0dd1893e2b1dfa2f8eeab0f4a05549`. No extraction, execution or import was required for this inspection. [E29]

| Format | Count | Finding |
| --- | ---: | --- |
| GLTF | 10 | Animated node hierarchies with embedded buffers/images; zero skins in every variant. |
| DAE | 10 | Animated hierarchy data; inspected documents contain no skin controllers/joint nodes. |
| VOX | 10 | Voxel source models. |
| PNG | 658 | 329 diffuse and 329 emissive files in the outer archive. |
| Unity package | 1 | 10 prefabs and 19 `.anim` assets in its 46 named asset paths. |
| Unreal UASSET / UMAP | 0 | No native Unreal project content supplied. |
| FBX | 0 | No ready FBX skeletal/animation delivery supplied. |

Variants: Chinese Dragon, Dark Dragon, Green Dragon, Lava Dragon, Mecha Dragon, Skull Dragon, Steampunk Dragon, White Dragon, Wooden Dragon, Zombie Dragon. Each GLTF contains 20 labels, except Chinese Dragon with 21 including an unexplained `lalal` label. The count includes `T Pose`; the 201 instances are not 201 unique combat moves. Named actions include idle, walk, run, flight, takeoff, landing, attacks, hit and death. The Unity package has 19 `.anim` names. These files **do contain animation**; they **do not establish a compatible Unreal skeletal rig**. [E29]

A rigid-node-to-skeleton/component conversion, clip baking, axis/unit/scale proof, physics/collision, LODs and Unreal animation/gameplay bindings are still needed. Validate one variant first if a separate voxel creature is approved. Keep it under a distinct prototype root and leave canonical Onyx unchanged. No license/readme entry was present in the inspected outer/Unity listings; preserve the source/listing/license note already held by the user rather than inferring ownership or requiring a new purchase. [E11, E29]

## Delivery and acceptance rules

**Native Unreal.** Prefer uncooked UE 5.9 native packages migrated with their complete hard/soft dependency closure, plugin content, skeletons, physics assets, materials, textures, animation Blueprints and data assets. Preserve exact /Game and plugin paths. Record the engine patch and plugin versions. Cooked containers or preview renders alone are insufficient for editable recovery.

**Skeletal meshes.** Keep the current target skeleton names, hierarchy, bind pose and proportions. Include reference pose and scale metadata. FBX recovery must preserve vertex weights, UVs, material slots, required morph targets and sockets; avoid added leaf bones or a changed shared reference pose. Use each creature’s appropriate rig rather than forcing quadrupeds or many-armed enemies onto Manny.

**Units and scale.** Gameplay distances in the inspected code are centimeters. Supply declared source units, forward/up axes and reference height; preserve the project’s approved actor/mesh scale. Existing Blender pipelines differ by source, so do not apply a blanket 100x conversion. Validate against Dani and canonical Onyx in a neutral reference scene.

**Paired motion.** Attacker and victim must have matching timeline/frame rate, coherent common coordinates, contact poses and complete start/exit motion. The current importer accepts one common source_mesh skeleton per pair; pre-retarget differing source rigs to that common skeleton or revise the pipeline deliberately. Supply normalized impacts, fatal index, duration, distance/yaw, sockets and shared_scene if appropriate. Retargeted target copies are derived outputs, not extra original motion purchases.

**Materials.** Supply original textures and UVs, material slot names, color-space/channel conventions and alpha mode. For ordinary PBR, identify base color, tangent normal and packed/separate scalar maps. Do not force a normal or metallic map onto an intentionally flat voxel material. Royal Dress has an exact four-JPG recovery contract; Plate/Viking already have documented material policies.

**LOD and collision.** For existing content, preserve approved LODs/physics/collision before reauthoring. New static props need intentional pivots, collision suited to interaction and sensible LODs; new skeletal creatures need physics bodies and correct capsule/trace coverage. No arbitrary global triangle budget is imposed by this audit. Validate visual scale and contact first, then set per-platform budgets.

**Animation timing.** Preserve source frame rate and record it explicitly; paired halves must match. Boss authoring currently uses 30 FPS. Preserve root-motion policy, start/release/impact/recovery markers and gameplay clip keys. Verify contact at the authored event frame and interrupted/canceled states; preview playback alone is not acceptance.

**Audio.** Existing footstep pipeline: mono 16-bit PCM 48 kHz and exact manifest hashes. Proposed new VO: dry mono 24-bit PCM 48 kHz, line-ID filenames and take metadata. Music/stems can be stereo with cue/loop information. VO is optional for the text prototype.

## Handoff manifest template

Keep the inventory and dependency manifests small and send them before large content batches. The following is a proposed schema; example paths do not assert that an asset already exists. Exact paired-execution manifest guidance is also included in the JSON deliverable.

```json
{
  "manifest_version": 1,
  "project_commit": "03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca",
  "engine_version": "5.9.x — fill exact local version",
  "assets": [
    {
      "asset_id": "Example_TideJournal",
      "relative_file": "Props/SM_TideJournal.fbx",
      "expected_unreal_path": "/Game/Scaleborn/Props/SM_TideJournal",
      "availability": "existing_local | uploaded | needs_authoring",
      "source_or_listing": "Existing source name or listing URL; no account credentials",
      "license_note": "License/source note held by owner; do not include receipts with unnecessary personal/payment data",
      "sha256": "fill after export",
      "format": "FBX",
      "units": "cm",
      "forward_axis": "+X",
      "up_axis": "+Z",
      "reference_height_cm": null,
      "skeleton_path": null,
      "root_motion_policy": null,
      "frame_rate": null,
      "clip_names": [],
      "material_slots": [],
      "texture_channels": {},
      "dependencies": [],
      "lods": [],
      "collision_notes": "simple/static or specified skeletal physics",
      "review_status": "unreviewed",
      "notes": "Example only; proposed path, not an existing discovered asset"
    }
  ]
}
```

Include source/license notes and hashes where available. Do not include Epic/Fab credentials, API tokens, signing keys or unrelated personal files. Preserve source-distributed runtime libraries when a plugin requires them; exclude regenerable build outputs from ordinary content transfers.

## Evidence and limits

Repository statements about an earlier local inspection are identified as documentary evidence, not a fresh inspection of the user workstation. Exact current package resolution, visual quality, licensing and successful cook/import require the workstation handoff. This audit does not claim any new assets or runtime behaviors have been implemented.

- **E01** — [README.md](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/README.md), 220-265: UE 5.9 toolchain; vendor content and local source art are generally outside git; restore an assembled snapshot or rebuild with supplied scripts; starter map and rebuild routes are named.
- **E02** — [Scaleborn.uproject](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Scaleborn.uproject), 23-155: Enabled engine/vendor plugins; ClothSetupKit alone is marked Optional among the listed vendor descriptors.
- **E03** — [Source/Scaleborn/Scaleborn.Build.cs](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/Scaleborn.Build.cs), 8-27: Scaleborn directly links vendor interaction, inventory, dialogue, rope, wheel, compass, storm and Win64 footstep modules.
- **E04** — `AUDIT:git ls-tree -r --name-only HEAD Content Plugins`, commit 03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca: Seven tracked Content packages; KawaiiPhysics and ScalebornTools plugin source are tracked. None of those seven Content packages is materialized in this scratch working tree.
- **E05** — [Docs/Fatal Executions Plan.md](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Docs/Fatal%20Executions%20Plan.md), 3, 118-128: Nine unarmed executions are installed; six single/dual-katana moves still require paired attacker/victim choreography. Compatible population retargets are derived work, not a new source pack per rig.
- **E06** — [Scripts/build_executions.py](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Scripts/build_executions.py), 1-11, 28-59, 150-186, 368-421: The additional-pair manifest accepts a common source_mesh plus attacker/victim FBXs or installed AnimSequences, normalized impacts, alignment and optional shared-scene metadata; current built-in PAIRS contain no katana move IDs.
- **E07** — [Docs/AssetFidelity/Wardrobe Materials.md](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Docs/AssetFidelity/Wardrobe%20Materials.md), 8-15, 17-27: Four Royal Dress maps were absent from both delivered folder and Fab cache in the documented inspection; a burgundy fallback remains. Other wardrobe issues are integration/visual checks.
- **E08** — [Scripts/wardrobe_pbr.py](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Scripts/wardrobe_pbr.py), 14-18, 22-86: Exact four JPG names and validation/packing policy: roughness and metallic must match dimensions and be grayscale; packed ORM uses white R, roughness G, metallic B.
- **E09** — [Scripts/setup_playable_beach.py](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Scripts/setup_playable_beach.py), 1-20: Starter map, Scarlett player Blueprint, ThirdPerson template and canonical Dragon Blueprint paths.
- **E10** — [Source/Scaleborn/ScalebornOutfitComponent.cpp](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornOutfitComponent.cpp), 96: Active hidden driver mesh is /Game/Characters/Scarlett/Scarlett.
- **E11** — [Docs/Locomotion/Dependencies.md](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Docs/Locomotion/Dependencies.md), 3-11, BodySupport section: Current Scarlett/dragon animation graphs, canonical DEF-* support chains and saddle hierarchy. Missing optional foot-contact tools are explicitly not dependencies.
- **E12** — [Scripts/prepare_world_population.py](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Scripts/prepare_world_population.py), 14-18, 35-43, 161-166: Exact 20-villager and 29-enemy GLB archive names; native humanoid chain detection and procedural/rig preparation already exist.
- **E13** — [Source/Scaleborn/ScalebornWarCamp.cpp](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornWarCamp.cpp), 41-42: Tidemark camp already uses Black_Orc, Orc_Raider, Crouching_Goblin, Ruined_Cottage and an existing wooden cart.
- **E14** — [Source/Scaleborn/ScalebornExpeditionSites.inl](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornExpeditionSites.inl), 29-42, 72-74, 94-105, 134-138: Existing Inga, Branka, Mara, returning Eren, Tide Cave journal, quiet-pipe clue and blackglass-mould reward.
- **E15** — [Source/Scaleborn/ScalebornExpedition.cpp](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornExpedition.cpp), 154-185, 264-268, 537-540, 738-739, 825-858, 1593-1599: Existing lantern, four shared villager appearances, boat, brazier, flame and returned-catch assets. Cave rewards currently use a generic chamber-seal sculpt rather than distinct journal/mould meshes.
- **E16** — [Scripts/prepare_boss_animations.py](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Scripts/prepare_boss_animations.py), 13-43, 901-997: Seven PolyReady source prefixes, 30 FPS preparation, individual boss proportions, role exports and authored extended clips.
- **E17** — [Scripts/import_paragon_encounters.py](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Scripts/import_paragon_encounters.py), 6-54: Grux/Briarbreaker, Sevarog/Tollkeeper, Revenant/Marksman, Boris/Ironhide and Rampage/Tideback native mesh and clip mapping.
- **E18** — [Scripts/prepare_archive_world.py](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Scripts/prepare_archive_world.py), 14-16, 41-50, 63-79: Three Fantasy Architecture archive names and the RPG Monsters And Characters 14 GLB archive, prepared into project-specific packages.
- **E19** — [Scripts/import_camp_armory.py](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Scripts/import_camp_armory.py), 14-17: Exact Nightfall Armory and two armor/weapon source archive names.
- **E20** — [Scripts/export_fitted_camp_armor.py](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Scripts/export_fitted_camp_armor.py), 7-23, 33-66: Reviewed .blend fits, armor validation.json and reference.json are source dependencies; exporter preserves fitted underlayers and UVs and caps an individual garment mesh at 45,000 polygons.
- **E21** — [Scripts/build_rider_animations.py](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Scripts/build_rider_animations.py), 21-67: Generated rider libraries, source pack roots, target driver skeleton and existing retargeter paths.
- **E22** — [Docs/Resident Dialogue and Saves.md](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Docs/Resident%20Dialogue%20and%20Saves.md), 3-13, 47-51: Cometforge local GGUF/runtime setup; authored local leads remain available without a running language model. No final voiced Dani/Onyx line delivery is established here.
- **E23** — [Source/Scaleborn/ScalebornWorldBoss.h](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornWorldBoss.h), 13-17: Twelve existing boss profiles are enumerated; this registry does not identify a separate final-antagonist model/profile.
- **E24** — [Docs/Scaleborn_World_and_Cast_Bible_v1.md](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Docs/Scaleborn_World_and_Cast_Bible_v1.md), 7-23, settlement dossiers, 1108-1122: New biographies/customs/scenes are proposals; Dani/Onyx remain the pair, both survive, Shattered Oath supplies the final killing blow, and there are five shards.
- **E25** — [Source/Scaleborn/ScalebornRiderAdvanced.cpp](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornRiderAdvanced.cpp), 300-351: Portal uses an existing simple glow on a prop; Ward has existing animation routes and applies a timed dragon effect.
- **E26** — [Source/Scaleborn/ScalebornDragonActionComponent.cpp](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornDragonActionComponent.cpp), 80-111, 396-400, 870-886: Canonical Dragon clips are loaded from existing project roots; Ward draws a debug circle; Fireball is currently a short fire burst.
- **E27** — [Source/Scaleborn/ScalebornInventory.cpp](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornInventory.cpp), 79-87: Inventory entries use existing RadialWeaponWheel icons; they are not evidence of a bespoke icon per catalog model.
- **E28** — [Scripts/import_surface_foley.py](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Scripts/import_surface_foley.py), 11-32: Existing staged source manifest expects exactly 30 mono, 16-bit PCM, 48 kHz WAVs: five surfaces, Walk/Run, three variants each.
- **E29** — `AUDIT:01-Voxel-Dragons-Pack-Upload.zip`, ZIP directory; all ten GLTF JSON documents; Unity tar pathname records: Direct metadata inspection confirms variant/formats/animation counts, rigid transform channels, absent skins, absent Unreal native packages, and no license/readme entry in the inspected listings.
- **E30** — [Source/Scaleborn/ScalebornRiderAppearance.cpp](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornRiderAppearance.cpp), 29-88, 111-139: Whole-Outfit array currently includes gauntlet, legplate, boot and back-garment records; dye/cape visual choices are not a modular stat system.
- **E31** — [Scripts/fit_fab_scarlett_armor.py](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Scripts/fit_fab_scarlett_armor.py), 35-43, 46-58: Exact garment source filenames and existing body/face morph names; Royal Dress FBX path is Avatall Eve Lniker Royal Dress/dress_lniker_royal_ex.fbx.
- **E32** — [Source/Scaleborn/ScalebornFabGameplay.cpp](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornFabGameplay.cpp), 262-273, 388, 471, 495: Existing stats, lock-on, psychokinesis, damage-indicator and blood-VFX content references.
- **E33** — [Source/Scaleborn/ScalebornPauseMenu.cpp](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPauseMenu.cpp), 55: Current pause UI can use the engine default font; unique UI typography is not required to prototype the planned data views.
- **E34** — [Source/Scaleborn/ScalebornProgress.cpp](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornProgress.cpp), 134-154: TradeCredits is an existing saved balance; the proposed economy does not require inventing a new currency wallet.
- **E35** — [Source/Scaleborn/ScalebornRiderFirearms.cpp](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornRiderFirearms.cpp), 79-80: RestoredShatteredOath is the preferred loadout mesh with ShatteredOath as fallback; preserve both appropriate package references.
