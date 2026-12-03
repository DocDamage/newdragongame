# Scaleborn — Free Tools and Targeted Fixes Implementation Plan

**Date:** December 3, 2026  
**Repository:** https://github.com/DocDamage/newdragongame  
**Working branch:** `feat/grounded-locomotion`  
**Reviewed source snapshot:** `1709c06ff69e922c61a5b45288856a05d8e0fe1c`  
**Engine target:** the project's existing Unreal Engine 5.9 installation  
**Additional software budget:** **$0**  
**Status:** Implementation plan. No plugin installation, code fix, asset conversion, or Unreal runtime verification was performed while creating this document.

## 1. Objective and scope

Implement the first four recommendations from the repository review:

1. Use Rewind Debugger and evaluate Cog to shorten diagnosis.
2. Fix the five identified logic defects and extend existing regression coverage.
3. Evaluate MeleeTrace on one attack only if it reduces attack-authoring work.
4. Improve complete world assemblies using Unreal's existing Level Instance and assembly workflows.

The goal is faster, more reliable development of the existing game. Completion does not require adopting either optional third-party plugin.

### Cost and architecture decisions

- Buy no plugins, asset packs, subscriptions, build services, or hardware for this work.
- Exclude DragonIK and all paid alternatives from these implementation batches.
- Use existing licensed assets and existing engine tools.
- Preserve the current movement, inventory, save, combat, input, and region-streaming architecture.
- Keep the existing contact-data baker and locomotion correction work.
- Treat Cog and MeleeTrace as optional experiments with explicit keep/remove decisions.
- Do not introduce a broad refactor, engine upgrade, GAS migration, new locomotion framework, or new save framework.
- Keep plugin evaluation separate from behavior fixes so a failed experiment cannot block the fixes.
- Use real project assets for the gameplay and world pilots. Temporary diagnostic fixtures must remain confined to test content.

A free plugin still has integration and maintenance costs. Retain it only when the tested workflow is simpler or faster than the current approach.

## 2. Starting point: reuse what already exists

Repository paths in this document are relative to the repository root. The evidence index at the end links the important files to the reviewed commit.

| Area | Existing implementation | Planning consequence |
| --- | --- | --- |
| Ground locomotion | `Scripts/bake_ground_motion.py`, `record_grounded_locomotion.py`, `summarize_grounded_locomotion.py`; native ground-motion and foot-lock code | Extend the current capture and metadata pipeline. Another contact baker is not required. |
| Native locomotion tests | `Scaleborn.Locomotion.SignedGroundSegment`, `ContactPhase`, and `StopDistance` | Target the missing clip-to-clip handoff case; preserve the existing continuous-time resolver coverage. |
| Save testing | Inventory/resident PIE fixtures, isolated forced-save-failure runner, standalone write/read verification | Extend those fixtures, including their isolated save directories and unique slots. |
| Input testing | `VerifyStandaloneSettings` in `ScalebornStandaloneSaveVerification.cpp` | Add semicolon and persisted-invalid-binding cases to the current settings tests. |
| World streaming | `ScalebornFabRegions.cpp` uses `ULevelStreamingDynamic::LoadLevelInstanceBySoftObjectPtr` | Preserve region ownership, preparation callbacks, and unload behavior. |
| World assemblies | `setup_southeast_coast.py` creates tagged inn/pier roots, attaches their pieces, and extracts house meshes from source Level Instance maps | Improve the existing authoring pipeline. A wholesale runtime conversion is unnecessary. |
| Assembly regression tests | Harbor inn, Fjordstead waterfront, coastal resident streaming, and arena preflight/apply checks | Reuse the appropriate route and ownership assertions for each changed assembly. |

These are source-inspection findings, not newly executed runtime results. The existing locomotion documentation includes prior measurements and incomplete visual checks. Those historical measurements must not be represented as proof that this plan has passed. [R1–R10]

### Required baseline

Before editing:

- Confirm the active branch and current commit. If it differs from the reviewed snapshot, inspect changes to the listed files and skip work already completed.
- Read applicable repository instructions and record the local Unreal build, compiler, plugin versions, and available project content.
- Confirm a reproducible Development Editor build using the existing setup instructions.
- Record the result of the narrow existing tests relevant to each upcoming change.
- Use the current test wrappers' isolated profile/slot safeguards. Do not point destructive fixtures at the normal player profile.
- Capture the specific failing scenario before its fix, or document precisely why it cannot yet be reproduced.
- Keep a separate branch or commit boundary for each optional plugin experiment.

Missing marketplace content or a missing local Unreal installation is a setup limitation, not evidence of a new code defect. Record the limitation and continue any source work that can be completed accurately.

## 3. Tool decisions

