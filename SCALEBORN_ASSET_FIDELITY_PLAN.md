# Scaleborn — Asset Fidelity and Visual Integration Plan

**Prepared:** December 1, 2026  
**Project:** Scaleborn — Dragon Rider Game  
**Repository:** [DocDamage/newdragongame](https://github.com/DocDamage/newdragongame)  
**Source baseline:** fee0d4354e7d248ab87078f4d92d890ab9783cb0  
**Engine baseline:** Unreal Engine 5.9  
**Status:** Implementation plan. No game code or assets were changed to produce this document; the proposed repairs have not been playtested.  
**Companion document:** SCALEBORN_MASTER_FIX_PLAN.md

## Contents

- [1. Objective and scope](#1-objective-and-scope)
- [2. Findings and evidence limits](#2-findings-and-evidence-limits)
- [3. Work register and implementation order](#3-work-register-and-implementation-order)
- [4. ART-01 — Establish the source and runtime baseline](#4-art-01--establish-the-source-and-runtime-baseline)
- [5. ART-02 — Restore spatial surface classification](#5-art-02--restore-spatial-surface-classification)
- [6. ART-03 — Restore ground material detail](#6-art-03--restore-ground-material-detail)
- [7. ART-04 — Complete sand movement and contact feedback](#7-art-04--complete-sand-movement-and-contact-feedback)
- [8. ART-05 — Resolve the deformation requirement](#8-art-05--resolve-the-deformation-requirement)
- [9. ART-06 — Rebuild coherent regional lighting](#9-art-06--rebuild-coherent-regional-lighting)
- [10. ART-07 — Preserve and refit environmental dressing](#10-art-07--preserve-and-refit-environmental-dressing)
- [11. ART-08 — Restore building identity and material fidelity](#11-art-08--restore-building-identity-and-material-fidelity)
- [12. ART-09 — Repair garment conversion and dye behavior](#12-art-09--repair-garment-conversion-and-dye-behavior)
- [13. ART-10 — Finish Scarlett’s existing visual identity](#13-art-10--finish-scarletts-existing-visual-identity)
- [14. ART-11 — Prove the quality and performance of the pilot](#14-art-11--prove-the-quality-and-performance-of-the-pilot)
- [15. ART-12 — Roll out the proven work](#15-art-12--roll-out-the-proven-work)
- [16. Deliverables and final acceptance](#16-deliverables-and-final-acceptance)
- [17. Source references](#17-source-references)

## 1. Objective and scope

Recover the visual quality and supported behavior of the owned assets inside Scaleborn’s actual playable world. Make the sand convincing at character height, give buildings a clear regional identity and believable relationship to the ground, and finish Scarlett’s current appearance without discarding working character, movement, or customization systems.

The first milestone is **one finished Pirate Beach area, one connected village block, and Scarlett in that environment**. This pilot must establish that integration preserves source material detail, surface behavior, scene composition, and gameplay readability before the same approach is expanded across the map.

This plan addresses the latest concern: the integrated assets do not resemble or behave like their advertised demonstrations. It expands the earlier master plan’s terrain, placement, building-variety, and presentation work. The master plan remains responsible for its gameplay, save/load, dragon-state, control, combat, and enemy-size repairs.

### Implementation constraints

- Continue in the existing Unreal repository. Inspect the current checkout and local instructions, and revalidate each finding against its current version before editing.
- Preserve the intended world layout and coastline. Improve the geometry locally where needed for credible contact and traversal; do not restore overlapping obsolete landscapes simply to recover their shaders.
- Keep the existing CMC Plus movement integration, current Scarlett and dragon assets, appearance choices, equipment fitting, save identifiers, and story state.
- Use owned assets and their original materials as the starting point. Keep the established organic fantasy direction; added detail should support that style.
- Preserve existing snow coverage, snow physical materials, footsteps, sliding, ash behavior, water interaction, streaming, and navigation.
- Inspect the installed binary assets before regenerating them. Several scripts preserve existing materials, and local artist edits may already improve on the checked-in generation baseline.
- Prefer project-owned material instances, configuration, and focused adapters. Keep source pack content available for comparison and future updates.
- Implement in reviewable batches. A source change, successful import, or compile does not establish visual or runtime acceptance.
- Use targeted verification that resolves the specific risk. Add automated checks for data mappings and behavioral boundaries where useful; use visual review for visual quality.
- Do not introduce new age, species, body proportions, or replacement-character assumptions from an older prototype. Finish the current approved Scarlett.

### Relationship to the master fix plan

| Earlier item | Relationship to this plan |
| --- | --- |
| WORLD-01; ENEMY-01/02 | Establish trusted character, building, and enemy scale references before final texture scale and settlement review. Large-enemy correction remains in the master plan. |
| ENV-01/02 | Keep final terrain authority and coherent building/road assemblies while refitting scenery. |
| ENV-03/05 | Reuse valid-lot, entrance-clearance, foundation, and traversal requirements in the pilot. |
| ENV-04 | Expand region-specific architecture selection through ART-08. |
| ENV-06 | Expand into spatial surfaces, close-range materials, sand behavior, and reference-scene comparison. |
| LOC-01 | Coordinate foot contact and movement feedback with ART-04 and ART-10. |
| QA-01; PERF-01 | Use current gameplay routes and measured performance in ART-11/12. |

The order below is specific to this fidelity workstream. It does not reduce the priority of the master plan’s progression-loss, exploit, or broken-state repairs.

## 2. Findings and evidence limits

The source establishes several integration losses. It does not reveal every live material graph, plugin setting, saved appearance choice, or scene in the user’s installed project. Exact advertisement matching also requires the particular video and asset version being compared.

| Finding | Evidence status | Consequence and required response |
| --- | --- | --- |
| Region integration suppresses imported skies, fog, selected water actors, directional lights, and post-process volumes; a shared sky is added separately. | Confirmed source behavior. [S02] | Rebuild the intended regional atmosphere within one coordinated world lighting setup. |
| Reference-coast preparation removes original Landscapes, instanced foliage actors, and rock-spawner actors. Additional scenery can be suppressed by name, size, or failed relocation. | Confirmed source behavior when reference coast is installed. [S03] | Preserve suitable authored dressing and surface data during terrain replacement. |
| The generated coast material starts with a world-map color texture and constant roughness of 0.92. | Confirmed initial generation path; an existing material may have manual improvements. [S05] | Inspect the live graph, then add appropriately scaled ground detail and blends where missing. |
| The map spans about 12.7 km across 3,072 pixels, approximately 4.14 metres per pixel. Regular interior terrain samples are about 12.42 metres apart. | Derived from generation constants; coastline clipping and later overlays differ. [S04] | Retain broad landform/color information while supplying local detail and adequate contact geometry. |
| Sand setup assigns physical materials to original Landscapes or their layers, while the new coast uses replacement static meshes without equivalent sand distribution in the checked-in pipeline. | Confirmed integration gap; live overrides may compensate. [S03][S06][S07][S08] | Verify the actual runtime floor and restore spatial surface recognition. |
| The DynamicDesert seller warns that its old terrain indentation/raising effect does not work through its legacy tessellation implementation in UE5; normal changes remain and sliding is supported. | Official listing, checked December 1, 2026. [W01] | Separate slide/material repairs from a modern deformation implementation. |
| Village generation uses three Viking house meshes for every non-Plains kit. | Confirmed source selection policy. [S13] | Create appropriate regional palettes using owned architecture. |
| Archive architecture textures above 2K are capped at 2K. The importer does not show a blanket replacement with a flat material. | Confirmed import policy; visual impact depends on the source maps and viewing conditions. [S14][S15] | Audit per-asset detail before changing texture budgets or shader channels. |
| The native default visible character uses XANDRA Warrior B; a separate Scarlett mesh drives pose while hidden. | Confirmed native defaults; the live Blueprint and saved appearance must be inspected. [S17] | Trace repairs to visible components and preserve current customization. |
| Royal Dress texture extraction is skipped; the poncho conversion uses flat materials; fitted camp garments share a single source material in their conversion path. | Confirmed script behavior; inspect current generated assets and affected outfits. [S19][S20][S21][S22] | Restore texture meaning and stable material-slot mappings without losing the fitting work. |
| Lumen is already configured in the project. | Confirmed configuration. [S12] | Diagnose material, scene, and quality settings rather than assuming one missing rendering checkbox. |

### Findings that must remain qualified

- Do not report every building’s PBR channels or normals as broken. That has not been demonstrated.
- Do not report the default visible face, eyes, or hair as missing their shaders. Trace the actual visible components first.
- Do not report all foliage or all footsteps as absent. Replacement dressing exists, and FootstepKitLite is integrated conditionally on Win64. [S11][S17]
- Do not treat the basic coast-generation material as proof of every live material node. Existing materials and snow overlays may augment it. [S05][S10]
- Do not equate a passing historical vendor-demo test with current replacement-terrain behavior.
- Do not promise that legacy tessellation can simply be enabled. Modern displacement options require their own integration and performance validation. [W01][W04]

## 3. Work register and implementation order

All tasks begin as **Planned**. Record later status as In progress, Implemented awaiting verification, Verified, Blocked with reason, or Not applicable with evidence.

| ID | Work package | Priority within this plan | Dependencies | Suggested responsibility |
| --- | --- | --- | --- | --- |
| ART-01 | Source, installed-asset, and runtime baseline | First | Complete local content for visual verification | Technical artist + gameplay engineer |
| ART-02 | Spatial surface classification on replacement ground | Core | ART-01; current world transforms | Gameplay engineer + technical artist |
| ART-03 | Ground detail, blends, and shoreline materials | Core | ART-01; ART-02 surface contract | Environment/technical artist |
| ART-04 | Sand sliding and contact feedback | Core | ART-02; representative ART-03 ground | Gameplay/VFX engineer |
| ART-05 | Deformation requirement and implementation branch | Conditional | ART-01 reference behavior; ART-02 | Rendering/technical artist |
| ART-06 | Shared lighting and regional atmosphere | Core | ART-01 | Lighting artist |
| ART-07 | Foliage, rocks, scenic assets, and ground transitions | Core | ART-02/03; stable ART-08 building footprints and entrances | Environment artist + world engineer |
| ART-08 | Building palettes, assembly, and material fidelity | Core | ART-01; master-plan scale/placement rules | Environment/technical artist |
| ART-09 | Garment materials, slot preservation, and dyes | Core | ART-01 visible-character inventory | Character technical artist |
| ART-10 | Scarlett’s visual finish and world presentation | Core | ART-09; representative ART-06 lighting | Character artist |
| ART-11 | Integrated pilot, regression checks, and performance | Required gate | Core tasks in the pilot | QA + art/engineering owners |
| ART-12 | Regional rollout and reproducible delivery | Follow-up | ART-11 passes | World/art owners |

### Recommended batches

1. **Baseline:** complete ART-01 and agree on the concrete comparison references already available from the packs and user’s videos.
2. **Ground and behavior:** define ART-02, implement ART-03 alongside its classification contract, then complete ART-04.
3. **Scene and character:** ART-06/08/09 can progress independently after baseline. Finish ART-07 and ART-10 against the stable ground and lighting.
4. **Pilot:** complete ART-11 on one connected beach-to-village route with Scarlett present.
5. **Rollout:** apply the proven approach through ART-12.

ART-05 is a separately tracked branch. The basic material and behavior repairs can proceed while it is evaluated. If true deformation is part of the chosen advertisement-parity target, that acceptance item remains open until demonstrated or explicitly recorded as a changed target.

## 4. ART-01 — Establish the source and runtime baseline

### Goal

Determine what the user actually sees, which source assets should be compared, and where the source-to-game transformation loses quality.

### Implementation

1. Record the current commit, engine build, plugin/content versions, playable map, platform, resolution, rendering preset, screen percentage/upscaler, and target machine. Record missing local content rather than assuming it is unused.
2. Inventory representative original assets: Pirate Island beach, a Medieval Kingdom building, the slide pack’s supported UE5 demonstration, XANDRA Warrior B, and the currently selected Scarlett outfit.
3. Match each advertisement to its product, version, engine version if stated, scene, and claimed behavior. Keep links and relevant timestamps. Mark unavailable video references as unresolved; use the pack’s supplied demo for the initial technical baseline.
4. Create controlled source-versus-integrated comparisons using matching camera distance, field of view, pose where relevant, lighting, exposure, and rendering settings. Also capture the original authored scene with its own presentation intact.
5. Enter the actual playable map and wait for runtime terrain replacement and streaming. Record the floor actor/component, visual material, material instance parameters, collision mode, physical material, and slide state at each pilot location.
6. Trace Scarlett’s visible components, material parents, saved wardrobe selection, morphs, and colors. Record the hidden pose driver separately.
7. Inspect the current material graphs and importer history before rebuilding. Identify artist-authored improvements, original pack dependencies, and source textures that must be retained.
8. Set the pilot boundary and fixed comparison cameras. Select one sandy slope, a wet shoreline, adjacent rock/grass, a dock or road, a village block, and a place to inspect Scarlett at gameplay and close distances.

### Required evidence

A compact baseline report must identify each asset’s source path, active path, owning import/conversion script, material references, current quality settings, and unresolved limitations. Use current region transforms; avoid stale fixed coordinates.

**Acceptance**

- [ ] The baseline distinguishes original pack presentation, converted asset, and actual gameplay presentation.
- [ ] Ground and character inventories identify the components that actually render and collide.
- [ ] Exact advertised behaviors are classified as supported, lost during integration, version-limited, or still unverified.
- [ ] Before captures and camera/settings records are reproducible.

**Entry points:** project setup, runtime coast installation, region preparation, outfit initialization, and existing slide validation. [S01][S02][S03][S17][S24]

## 5. ART-02 — Restore spatial surface classification

### Goal

Make rendering, sliding, footsteps, sound, trails, and other ground responses agree about the surface beneath the player.

### Implementation

1. Define explicit base surfaces for dry sand, rock, soil/grass, road, wood, and ash as appropriate to the pilot. Treat wetness and snow coverage as overlays where that matches the existing systems; document their precedence.
2. Preserve or regenerate surface masks from authored landscape layers and deliberate region data. Do not infer gameplay surfaces from the color of the world-map atlas.
3. Store coverage in stable world or terrain-local coordinates with a documented transform. Use the same source data for visual blending and gameplay resolution; specify thresholds where a visual blend becomes a gameplay category.
4. Prototype and verify the bridge required by the current collision setup. Valid approaches include material-section physical materials where appropriate or a bounded surface-query adapter that supplies the vendor integration with equivalent surface eligibility. Select based on the actual static mesh, collision trace, and plugin behavior.
5. Confirm whether the current Comp_Slide reads a returned physical-material object, a surface enum, or its GroundPhysMat list. Preserve its supported interface or make a focused adapter; do not assume a shader blend changes collision classification.
6. Map ash and snow deliberately. Preserve existing snow coverage checks, its physical-material override, slide-list handling, footprints, and grooves. A blanket snow material alone is not the whole current eligibility rule. [S09][S10]
7. Define safe behavior outside known coverage and at terrain seams. Do not globally mark an island as sand to force sliding.
8. Update validation locations to resolve from the current world layout and record the actual runtime ground.

### Proposed surface policy to tune in the pilot

| Surface | Movement eligibility | Contact presentation |
| --- | --- | --- |
| Dry sand | Sand sliding on eligible slopes, using the existing supported controller | Sand footsteps, appropriate dust, footprints/trails |
| Wet sand | Explicitly tuned sand policy; keep it identifiable as wet sand | Wet material response and reduced dry dust |
| Ash | Preserve intended ash sliding | Ash-specific color, sound, and particles |
| Rock, road, wood | Their own movement policy | Hard-surface response; no accidental sand trail |
| Soil/grass | Existing intended movement policy | Suitable soil/vegetation feedback |
| Snow-covered ground | Preserve coverage-dependent snow behavior | Existing snow spray, footprints, and grooves |

These are proposed gameplay/art policies, not claims of exact real-world material simulation.

**Acceptance**

- [ ] Runtime probes return intended surfaces on the replacement meshes, including both sides of boundaries.
- [ ] Visual coverage and gameplay classification agree within the documented transition policy.
- [ ] Grass, roads, docks, and rock do not inherit sand behavior.
- [ ] Ash and snow retain their intended behavior after streaming, reload, and region-transform changes.

**Entry points:** coast generation/import, reference-coast placement, sand setup and adapter, snow coverage. [S03][S04][S05][S06][S07][S08][S09][S10]

## 6. ART-03 — Restore ground material detail

### Goal

Make the playable terrain credible at boot height while preserving the broad world layout.

### Implementation

1. Audit the live M_ReferenceCoast and its instances. Keep valid local improvements and snow augmentation.
2. Retain broad map color only where it helps the intended art direction. Add correctly scaled repeating surface detail, normals, roughness variation, and controlled breakup for sand, rock, soil, and grass.
3. Use ART-02 coverage data for coherent terrain blends. Review whether height-aware blends, decals, meshes, or other existing project techniques are the simplest appropriate solution at each transition.
4. Add readable dune/ripple structure at useful scales. Use geometry where silhouette, contact, or traversal requires it; use material detail for smaller shading features. Evaluate the coarse regular ground sampling at the pilot’s slopes, shoreline, steps, and foundations.
5. Add a deliberate wetness transition at the shoreline, tied to the project’s actual water/shore definition. Avoid a static painted brown strip being the sole representation of wet sand.
6. Correct texture scale and UV/world alignment across island pieces. Keep grain size, rock detail, and grass/soil patterns consistent with Scarlett and nearby buildings.
7. Add limited local debris and small surface objects where useful. Coordinate placement with roads, water, footprints, and performance.
8. Make the authoring/import workflow reproduce the improved assignments. Avoid a future regeneration silently reverting to the basic graph.

**Acceptance**

- [ ] Fixed close and gameplay cameras show appropriate detail and light response without obvious seams or distracting repetition.
- [ ] Sand, rock, soil/grass, and wet shore remain visually distinct under the pilot’s lighting conditions.
- [ ] Local geometry supports credible contact and accessible building/shore transitions.
- [ ] The material remains assigned after terrain regeneration, map reload, and streaming; snow still renders correctly.

**Entry points:** terrain build/import and snow overlays. [S04][S05][S10]

## 7. ART-04 — Complete sand movement and contact feedback

### Goal

Make the supported sand interaction work on the current playable floor, with consistent visual, audio, and movement feedback.

### Implementation

1. Verify that the vendor slide component loads and that its reflected properties and expected assets match the installed pack version. Separate component-load failures from ineligible-floor failures.
2. Test slide entry, downhill travel, steering, animation, floor handling, and exit on classified sand. Preserve existing movement ownership and avoid a second competing slide controller.
3. Cover transitions onto firm ground, dune lips, falling, landing, entering water, and action interruptions. Restore any changed movement settings on every exit path.
4. Inspect FootstepKitLite and the vendor effect mappings before adding new footsteps or particles. Establish one owner for each foot-contact event and effect.
5. Route footsteps, sound, dust, footprints, and slide trails through the resolved surface. Preserve snow and ash distinctions.
6. Implement missing sand marks using a technique suitable for the actual terrain and budget. Document lifetime, maximum count or coverage, pooling/reset behavior, slope projection, and how marks avoid walls and unrelated surfaces.
7. Review dragon landing/takeoff dust where it intersects the pilot. Existing general land dust does not by itself establish sand-specific response. Improve surface selection where needed without redesigning flight effects. [S25]
8. Validate through normal gameplay on the replacement terrain. Retain useful focused tests, but update legacy-coordinate and editor-Landscape assumptions.

**Acceptance**

- [ ] Sand slides start and end on intended surfaces and slopes, with stable animation and movement restoration.
- [ ] One intended contact event produces one intended set of effects.
- [ ] Sand, wet sand, ash, snow, and hard ground produce the configured responses.
- [ ] Footprints/trails have bounded resource use and do not visibly project onto nearby walls or unrelated surfaces.
- [ ] Existing snow, water, mounted, and ordinary walking behavior remain functional.

**Entry points:** sand adapter, FootstepKitLite integration, snow stamping, dragon dust, and current slide tests. [S09][S10][S11][S17][S24][S25]

## 8. ART-05 — Resolve the deformation requirement

### Goal

State precisely which advertised sand effect is expected and implement that level honestly.

The seller’s current warning means the old pack’s geometric indentation cannot be counted as a feature recovered simply by restoring its slide component. Modern Nanite displacement is a possible separate technical avenue, not a guaranteed drop-in replacement. [W01][W04]

### Three distinct acceptance levels

| Level | Visible result | Additional requirement |
| --- | --- | --- |
| Surface marks | Footprints/grooves change color and normal response | Correct projection, blending, lifetime, and surface eligibility |
| Rendered deformation | Tracks change the rendered surface shape | Compatible material/mesh implementation and a measured rendering budget |
| Physical deformation | The changed surface also affects collision/contact | Collision, movement, traces, foot placement, persistence/reset, and gameplay validation |

### Implementation

1. Use ART-01 references to record the required level. If the reference is unclear, preserve the unresolved requirement explicitly while finishing the supported material and slide work.
2. Inspect what the installed pack still provides and what can be reused.
3. For rendered or physical deformation, prototype one small patch in the actual engine version and target platform. Evaluate the supported approach and its interaction with the current terrain, shadows, snow, water boundaries, and streaming.
4. Specify whether tracks persist across travel, reload, and streaming. Keep the simplest policy that meets the desired experience.
5. If collision remains unchanged, describe the result as visual deformation. Do not imply that the character or dragon interacts with displaced collision.
6. Continue the core fidelity work independently. If this branch cannot meet its target, record the unmet requirement and evidence rather than marking advertisement parity complete.

**Acceptance**

- [ ] The required level and any known limitation are explicit.
- [ ] No legacy-tessellation toggle is presented as the solution.
- [ ] Demonstrations show the actual rendered and collision behavior separately.
- [ ] The selected implementation meets its measured budget and persistence/reset policy.

## 9. ART-06 — Rebuild coherent regional lighting

### Goal

Recover the environments’ intended atmosphere within a connected world.

### Implementation

1. Compare original demo lighting and the shared Scaleborn setup. Inventory the removed sun/sky/fog/post-process contribution, useful local lights, and water-related presentation.
2. Keep a coordinated global sky, sun, and exposure policy. Translate appropriate regional mood into deliberate local lighting, fog, color treatment, and post-process settings.
3. Retain or reproduce useful source light beams, smoke, and other presentation effects where they suit the game.
4. Review material response under neutral light before compensating with grading. Avoid hiding a material conversion defect through extreme exposure or saturation.
5. Verify water and required source dependencies in the installed project. The official Pirate Island and Medieval Kingdom listings describe specific Water-related dependencies; check their actual installed versions and project use. [W02][W03]
6. Use representative transitions between outdoor light, shade, shoreline, and interiors. If the game changes time or weather, include those relevant states.
7. Profile quality changes on the target machine. Lumen is already configured; select improvements from observed problems and measured costs. [S12]

**Acceptance**

- [ ] The pilot preserves a coherent mood and readable materials at normal gameplay exposure.
- [ ] Region transitions avoid duplicate global lights, abrupt grading jumps, and unintended overexposure.
- [ ] Scarlett, buildings, foliage, and ground respond coherently to the same lighting.
- [ ] Original-versus-integrated differences are documented as recovered, intentional, or unresolved.

**Entry points:** region suppression, shared beach effects/sky, renderer configuration, source pack scenes. [S02][S12][W02][W03]

## 10. ART-07 — Preserve and refit environmental dressing

### Goal

Recover the authored vegetation, rocks, scenic forms, and ground transitions that make the world feel composed.

### Implementation

1. Separate retirement of obsolete terrain from migration of useful foliage and rock instances.
2. Inventory original instance types, transforms, material references, species, densities, and regional distribution. Record retained, moved, replaced, and suppressed actors with reasons.
3. Reproject suitable dressing onto the final terrain while preserving region identity. Reject placements in water, roads, entrances, building footprints, and required traversal spaces.
4. Review broad name/size suppression rules. Replace fragile guesses with explicit metadata or reviewed exceptions where needed for scenic cliffs, large rocks, background formations, and assemblies.
5. Keep modular building and road relationships coherent during movement. Use the master plan’s assembly and terrain-authority fixes.
6. Inspect converted prefabs for useful omitted presentation: decals, local effects, component-level paint/data, and lights where present. Do not assume every prefab had each feature.
7. Add deliberate transitions at foundations and paths using appropriate rubble, soil, vegetation, edging, decals, and geometry. Keep entrances and collision readable.
8. Verify streaming and regeneration do not duplicate, erase, or gradually shift migrated dressing.

**Acceptance**

- [ ] The pilot’s ground-level views retain the useful richness of the source scene.
- [ ] Foliage and rocks are grounded, region-appropriate, and clear of routes and entrances.
- [ ] Scenic assets are removed or retained for recorded reasons.
- [ ] Dressing survives unload/reload and the documented rebuild workflow without duplication or drift.

**Entry points:** reference-coast preparation and prefab reconstruction scripts. [S03][S26][S27][S28]

## 11. ART-08 — Restore building identity and material fidelity

### Goal

Use the owned architecture as coherent regional settlements and preserve the materials that give each structure character.

### Implementation

1. Replace the non-Plains fallback to the same three Viking houses with curated palettes keyed to region, settlement function, scale, and architectural style. Use existing appropriate kit content.
2. Select a representative cottage, workshop/forge, waterfront structure, and landmark for source-versus-game inspection.
3. Verify source material slots, texture references, UVs, base color, normal direction, packed channel meanings, roughness/metallic factors, and any required alpha/emissive behavior. Inspect native Unreal assets and converted GLBs according to their actual pipelines.
4. Review the blanket 2K cap per asset. Measure source, imported maximum, and resident texture dimensions; account for UV layout and camera distance. Increase selected budgets only where the comparison demonstrates a useful gain.
5. Preserve original master materials or compatible project-owned instances where possible. Record deliberate simplifications individually.
6. Apply the master plan’s scale, footprint, foundation, entrance, and assembly rules. Use suitable regional foundations, stairs, ramps, retaining walls, and approaches.
7. Make the village block read as a place with a purpose: building roles, street orientation, usable entrances, believable service space, and a hierarchy of landmarks.
8. Preserve navigable paths and required interactions. Add dressing only after structures fit the final ground.

**Acceptance**

- [ ] Different settlement kits use deliberately appropriate architecture instead of the same automatic fallback.
- [ ] Representative building materials retain source detail or have a documented, visually reviewed adaptation.
- [ ] Texture-budget changes are supported by camera comparisons and memory measurements.
- [ ] The pilot block has grounded buildings, usable entrances, coherent roads, and no improvised mismatched roof/foundation assemblies.
- [ ] Scale is reviewed with Scarlett, a dragon where relevant, and the master plan’s trusted references.

**Entry points:** village selection, archive imports/placement, camp assembly and foundations. [S13][S14][S15][S16][S29]

## 12. ART-09 — Repair garment conversion and dye behavior

### Goal

Retain garment material identity and source detail through fitting, import, customization, and save/load.

### Implementation

1. Start from ART-01’s currently visible appearance inventory. Trace each affected garment through its own conversion path; do not repair the hidden pose driver and count that as a visible improvement.
2. Replace the shared Vendor slot identity with stable identifiers for each source garment material. Carry the identifiers through the export manifest, fitted mesh, and import mapping.
3. Restore the corresponding material to each fitted slot. Preserve the existing separate body/hand/leg underlayer mappings. Keep the valid single-material path for genuinely atlased items.
4. Record map purpose, channel mapping, color space, normal convention, UV transforms, and scalar factors. Verify packed layouts rather than treating an arbitrary Roughness image as ORM.
5. Support required external texture references as well as packed images. Missing or unsupported material inputs must produce an actionable item/slot diagnostic instead of silently becoming flat constants.
6. Preserve or reconstruct source material operations where necessary. Handle AO, opacity, emissive, or other properties when the actual garment uses them; avoid blanket shader changes without evidence.
7. Inspect Royal Dress and poncho outputs specifically. Restore compatible fabric detail while preserving the useful fitting/morph work. For the poncho’s replacement geometry, transfer, rebake, or author detail for its actual UVs; old maps cannot be assumed to fit.
8. Define dyeable regions with appropriate masks or slot rules. Preserve metal, trim, lining, ornament, and exposed skin unless deliberately designated dyeable.
9. Keep appearance IDs and saved colors compatible. Restore Original correctly and remove stale overrides when changing garments.
10. Preserve artist-edited assets during regeneration. Make conversion changes reviewable and rerunnable without destroying unrelated material work.

### Representative verification set

Use the default Warrior B appearance, Royal Dress, poncho, one real multi-material imported garment, and one single-material garment. If a required class is unavailable, record that gap and do not claim that path passed.

**Acceptance**

- [ ] Source slot identities map to the correct fitted materials without missing or collapsed assignments.
- [ ] Diagnostic views verify applicable texture channels, color spaces, normals, and UV correspondence.
- [ ] Missing inputs produce a clear report naming the item and slot.
- [ ] Fabric, leather, metal, and ornament retain their intended differences during light/character rotation.
- [ ] Dye affects intended regions; Original and saved looks restore correctly; overrides do not leak between outfits.
- [ ] Representative idle, run, guard, attack, mounted, and relevant body-shape poses preserve fit and material detail.

**Entry points:** visible outfit/appearance system and garment preparation/import scripts. [S17][S18][S19][S20][S21][S22]

## 13. ART-10 — Finish Scarlett’s existing visual identity

### Goal

Give the current Scarlett a coherent, recognizable finish while keeping her established character and customization.

### Implementation

1. Use the current accepted appearance as the starting reference. Document the intended silhouette, hair treatment, principal colors, outfit hierarchy, and relationship to the dragon-rider role.
2. Refine material separation and fine detail on the actual visible components. Keep skin, hair, cloth, leather, metal, and accessories legible at the normal camera distance.
3. Inspect face/eye/hair materials only after tracing their live parents and parameters. Correct demonstrated defects without assuming the source shaders are missing.
4. Preserve current morph controls, saved looks, equipment attachment, cape behavior, animation compatibility, and useful garment fitting.
5. Review default and representative alternate outfits as variations of the same character. Avoid using a uniform tint over every material as the main method of coherence.
6. Compare a controlled source/fitted presentation with actual gameplay lighting. Also inspect the wardrobe menu separately: its capture settings and disabled cloth simulation differ from the game. [S23]
7. Capture motion as well as stills. Look for clothing clipping, stretched patterns, disconnected accessories, weak silhouettes, and material response that changes unexpectedly during animation.
8. Make the menu useful for appearance selection, with readable colors and material differences. It does not need to duplicate every world lighting condition.

**Acceptance**

- [ ] Scarlett remains the existing character, with preserved saved customization and animation compatibility.
- [ ] Default and selected alternate looks have a deliberate material/color hierarchy at gameplay distance.
- [ ] Source/fitted, menu, and in-world captures identify the same selected outfit and explain remaining differences.
- [ ] No claimed skin, eye, or hair repair is based only on a hidden mesh or an unrelated export script.

**Entry points:** outfit defaults, appearance application, and menu capture. [S17][S18][S23]

## 14. ART-11 — Prove the quality and performance of the pilot

### Pilot route

Build one connected route through dry beach, a slideable dune, a wet shore, adjacent hard ground, a dock/road, and the village block. Use Scarlett’s default look and representative affected outfits. Include a dragon landing/takeoff where it is relevant to ground response.

### Required verification matrix

| Review | Evidence required | Pass condition |
| --- | --- | --- |
| Source fidelity | Matched source/integrated views and current material inventories | No unexplained loss of source detail in the reviewed assets |
| Ground close-up | Fixed boot-height and gameplay cameras | Correct scale, readable sand/wetness, coherent blends and contact |
| Surface response | Actual floor/material/classification and slide-state observations | Intended behavior on sand and clean transitions to other surfaces |
| Scene composition | Approach, walking, and overhead views | Grounded architecture, restored useful dressing, clear routes |
| Scarlett | Neutral/source comparison, menu view, gameplay stills and motion | Preserved material identity, fitting, dyes, and character readability |
| Streaming/save | Leave/return, reload, and saved-appearance checks | Surfaces, dressing, materials, and looks remain consistent |
| Performance | Same route, settings, hardware, and capture conditions before/after | Meets the project’s target with measured and documented tradeoffs |

### Performance method

Record the project’s existing target and test configuration before optimization. Measure CPU/GPU frame time, visible loading hitches, texture residency/pool pressure, and the effect/instance counts relevant to changed content. Compare representative steady traversal and asset arrival rather than unrelated scenes.

Use the simplest optimizations that address observed costs: appropriate texture budgets, instancing, effect bounds/lifetime, culling/LOD settings, or supported mesh rendering options. Do not turn every asset to maximum resolution or every graphics setting to cinematic by default.

If a formal performance target is not documented, record the current stable baseline and the measured change. Mark the final target as unresolved instead of inventing an FPS promise.

### Review gate

The pilot is ready for rollout when the required visual and behavioral checks pass and the performance result is documented. Compile success, actor counts, or successful teleportation alone cannot satisfy this gate.

Any missing source asset, unavailable runtime, or unresolved material discrepancy remains visible in the report. End optional testing once the concrete risks and required acceptance conditions are resolved.

## 15. ART-12 — Roll out the proven work

### Implementation

1. Apply the proven surface/material workflow to the remaining regions in small batches. Keep each region’s appropriate palette, species, architecture, and atmosphere.
2. Reuse the shared surface contract while configuring regional materials and effects. Do not collapse every region into the pilot’s sand or lighting treatment.
3. Update generation/import scripts, configuration, and documentation together so future rebuilds retain the improvements.
4. Keep the comparison scene and a short representative route for regression review.
5. Recheck only the relevant dependencies when a region changes: surface recognition, snow/ash, water, streaming, architecture grounding, saved appearance, and measured performance.
6. Record deliberate source differences and remaining advertisement limitations.
7. Integrate results with the master fix plan’s item statuses. Do not mark enemy scale, save/load, or combat repairs complete merely because the visual pilot passed.

**Acceptance**

- [ ] Each completed region has current evidence and no unresolved critical surface/placement regression.
- [ ] Importing, regenerating, or reopening the project preserves the documented material and dressing setup.
- [ ] Source-reference assets remain available for comparison.
- [ ] The master plan and this plan agree on implemented, verified, and outstanding work.

## 16. Deliverables and final acceptance

### Expected implementation deliverables

Use a focused documentation folder in the repository, such as Docs/AssetFidelity, when implementing. Include:

1. **Baseline report:** engine/content versions, active assets, current rendering settings, source references, and reproducible cameras.
2. **Surface specification:** surface/overlay definitions, coverage data, collision or query bridge, transition rules, and consumers.
3. **Material audit:** representative building and garment slot/map mappings, identified losses, repairs, and deliberate compromises.
4. **Migration report:** retained, moved, and suppressed scenery with reasons.
5. **Pilot evidence:** matched source/integrated captures, gameplay clips, surface-response observations, and performance measurements.
6. **Rebuild instructions:** exact authoring/import order and how artist edits are preserved.
7. **Completion report:** commits/assets changed, checks actually run, unresolved limitations, and remaining master-plan dependencies.

Keep filenames and asset IDs stable where existing saves or scripts depend on them. Document migrations when changes are necessary.

### Final checklist

- [ ] Current installed assets and the actual runtime floor were inspected before repairs.
- [ ] The source packs’ appearance was compared under controlled conditions.
- [ ] Replacement terrain has useful close-range detail and correct material scale.
- [ ] Sand appearance and gameplay classification agree on the current terrain.
- [ ] Sliding, contact effects, footprints/trails, and hard-ground exits behave as specified.
- [ ] Ash, snow, water, ordinary locomotion, and mounted behavior remain functional.
- [ ] The required level of sand deformation is explicit and honestly verified or left open.
- [ ] Regional lighting recovers intended atmosphere within a coordinated world setup.
- [ ] Useful foliage, rock dressing, and scenic forms survive terrain conversion.
- [ ] Building palettes fit their regions; structures, entrances, and roads fit the ground.
- [ ] Representative building materials and texture budgets pass source comparison.
- [ ] Garment conversion preserves slot identity, texture meaning, fitting, and dye boundaries.
- [ ] Scarlett’s current identity and saved appearance remain intact and visually coherent.
- [ ] The pilot passes the documented visual, behavioral, streaming, and performance gate.
- [ ] The improvements survive the normal regeneration and import workflow.
- [ ] Remaining limitations and unrelated master-plan repairs are accurately reported.

## 17. Source references

Repository references below are pinned to the audited commit. Revalidate against the implementation checkout before editing. Function and script names in this plan identify entry points; the full installed project is required to inspect binary assets and run the game.

### Project source

[S01]: https://github.com/DocDamage/newdragongame/blob/fee0d4354e7d248ab87078f4d92d890ab9783cb0/README.md
[S02]: https://github.com/DocDamage/newdragongame/blob/fee0d4354e7d248ab87078f4d92d890ab9783cb0/Source/Scaleborn/ScalebornFabRegions.cpp
[S03]: https://github.com/DocDamage/newdragongame/blob/fee0d4354e7d248ab87078f4d92d890ab9783cb0/Source/Scaleborn/ScalebornReferenceCoast.cpp
[S04]: https://github.com/DocDamage/newdragongame/blob/fee0d4354e7d248ab87078f4d92d890ab9783cb0/Scripts/build_reference_coast.py
[S05]: https://github.com/DocDamage/newdragongame/blob/fee0d4354e7d248ab87078f4d92d890ab9783cb0/Scripts/import_reference_coast.py
[S06]: https://github.com/DocDamage/newdragongame/blob/fee0d4354e7d248ab87078f4d92d890ab9783cb0/Scripts/setup_sand_slide.py
[S07]: https://github.com/DocDamage/newdragongame/blob/fee0d4354e7d248ab87078f4d92d890ab9783cb0/Scripts/setup_beach_sand_slide.py
[S08]: https://github.com/DocDamage/newdragongame/blob/fee0d4354e7d248ab87078f4d92d890ab9783cb0/Scripts/setup_volcano_ash_slide.py
[S09]: https://github.com/DocDamage/newdragongame/blob/fee0d4354e7d248ab87078f4d92d890ab9783cb0/Source/Scaleborn/ScalebornSandSlide.cpp
[S10]: https://github.com/DocDamage/newdragongame/blob/fee0d4354e7d248ab87078f4d92d890ab9783cb0/Source/Scaleborn/ScalebornSnow.cpp
[S11]: https://github.com/DocDamage/newdragongame/blob/fee0d4354e7d248ab87078f4d92d890ab9783cb0/Source/Scaleborn/Scaleborn.Build.cs
[S12]: https://github.com/DocDamage/newdragongame/blob/fee0d4354e7d248ab87078f4d92d890ab9783cb0/Config/DefaultEngine.ini
[S13]: https://github.com/DocDamage/newdragongame/blob/fee0d4354e7d248ab87078f4d92d890ab9783cb0/Source/Scaleborn/ScalebornExpedition.cpp
[S14]: https://github.com/DocDamage/newdragongame/blob/fee0d4354e7d248ab87078f4d92d890ab9783cb0/Scripts/import_archive_world.py
[S15]: https://github.com/DocDamage/newdragongame/blob/fee0d4354e7d248ab87078f4d92d890ab9783cb0/Scripts/prepare_archive_world.py
[S16]: https://github.com/DocDamage/newdragongame/blob/fee0d4354e7d248ab87078f4d92d890ab9783cb0/Source/Scaleborn/ScalebornArchiveArchitecture.cpp
[S17]: https://github.com/DocDamage/newdragongame/blob/fee0d4354e7d248ab87078f4d92d890ab9783cb0/Source/Scaleborn/ScalebornOutfitComponent.cpp
[S18]: https://github.com/DocDamage/newdragongame/blob/fee0d4354e7d248ab87078f4d92d890ab9783cb0/Source/Scaleborn/ScalebornRiderAppearance.cpp
[S19]: https://github.com/DocDamage/newdragongame/blob/fee0d4354e7d248ab87078f4d92d890ab9783cb0/Scripts/fit_fab_scarlett_armor.py
[S20]: https://github.com/DocDamage/newdragongame/blob/fee0d4354e7d248ab87078f4d92d890ab9783cb0/Scripts/import_fab_scarlett_armor.py
[S21]: https://github.com/DocDamage/newdragongame/blob/fee0d4354e7d248ab87078f4d92d890ab9783cb0/Scripts/export_fitted_camp_armor.py
[S22]: https://github.com/DocDamage/newdragongame/blob/fee0d4354e7d248ab87078f4d92d890ab9783cb0/Scripts/import_fitted_camp_armor.py
[S23]: https://github.com/DocDamage/newdragongame/blob/fee0d4354e7d248ab87078f4d92d890ab9783cb0/Source/Scaleborn/ScalebornAppearanceMenu.cpp
[S24]: https://github.com/DocDamage/newdragongame/blob/fee0d4354e7d248ab87078f4d92d890ab9783cb0/Scripts/test_sand_slide.py
[S25]: https://github.com/DocDamage/newdragongame/blob/fee0d4354e7d248ab87078f4d92d890ab9783cb0/Source/Scaleborn/ScalebornFlightEffects.cpp
[S26]: https://github.com/DocDamage/newdragongame/blob/fee0d4354e7d248ab87078f4d92d890ab9783cb0/Scripts/setup_fab_locations.py
[S27]: https://github.com/DocDamage/newdragongame/blob/fee0d4354e7d248ab87078f4d92d890ab9783cb0/Scripts/setup_fab_outposts.py
[S28]: https://github.com/DocDamage/newdragongame/blob/fee0d4354e7d248ab87078f4d92d890ab9783cb0/Scripts/setup_southeast_coast.py
[S29]: https://github.com/DocDamage/newdragongame/blob/fee0d4354e7d248ab87078f4d92d890ab9783cb0/Source/Scaleborn/ScalebornWarCamp.cpp

| Reference | Entry point |
| --- | --- |
| [S01] | README — installed content, engine, and plugin setup |
| [S02] | ScalebornFabRegions.cpp — imported scene suppression and shared sky/effects |
| [S03] | ScalebornReferenceCoast.cpp — terrain installation, source removal, scenery relocation |
| [S04] | build_reference_coast.py — terrain dimensions, sampling, and broad color |
| [S05] | import_reference_coast.py — generated material, mesh collision, and assignment |
| [S06], [S07], [S08] | Original desert, beach, and ash physical-material setup |
| [S09], [S10] | Slide adapter and snow material/coverage/track integration |
| [S11] | Build configuration — FootstepKitLite dependency |
| [S12] | Renderer configuration |
| [S13] | Village architecture selection |
| [S14], [S15], [S16] | Archive extraction, import, texture budget, and placement |
| [S17], [S18] | Visible Scarlett outfit, saved appearance, and customization |
| [S19], [S20] | Fitted garment material extraction and import |
| [S21], [S22] | Camp-garment material-slot export and restoration |
| [S23] | Appearance menu capture settings |
| [S24] | Existing sand-slide validation and location assumptions |
| [S25] | Dragon flight/landing dust |
| [S26], [S27], [S28] | Prefab reconstruction paths |
| [S29] | Camp structure assembly and scale |

### Official asset and engine references

- **[W01 — DynamicDesert+SlideSystem](https://www.fab.com/listings/a33124ee-0210-45fd-a738-b8dd5b02f866):** current support status and the legacy-tessellation limitation.
- **[W02 — Pirate Island](https://www.fab.com/listings/3074f764-da0c-4b18-8687-1c246fe361f4):** intended environment features, rendering support, and dependencies.
- **[W03 — Medieval Kingdom](https://www.fab.com/listings/42d4a792-2b66-423d-9b20-84d6b2c578d8):** modular architecture, foliage, scene effects, and dependencies.
- **[W04 — Epic: Nanite Virtualized Geometry](https://dev.epicgames.com/documentation/en-us/unreal-engine/nanite-virtualized-geometry-in-unreal-engine):** modern Nanite capabilities, including material-driven runtime displacement; evaluate the installed engine/platform before selecting an implementation.

[W01]: https://www.fab.com/listings/a33124ee-0210-45fd-a738-b8dd5b02f866
[W02]: https://www.fab.com/listings/3074f764-da0c-4b18-8687-1c246fe361f4
[W03]: https://www.fab.com/listings/42d4a792-2b66-423d-9b20-84d6b2c578d8
[W04]: https://dev.epicgames.com/documentation/en-us/unreal-engine/nanite-virtualized-geometry-in-unreal-engine

