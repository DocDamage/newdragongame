# SCALEBORN — NPC and Environment Implementation Plan

**Prepared:** December 2, 2026  
**Project:** Scaleborn, existing Unreal Engine game  
**Repository:** [DocDamage/newdragongame](https://github.com/DocDamage/newdragongame)  
**Source reviewed:** `main` during this conversation; GitHub search results referenced `fee0d4354e7d248ab87078f4d92d890ab9783cb0`. Recheck the actual working branch before implementation.  
**Document status:** Implementation plan. No game changes, Unreal execution, or packaged-build verification were performed while preparing it.

## 1. Goal and scope

Complete the Cometforge NPC integration and use the newly acquired environment assets to improve the appearance and surface response of Scaleborn's beaches, volcanic terrain, burned woodland, and gravel routes.

This plan consolidates the current session's discussion of:

- Cometforge installation, model operation, resident dialogue, NPC identity, memory, saves, compatibility, and packaging.
- Beach sand, lava stone, volcanic sand, ash, burnt firewood, burnt grass, burnt forest floor, and gravel roads.
- Material maps, texture scale, terrain geometry, landscape blending, wet shorelines, environmental placement, and the painterly visual direction.
- Footsteps, footprints, sand and ash spray, sliding, movement response, and designated heat hazards.
- A small, playable environment example followed by wider rollout and combined performance checks.

### Required outcomes

1. Residents produce real generated replies through the existing interaction interface.
2. NPC memory restores with the correct game save and stays isolated from other playthroughs and editor tests.
3. Each environment has readable, cohesive materials and believable transitions at normal gameplay distances.
4. Surface sounds, particles, footprints where implemented, and sliding agree with the ground the player can see.
5. Existing maps, progression, interaction controls, and working sand-slide behavior remain functional.
6. A packaged Win64 build demonstrates the complete result on the intended hardware.

### Working rules

- Continue the existing Unreal project and its current systems. Make focused changes rather than restarting or replacing the architecture.
- Use the user's supplied assets. Record missing maps, meshes, or dependencies before choosing a substitute; do not introduce unauthorized placeholders or purchases.
- Preserve the painterly art direction through palette, material response, detail strength, lighting, and composition.
- Keep data, material authoring, NPC persistence, and surface feedback in their appropriate modules. Avoid expanding the player controller into a general-purpose environment manager.
- Treat screenshots and source inspection as different evidence from runtime behavior. Mark each verification honestly.
- Full granular sand simulation, a new fluid solver, a whole-world destruction system, voice generation, and a new quest-generation system are outside this implementation scope.

## 2. Verified baseline and unresolved details

The following findings came from repository files and publisher documentation inspected during the conversation. They describe source/configuration evidence, not a fresh local playtest.

| Area | Evidence from this session | Implication |
| --- | --- | --- |
| Engine declaration | `Scaleborn.uproject` declares UE 5.9. [R1] | Confirm the actual installed engine and project association before building. |
| Plugin declaration | `CometforgeNPC` is enabled for Win64 and appears in the game's module dependencies. [R1] [R2] | Basic project hookup already exists. |
| Publisher compatibility | The dedicated setup documentation lists UE 5.7 and Win64. [P2] | Compatibility with the project's declared version needs a local build and runtime check. |
| Resident dialogue | `OpenResidentDialogue()` creates the custom widget, supplies the resident's name, builds `NpcId` from region/population ID, identifies Scarlett, and adds a scripted greeting. [R3] | Extend this existing route. |
| Dialogue controls | The custom widget handles closing, controller question submission, and reply scrolling. [R4] | Preserve these controls and test them during generation. |
| Current persona | The prompt identifies a local resident and discourages invented objectives, rewards, relationships, and world changes. [R3] | More specific world knowledge must be supplied deliberately. |
| Existing dialogue test | The smoke test opens the widget and checks the greeting. It does not submit a question or validate inference. [R6] | A genuine model-response check is still required. |
| Game persistence | The inspected progress implementation saves/loads game state without Cometforge memory calls. [R5] | Memory synchronization is an integration task. |
| Save names | Normal progress uses `ScalebornShatteredOath`; explicit PIE save/load uses `ScalebornInventoryPIE`. [R5] | Mirror the existing separation when adding memory. |
| Beach sliding | The setup script assigns `PhyMat_Sand` to the beach's sand layer and refreshes landscape collision. [R7] | Preserve the physical assignment when changing the visual material. |
| Volcanic sliding | The setup script assigns the same sand physical material to VolcanoLand layer infos ending `_Base`; rock, lava, and crater layers retain their treatment. [R8] | Ash can share movement behavior while receiving distinct feedback. |
| Slide spray | The C++ wrapper restores the pack's default sand spray unless applying its snow override. It has no explicit volcanic-ash selection. [R9] | Dark ash spray needs a separate hookup. |
| Runtime files | The project README identifies Cometforge's model directory and third-party inference libraries as runtime requirements. [R10] | Validate their presence in the packaged application. |

### Not yet established

- The installed Cometforge version, exact C++ interfaces, local configuration overrides, and contents of its `Docs/KNOWNISSUES.md`.
- A successful generated conversation, reliable memory restoration, and functioning packaged inference on the user's machine.
- The contents and import state of the newly downloaded asset packs: complete materials versus individual images; texture sets versus meshes; map packing, scale, resolution, and dependencies.
- Whether the current imported landscape assets already contain some desired material features.
- The current coverage of surface-specific footstep and footprint settings in external plugins or binary assets.
- Frame-time, VRAM, streaming, and reply-latency measurements with both the new environment materials and local inference active.

## 3. Implementation sequence

The environment intake can proceed alongside the NPC audit. Complete each dependency before rolling its changes across the game.

| Batch | Work | Dependency | Completion evidence |
| --- | --- | --- | --- |
| 00 | Verify branch, engine, installed plugin, assets, and baseline behavior | None | Short inventory and baseline captures |
| 01 | Prove Cometforge model operation through the existing resident UI | Plugin/API audit | Generated reply in editor and a packaged smoke test |
| 02 | Integrate memory with saves and asynchronous conversation lifecycle | Batch 01 and installed memory contract | Save isolation and restore results |
| 03 | Inventory/import the eight environment asset categories | Asset access | Map/mesh manifest and correctly configured materials |
| 04 | Build one beach section and one burned-woodland-to-volcanic route | Batch 03 | Consistent gameplay-view comparisons |
| 05 | Connect surface classification, sounds, particles, footprints, and movement | Existing surface audit and Batch 04 | Traversal and boundary checks |
| 06 | Improve resident knowledge using actual game state | Batch 02 | Grounded replies without unauthorized gameplay changes |
| 07 | Validate the environment and NPC system together, then expand | Batches 02, 04, 05, 06 | Packaged acceptance report and measured performance |

## 4. Batch 00 — Establish the implementation baseline

### 4.1 Project and plugin audit

- [ ] Confirm the user's active working branch and preserve unrelated local changes.
- [ ] Record the actual engine build, project association, plugin version, and whether Cometforge is installed at engine or project level.
- [ ] Inspect the installed `.uplugin`, settings definitions, relevant headers, memory implementation, and `Docs/KNOWNISSUES.md`.
- [ ] Confirm the available asynchronous conversation, save/load, snapshot, reset, and error-reporting interfaces.
- [ ] Identify which configuration files contain local overrides. Record non-secret settings only.
- [ ] Verify that the project loads the intended plugin copy; resolve duplicate copies using the established project setup.
- [ ] Build the existing editor target before changing functionality and record any existing failure separately.

The public documentation establishes capability, not the exact installed C++ signature. Implement against the installed headers. If the declared UE version differs from the supported binary build, use the appropriate supported package or a source build validated against the actual engine; changing a version label alone does not establish compatibility. [R1] [P2]

The publisher describes Vulkan as the embedded model backend. Its setup instructions do not require changing the Unreal rendering RHI. Preserve the current renderer unless investigation identifies a specific, reproducible requirement. [P1] [P2]

### 4.2 Environment baseline

- [ ] Locate the active beach and volcanic landscapes, their material instances, layer-info assets, physical materials, and collision settings.
- [ ] Record the existing slide behavior and the layer assignments used by the setup scripts.
- [ ] Capture the beach, volcanic ground, and intended road route from fixed gameplay cameras.
- [ ] Note lighting, exposure, resolution, scalability settings, and frame-time/streaming behavior for meaningful comparisons.
- [ ] Locate the newly acquired packs in the user's project or download directories. Inspect their actual files before planning geometry-dependent dressing.

**Exit condition:** The implementation has an accurate local inventory and can distinguish existing problems from regressions introduced by this work.

## 5. Batch 01 — Make Cometforge operation observable and reliable

### 5.1 Use the existing local-model route

Recommended initial configuration is On-Device, with Auto Start enabled and the bundled model discovered through the plugin's supported mechanism. The publisher documents a bundled Ministral 3 3B GGUF of roughly 2 GB. That file size is not a complete runtime-memory budget. [P1] [P2]

- [ ] Confirm the configured mode and that the model file is readable.
- [ ] Confirm the model runtime initializes successfully and record actionable errors when it cannot.
- [ ] Keep model ownership at the plugin/service level; avoid loading a separate model for each resident.
- [ ] Use the existing Cometforge widget and its supported asynchronous path, or connect the supported async interface if the installed widget does not provide it.
- [ ] Treat Cloud and BYOM as optional alternatives. Do not switch the game to either automatically to hide a local failure.

If needed to isolate a failure, use the supplied demo map `/CometforgeNPC/Maps/CometforgeDemo`. Success there helps distinguish plugin/runtime problems from the Scaleborn interaction path. The demo is a diagnostic aid, not a replacement for resident integration. [P1]

### 5.2 Exercise the actual resident path

- [ ] Approach a friendly resident using the normal game interaction.
- [ ] Confirm the resident's name, Scarlett's identity, and the existing authored greeting.
- [ ] Submit a question and observe a new generated response.
- [ ] Confirm input remains responsive while generation is pending.
- [ ] Close the dialogue using keyboard and controller; verify the normal input mode and cursor state return.
- [ ] Reopen the same resident and open a different resident; confirm their identities remain distinct.
- [ ] Handle model initialization failure or a failed request with a clear, recoverable conversation state.

Retain the existing UI/greeting smoke test, but add a focused generated-response check. An authored greeting and a real inference response must be identifiable as different test outcomes. [R3] [R4] [R6]

### 5.3 Define asynchronous request ownership

Associate each request with its resident identity and the active world/playthrough generation. Handle a widget closing, resident unloading, map transition, save load, New Game, and application shutdown explicitly.

- [ ] Prevent duplicate submissions while a turn is pending, or queue them through a bounded supported mechanism.
- [ ] Ensure a late reply cannot update a destroyed widget or the wrong resident.
- [ ] Cancel or drain in-flight work before restoring another playthrough's memory, according to the installed API.
- [ ] Prevent late memory writes into the restored playthrough. Filtering the visible callback alone is insufficient if the plugin records memory internally before that callback.
- [ ] Give shutdown a bounded policy for active inference; do not leave the game waiting indefinitely.
- [ ] Preserve any already completed conversation turn according to the selected save policy.

**Exit condition:** Real replies work through Scaleborn's resident interface, and normal UI/world lifecycle changes cannot leave the interaction stuck or attach a reply to the wrong state.

## 6. Batch 02 — Make NPC memory follow game saves

### 6.1 Persistence policy

Use Save Game memory mode for campaign consistency. The publisher documents a default Persistent mode that spans reloads and slots, and a Save Game mode requiring companion memory save/load operations using the game's slot name. Inspect the installed implementation before wiring those operations. [P2]

| Game event | Required behavior |
| --- | --- |
| Startup with an existing campaign save | Restore the campaign and its corresponding memory before accepting dialogue. |
| Manual save | Capture a consistent world/memory state and report success accurately. |
| Autosave | Apply the same consistency rules as manual save. |
| Completed conversation | Mark relevant memory/progress dirty so a conversation is not lost merely because inventory did not change. |
| Manual load | Settle active inference, restore matching state, and reject stale work from the previous state. |
| New Game | Initialize a clean active playthrough without deleting unrelated saved playthroughs. |
| PIE testing | Isolate test memories from normal game memories and other relevant PIE instances. |
| Map change within one campaign | Preserve the campaign's memory and stable resident identities. |

Integrate with the existing owners in `ScalebornProgress.cpp`: `LoadOathProgress()`, `WriteProgress()`, the manual save/load routes, and existing autosave scheduling. Inspect the complete call chain before choosing the exact hook points. [R5]

### 6.2 Preserve identity and slot ownership

- [ ] Preserve the current `NpcId` behavior while verifying stability across resident recreation and level reloads.
- [ ] Check for duplicate population IDs within the effective region/ID namespace.
- [ ] If a resident can change region, decide how the same character keeps its identity. Do not change the ID format without a memory migration strategy.
- [ ] Use the existing normal and editor slot separation, with the correct user index where applicable.
- [ ] Keep resident identity independent of the displayed name, which may change without representing a new person.
- [ ] Inspect what `Reset All Memory` actually deletes before attaching it to New Game. The active reset must preserve other campaign slots.

### 6.3 Save consistency and migration

The existing game save and a plugin companion save are separate persistence operations unless the installed snapshot API permits their data to be stored together. Explicitly select and document the supported approach:

- **Single save payload:** Store a supported serialized memory snapshot with the game save, if the installed API and migration needs make this suitable.
- **Companion memory save:** Use the plugin's supported slot operations and add a consistency/recovery policy so mismatched game and memory writes are detected.

Do not claim atomicity from issuing two sequential save calls. If companion files are used, tie them to a save generation through a supported manifest, metadata, or equivalent verified mechanism. Keep the last consistent state recoverable when an operation fails.

- [ ] Capture only completed turns, or deliberately wait for the pending turn before capture; use one documented policy.
- [ ] Debounce conversation-triggered autosaves instead of saving every streamed token.
- [ ] Report complete success only when the selected persistence contract has succeeded.
- [ ] Handle old saves with no memory companion/snapshot. Initialize scoped empty memory or apply a documented migration, rather than loading unrelated persistent memory.
- [ ] Preserve existing memories before changing persistence modes; do not blindly reset the user's current global memory.
- [ ] Handle corrupt or incompatible memory without silently overwriting the last good copy.
- [ ] Ensure a failed world restore cannot leave memory loaded from a different state.

### 6.4 Focused acceptance tests

- [ ] Save a known conversation, quit completely, restart, and verify restored records.
- [ ] Save before a new fact, introduce that fact, reload the earlier save, and verify the later record is absent.
- [ ] Use two test saves with different facts and confirm isolation in both directions.
- [ ] Verify resident A's private conversation does not become resident B's memory merely because they share the same model.
- [ ] Start a new playthrough and confirm clean active memory while previous saves remain loadable.
- [ ] Confirm editor conversations do not appear in the normal campaign.
- [ ] Load, close the UI, change maps, and quit while a reply is pending; verify lifecycle handling.
- [ ] Exercise a missing-model error and a memory-save failure without reporting a false successful save.

Use persisted/restored records, snapshots, or the strongest equivalent exposed by the installed plugin as deterministic evidence. Asking the model to recall a fact is an additional behavioral check; wording and recall can vary even when storage is correct.

**Exit condition:** NPC knowledge belongs to the loaded campaign state, and persistence failures or stale replies cannot silently mix playthroughs.

## 7. Batch 03 — Inventory and prepare the new assets

All eight categories were reported as downloaded or added. Their file contents and actual in-game assignments remain unverified.

| Category | Intended use | Intake checks |
| --- | --- | --- |
| Beach sand | Dry beach ground and a tuned wet shoreline variant | Tile scale, grain/ripple size, normal and roughness maps |
| Lava stone | Cooled volcanic rock, exposed slopes, and compatible rock meshes | Rock scale, pores/cracks, supplied meshes, emissive separation |
| Volcanic sand | Dark loose ground in volcanic areas | Grain scale, color range, distinction from rock and ash |
| Ash | Thin deposits and deeper localized accumulation | Ground material versus decal/overlay, masks, opacity needs |
| Burnt firewood | Charred logs, timber, camps, and debris | Texture-only versus actual log/timber meshes and collision |
| Burnt grass | Scorched ground patches and sparse standing remnants | Ground texture versus vegetation cards/meshes; opacity and wind setup |
| Burnt forest floor | Dominant burned-woodland ground | Soil, charcoal, debris scale, compatible clutter meshes |
| Gravel roads | Readable routes through the environment | Stone size, repeat distance, edge blending, suitable road/terrain workflow |

### 7.1 Produce an asset manifest

For each supplied set, record its source/name, actual local/imported path, intended use, available maps, mesh availability, physical coverage scale if supplied, resolution, channel packing, normal convention, and missing dependencies. Keep the source attribution/license information that ships with the download alongside that record.

A texture named burnt firewood does not establish that a log mesh is included. A burnt-grass ground image does not establish that standing vegetation is included. Use suitable existing supplied geometry where available and record genuine gaps.

### 7.2 Import and material checks

- [ ] Connect Base Color/Albedo, Normal, Roughness, and any relevant supplied height/AO/emissive maps to their intended inputs. [E1] [E2]
- [ ] Verify color-space settings: color textures use the appropriate color workflow; numerical maps and masks must retain their data values.
- [ ] Verify normal-map compression and orientation. Correct a normal convention mismatch only when confirmed.
- [ ] Inspect packed ORM/ARM or other channels from pack documentation or the images themselves; do not guess their order.
- [ ] If the pack supplies gloss rather than roughness, convert it correctly rather than treating the two as identical.
- [ ] Preserve useful mipmaps and streaming. Choose resolution based on gameplay distance and measured cost.
- [ ] Check texture coverage scale against the player and environment. Sand grains should not read as pebbles or gravel as boulders.
- [ ] Keep ordinary sand, ash, and stone nonmetallic unless the specific material contains an intentionally authored metallic component.
- [ ] Compare samples under the actual game lighting and exposure, including a low-angle view.

Base color, reflection response, and normal detail are separate parts of Unreal material authoring. A normal map adds apparent small-scale relief through shading; dunes, large rock formations, and walkable height changes require suitable geometry and collision. [E1] [E2]

**Exit condition:** Each available set has a verified purpose, correct maps, believable scale, and known geometry requirements.

## 8. Batch 04 — Build the environment examples

### 8.1 Shared material approach

Extend the existing landscape/material setup wherever practical. Use reusable functions and material-instance controls for scale, color variation, roughness, normal strength, wetness, and transition masks. Do not create a separate unrelated shader for every patch.

- [ ] Preserve landscape target-layer names and existing painted weights unless a deliberate migration is necessary.
- [ ] Combine close surface detail with broader variation so repeated tiles are less conspicuous.
- [ ] Blend color, normal, and roughness together at transitions.
- [ ] Use height-based blending where the supplied maps support it, such as sand or ash between stones. [E3]
- [ ] Keep a valid base layer and check for black or undefined areas at multi-layer intersections.
- [ ] Use the project's existing mesh-to-ground blending method where suitable. Add RVT or another mechanism only if it solves a demonstrated seam or integration need.
- [ ] Evaluate displacement as an optional detail technique after the ordinary material works. Verify collision/contact separately; a more detailed rendered surface does not automatically establish matching collision.

### 8.2 Beach example

Choose a representative section containing dry sand, a shoreline transition, a rock boundary, and a usable sandy slope.

- [ ] Apply the new sand maps at consistent real-world scale.
- [ ] Add broad patches of restrained color/roughness variation without noisy speckling.
- [ ] Create a gradual wet shoreline treatment using appropriate color, normal, and roughness changes.
- [ ] Drive wetness from a suitable shoreline mask and the existing water system where available. If it is initially static, label it as static rather than claiming wave-driven wetting.
- [ ] Blend into adjacent rocks and vegetation without straight paint boundaries.
- [ ] Preserve the existing sand physical-material assignment and refresh collision when required.
- [ ] Check foot contact and sliding across the transition from sand to rock.

Wave foam, water impacts, and dynamic shoreline change belong to the water/effects integration. The new sand images do not create those systems; verify how the existing water meets the improved shore.

### 8.3 Burned woodland example

Build an irregular transition from surviving vegetation into increasingly scorched ground.

- [ ] Introduce burnt grass in patches, then make burnt forest floor dominant deeper into the burned area.
- [ ] Place ash as deposits and overlays with varied coverage, not a uniform gray coating across every object.
- [ ] Use supplied charred wood on plausible logs, camps, damaged structures, and debris clusters.
- [ ] Match nearby vegetation to the apparent damage. A burned floor beneath untouched dense green vegetation needs an intentional explanation or a placement correction.
- [ ] Leave pockets of surviving ground or vegetation where they improve the composition and transition.
- [ ] Ground props properly; avoid floating ends, repeated rotations, obviously regular spacing, and route-blocking collision.
- [ ] Preserve readable differences between ash, charcoal, soil, rock, and wood under normal gameplay lighting.

Standing grass and logs require geometry. If the downloads only provide textures, use compatible existing assets or record the missing geometry rather than claiming the area is fully dressed.

### 8.4 Volcanic example

- [ ] Apply volcanic sand to loose base ground and ash to suitable deposits.
- [ ] Apply lava stone to exposed cooled rock and compatible outcrops.
- [ ] Preserve the separate rock, lava, and crater layers identified by the current setup. [R8]
- [ ] Use large terrain/rock shapes to establish the area's silhouette, with textures providing the smaller surface detail.
- [ ] Blend sand and ash around rock bases and through depressions.
- [ ] Reserve glowing material treatment and active heat effects for authored hot locations.
- [ ] Keep cooled, safe rock visually distinguishable from active hazards.
- [ ] Check material repetition from dragon-flight views as well as Scarlett's ground camera.

### 8.5 Gravel route

Create one continuous route from burned woodland into volcanic ground, using the existing road or terrain workflow where available.

- [ ] Maintain a readable traveled route with irregular, blended edges.
- [ ] Fit the road to the terrain and its collision instead of hiding a floating strip with texture.
- [ ] Introduce local patches of ash, scorched ground, or volcanic sand while retaining navigation clarity.
- [ ] Transition toward sandy tracks where the route approaches beach terrain.
- [ ] Keep clutter out of the usable path unless it is an intentional obstacle.
- [ ] Check width, steep sections, turns, intersections, and movement across road edges.

**Exit condition:** One beach section and one connected burned-woodland-to-volcanic route look coherent at close, medium, and distant gameplay views before the approach is spread across the world.

## 9. Batch 05 — Make surface behavior match appearance

### 9.1 Establish a shared surface-response definition

Audit existing surface detection first. Map the game's supported surface classification to material appearance, movement, sounds, effects, and footprint settings. The names below describe desired categories; they are not claims that these enum values or assets already exist.

| Surface category | Movement/slide intent | Contact feedback | Footprint intent |
| --- | --- | --- | --- |
| Dry beach sand | Preserve existing sand sliding on suitable slopes | Sand audio and light sand-colored spray | Visual impressions where supported |
| Wet beach sand | Tune contact/movement deliberately; preserve valid slope behavior | Damp-sand response, restrained loose dust | Distinct wet impressions if implemented |
| Volcanic sand | Preserve eligible loose-ground sliding | Dark grit/ash spray and matching audio | Dark-ground impressions where useful |
| Loose ash | Define whether the layer is a thin cover or loose ground | Subtle ash dust; avoid constant opaque clouds | Shallow visual impressions where supported |
| Cooled lava stone | Firm rock behavior; preserve valid rock exclusions | Hard contact audio, little loose dust | No soft-sand print treatment |
| Burnt forest floor | Existing soil-like traversal, tuned only if needed | Soil and brittle-debris response | Only where supported by the ground treatment |
| Gravel | Controlled normal traversal; any slide behavior is deliberate | Crunching sound and restrained grit | Sparse displacement/scuff appearance if implemented |
| Charred wood | Collision appropriate to the actual mesh | Wood contact/impact feedback | No automatic soil footprint |
| Snow | Preserve existing snow behavior | Preserve the snow spray override | Preserve existing supported snow treatment |

Physical materials and surface types identify physical surfaces; character movement controls remain a separate system. Do not assume changing a physical-material friction number automatically configures the player's movement component. [E4] [E5]

### 9.2 Preserve DynamicDesertSlide compatibility

The current beach and volcanic setup scripts share `PhyMat_Sand`, and the wrapper integrates the pack's `Comp_Slide` behavior. Its snow handling also interacts with the physical-material list. Inspect that installed contract before changing assignments. [R7] [R8] [R9]

Choose the least disruptive supported method:

1. Preserve the shared movement physical material and obtain a distinct visual/feedback category from a reliable surface profile or layer-aware query; or
2. Introduce separate physical materials only after explicitly registering them with the slide system and other surface consumers.

- [ ] Do not assign a new ash material and assume `Comp_Slide` recognizes it.
- [ ] Update `UpdateSprayMaterial()` or its appropriate owner to select sand, volcanic ash, and snow feedback correctly.
- [ ] Restore the original particle material when leaving an override.
- [ ] Rebuild/refresh relevant landscape physical-material collision data after assignment changes.
- [ ] Verify transitions in both travel directions and across streamed/reloaded landscape sections.
- [ ] Keep rock and lava behavior distinct from the slideable ash/base layers.

Visual blending can be gradual while collision-derived surface classification changes at a dominant-layer boundary. Inspect what the hit query actually returns and apply stable feedback selection so audio/particles do not flicker between categories.

### 9.3 Footsteps and contact effects

- [ ] Inspect the current footstep system and its supported surface mappings before adding another effect emitter.
- [ ] Trigger feedback from actual foot-contact timing appropriate to the existing animation setup.
- [ ] Avoid duplicate sounds from overlapping systems.
- [ ] Select audio and particles from the same effective surface response used by gameplay.
- [ ] Suppress inappropriate grounded footsteps while airborne or swimming.
- [ ] Scale or suppress effects for wet ground, normal walking, running, landing, and sliding as appropriate.
- [ ] Pool or otherwise bound transient effects, and prevent abandoned components after unloading.

### 9.4 Footprints and deformation

Begin with a bounded visual footprint implementation if the existing system supports it. A footprint decal or mask can provide contact feedback without creating full terrain deformation.

- [ ] Verify whether a reusable footprint system already exists before building one.
- [ ] Match left/right foot placement, orientation, contact normal, scale, and the chosen surface.
- [ ] Avoid prints on cooled rock, vertical faces, water, or other unsuitable surfaces.
- [ ] Set a controlled lifetime/count and clean up on relevant world lifecycle events.
- [ ] Decide whether shoreline wetting should erase prints; connect this only when water-state information is available.
- [ ] Treat actual depressions, terrain collision changes, and persistent world-scale trails as a separate extension if requested.

### 9.5 Movement and heat

Tune acceleration, braking, slope entry/exit, and slide steering using the existing movement system. Keep ordinary traversal responsive; any slowdown or loss of traction must serve gameplay and be tested against the animation speed.

Audit existing heat/hazard locations and keep damage controlled by explicit gameplay state. Ash, charred wood, black sand, and cooled lava stone are not automatically hazardous because of their appearance. Check hazard edges, safe routes, and feedback using the actual collision/query path.

**Exit condition:** The player hears, sees, and feels the expected surface response without breaking existing sliding, snow handling, collision, or normal traversal.

## 10. Batch 06 — Give residents useful, grounded knowledge

Extend the current resident prompt through authored data and verified world-state inputs rather than placing large amounts of lore inside the controller. [R3]

For each relevant resident, provide:

- Stable identity, name, occupation, personality, and normal speaking style.
- Region and places that resident plausibly knows.
- Relevant local history and authored facts.
- Quest information they are permitted to reveal.
- Current settlement conditions and verified player events they could know about.
- A concise distinction between permanent character facts, current world facts, and remembered conversation.

Use the new environment where it is backed by actual world content: a resident can describe the gravel route or a burned woodland only after those locations and facts have been authored. Do not let the model invent a usable route, reward, completed objective, or world-state change.

- [ ] Keep quest completion, rewards, inventory changes, and relationship values under game-system authority.
- [ ] Pass verified state needed for a reply; do not treat the model's own claims as evidence that an action occurred.
- [ ] Keep prompts concise enough for the selected model and memory budget.
- [ ] Check two residents with different roles for distinct, locally appropriate responses.
- [ ] Test a leading player question that asserts a false reward or completed quest; verify it cannot alter game state.

The free plugin's documented memory/model routing should not be treated as proof that the broader premium cognition features are installed. Confirm the actual edition before depending on relationships, beliefs, or autonomous action systems. [P3]

**Exit condition:** Residents can discuss authored locations and relevant state while the game retains authority over progression and actions.

## 11. Batch 07 — Packaged validation and wider rollout

### 11.1 Validate both systems together

Use the user's previously supplied RTX 3060 12 GB / Windows desktop as the initial target unless the actual target has changed. Measure the game with its intended settings; do not treat the model's download size as its full VRAM requirement.

- [ ] Run a packaged Win64 build with the model and required runtime files staged through the plugin's supported packaging rules. [R10] [P1]
- [ ] Verify model discovery without relying on an editor-only absolute path.
- [ ] Confirm the selected On-Device path can operate without an external model server.
- [ ] Record cold model start, steady-state reply latency, and failure recovery.
- [ ] Measure frame times, texture-streaming pressure, memory use, and visible effects with inference idle and active.
- [ ] Traverse both environment examples while a resident response is pending.
- [ ] Check ground and dragon-flight views for mip changes, tiling, overly strong normal detail, and missing assets.
- [ ] Check no unintended memory leakage occurs across packaged save/load and editor tests.

Use the measured baseline and the project's agreed gameplay target to set numerical limits. Record those limits before final acceptance rather than inventing a performance guarantee. Prefer reducing unnecessary material layers, texture residency, excessive particle coverage, or avoidable inference workload over hiding a regression behind a different test scene.

### 11.2 Expand only after the examples pass

- [ ] Apply the validated beach treatment to the remaining relevant beach sections.
- [ ] Apply volcanic sand, ash, and cooled-rock treatments to their intended layers and locations.
- [ ] Dress burned areas using the verified asset set and placement rules.
- [ ] Extend gravel routes while preserving terrain fit, navigation, and collision.
- [ ] Recheck surface mappings after each regional material/layer change.
- [ ] Keep earlier captures so improvements and regressions remain easy to assess.

## 12. Acceptance matrix

| ID | Acceptance condition | Evidence |
| --- | --- | --- |
| NPC-01 | A resident produces a new generated answer after player submission. | Captured interaction and request outcome; greeting alone is insufficient. |
| NPC-02 | Dialogue closes and restores controls during normal and failed requests. | Keyboard/controller playtest. |
| NPC-03 | Resident identities remain stable and distinct across reloads. | ID inspection and memory checks. |
| NPC-04 | Save/load restores the corresponding memory state. | Persisted/restored record comparison. |
| NPC-05 | Earlier saves, separate campaigns, and PIE remain isolated. | Distinct-fact test cases and save ownership evidence. |
| NPC-06 | Pending replies cannot mutate a different loaded playthrough. | Load/New Game/map-change tests during inference. |
| NPC-07 | Partial save failures are detected and recoverable. | Controlled failure and truthful save result. |
| NPC-08 | Resident dialogue cannot award items or complete quests through text alone. | Game-state check after misleading requests. |
| ENV-01 | All eight asset categories have verified contents and intended placements. | Asset manifest. |
| ENV-02 | Materials use the supplied maps correctly and at believable scale. | Material inspection and gameplay-view comparisons. |
| ENV-03 | Beach dry/wet/rock transitions are coherent and retain valid collision. | Fixed views and walking/sliding test. |
| ENV-04 | Burned woodland, ash, volcanic sand, and cooled rock remain visually distinguishable. | Route walkthrough under normal lighting. |
| ENV-05 | Gravel routes fit terrain and remain readable and traversable. | Route traversal and edge checks. |
| ENV-06 | Props and vegetation correspond to supplied geometry and sit convincingly in the scene. | Placement/collision review. |
| ENV-07 | Sand/ash/snow slide effects match the selected surface. | Slides and boundary crossings in both directions. |
| ENV-08 | Footsteps and contact particles match the ground without duplication. | Surface contact playtest. |
| ENV-09 | Any delivered footprint feature has correct placement and bounded lifetime/cost. | Contact and lifecycle checks. |
| ENV-10 | Safe cooled ground and active hazards follow explicit gameplay rules. | Hazard-edge and safe-route tests. |
| BUILD-01 | The actual engine/plugin combination builds and runs in packaged Win64. | Build record and executable test. |
| BUILD-02 | Packaged model/assets are found without editor-only dependencies. | Packaged startup and environment traversal. |
| PERF-01 | Environment and inference together meet the recorded performance target. | Comparable idle/active measurements. |

Use visual inspection for material and placement quality, focused runtime checks for behavior, and deterministic persistence checks for saves. Add automated tests where they protect meaningful regressions; avoid tests that merely restate material constants or source implementation.

## 13. Implementation deliverables

- Updated project code, configuration, and assets in the existing repository/workflow.
- Asset manifest for the eight supplied categories and a short record of unresolved geometry/map gaps.
- Documented NPC memory policy, slot ownership, migration behavior, and async request lifecycle.
- One finished beach example and one gravel route through burned woodland into volcanic terrain, followed by rollout of the validated approach.
- Surface-response mapping for movement, footsteps, particles, and any footprint implementation.
- Before/after gameplay captures using comparable lighting and cameras.
- A concise verification report covering the acceptance matrix, package/runtime results, and measured performance.
- A remaining-issues list that distinguishes missing assets, integration defects, unsupported plugin behavior, and intentionally deferred extensions.

### Suggested first implementation handoff

Continue the existing Scaleborn Unreal project in `DocDamage/newdragongame`. Begin by checking the actual working branch, engine, installed Cometforge interfaces, and the user's new environment packs. Prove one real resident response, integrate NPC memory with the current campaign/editor saves, and protect save/load from late asynchronous replies. Build one beach section and one gravel path through burned woodland into volcanic ground using the supplied sand, lava stone, volcanic sand, ash, burnt firewood, burnt grass, burnt forest floor, and gravel assets. Preserve the current landscape layers and sand-slide physical-material setup. Add distinct volcanic-ash feedback, verify footsteps and any delivered footprints, and retain explicit control of heat hazards and quest state. Validate the model and improved environment together in a packaged Win64 build before wider rollout. Report implemented changes and actual evidence; do not mark source inspection or an authored greeting as a successful runtime test.

## 14. Source register

Repository references identify files inspected or located during this session. They link to `main`, which can change; implementation should record its actual commit. Publisher references document capabilities, while recommendations and acceptance conditions above are project-specific engineering decisions.

| Reference | Source |
| --- | --- |
| R1 | [Scaleborn.uproject][R1] |
| R2 | [Scaleborn.Build.cs][R2] |
| R3 | [ScalebornFabSystems.cpp][R3] |
| R4 | [ScalebornResidentDialogue.cpp][R4] |
| R5 | [ScalebornProgress.cpp][R5] |
| R6 | [test_fab_gameplay.py][R6] |
| R7 | [setup_beach_sand_slide.py][R7] |
| R8 | [setup_volcano_ash_slide.py][R8] |
| R9 | [ScalebornSandSlide.cpp][R9] |
| R10 | [Project README][R10] |
| P1 | [Cometforge NPC Fab listing][P1] |
| P2 | [Cometforge NPC setup documentation][P2] |
| P3 | [Cometforge editions and capabilities][P3] |
| E1 | [Epic: Material Inputs][E1] |
| E2 | [Epic: Physically Based Materials][E2] |
| E3 | [Epic: Landscape Materials][E3] |
| E4 | [Epic: Physical Materials User Guide][E4] |
| E5 | [Epic: CharacterMovement GroundFriction][E5] |

[R1]: https://github.com/DocDamage/newdragongame/blob/main/Scaleborn.uproject
[R2]: https://github.com/DocDamage/newdragongame/blob/main/Source/Scaleborn/Scaleborn.Build.cs
[R3]: https://github.com/DocDamage/newdragongame/blob/main/Source/Scaleborn/ScalebornFabSystems.cpp
[R4]: https://github.com/DocDamage/newdragongame/blob/main/Source/Scaleborn/ScalebornResidentDialogue.cpp
[R5]: https://github.com/DocDamage/newdragongame/blob/main/Source/Scaleborn/ScalebornProgress.cpp
[R6]: https://github.com/DocDamage/newdragongame/blob/main/Scripts/test_fab_gameplay.py
[R7]: https://github.com/DocDamage/newdragongame/blob/main/Scripts/setup_beach_sand_slide.py
[R8]: https://github.com/DocDamage/newdragongame/blob/main/Scripts/setup_volcano_ash_slide.py
[R9]: https://github.com/DocDamage/newdragongame/blob/main/Source/Scaleborn/ScalebornSandSlide.cpp
[R10]: https://github.com/DocDamage/newdragongame/blob/main/README.md
[P1]: https://www.fab.com/listings/57dd3935-6413-48be-8b86-067e789cccd9
[P2]: https://tntholley.com/cometforge-npc-documentation/
[P3]: https://tntholley.com/cometforge/
[E1]: https://dev.epicgames.com/documentation/en-us/unreal-engine/material-inputs-in-unreal-engine
[E2]: https://dev.epicgames.com/documentation/en-us/unreal-engine/physically-based-materials-in-unreal-engine
[E3]: https://dev.epicgames.com/documentation/en-us/unreal-engine/landscape-materials-in-unreal-engine
[E4]: https://dev.epicgames.com/documentation/en-us/unreal-engine/physical-materials-user-guide-for-unreal-engine
[E5]: https://dev.epicgames.com/documentation/unreal-engine/API/Runtime/Engine/GameFramework/UCharacterMovementComponent/GroundFriction?application_version=5.5