| Tool | Decision | Integration rule |
| --- | --- | --- |
| Rewind Debugger / Animation Insights | Use first | Enable for diagnosis in the existing editor workflow. |
| Existing Unreal Automation tests and PIE fixtures | Use and extend | Keep established names and harnesses; add focused cases. |
| CQTest | Optional implementation aid | Add only if a new world/input test genuinely becomes simpler. Do not migrate existing tests merely to use it. |
| Gauntlet | Optional runner for repeatable packaged checks | Reuse existing PowerShell/native verification first; add a runner only where it removes repeated manual orchestration. |
| Cog | Conditional, free/MIT | Compile against the actual project engine; use relevant debugging modules and a small project adapter. |
| MeleeTrace | Conditional, free on Fab | Trial one attack with one active hit-detection owner. |
| Native Level Instances and current tagged assemblies | Use | Preserve existing runtime streaming and gameplay ownership. |
| Packed Level Actors | Optional visual optimization | Limit to suitable static visual subsets; exclude gameplay actors and authoritative interaction/collision structures. |
| FootContactCurves / FootSyncMarkerGenerator | Defer | The current branch already has contact metadata baking. |
| DragonIK / Prefabricator / replacement frameworks | Excluded from this scope | No purchase or additional framework dependency is needed for the planned fixes. |

Cog's current README describes a UE 5.8-or-greater sample; this is not a verified Scaleborn UE 5.9 build. MeleeTrace's live Fab listing is free, but compatibility with this project remains unverified. Resolve compatibility during a bounded pilot, not through an assumed version guarantee. [S2–S4]

## 4. Execution order and deliverables

| Batch | Work | Deliverable / exit condition |
| --- | --- | --- |
| 0 | Baseline and narrow reproductions | Current build/test inventory and identified failing cases |
| 1 | Rewind instrumentation; optional Cog trial | Repeatable diagnosis workflow and Cog keep/remove decision |
| 2A | Save candidate validation and backup recovery | Focused persistence fix and recovery regressions |
| 2B | Nonphysics damage eligibility and mounted magic scaling | Two small combat changes with real-path coverage |
| 2C | Reserved-key validation | Shared setting/loading rule and cold-start tests |
| 2D | Signed-rate contact handoff | Transition conversion fix and native plus rendered evidence |
| 3 | Optional one-attack MeleeTrace pilot | Measured authoring comparison and keep/remove decision |
| 4 | One world-assembly authoring pilot | Reusable authoring source, preserved gameplay ownership, stream/reload checks |
| 5 | Consolidated verification and handoff | Evidence manifest, known limitations, documented setup and rollback |

Run Unreal builds and editor sessions sequentially on the development PC. Reuse completed evidence when the relevant code, assets, engine build, and test conditions have not changed.

---

## 5. Workstream 1 — Rewind Debugger and optional Cog

### 5.1 Establish one repeatable locomotion diagnosis route

Start with the single-blade backward-to-diagonal transition implicated in the handoff review. Use the existing capture workflow to stage the rider, equipment, floor, input, and frame-rate conditions. Add a small route extension if that exact transition is not currently selectable.

Enable Animation Insights and open Rewind Debugger. Enable any needed Pose Watches before recording. Epic documents recording and scrubbing animation sequences, variables, notifies, and related object tracks. Custom game values may need additional instrumentation. [S1]

Record or expose:

- Run identifier, code revision, asset paths/fingerprints, engine frame, and simulation time.
- Actual frame delta and observed frame rate.
- Movement mode, floor component/base, capsule velocity, and local input.
- Active animation/montage, slot ownership, blend weight, and track position.
- The selected animation segment and resolved source-animation time.
- Sequence rate, segment rate, and montage playback direction/rate where applicable.
- Outgoing and incoming contact phase during a handoff.
- Foot-anchor ownership, solver influence, and the reason an anchor is retained or released.
- Visible foot/sole location and the relevant support surface.

Use consistent names and run IDs so the timeline, numeric capture, and rendered clip describe the same event. Do not compare a final pose from one engine frame to solver output from another.

### 5.2 Separate diagnosis from behavioral changes

First capture the existing behavior. Then change only the narrow code path under investigation and repeat the same route.

Begin with 30 and 60 FPS conditions because the existing harness supports them. Record achieved frame rates; a configured cap does not prove that rate was achieved. Use higher-rate checks only when they resolve a remaining timing risk or the existing gate requires them.

Measure complete contact windows and inspect the transition visually. Keep the existing rule that unsupported or unqualified pilots stay disabled. A lower bone-drift statistic alone is insufficient if the visible sole clips, the body pops, or mounted alignment worsens. [R1, R2]

### 5.3 Evaluate Cog as a development tool

1. Pin a reviewed upstream revision and retain its license.
2. Compile a minimal trial against the exact engine/toolchain used by Scaleborn.
3. Integrate only the relevant core/debug/engine/input functionality.
4. Follow Cog's current world-subsystem integration rather than an older GameState tutorial.
5. Keep project-specific instrumentation behind a small adapter so it does not spread through gameplay code.
6. Start with collision inspection, input inspection, and one compact combat diagnostic view.
7. Display custom damage decisions only where Scaleborn explicitly emits them; Cog will not infer those rules automatically.
8. Keep debug initialization and interactive windows out of Shipping. Any common interface module required by the selected Cog integration must still compile and package correctly.
9. Check one Development game build in addition to the Editor build before accepting the integration.

Suggested combat diagnostic fields are attack ID, target identity, collision result, eligibility outcome, rejection reason, damage classification, scaled damage, and whether an impulse was applied.

Cog exposes collision and input inspection and modular debugging facilities; custom attack reasoning requires this project adapter. [S2]

### 5.4 Keep/remove decision

**Keep Cog** when it compiles cleanly, exposes the selected scenario reliably, remains inactive in Shipping, and reduces the steps needed to diagnose at least one real issue.

**Remove or defer Cog** if compatibility requires broad engine/plugin changes, its UI conflicts with the game's controls, or existing logs/debug draws answer the same questions just as easily. Continue with Rewind Debugger and existing project diagnostics.

Do not make fixing the game depend on finishing a Cog port.

### Acceptance and rollback

- A developer can reproduce and inspect the selected transition from documented steps.
- Collision detection and game-side damage rejection can be distinguished.
- Instrumentation does not change attack outcomes, animation ownership, or save state.
- Existing capture summaries still work.
- Disabling the adapter leaves the game behavior unchanged.
- Rollback removes the plugin integration commit and adapter references without reverting independent gameplay fixes.

---

## 6. Workstream 2 — Five focused fixes with existing regression coverage

Treat each finding as a separate change. Confirm it against the implementation branch before editing. Preserve existing successful cases and use the smallest shared helper that prevents duplicated rules.

### 6.1 Save recovery must validate the whole candidate checkpoint

**Implementation:** `Source/Scaleborn/ScalebornProgress.cpp`, `ScalebornInventory.cpp`, and their existing declarations where required.

**Problem to address:** A primary save can pass progress/resident checks but fail inventory restoration later, preventing selection of a usable `_Previous` checkpoint. The existing inventory restore already validates resolved stacks before clearing live inventory. Reuse that validation rather than inventing a second definition of a valid inventory. [R3]

**Implementation steps**

1. Extract or expose the existing inventory validation as a read-only validation path.
2. Validate each candidate's compatible progress, player, resident, and inventory state before choosing it for application.
3. Distinguish recoverable corruption from deliberately unsupported future formats.
4. Try the previous checkpoint for recoverably invalid primary data.
5. Preserve the established rejection policy for unknown future progress/resident formats. Do not silently downgrade to an older checkpoint merely because a newer format cannot be read.
6. Use the same candidate-selection rule for startup loading and campaign-switch preflight.
7. Apply one complete selected checkpoint, without mixing primary and backup sections.
8. Keep the good backup safe on the next save; never rotate the invalid primary over it.
9. Report recovery clearly through existing logging/status mechanisms.

**Extend existing fixtures**

- `Scripts/test_inventory_persistence.py`
- `Scripts/test_forced_save_failure.py`
- `Scripts/verify_forced_save_failure.ps1`
- `Scripts/test_resident_persistence.py`
- `Source/Scaleborn/ScalebornStandaloneSaveVerification.cpp`

**Required cases**

| Case | Expected result |
| --- | --- |
| Supported primary format with invalid inventory; valid previous checkpoint | Restore the complete previous checkpoint and report recovery |
| Valid primary and valid backup | Primary wins |
| Invalid primary and invalid/missing backup | Explicit load failure; no partial mutation of a running campaign |
| Future progress/resident format | Preserve existing refusal and durable bytes |
| Repeated recovery/load | No duplicate inventory, equipment, or resident state |
| Save after recovery | Valid backup remains recoverable |
| Failed destination campaign preflight | Current campaign remains intact; no premature travel or state replacement |

At cold startup, preserve the game's deliberate safe failure behavior. During an active campaign, failed preflight must preserve live state. Use separate processes where needed to prove disk persistence rather than an in-memory reload.

### 6.2 Damage eligibility must not depend on physics simulation

**Implementation:** `ScalebornDragonActionComponent.cpp`, especially `DragonMeleePermissions` and `TickHits`.

The review identified a noncharacter eligibility check tied to `IsSimulatingPhysics()`. An operational ballista is an example of a damageable actor that need not simulate physics. [R4]

**Implementation steps**

1. Use the project's existing damageable contract/tags and exclusions to decide whether damage is allowed.
2. Evaluate physics impulse eligibility separately.
3. Preserve obstruction checks, range, attack timing, friendly/dead-character rules, and hit deduplication.
4. Keep character launch behavior separate from rigid-body impulses.
5. Retain the current hit-query implementation for this fix. MeleeTrace is not needed to repair the eligibility rule.

**Extend existing fixtures**

- `Scripts/test_dragon_actions.py`
- `Scripts/test_siege_and_oath.py`
- Existing `scaleborn.Dragon.DebugMeleeTrace` diagnostics

The current siege fixture includes direct damage application. Add a case that reaches the ballista through a real dragon attack; direct `apply_damage` alone cannot prove that the melee filter works. [R4]

**Required cases**

- Unobstructed, damageable nonphysics ballista loses health through the real attack path.
- Nondamageable actors and established excluded characters remain unaffected.
- A blocking object still prevents a hit where the existing combat rules require it.
- Physics props retain intended impulses; nonphysics targets receive no rigid-body impulse.
- Multiple components on one target produce one damage application per scheduled hit.
- Later intentional combo hits still work.

### 6.3 Mounted magic must use the Magic damage classification

**Implementation:** `ScalebornRiderActionComponent.cpp`; inspect `ScaleRiderDamage` and `EScalebornRiderDamage` in `ScalebornFabGameplay.cpp/.h`.

The mounted nonbow attack path starts riding magic clips but reaches scaling through the Melee classification. This is a damage-scaling issue; changing a collision trace channel does not fix it. [R5]

**Implementation steps**

1. Identify the existing mounted magic impact route and make its damage classification explicit.
2. Select `EScalebornRiderDamage::Magic` at the correct impact/scaling boundary.
3. Preserve base damage unless an independent design change is requested.
4. Preserve instigator attribution, hit timing, obstruction, and duplicate-hit protection.
5. Keep on-foot melee and mounted ranged behavior unchanged.

Reuse mounting/input setup from `test_gamepad_dragon.py` and `test_rider_animation_catalog.py`, and damage fixture patterns from `test_fab_gameplay.py`.

**Required cases**

- Deliberately different Melee and Magic multipliers expose the classification actually used.
- Changing only Magic scaling changes mounted spell damage as expected.
- Changing only Melee scaling does not change that spell.
- On-foot melee, mounted bow, and firearm checks continue to pass.
- One intended impact produces one correctly attributed damage event.

Prefer a small dedicated regression case to expanding a large unrelated fixture.

### 6.4 Reserve semicolon consistently when setting and loading bindings

**Implementation:** `ScalebornContextInput.cpp`, `ScalebornWorldMap.cpp`, and relevant settings code.

The world map directly polls semicolon. Interactive remapping omits that key from reserved-key checks, and persisted binding loading uses weaker checks. The narrow policy for this batch is to keep semicolon reserved for the map. [R6]

**Implementation steps**

1. Centralize the existing valid/reserved-key rule in a small helper.
2. Reuse it for interactive assignment and persisted-key loading.
3. Reject semicolon without overwriting the previous valid binding.
4. Replace an invalid saved assignment with the existing safe default/fallback behavior.
5. Preserve duplicate-key handling, reset behavior, and the map toggle.

**Extend existing coverage**

- `VerifyStandaloneSettings` in `ScalebornStandaloneSaveVerification.cpp`
- Existing `scaleborn.TestStandaloneSettings` entry point
- `Scripts/test_world_map.py`
- Map-open attack-suppression checks in `Scripts/test_gamepad_dragon.py`

**Required cases**

- Semicolon assignment is rejected and the previous binding survives.
- Semicolon opens/closes the map without dispatching the context action.
- A previously saved semicolon binding is rejected during a cold process start.
- Existing F10 rejection, NumPadSeven acceptance, duplicate rejection, reset, dispatch, and persistence checks remain valid.

Keep this as an input-validation correction. A global input-system replacement is outside scope.

### 6.5 Convert montage and sequence time correctly during contact handoff

**Implementation:** `ScalebornRiderAnimationComponent.cpp` (`PlayClip` keep-cycle handoff), `ScalebornGroundMotion.cpp` (`TransferPhase`), and the existing segment-resolution logic in `ScalebornGroundFootLock.cpp`.

The target is the outgoing-to-incoming clip transition. The existing continuous signed-segment resolver already has meaningful coverage. The handoff currently treats montage position as source sequence time and uses the selected source time as a montage start position. Those values differ for reversed/rate-scaled/offset segments. [R7]

**Implementation steps**

1. Resolve outgoing montage-track time into the actual outgoing sequence source time using the engine's segment behavior.
2. Transfer the contact phase in source-animation space.
3. Convert the selected incoming source time back to the incoming montage's track space.
4. Handle effective signed rates, segment offsets, looping, and ownership deliberately.
5. Reuse the established segment eligibility/validation policy.
6. Release old anchors and use the existing safe fallback for unsupported metadata, ambiguous segments, direction reversals, or invalid ownership.
7. Preserve source animation assets and leave unrelated correction pilots at their existing defaults.

**Extend existing native tests**

- `Scaleborn.Locomotion.SignedGroundSegment`
- `Scaleborn.Locomotion.ContactPhase`
- Preserve `Scaleborn.Locomotion.StopDistance` coverage

Add transition-specific cases for positive and negative sequence rates, including ±1.25; outgoing and incoming offsets; loop seams; direction reversal; and ambiguous/unsupported segments. Compare against Unreal's actual segment evaluation rather than duplicating the implementation's algebra inside the test.

**Runtime/visual acceptance**

Replay the affected single-blade backward-to-diagonal route using the existing capture tools. Inspect the planted foot and visible sole through the blend, with matched frame/phase records. Require correct time mapping, no stale-anchor pop, and no regression in the matched route. Keep the correction gated if visual acceptance remains incomplete.

This fix does not establish that every mounted strafe or shore-transition problem is solved. Those broader locomotion observations remain explicitly open until their own evidence passes.

### 6.6 Test strategy for the complete fix batch

Use the lowest-cost test that exercises the actual behavior:

- Native Automation tests for deterministic time/phase logic and validation helpers.
- Existing PIE fixtures for attacks, input dispatch, inventory, and world state.
- Separate-process save/read checks for durable persistence.
- Rendered captures for visible foot/sole behavior and geometry.
- Existing packaged verification for the changed runtime routes when preparing the integrated build.

CQTest is available if one new world/input fixture benefits from its helpers. Gauntlet can later orchestrate an existing cooked build, but it does not create the assertions or the build. Neither is a prerequisite for completing these fixes. [S5, S6]

---

## 7. Workstream 3 — Optional one-attack MeleeTrace pilot

### 7.1 Establish whether there is work to save

First record how the current attack is authored: sockets or offsets, active timing window, sweep shapes, hit deduplication, obstruction checks, and debugging steps.

Use one existing grounded claw swipe as the candidate if its animation/sockets are suitable. Record the exact action, montage, mesh, and sockets from the project. If that attack is already easy to maintain, a documented decision to keep the existing implementation completes this workstream.

Do not change the full combat system to manufacture a use for the plugin.

### 7.2 Trial integration

1. Obtain the free upstream plugin through its official Fab/GitHub source and pin a revision.
2. Compile it against the actual UE 5.9 project toolchain.
3. Use a copy of the candidate attack montage for the experiment.
4. Configure a single active hit window and appropriate trace shape.
5. Route hit events into the existing Scaleborn damage/eligibility path.
6. Select the project's appropriate collision query configuration explicitly.
7. Ensure exactly one provider applies hits for the selected attack: existing implementation or plugin.
8. End active traces on normal completion, cancellation, death, interruption, and relevant movement/possession transitions.
9. Preserve intended later combo hits and existing damage attribution.
10. Compile and exercise the runtime game target before adoption; unlike Cog, an adopted MeleeTrace implementation participates in gameplay and may need to ship.

The plugin supports socket-based traces and animation-timed windows. Its documentation states that one trace reports an actor once; reconcile that behavior with Scaleborn's scheduled multi-hit rules. [S3, S4]

### 7.3 Compare the same attack

| Scenario | Required behavior |
| --- | --- |
| Stationary valid target | Intended hit produces the expected damage once |
| Nonphysics damageable ballista | Passes the corrected eligibility rule |
| Obstructed target | Respects the established obstruction policy |
| Target with several collision components | No duplicate damage for one scheduled hit |
| Later combo window | Intended subsequent hit remains possible |
| Attack cancellation/interruption | No late ghost hit after the window ends |
| 30 and 60 FPS runs | No new missed/duplicate hits within tested movement conditions |
| Gameplay build | No editor-only dependency or missing plugin content |

Use the same damage multipliers, target health, animations, and route for comparison. Do not attribute a damage-rule fix to the trace plugin.

### 7.4 Adoption decision

Keep MeleeTrace only if it preserves behavior and visibly simplifies setup, editing, or previewing of the candidate attack. Record the old/new authoring steps and any measured runtime cost.

If it requires a large compatibility port, complicates hit ownership, or offers little practical gain, remove the experiment and keep the corrected existing attack implementation.

If retained, expand attack by attack after this batch. A full attack migration is not part of this plan.

**Rollback:** switch the candidate to the original provider, restore its original montage reference, remove the experimental dependency, and rerun the narrow combat regressions. The nonphysics damage fix remains independent.

---

## 8. Workstream 4 — Complete assemblies using the existing world pipeline

### 8.1 Preserve the existing ownership model

This project already streams region levels and creates complete tagged assemblies. The Southeast authoring script also reads house pieces from source Level Instance maps. Start by making those mechanisms easier to author and verify. [R8, R9]

Primary implementation areas:

- `Scripts/setup_southeast_coast.py`
- `Source/Scaleborn/ScalebornFabRegions.cpp`
- `Source/Scaleborn/ScalebornReferenceCoast.cpp`
- Existing assembly source assets and region maps

Pilot **Harbor Inn** first; use the harbor pier as the next case only after the pilot passes.

Inventory each pilot's:

- Assembly root, tags, source asset, region owner, and placement anchor.
- Visual members, material assignments, local transforms, and scales.
- Gameplay actors, markers, interactions, support/collision components, and saved identities.
- Terrain/floor ownership and generated footing/stair behavior.
- Dependencies and cook inclusion.

### 8.2 Choose the simplest native authoring representation

Use a source Level Instance where editing/reusing the whole assembly provides a concrete benefit.

For the current generator, the preferred low-disruption option is to edit reusable visuals in a source level and emit them through the existing tagged-assembly pipeline. Keep direct gameplay relationships compatible with the current region preparation code and tests.

Use a nested runtime Level Instance only if there is a specific benefit and its load/preparation/unload behavior has been validated. The current region code operates on loaded levels; nested content must not bypass preparation callbacks, ground fitting, resident registration, or collision policy.

Keep one authoring source of truth. Avoid hand-editing generated output that the next script run will overwrite.

Epic distinguishes reusable Level Instances from Packed Level Actors optimized for static visual collections. Level Instances do not supply a separate streaming strategy outside a World Partition main world. Do not introduce World Partition or replace Scaleborn's streamer for this task. [S7]

### 8.3 Fit the assembly to terrain

1. Establish the intended floor/deck datum and a stable placement anchor.
2. Keep structural floors and walls upright.
3. Use existing authored foundations, supports, stairs, or deliberate terrain fitting for elevation differences.
4. Preserve the identified collision authority for walkable routes.
5. Verify door width, step/riser height, headroom, and the actual actor capsule.
6. Inspect from gameplay height as well as an overhead view.
7. Use only existing appropriate materials/meshes for visible foundation and seam work.
8. Move decorative dressing only after the playable approach and support geometry are correct.

Surface snapping can assist initial placement; it does not prove foundation coverage, walkability, or structural fit. Do not physics-drop entire buildings or piers.

### 8.4 Preserve gameplay and identity

- Keep semantic tags and stable identity rules used by save, resident, interaction, and test systems.
- Avoid duplicate actor registration or extra runtime copies of an assembly.
- Keep doors, hearths, triggers, markers, and authoritative collision in the correct streamed ownership.
- Avoid packing gameplay actors into visual-only Packed Level Actors.
- Do not use actor-count changes to conceal lost roles. If the design intentionally changes membership, update the source manifest and tests to explain the new membership.

The existing Harbor Inn fixture expects a tagged root with 23 directly attached members, plus generated footing/tread checks. Preserve that contract for the first pilot unless a justified design change is explicitly documented. [R10]

### 8.5 Verify one assembly before expanding

Reuse:

- `Scripts/test_southeast_harbor_inn.py`
- `Scripts/test_fjordstead_waterfront.py`
- `Scripts/test_coastal_resident_streaming.py`
- Relevant existing arena preflight/post-apply guards when work touches that protected area

Required checks:

1. Load the region and verify one expected assembly, all semantic members, materials, support roles, and interaction targets.
2. Walk the real approach, entrance, interior, and exit using normal movement.
3. Check floor support, collision, visible seams, doorway clearance, and intended interactions.
4. Leave the streaming range and verify the old assembly and region-owned components unload.
5. Return and verify a fresh instance with the same intended layout and state, without duplicates.
6. Cold-restart and verify persistence-dependent interactions and identities.
7. Repeat the selected route in the packaged Development build before calling the runtime change complete.
8. Compare matched gameplay-camera images, not just actor transforms or headless checks.

Preserve the existing area's source fingerprints and rollback assets. Do not touch unrelated arena or road content just because it shares the map.

### Acceptance and rollback

Accept the pilot when complete assemblies are easier to edit/reuse, gameplay ownership remains correct, and rendered plus stream/reload checks pass.

If a nested Level Instance causes preparation or identity problems, retain the improved source-level authoring and emit the current flat tagged assembly. That is a valid completion without a new runtime framework.

Rollback restores the previous source assembly/map and reruns the same approach and stream/reload fixture. Do not restore or alter the user's unrelated campaign data.

---

## 9. Evidence, performance, and completion rules

### Evidence record

For each batch, record:

- Source commit and relevant asset fingerprints.
- Engine/toolchain and plugin revision, if applicable.
- Test/route name and execution mode: native, PIE, standalone, or packaged.
- Isolated save/profile identity for stateful tests.
- Actual frame-rate/timing conditions.
- Expected result, observed result, and pass/fail/blocked status.
- Paths to machine-readable reports, logs, and any matched visual evidence.
- Remaining limitations and a short keep/remove decision for optional tools.

Use the existing `Saved/PlanVerification` and capture conventions. Put concise setup instructions and results summaries in the existing documentation structure. Do not commit large transient captures or proprietary marketplace payloads merely to make the branch look complete.

### Performance checks

Measure only the concrete risks introduced:

- Debug instrumentation overhead with diagnostics disabled and enabled.
- Runtime hit-query behavior/cost for the single MeleeTrace candidate.
- Actor/component counts, streaming cleanup, and relevant rendering cost for the assembly pilot.

Avoid broad optimization work or repeated full-suite runs without a remaining risk. A separate measured performance regression is a reason to defer the optional tool, not to buy a replacement.

### Overall definition of done

- [ ] No additional purchase, paid trial, subscription, or paid build service was introduced.
- [ ] The existing game architecture and owned asset library remain the foundation.
- [ ] Rewind-based reproduction and inspection are documented.
- [ ] Cog has an evidence-backed keep/remove decision.
- [ ] Each of the five logic findings is fixed and covered, or clearly documented as already resolved/not reproduced on the implementation commit.
- [ ] Save recovery and settings persistence include appropriate cold-process checks.
- [ ] The signed handoff has native transition coverage and explicit visual status.
- [ ] MeleeTrace has a one-attack keep/remove decision; declining it does not block completion.
- [ ] One assembly authoring pilot passes ownership, collision, interaction, unload/reload, and relevant packaged checks.
- [ ] Debug-only behavior remains inactive in Shipping; adopted runtime dependencies package correctly.
- [ ] Setup instructions, dependency revisions, known limitations, and rollback steps are current.
- [ ] No unchecked or headless-only result is described as visually or shipping verified.

## 10. Handoff instruction for the implementing agent

Continue the existing `feat/grounded-locomotion` work from the current repository state. First compare the current commit with the reviewed snapshot. Reuse the existing native Automation tests, PIE scripts, isolated save runners, locomotion capture tools, and tagged streamed assemblies.

Complete the small logic fixes independently of optional plugin trials. Use Rewind Debugger for the affected animation transition. Evaluate Cog and one MeleeTrace attack only when they provide a concrete benefit and compile with the existing UE 5.9 toolchain. Keep the world pilot compatible with the current region preparation, collision, and identity rules.

Spend $0 on additional software. Skip optional dependencies that require extensive porting or duplicate working systems. Report actual verification and unresolved limits. Do not restart the project or claim all locomotion/world issues are solved by this batch.

## 11. Evidence and reference index

### Repository evidence — reviewed commit

The following links refer to `1709c06ff69e922c61a5b45288856a05d8e0fe1c`. Inspect the implementation branch before applying changes.

- **R1 — Existing locomotion pipeline and test/capture history:** [Dependencies.md](https://github.com/DocDamage/newdragongame/blob/1709c06ff69e922c61a5b45288856a05d8e0fe1c/Docs/Locomotion/Dependencies.md)
- **R2 — Outstanding locomotion capture/visual gates:** [Next Capture Checklist.md](https://github.com/DocDamage/newdragongame/blob/1709c06ff69e922c61a5b45288856a05d8e0fe1c/Docs/Locomotion/Next%20Capture%20Checklist.md)
- **R3 — Save selection and inventory validation:** [ScalebornProgress.cpp](https://github.com/DocDamage/newdragongame/blob/1709c06ff69e922c61a5b45288856a05d8e0fe1c/Source/Scaleborn/ScalebornProgress.cpp), [ScalebornInventory.cpp](https://github.com/DocDamage/newdragongame/blob/1709c06ff69e922c61a5b45288856a05d8e0fe1c/Source/Scaleborn/ScalebornInventory.cpp)
- **R4 — Dragon eligibility and siege fixture:** [ScalebornDragonActionComponent.cpp](https://github.com/DocDamage/newdragongame/blob/1709c06ff69e922c61a5b45288856a05d8e0fe1c/Source/Scaleborn/ScalebornDragonActionComponent.cpp), [test_siege_and_oath.py](https://github.com/DocDamage/newdragongame/blob/1709c06ff69e922c61a5b45288856a05d8e0fe1c/Scripts/test_siege_and_oath.py)
- **R5 — Mounted impact and scaling:** [ScalebornRiderActionComponent.cpp](https://github.com/DocDamage/newdragongame/blob/1709c06ff69e922c61a5b45288856a05d8e0fe1c/Source/Scaleborn/ScalebornRiderActionComponent.cpp), [ScalebornFabGameplay.cpp](https://github.com/DocDamage/newdragongame/blob/1709c06ff69e922c61a5b45288856a05d8e0fe1c/Source/Scaleborn/ScalebornFabGameplay.cpp)
- **R6 — Binding validation and existing standalone settings tests:** [ScalebornContextInput.cpp](https://github.com/DocDamage/newdragongame/blob/1709c06ff69e922c61a5b45288856a05d8e0fe1c/Source/Scaleborn/ScalebornContextInput.cpp), [ScalebornWorldMap.cpp](https://github.com/DocDamage/newdragongame/blob/1709c06ff69e922c61a5b45288856a05d8e0fe1c/Source/Scaleborn/ScalebornWorldMap.cpp), [ScalebornStandaloneSaveVerification.cpp](https://github.com/DocDamage/newdragongame/blob/1709c06ff69e922c61a5b45288856a05d8e0fe1c/Source/Scaleborn/ScalebornStandaloneSaveVerification.cpp)
- **R7 — Handoff and signed segment tests:** [ScalebornRiderAnimationComponent.cpp](https://github.com/DocDamage/newdragongame/blob/1709c06ff69e922c61a5b45288856a05d8e0fe1c/Source/Scaleborn/ScalebornRiderAnimationComponent.cpp), [ScalebornGroundFootLock.cpp](https://github.com/DocDamage/newdragongame/blob/1709c06ff69e922c61a5b45288856a05d8e0fe1c/Source/Scaleborn/ScalebornGroundFootLock.cpp), [ScalebornSignedGroundSegmentTest.cpp](https://github.com/DocDamage/newdragongame/blob/1709c06ff69e922c61a5b45288856a05d8e0fe1c/Source/Scaleborn/ScalebornSignedGroundSegmentTest.cpp), [ScalebornGroundMotion.cpp](https://github.com/DocDamage/newdragongame/blob/1709c06ff69e922c61a5b45288856a05d8e0fe1c/Source/Scaleborn/ScalebornGroundMotion.cpp)
- **R8 — Runtime region ownership:** [ScalebornFabRegions.cpp](https://github.com/DocDamage/newdragongame/blob/1709c06ff69e922c61a5b45288856a05d8e0fe1c/Source/Scaleborn/ScalebornFabRegions.cpp), [ScalebornReferenceCoast.cpp](https://github.com/DocDamage/newdragongame/blob/1709c06ff69e922c61a5b45288856a05d8e0fe1c/Source/Scaleborn/ScalebornReferenceCoast.cpp)
- **R9 — Assembly roots and source Level Instance extraction:** [setup_southeast_coast.py](https://github.com/DocDamage/newdragongame/blob/1709c06ff69e922c61a5b45288856a05d8e0fe1c/Scripts/setup_southeast_coast.py)
- **R10 — Assembly ownership/support/reload fixture:** [test_southeast_harbor_inn.py](https://github.com/DocDamage/newdragongame/blob/1709c06ff69e922c61a5b45288856a05d8e0fe1c/Scripts/test_southeast_harbor_inn.py)
- **R11 — Existing isolated save runner:** [verify_forced_save_failure.ps1](https://github.com/DocDamage/newdragongame/blob/1709c06ff69e922c61a5b45288856a05d8e0fe1c/Scripts/verify_forced_save_failure.ps1)
- **R12 — Project setup and existing dependencies:** [README.md](https://github.com/DocDamage/newdragongame/blob/1709c06ff69e922c61a5b45288856a05d8e0fe1c/README.md), [Scaleborn.uproject](https://github.com/DocDamage/newdragongame/blob/1709c06ff69e922c61a5b45288856a05d8e0fe1c/Scaleborn.uproject)

### Primary tool documentation

- **S1:** [Epic — Rewind Debugger](https://dev.epicgames.com/documentation/en-us/unreal-engine/animation-rewind-debugger-in-unreal-engine)
- **S2:** [Cog — official repository, integration guide, and MIT license](https://github.com/arnaud-jamin/Cog)
- **S3:** [MeleeTrace — official free Fab listing](https://www.fab.com/listings/62565d62-8067-4c34-a3b2-19f74ef6f857)
- **S4:** [MeleeTrace — official source](https://github.com/rlewicki/MeleeTrace) and [author's setup/API wiki](https://github.com/rlewicki/MeleeTrace/wiki)
- **S5:** [Epic — CQTest](https://dev.epicgames.com/documentation/en-us/unreal-engine/cqtest-test-framework-for-unreal-engine)
- **S6:** [Epic — Gauntlet overview](https://dev.epicgames.com/documentation/en-us/unreal-engine/gauntlet-automation-framework-overview-in-unreal-engine)
- **S7:** [Epic — Level Instancing](https://dev.epicgames.com/documentation/en-us/unreal-engine/level-instancing-in-unreal-engine)

Tool documentation establishes available features. It does not establish that a third-party plugin has compiled or passed runtime tests in Scaleborn. Repository evidence identifies the starting point; the acceptance checks above define the work still to be done.

