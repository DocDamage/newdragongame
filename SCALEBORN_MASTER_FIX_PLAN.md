# Scaleborn — Master Fix and World Integration Plan

**Prepared:** December 1, 2026  
**Project:** Scaleborn — Dragon Rider Game  
**Repository:** [DocDamage/newdragongame](https://github.com/DocDamage/newdragongame)  
**Audited branch:** main  
**Audited commit:** fee0d4354e7d248ab87078f4d92d890ab9783cb0  
**Engine:** Unreal Engine 5.9  
**Document status:** Implementation plan. The audit and this document do not constitute implemented fixes or a successful Unreal playtest.

## Contents

- [Implementation directive and evidence limits](#1-directive-for-the-implementing-agent)
- [Priorities and issue register](#2-priorities-and-issue-register)
- [Baseline](#3-first-implementation-batch-establish-an-honest-baseline)
- [Gameplay, persistence, and controls](#4-gameplay-persistence-and-control-repairs)
- [Dragon lifecycle, water, and melee](#5-dragon-lifecycle-water-and-melee)
- [Locomotion and foot contact](#6-loc-01--preserve-and-finish-locomotionfoot-contact-work)
- [World scale and environment](#7-world-scale-and-environment-implementation)
- [Enemy scale and hitboxes](#8-enemy-scale-hitboxes-and-encounter-placement)
- [UI, settings, and profiling](#9-ux-01--finish-controls-presentation-and-essential-settings)
- [Implementation batches and pilots](#10-implementation-order-and-review-batches)
- [Verification requirements](#11-qa-01--verification-and-evidence-requirements)
- [Deliverables](#12-deliverables-expected-from-implementation)
- [Final checklist](#13-final-acceptance-checklist)
- [Implementation entry points](#14-implementation-entry-points)
- [Sources and saved review images](#15-source-references-and-review-images)

## 1. Directive for the implementing agent

Continue the existing Unreal project and resolve the issues in this plan. Preserve its architecture, purchased content, current player and dragon assets, gameplay features, world layout intent, and saved player progress. Work in DocDamage/newdragongame; the older TypeScript/Three.js repository is a different project state.

This plan consolidates the session's gameplay audit and the follow-up review of asset placement, building variety, terrain integration, and oversized enemies. It also carries forward the locomotion/skating concern as a compatibility and verification workstream. Finish one coherent batch at a time, record the evidence, and continue through the dependencies. A visual issue requires an in-game visual review before it can be marked complete.

### Working rules

- Inspect the current checkout and local instructions first. Compare its HEAD with the audited commit and verify that each defect still exists before changing it. The source links below are immutable evidence for the audited version.
- Keep the existing CMC Plus movement integration. Do not replace the project with ALS, GASP, another controller, a fresh prototype, or a new engine as a shortcut.
- Use the supplied and already owned assets. Curate and adapt them before proposing another asset pack. Do not make this repair depend on the unavailable Foot Contact Curves product.
- Preserve the intended organic, painterly fantasy appearance. Improve shape, scale, surface detail, and integration without introducing temporary block models into finished player-facing areas.
- Separate responsibilities. Prefer focused components, data assets, and helpers; keep new implementation files roughly 300–500 lines where practical. Avoid an unrelated whole-project refactor.
- Use existing test and capture infrastructure where it covers the required behavior. Add focused regression cases for defects that it does not cover. Do not use test count as a substitute for useful evidence.
- Preserve ordinary controller remapping, camera sensitivity, deadzones, inversion, prompt styles, and hold/toggle settings. These features already exist.
- Preserve snow overlays, snow physical materials, footprints, sliding, water interactions, streaming, service prompts, camp persistence, and story gates during environment work.
- Make changes in reviewable batches. Do not describe a source-only inspection, a saved historical test report, or a compile as a new runtime pass.

### Evidence limits

The source review used the commit above. The architecture review also used the repository's saved **Final** survey images. Those are historical in-game/editor captures, not a fresh run of the user's current build. The survey capture implementation is not checked in, so broad claims about missing live foliage or lighting cannot be made from the pictures alone.

The repository does not include all vendor plugins, maps, Blueprint assets, and generated content. Native code findings are concrete where stated; Blueprint persistence behavior, current material edits, final enemy dimensions, and live collision results need inspection in the complete local project. The README describes the UE 5.9 content and CMC Plus setup. [Project setup][setup]

## 2. Priorities and issue register

**P0:** Prevent exploits, lost progression, or broken core state.  
**P1:** Correct combat, world scale, placement, traversal, and encounter consistency.  
**P2:** Complete presentation, settings, and visual integration.  
**Design decision:** An existing behavior was identified, but changing it requires an explicit project policy rather than treating it as a coding error.

| ID | Priority | Issue | Evidence status | Main dependency |
| --- | --- | --- | --- | --- |
| SAVE-01 | P0 | Ration use and loading can restore the item while retaining its healing | Native state/load inconsistency; reproduce exact timing | Baseline save fixtures |
| SAVE-02 | P0 | Native save coverage omits stat progression, current health, and ammunition state | Native schema confirmed; inspect vendor Blueprint ownership | SAVE-01 transaction design |
| SAVE-03 | P1 | Loading progress does not reconcile existing outdoor boss actors with loaded victory flags | Source-confirmed load/placement gap | SAVE-02 and stable encounter IDs |
| DRG-01 | P0 | Mount/dismount transitions can overwrite the downed dragon's Dead action and disrupt revival | Source-confirmed state conflict | Lifecycle ownership |
| COM-01 | P1 | Guard animation eligibility and damage mitigation use different weapon rules | Source-confirmed | Shared combat capability policy |
| INP-01 | P1 | X, M, and right bracket are bound to competing actions | Source-confirmed duplicate dispatch paths | Shared input action ownership |
| PROG-01 | P1 | Native stat integration visibly consumes health, while other advertised upgrades lack equivalent native consumers | Source-confirmed integration gap; inspect vendor definitions | SAVE-02 |
| DRG-02 | P1 | Leaving water during WaterLand can leave the dragon in a blocking transition | Source-confirmed conditional transition | DRG-01 state rules |
| WAT-01 | P1 | Water lookup caches once and resolves overlaps by first XY match | Source-confirmed | Streaming-aware registry |
| COM-02 | P1 | Dragon melee can reach through obstacles and displace protected friendly characters | Source-confirmed attack path risks | Shared target eligibility and obstruction rules |
| LOC-01 | P1 | Rider/dragon skating and foot contact need an integrated movement-animation review | Prior user-reported concern; verify in current runtime | Stable actor scale and movement |
| WORLD-01 | P1 | Scenery, population, bosses, and camp buildings use inconsistent scale authorities | Source-confirmed | Measured scale references |
| ENV-01 | P1 | Replaced terrain can leave existing structures at their old elevations | Source-confirmed | Final terrain authority |
| ENV-02 | P1 | Independently relocating modular pieces can break buildings, roads, and piers | Source-confirmed mechanism; verify affected assemblies | ENV-01 |
| ENV-03 | P1 | Failed lot searches can still spawn structures; ordinary homes lack full entrance-aware checks | Source-confirmed | Asset footprint and entrance metadata |
| ENV-04 | P1 | Castle and Demonic settlements reuse Viking homes; roof assembly and camp width rules weaken identity and scale | Source-confirmed | WORLD-01 and curated palettes |
| ENV-05 | P1/P2 | Generic rectangular foundations lack complete regional transitions and entrance access | Source plus saved visual evidence | ENV-03 |
| ENV-06 | P2 | Generated coast material and regular terrain grid are too coarse for close presentation | Authoring pipeline confirmed; inspect current material assets and snow layers | ENV-01 |
| ENEMY-01 | P1 | Large authored enemies, unnormalized vendor bosses, and reduced scenery produce inconsistent proportions | Source-confirmed targets; actual meshes need measurement | WORLD-01 |
| ENEMY-02 | P1 | Visible enemy dimensions, movement collision, hit targets, attack reach, and arena clearance are disconnected | Source-confirmed policy mismatch; verify concrete misses/clipping | ENEMY-01 |
| UX-01 | P2 | Large startup controls dump; missing native keyboard remapping and audio/video screens | Native UI confirmed; inspect any additional Blueprint UI | INP-01 |
| DESIGN-01 | Decision | Defeat always returns Scarlett to Pirate Beach | Intentional current implementation | Preserve unless checkpoint policy is adopted |
| QA-01 | Required | Historical presence/teleport tests do not prove connected routes, current appearance, or save consistency | Coverage limitation | Each implementation batch |
| PERF-01 | Profile only | First-mount synchronous loads and per-frame effect instance rebuilding may be expensive | Specific source candidates; no measured hitch/FPS defect | Repeatable cold/warm captures |

## 3. First implementation batch: establish an honest baseline

1. Record the current commit, engine version, map, plugin versions, and content snapshot identity. Keep a list of unavailable local content that blocks visual/runtime verification.
2. Build the existing ScalebornEditor Development Win64 target using the installed UE 5.9 toolchain. Follow the repository's CMC Plus compatibility patch instructions if the local copy requires them.
3. Back up real saves. Use separate test save slots and disposable fixture profiles for exploit/migration checks.
4. Capture the exact baseline states needed for this plan: guarded hits by loadout, the ration/load sequence, dragon defeat/mount/dismount, early shore exit, late-streamed water, and the three input conflicts.
5. Capture comparable rider-height, overhead, and approach views at Keep Market, Whitevein, Stormglass, Stormwatch Lighthouse, the Northeast/Southeast waterfronts, and the Infernal arena. Include Scarlett and a metric reference in scale review captures.
6. Record whether each issue reproduces, was already fixed, or is blocked by missing assets. Retain the underlying checks even when a defect has already been corrected.

Do not wait for every art asset to become available before correcting a verifiable native state defect. Keep blocked visual acceptance separate from completed implementation.

## 4. Gameplay, persistence, and control repairs

### SAVE-01 — Make consumable use and save/load state consistent

**Problem:** The session identified a sequence where a ration heals Scarlett, loading restores the saved inventory count, and current health is retained. Pausing can expose the interval before a pending inventory autosave runs. The defect is the mismatch between inventory and gameplay state restored by a load, not simply an autosave delay.

**Entry points:** PauseMenu::UseProvision, ConsumeHomeSupply, HealScarlett, QueueProgressSave, ApplyProgress, and ScalebornLoad. The current next-tick autosave is suppressed in PIE, so test explicit fixture saves in PIE and the actual paused autosave timing in a standalone session. [Provision consumption][consumption] · [Save/load implementation][progress]

**Required implementation**

- Trace the complete path from the pause-menu use button through inventory removal, healing, dirty-state notification, save scheduling, and manual load.
- Establish one transaction boundary for an item use. Validate eligibility, consume exactly one item, apply the effect, update UI, and mark the same logical snapshot dirty. If any required operation fails, restore the pre-use state.
- Define explicit load semantics: loading restores the saved inventory and saved vital state together. A rewind to an older save must rewind both sides of the transaction.
- Do not solve this only by disabling use while paused or by making the timer shorter. Other load timings would still expose mixed snapshots.
- Cancel or supersede stale queued autosaves when a load begins. A pre-load callback must not overwrite the newly loaded state.
- Report save failure without claiming the action was durably persisted. Preserve a coherent in-memory state and a recoverable previous save.

**Acceptance**

- Save with a known ration count and health; use a ration, immediately pause/load, and confirm that both values return to the same saved snapshot.
- Use an explicit fixture with 100 health, sufficient maximum health, and one 45-point ration: after eating and rolling back, the valid restored state is 100 health and one ration, never 145 health and one ration. Repeat ten times, then cover other provision types and near-full health.
- Repeat while already in a menu, after the autosave completes, after rapid double activation, and after closing/reopening the application.
- A failed consume does not heal. A successful consume removes exactly one item. Loading does not duplicate items or accumulate free healing.
- A stale save callback cannot overwrite a later load or a later completed save.

### SAVE-02 — Persist complete progression and gameplay snapshots

**Problem:** The native save schema does not establish persistence for stat level, attributes, upgrade currency, current health, or firearm ammunition. Vendor Blueprint saves may cover part of this; inspect them before introducing a second owner. Inventory, appearance, and existing world/story progress already have save behavior that must survive the change.

**Entry points:** UScalebornOathProgress, WriteProgress, ApplyProgress, EnsurePackComponents, InitializeBaseAttributes, UpgradeAttribute, and equipment/ammunition capture. Add an outer progress-schema version; the existing inventory sub-snapshot version alone does not version new player/world state. [Progress schema][save-schema] · [Save application and writing][progress]

**Required implementation**

1. Build a state-ownership table from the real project. For each field, identify the live owner, persisted owner, load order, defaults, and migration rule.
2. Add an explicitly versioned player-state snapshot or extend the existing authoritative save object. Avoid independently saving interdependent inventory and stats to unsynchronized slots.
3. Persist level/progression identifiers, allocated attributes, spendable upgrade currency, current/max-health policy, equipped loadout, and magazine/reserve ammunition where the design intends continuity.
4. Preserve independent left/right handgun rounds and any weapon-specific ammunition state already modeled in native code.
5. Load definitions and base attributes before calculating derived stats; then restore and clamp current resources against the derived maxima; finally refresh equipment, presentation, and HUD. Avoid a later initialization pass overwriting loaded values.
6. Introduce a migration from the current save version. Older saves must retain their inventory, gear, appearance, camp discoveries/casualties/caches, settlements, cave progress, boss defeats, and Shattered Oath progress.
7. For fields absent from older saves, apply documented defaults once. Do not invent prior stat purchases or subtract currency again. Back up before rewriting the old format.
8. Validate bounds and identifiers before applying a save. On corrupt or unsupported data, preserve the existing save and provide a clear recoverable error.

**Snapshot policy table**

| State | Required policy |
| --- | --- |
| Inventory and consumables | Saved and restored with their associated effects |
| Stats, level, allocated attributes, upgrade currency | Saved by one verified authoritative owner |
| Current health and maximum health | Restore deterministically after derived-stat initialization; document old-save default |
| Firearm magazines and reserves | Preserve modeled per-weapon/per-hand state; validate against current capacity |
| Equipment, appearance, quick-swap selection | Retain existing behavior and reject missing content safely |
| Camps, settlements, cave gates, bosses, story items | Preserve existing IDs and progress |
| Input/audio/video preferences | Store as user settings rather than rewinding them with a gameplay save |
| Respawn location | Preserve Pirate Beach until DESIGN-01 adopts a different policy |
| Temporary attack/animation state | Reset to a safe documented state; do not resume half-completed damage transactions |

**Acceptance**

- A save/restart/load round trip preserves earned and spent progression, health policy, ammunition, equipment, and world progress.
- A load into an already running session produces the same state as a cold startup load.
- Current-format and older-format fixture saves both migrate successfully. Unsupported/corrupt saves do not silently erase progress.
- Repeated loads do not award XP/currency, refill ammunition, or trigger purchase costs again.
- Upgrade, consumable use, reward collection, and manual load cannot produce mixed-version snapshots.

### SAVE-03 — Reconcile live outdoor encounters after loading

**Problem:** PlaceBoss checks saved defeat flags when spawning, but ApplyProgress does not reconcile already spawned outdoor bosses with the newly loaded victory state. ResetInteriors only addresses expedition interiors. Loading a completed fixture can leave an existing guardian alive; loading an earlier fixture after its actor has disappeared can leave an incomplete encounter without its boss. These are source-derived cases that need current runtime reproduction. [Encounter placement][boss-placement] · [Progress application][progress]

**Required implementation**

- Introduce a reconciliation pass keyed by stable encounter ID and the loaded progress snapshot.
- Retire/remove actors whose loaded state is defeated; restore exactly one valid actor for incomplete encounters when the required region and assets are ready.
- Coordinate this with asynchronous region load/unload so the reconciliation pass and ordinary placement cannot both spawn a boss.
- Reset health, attack/action state, transient timers, corpse lifetime, and reward eligibility according to the restored encounter state. Do not award rewards merely because a reconciliation callback runs.
- Refresh associated shard gates and world feedback using the same snapshot. Preserve the existing distinction between optional bosses and Shattered Oath guardians.

**Acceptance**

- Load a completed-guardian fixture into a fresh live world: the defeated outdoor guardian is absent and its associated gate state is correct.
- Load a pre-defeat fixture after killing the guardian and allowing its corpse to disappear: exactly one viable guardian returns and its reward progression works once.
- Repeated load and stream-out/stream-in cycles neither duplicate actors nor issue duplicate rewards.
- Test rollback with explicit fixtures; ordinary victory autosaves overwrite the shipping single slot and are not a substitute for this setup.

### COM-01 — Unify guard capability and damage mitigation

**Evidence:** HasGameplayGuard permits drawn blades, hammer, and polearm, while ModifyIncomingDamage uses a narrower eligibility rule. Native rider health consumes the latter. This can show a valid guard animation without the corresponding reduction. [Guard and mitigation rules][guard] · [Native damage application][rider-damage]

**Required implementation**

- Establish one per-loadout guard profile used by input acceptance, animation selection, guard state, mitigation, and prompts.
- Separate CanGuard, CanParry, guarding phase, directional protection, and damage reduction. Do not infer all of these from whether a particular animation clip happens to be playing.
- Cover single/dual katana, greatsword, sword/shield, dagger variants, hammer, spear/staff, and unarmed explicitly. Keep bow/firearm aim from being misclassified as guard.
- Preserve the existing directional requirement unless balance design deliberately changes it. Apply mitigation once in the authoritative damage path.
- As an initial balance-preserving proposal, retain 0.68 damage for unarmed guard and 0.20 for sword/shield, and use the existing other-melee 0.50 multiplier for newly corrected melee guards. Keep these values in the shared profile and review them as tuning, not universal requirements.
- Preserve execution invulnerability and existing parry timing without granting invulnerability during unrelated reaction or transition states.

**Acceptance**

- For every supported loadout, a controlled frontal hit during an active guard produces its declared reduction; an unguarded or rear hit does not.
- Hold guard longer than the existing 0.19-second parry window for the sustained-block comparison, then test parry separately.
- Guard intro, sustained guard, guard-hit reaction, release, interruption, and weapon swap have predictable protection windows.
- Damage taken, HUD feedback, animation, and sound agree. A missing optional clip cannot silently remove an advertised mechanic.
- Parry and execution regression checks pass without duplicate damage or immunity leakage.

### INP-01 — Resolve competing keyboard actions

**Confirmed conflicts**

| Input | Competing actions |
| --- | --- |
| X | Toggle crawling / grapple |
| M | Cycle unarmed style / hold psychokinesis |
| Right bracket | Equip sword and shield / cycle lock-on target |

The bindings enter the same controller input component; some held bindings deliberately do not consume input. The startup help also advertises overlapping assignments. [Controller bindings][controller-input] · [Additional gameplay bindings][gameplay-input]

**Required implementation**

- Create one authoritative action map for keyboard, mouse, and controller prompts. Remove duplicate direct handlers when an action is moved into the shared dispatcher.
- Prefer an existing Enhanced Input/context solution if it is already integrated. A small central dispatcher is also acceptable; do not rebuild the entire input system merely to fix three collisions.
- Give menu, mounted, on-foot, traversal, aiming, and interaction contexts explicit ownership and precedence.
- For context-sensitive sharing, resolve one action before executing it. Example: a valid grapple can claim X; otherwise X may crawl. Do not run both handlers and attempt to undo one afterward.
- For M, use separate configurable actions or a genuinely exclusive tap/hold resolver that cancels the tap when the hold qualifies. Verify release, cancellation, lost focus, and pause behavior.
- Keep target cycling and equipment selection distinct while locked on. An equipment shortcut should not also advance the target.
- Update the controls page, contextual prompts, startup onboarding, and README from the resulting bindings.

**Acceptance**

- Each conflict key dispatches exactly one intended action in every relevant context.
- Holding/releasing M near and away from a valid physics prop does not change combat style unexpectedly.
- X cannot begin a grapple and change crawl state on the same press.
- Cycling targets cannot equip/stow a shield or sword.
- Rebinding, controller input, pause/unpause, focus loss, mounted control, and key release do not leave stuck held actions.

### PROG-01 — Connect advertised stat upgrades to actual gameplay

**Problem:** Native RefreshStats explicitly consumes derived Health/HP, while the reviewed native damage/guard paths use fixed values. Other vendor stat definitions and Blueprint effects must be inspected before deciding which upgrades currently do nothing. [Stat integration][stats]

**Required implementation**

- List every upgrade shown in the actual stat UI and map it to a real gameplay consumer. Mark any unsupported attribute honestly until implemented.
- Use a typed, centralized stat adapter between the vendor system and native gameplay. Resolve actual project identifiers instead of guessing attribute names.
- Define base values, scaling formulas, caps, and ownership for each supported effect. Apply a modifier once; avoid stacking a vendor-calculated derived value with a duplicate native multiplier.
- Wire supported offensive attributes into the appropriate melee, ranged, and spell calculations; wire defensive or resource attributes only where the current design has those mechanics.
- Keep purchased stats synchronized with SAVE-02 and refresh the relevant values after purchase, load, equipment change, and respec if one exists.
- Display the actual before/after effect and cost. Do not sell a stat that has no active consumer.

**Acceptance**

- Every purchasable upgrade has a documented measurable effect or is explicitly unavailable.
- A controlled before/after scenario matches the declared formula and UI; the result persists across restart.
- Health increases follow the chosen current-health policy without unintended full healing.
- Changing equipment or reloading a save does not multiply an upgrade a second time.

### DESIGN-01 — Preserve or deliberately change defeat recovery

**Current behavior:** Scarlett's native defeat recovery returns to Pirate Beach. The earlier audit identified this as a design choice, not proof that checkpoint code is broken.

The controller's RespawnScarlett uses the saved initial spawn transform; camp restoration heals/resupplies without replacing that transform. [Current respawn implementation][respawn]

**Default for this repair plan:** preserve the existing beach return while repairing state, save, and world issues. Make recovery messaging clear and retain a safe spawn.

If the project later adopts latest-hearth checkpoints, implement it as a separate feature: stable checkpoint ID, persistence, unlock/activation rule, region streaming, validated ground position, safe fallback, dragon reconciliation, and save migration. Do not silently replace the respawn policy while repairing persistence.

**Acceptance:** defeat from land, water, a dungeon, mounted travel, and a streamed region returns to the intended safe destination without duplicate actors, lost permanent progress, or a player stuck below terrain.

## 5. Dragon lifecycle, water, and melee

### DRG-01 — Protect downed state from rider transitions

**Problem:** Mount or dismount updates can replace the dragon's Dead action, while its six-second recovery logic depends on that action. A lifecycle state must not depend on which visual action a rider transition last selected.

**Entry points:** DragonActionComponent::React, Start, TickComponent, Revive, OnRiderMounting, and OnRiderDismounting; RiderAnimationComponent::BeginMount/TickRideTransition; PlayerController::ToggleDragon. The aerial-catch path already contains a downed check; preserve it and close the other entry points. [Recovery condition][dragon-recovery] · [Ride reactions][dragon-ride]

**Required implementation**

- Give health/downed/recovering/alive state one authoritative owner independent of the animation/action enum.
- Prevent mounting a dead, downed, or otherwise non-mountable dragon at both the interaction request and final possession/attachment commit.
- When a mounted dragon is defeated, detach or evacuate Scarlett safely while retaining the dragon's downed state. A rider-presence notification must not overwrite death/recovery.
- Drive the existing recovery interval from lifecycle state and elapsed time. Preserve the current duration unless balance changes are explicitly desired.
- Make death, forced dismount, revival, recall, and load/stream reconciliation idempotent. Clear stale timers and attachments on destruction or transition cancellation.
- Review flight-phase cancellation during downing: yielding animation ownership must not leave a takeoff/breach/trick phase continuing to write movement. Treat this as a lifecycle regression check until reproduced.
- Define how saving/loading a downed dragon is handled. Either persist a validated recovery state or normalize to a documented safe state; do not restore conflicting health/action/possession fields.

**Acceptance**

- Defeat while unmounted and mounted; attempt repeated mount input before, during, and after recovery.
- Forced dismount does not cancel revival. The dragon recovers once at the intended time and becomes mountable only in a valid state.
- Rider input, camera, collision, attachment, and possession return to normal after recovery.
- Missing/interrupted death animation does not stop recovery; lethal damage during mount approach, takeoff, breach, or an airborne trick cancels conflicting motion safely.
- Stream/unstream or save/load during a supported downed state cannot create an immortal, permanently dead, or multiply possessed dragon.

### DRG-02 — Complete water-landing transitions after shore exit

**Problem:** WaterLand completion is conditioned on still swimming. Moving onto shore early can leave the action active, blocking subsequent actions such as takeoff.

**Entry points:** FlightAnimComponent::StartWaterLanding, its WaterLand tick branch, takeoff phase eligibility, and FlightSwimActions shore handling. Reentering water may clear the existing condition; this is a stuck transition on land, not a claim of an unrecoverable whole-game lock. [WaterLand completion][water-land]

**Required implementation**

- Handle completion of the transition in a general state update, not solely inside the swimming branch.
- Define valid exits for still in water, shallow water, grounded on shore, falling off an edge, interrupted, downed, and movement-mode change.
- Clear temporary animation/action locks when the transition ends or is cancelled. Do not force swimming back on merely to satisfy animation logic.
- Reconcile movement mode with actual water/ground state and the water query repaired in WAT-01.

**Acceptance**

- Land in water, move onto shore before the clip ends, then walk, turn, dismount, remount, and take off.
- Repeat without shore exit, with a very shallow landing, while turning, and after a forced interruption.
- No stale WaterLand flag, animation lock, or contradictory flying/swimming/grounded mode remains.

### WAT-01 — Resolve water correctly as the world streams

**Problem:** A once-built list misses later-streamed water volumes. Returning the first volume whose XY footprint matches does not establish correct overlap priority or valid vertical membership.

**Entry points:** FlightAnimComponent::BeginPlay/WaterSurfaceBelow and the separate DragonActionComponent water cache used by WaterAhead. Float, plunge, dive/resurface, breach, and underwater camera consumers must agree. [Initial discovery][water-discovery] · [Surface resolver][water-surface]

**Required implementation**

- Maintain a world-level registry or refreshable spatial query that observes volume addition, removal, streaming visibility, and destruction. Use safe references and remove stale entries.
- Keep the query API shared by the rider, dragon swimming, surface effects, and any consumer that needs the same water surface.
- Distinguish XY surface sampling from actual immersion. Include vertical extent, applicable water type, and the project's intended volume priority.
- Keep a separate query for the appropriate landing surface below an airborne point. Prefer the swimmer's actual active physics volume when immersed; airborne queries must not require the point itself to be underwater.
- Record the visible surface offset per water body instead of assuming every asset shares the current global volume-top subtraction. Check rotated/nonrectangular footprints, not only their world bounding boxes.
- Define deterministic tie-breaking for overlapping eligible volumes; do not rely on actor enumeration order.
- Cache results only with invalidation rules. Avoid a full actor scan every frame as the permanent fix.
- Retain legitimate submerged ruins and cave water. A generic sea plane must not incorrectly override a higher local water surface or a dry interior.

**Acceptance**

- Start near Pirate Beach, stream another region later, enter its water, then unload/reload it and repeat.
- Test overlapping ocean/local volumes, different elevations, water above/below the query point, shore boundaries, destruction, and empty/no-water results.
- The rider and dragon agree about water height and immersion at the same point; no stale pointer or first-match jitter occurs.

### COM-02 — Make dragon melee respect obstructions and friendly eligibility

**Problem:** The reviewed melee path gathers overlap targets without an obstruction check. Friendly/protected characters can also receive knockback even when their damage path rejects the hit.

**Entry point:** DragonActionComponent::TickHits overlaps Pawn, PhysicsBody, and WorldDynamic candidates, then applies damage and launch independently. Population residents/animals reject damage separately. [Melee resolution][dragon-melee]

**Required implementation**

- Use one explicit combat-policy result containing separate damage, displacement, reaction, and status-effect permissions. Protected residents must not pass a later independent launch branch. A zero-damage armored/invulnerable enemy or movable prop may still have an intentional response; do not equate all eligibility to damage greater than zero.
- Use the relevant attack origin and shape to verify unobstructed contact. Sweep or trace along the attack path toward eligible target hit shapes; account for the dragon's own mesh/owner/rider so self-collision does not reject every hit.
- Start the obstruction check at the mouth/claw/tail or its validated attack path, not solely at the forward-offset overlap sphere centre, which may already be beyond a wall. Include relevant closed dynamic doors as cover.
- Distinguish solid cover from explicitly pass-through scenery. Avoid a global visibility-channel change that alters unrelated aiming or interaction behavior.
- Preserve per-hit-beat actor deduplication so multiple overlapping components cannot multiply one impact; retain intentional later hits in multi-hit moves.
- Apply impulse only to eligible target types and states, using the intended attack direction and magnitude.

**Acceptance**

- An enemy within melee range behind a solid wall receives no melee damage, reaction, or launch; an exposed enemy does.
- A protected villager within the same overlap remains undamaged and undisplaced.
- Multiple components, a nearby rider, corpses, bosses, and physics props do not produce duplicate or invalid effects.
- The bite combo can still land its three authored impacts without component-driven extra hits or a whole-move deduplication rule suppressing later beats.
- Air/ground attack variants preserve their intended reach and hit timing.

## 6. LOC-01 — Preserve and finish locomotion/foot-contact work

This is the earlier user-reported skating concern carried forward for integration. Reproduce it on the current player and dragon before attributing it to one cause. The session did not establish that buying an animation tool would fix the underlying speed, scale, or state mismatch.

### Implementation approach

1. Preserve CMC Plus and the current action/animation routing. Inventory the actual locomotion clips, their source scale, root-motion policy, travel distance/cycle, contact intervals, and transitions.
2. Drive gait selection from actual world movement velocity and movement mode, with appropriate hysteresis. Input intent alone must not keep a run cycle playing against a wall or after velocity stops.
3. Match cycle speed to the clip's authored travel speed. Use bounded playback-rate adjustment and a compatible stride/warping solution only after the base clip and scale are correct. Never apply movement twice through both root motion and code.
4. Use validated contact curves/notifies or derived contact data from the owned clips. Do not introduce a dependency on an unavailable download.
5. Add foot placement and pelvis correction appropriate to the current rig and animation pipeline. Preserve a planted foot only during its real contact interval; release it for swing, turns, transitions, jumps, swimming, and mounted actions.
6. Handle dragon limb contact with its own skeleton, stance, body clearance, and gait timing. Do not copy human foot offsets onto the dragon.
7. Recalibrate contact after WORLD-01 scale changes and ENV-01 ground repairs. Foot IK must not be used to conceal buildings, roads, or collision terrain at the wrong height.

### Acceptance

- Record straight movement, gradual starts/stops, slow turns, strafing/backpedaling where supported, a wall stop, slopes, stairs, and uneven terrain at rider height.
- Test representative unarmed and weapon locomotion, sprinting, crouching, jumping/landing, and transitions into and out of mounted/swimming states.
- Verify at different render frame rates with the same movement settings. Compare world-space planted-foot drift over the actual contact interval, not just an attractive still image.
- Capture rider and dragon results before/after from matched cameras. Feet must not visibly slide during a declared plant, penetrate steps, or remain locked during a swing.
- Preserve intentional sliding on sand/ash/snow. Sliding is a gameplay mechanic and must not be mistaken for a locomotion defect.

## 7. World scale and environment implementation

### WORLD-01 — Establish one meaningful world-scale standard

**Confirmed baseline:** Volcano Land's streamed environment uses 0.30 scale; Dragon Cave uses 0.55; Medieval Kingdom uses 0.62. Newly spawned population actors retain their full declared heights. Camp main structures are normalized to a 635 cm maximum horizontal extent. These are separate scale policies. [Region transforms][region-scale] · [Population placement][population-spawn] · [Camp structure scaling][camp-scale]

| Current environment scale | Region | Unscaled actor relative to original scenery relationship |
| --- | --- | --- |
| 0.30 | Volcano Land | About 3.33 times larger in relative terms |
| 0.55 | Dragon Cave | About 1.82 times larger in relative terms |
| 0.62 | Medieval Kingdom | About 1.61 times larger in relative terms |

These ratios describe the transform mismatch, not a measured defect in every individual building. New settlement meshes and special landmarks can follow additional sizing rules.

**Required implementation**

- Create a measured reference scene containing the current Scarlett, a normal resident, a door, stairs, a cottage, a regular enemy, a giant, and representative bosses. Use UE's normal centimetre convention and record world-space dimensions. [Epic units documentation][epic-units]
- Separate terrain/world-layout compression from human-use architecture. Preserve the approved island arrangement while moving settlement anchors, modifying spacing, and refitting local terrain as needed.
- Replace the universal camp-width rule with per-asset scale metadata. A cottage, tower, fortress, citadel, and mine complex need individual architectural proportions.
- Measure entrance width/height, floor levels, stairs, service counters, and camera clearance. A model's outer bounding box alone is insufficient.
- Normalize imported units exactly once and record the result. Inspect mesh import scale, actor scale, parent scale, level-instance scale, and animation root transforms before changing any multiplier.
- Treat merged decorative dioramas as decorative until their internal doors, floors, and geometry prove suitable for playable use. Use appropriate modular pieces where a monolithic asset cannot satisfy the route.
- Retest attachment offsets, interactions, collision, enemy placement, and camera behavior wherever size changes.

**Required asset metadata**

| Field | Purpose |
| --- | --- |
| Stable asset ID and role | Home, tavern, forge, tower, mine, ruin, landmark, decorative background |
| Region/style palette | Controls architectural identity and permitted material variants |
| Normalized scale and measured dimensions | Prevents repeated unit conversion and convenience resizing |
| Footprint/support probes | Fits the actual rotated structure to terrain |
| Entrance transform and clearance | Connects a usable threshold to a route |
| Floor/roof/attachment anchors | Supports coherent modular construction |
| Foundation type and grade limits | Chooses appropriate terraces, piles, or retaining structures |
| Material family and detail scale | Keeps stone/wood/ground relationships consistent |
| Placement/assembly ID | Preserves identity through relocation, streaming, and saves |

**Acceptance:** human-use architecture passes measured doorway/stair/service checks, camps retain appropriate size hierarchy, and adjacent actors do not acquire unintended level/parent scale. Capture the same reference lineup after the changes.

### ENV-01 — Refit existing structures to the final terrain

**Evidence:** PrepareLevel samples the replacement terrain height but skips ordinary static assets already over dry land, retaining their old elevation. Terrain smoothing, coast shaping, and regional stretching can invalidate that old relationship. Northeast terrain is expanded 2.8 times in the source sampling while the authored actor level uses its own placement transform. [Terrain preparation][terrain-prepare] · [Coast generation][coast-build]

**Required implementation**

- Treat the finished collision terrain as the placement authority. Avoid switching back to the old analytical ground formula for selected structures.
- Measure the base/footprint and entrance route of each complete assembly. Distinguish intentional elevation, submerged ruins, bridges, and over-water structures from accidental floating.
- Move a coherent assembly once, or modify its local support terrain/foundation. Avoid accumulating incremental offsets on every streaming cycle.
- Preserve fixed design anchors and choose explicit alternates when a site is invalid. Record relocation distance and reason for review.
- After terrain geometry changes, rebuild or regenerate dependent routes and supports against the resulting surface.

**Acceptance**

- At each repaired site, no unintended gap or burial remains at visible support/entrance edges; artistic overhangs and piers are explicitly classified.
- After repeated unload/reload, the assembly has the same transform and support relationship.
- A change to a terrain patch invalidates and refits dependent placements predictably.
- Northeast/Southeast approach routes are walked continuously rather than verified only by teleporting to endpoints.

### ENV-02 — Keep buildings, roads, bridges, and piers coherent

**Evidence:** The generic coast preparation loop works on unattached actors and classifies them partly by asset-name fragments. The Southeast house and pier builders create independent pieces; pier decking can match Floor while its piles do not match a building keyword. [Terrain classification][terrain-prepare] · [Southeast assemblies][southeast-assembly]

**Required implementation**

- Give each building, bridge, and pier a shared assembly root or equivalent placement record. Store meaningful semantic roles instead of depending on names containing House, Floor, or Bridge.
- Ground or reject the whole assembly. Keep mesh pieces, collision supports, service actors, signs, lights, and interaction volumes attached to the same placement contract.
- Give waterfront structures a separate rule: landward endpoint, shoreline alignment, deck continuity, water clearance, seabed support, and a walkable ramp or stair connection.
- Preserve underwater ruins using explicit role/ownership data rather than a universal root-Z cutoff.
- Rebuild road connections from destination entrances and junctions against final terrain. Keep paving height, physical walking surface, grade, bridges, and thresholds consistent.
- Keep intentionally noncolliding visual paving nonblocking only when the underlying terrain/support actually supplies the required route.

**Acceptance:** no separated wall/roof modules, missing pier piles, deck gaps, floating paving, blocked bridge entrances, or disconnected door paths after both initial load and region reload. Walk from shore to pier end and from settlement arrival to each tested entrance without teleportation.

### ENV-03 — Respect placement rejection and validate actual entrances

**Evidence:** Special settlement landmarks call GroundMesh even when FindLot fails. Selected camps ignore FindLot's returned boolean. Ordinary homes use a generic 300 cm ground search before choosing the actual house. Richer lot and scenery checks already exist elsewhere and should be reused. [Settlement placement][settlement-placement] · [Camp placement][camp-scale] · [Lot survey][lot-survey]

**Required implementation**

- Return an explicit placement result: accepted, needs authored alternative, deferred for streaming, or rejected. Never silently spawn at the original point after an invalid lot result.
- Retry bounded, curated alternatives with clear diagnostics. Omit nonessential scenery when no valid lot exists; keep required gameplay sites discoverable through a documented alternate placement or a clear development blocker.
- Apply actual rotated mesh/support bounds to ordinary homes, service buildings, camps, and landmarks.
- Include entrance location, approach corridor, adjacent-building spacing, existing roads, slope, and the player's collision/camera envelope in candidate evaluation.
- Preserve the existing nine-point terrain survey, scenery-crossing traces, and meaningful approach checks. Extend their coverage rather than replacing them with one centre trace.
- Relocate linked NPC/service points, lights, cache markers, and map anchors coherently. Preserve stable persistent IDs when scenery moves.

**Acceptance**

- Deliberately invalid sites return a failure/deferred result and do not silently place a building in rock, a road, water, or another building.
- A rotated or resized house uses its actual footprint and door, not a fixed generic radius.
- Every pilot service remains interactable from an accessible route; camp caches retain their saved state and map identity.
- Placement diagnostics identify the rejected constraint and the selected alternative without spamming every frame.

### ENV-04 — Curate regional buildings and fit modular roofs

**Evidence:** VillageHouse selects tipi assets only for Plains; all other kits receive one of three Viking houses. Demonic sites add a roof at a fixed 280 cm offset and 0.60 scale. A few special first-plot landmarks do not fix the ordinary-house selection. [Settlement selection and assembly][settlement-placement]

**Required implementation**

- Implement real palettes for coastal/Viking, Kingdom, volcanic, Plains, snow/mining, and desert settlements. Define primary building families, compatible secondary structures, roof/material variants, and restricted hero landmarks.
- Use building function to choose lots: forge beside a work yard, inn on the arrival route, well in a usable shared space, barn near the settlement edge, mine entrance embedded into a plausible rock face, lighthouse visible from the sea and reachable from land.
- Draw from the existing catalog selectively. It contains 83 models; the saved survey documents only a subset. Selection and fit matter more than distributing every model.
- Replace the fixed Demonic roof offset with measured anchors or a compatible authored assembly. If a roof does not belong to that house, select a coherent complete building instead.
- Use controlled variation in complete structures, material variants, condition, and orientation. Avoid arbitrary scaling that alters door sizes or arbitrary rotation that turns doors into walls or slopes.
- Keep a consistent local roofline and street logic while allowing landmark silhouettes to stand out.

**Proposed regional direction — using existing candidates**

| Region/location | Candidate structures | Placement and material treatment |
| --- | --- | --- |
| Pirate Beach / Tidemark / coastal settlements | Rustic Timber Cottage, selected Stone Cottage variants, coastal lighthouse assets | Working waterfront clusters, weathered wood, salt-stained stone, worn paths, controlled shore vegetation |
| Medieval Kingdom / Keep Market | Medieval Tavern Red/Blue, Red Roof Brick House, Stone Cottage variants, Medieval Church, Wooden Barn | Street-facing entrances, a coherent market/service yard, appropriate masonry and timber proportions |
| Volcano / Basalt Watch / Emberforge / Last Ash | Infernal Gothic Ruins, Ancient Lava Gateway Ruins, Emberglyph Pillar Shrine, compatible workshop structures | Dark regional masonry, sheltered compounds, ash and rubble transitions, clear work and evacuation routes |
| Southwest / Whitevein / Rimeharbor | Stone Longhouse, Mine Construction Site, Lanternrock Mine Entrance, compatible sheds, stone stair sets | Terraced lots, rock-supported mine portals, useful yards, snow accumulation with cleared entries |
| Desert / Three Wells / Copper Wall | Sandstone Fortress Ruins, Desert Arch variants, courtyard and well elements | Water-centred layout, compact sheltered groups, sand buildup and salvage details suited to the existing world |
| Northeast Reach / Fjordstead | Existing Viking family, Stone Longhouse, selected temple/ruin landmarks | Harbor-to-settlement route, visible street hierarchy, fitted pier approaches, weathered regional stone |

The catalog establishes availability, not final game-readiness. Measure, inspect, and validate each candidate before replacing a working structure. [Catalog][catalog]

**Acceptance:** Kingdom and volcanic ordinary housing no longer collapse to the same three-house selector; roofs meet their actual supporting geometry; each pilot settlement has a readable regional identity and building function; new variety does not break entrances, performance, interactions, or navigation.

### ENV-05 — Finish foundations, approaches, and scenery transitions

**Evidence:** SeatOnGrade creates one footprint-sized engine cube with Castle Town brick material. FindLot can accept relief up to 245 cm normally and 365 cm on the Southwest mine slope. The helper provides support but no stairs, ramp, or entrance connection. Saved Final views still expose rectangular foundation edges at Whitevein and Stormglass. [Foundation helper][foundation] · [Survey][survey]

**Required implementation**

- Retain support correction, then choose a regional foundation solution: stepped masonry, timber piles, retaining wall and graded yard, rock-cut footing, rubble bank, or another appropriate authored structure.
- Solve the entrance from its actual side. Add stairs/ramps or grade the ground where the threshold requires it. Confirm collision and headroom.
- Break up visible rectangular support boundaries where the structure is supposed to merge into natural terrain. Keep structural retaining walls readable where a built terrace is intentional.
- Match material scale, color, roughness, wear, snow/sand/ash accumulation, and contact transitions between the building, foundation, and ground.
- Dress with a limited set of purposeful rocks, vegetation, debris, work props, and paths. Keep combat sightlines, entrances, camera movement, and service areas clear.
- Avoid hiding geometry errors under dense foliage or building a large generic pedestal simply because it passes support tests.

**Named pilot corrections**

| Site | Remaining issue to verify in current build | Required result |
| --- | --- | --- |
| Whitevein mine yard | Exposed retaining block and abrupt edge transition | A convincing supported yard with a usable entrance, fitted retaining treatment, and snow/rock integration |
| Lanternrock mine entrance | Small freestanding entrance/platform relationship to the surrounding slope | A portal that belongs to the rock face and a continuous route into its intended interaction area |
| Stormglass citadel ruin | Isolated structure on a sharply bounded platform | Correct architectural scale, coherent approach, and natural/ruined edges appropriate to the site |
| Stormwatch Lighthouse | Separation from old rocks improved, but saved view looks isolated on bare ground | A readable coastal landmark with a connected access route and restrained supporting scenery |
| Keelwick and Whitevein forges | Footing transitions and service alignment | Supported work areas with accessible prompts, matching material treatment, and room to move |
| Keep Market tavern/forge | Fitted lots but weak street/yard integration | Entrances and service fronts connect to a coherent market approach |

The survey already corrected particular floating/buried bases and removed the roof above Last Ash's open courtyard. Do not reopen those as if the earlier correction never happened; verify the current result and finish the remaining integration.

### ENV-06 — Add ground-level terrain detail while preserving existing systems

**Confirmed authoring baseline:** the coast generator uses a 3072-pixel image across 1,271,896.82 cm, about 4.14 m per image pixel. Its regular mesh sampling step is three pixels, about 12.42 m. The initial material graph connects the world-map image to base color with roughness 0.92. That supports broad shape and color, not fine walking-surface detail. [Coast generation][coast-build] · [Material generation][coast-material]

**Important qualification:** build_material preserves an already existing material graph, so inspect the real M_ReferenceCoast asset before replacing it. Runtime snow adds a duplicate-mesh ground layer to selected reference terrain, including Medieval Kingdom and Southwest Island, and changes its physical material. The live surface is not necessarily just the generated base graph. [Existing snow integration][snow]

**Required implementation**

- Retain the atlas as macro color or regional/biome control. Add correctly scaled tiled sand, soil, gravel, grass/vegetation floor, rock, ash, and snow detail as appropriate.
- Add suitable normals and roughness variation, then blend local paths, foundations, rock bases, shore wetness, and accumulated material. Match detail scale across adjacent assets.
- Use masks, vertex data, decals, world-aligned material techniques, or RVT where compatible with the actual mesh/material pipeline. Prototype on one pilot area and verify performance before broad rollout. RVT supports static-mesh and terrain shading workflows when configured; it is an implementation option, not a substitute for fitting geometry. [Epic RVT documentation][epic-rvt]
- Add terrain geometry only where it supports visible/local shape: route grades, narrow terraces, steps, foundations, and shoreline contacts. Avoid uniformly multiplying the entire world's mesh density.
- Preserve snow accumulation, footprints, slide surfaces, water collision, material classification, and region streaming. Avoid duplicate collision on decorative surface layers.
- Review from the ground, a normal mounted camera, and flight height. Close detail must not create obvious tiling or shimmer from above.

**Acceptance:** ground detail remains believable beside detailed architecture; foundation/path boundaries blend; intended snow and sliding still work; no material holes, z-fighting, duplicate collision, or unacceptable frame-time/streaming regression appears on the pilot route.

## 8. Enemy scale, hitboxes, and encounter placement

### ENEMY-01 — Measure and normalize enemies under a shared policy

**Confirmed authored targets**

| Enemy | Region | Category | Declared target |
| --- | --- | --- | --- |
| Infernal Dragon Demon | Volcano Land | Main boss | 5.85 m idle silhouette |
| Bloodfrost Revenant | Medieval Kingdom | Main boss | 4.15 m idle silhouette |
| Abyssal Reaper | Pirate Beach wreck | Main boss | 4.10 m idle silhouette |
| Ammit's Bloodline | Desert / Ashen Wastes | Main boss | 3.70 m idle silhouette |
| Demonic Spider | Dragon Cave | Main boss | 3.45 m idle silhouette |
| Abyssal Empress | Pirate Beach | Main boss | 2.95 m idle silhouette |
| Vaelith | Plains Village | Main boss | 2.90 m idle silhouette |
| Frost Giant | Medieval Kingdom | Population enemy | 3.42 m imported-bounds target |
| Desert Titan | Desert / Ashen Wastes | Population enemy | 3.35 m imported-bounds target |
| Two-Headed Giant | Desert / Ashen Wastes | Population enemy | 3.21 m imported-bounds target |
| Troll Giant | Plains Village | Population enemy | 3.20 m imported-bounds target |
| Cyclops Giant | Desert / Ashen Wastes | Population enemy | 3.12 m imported-bounds target |
| Bearded / Leather / Axe / Ogre Giants | Plains Village | Population enemies | 3.06 / 3.02 / 2.98 / 2.81 m bounds targets |

Boss silhouette includes whatever extends the evaluated idle mesh: wings, horns, weapons, or raised appendages. It is not necessarily anatomical feet-to-head height. Population scales against imported reference bounds, which is another measurement. These values are source targets, not fresh live measurements. [Boss preparation][boss-targets] · [Population definitions][population-targets] · [Population fitting][population-fit]

**Three existing scale authorities**

1. Main bosses are normalized in Blender using evaluated idle mesh height.
2. Population/archive enemies are normalized at runtime using imported mesh bounds.
3. Paragon bosses are copied at vendor mesh size without equivalent target-height normalization in the importer. This includes Briarbreaker, Hollow Tollkeeper, Ashbound Marksman, Ironhide, and Tideback. Measure them; their capsule size does not establish their visual height. [Paragon import][paragon-import]

The review did not establish a universal 100-times import error or blanket double scale. Investigate the exact live outlier through its complete import/actor/parent/level/animation transform chain before assigning a cause.

**Required implementation**

- Measure body height, full idle bounds, dynamic action envelope, feet origin, wingspan/weapon extent, and world scale for every population archetype and boss.
- Store an explicit authored profile. Keep body dimensions separate from horns/wings/weapons so an idle pose does not determine anatomical scale accidentally.
- Normalize units once. Reconcile the three existing pipelines rather than adding an extra runtime multiplier on top of unknown import normalization.
- Correct architecture under WORLD-01 before judging creature size solely against a reduced building.
- Review giant frequency and placement. The Plains population currently includes five giant variants; make their presence deliberate rather than using large bodies as a default threat indicator.
- Place giants in clearings, broad approaches, ruins, or arenas with useful attack and camera room. Preserve intentional fantasy scale when it supports the encounter.

**Proposed art targets for review, not existing project requirements**

| Class | Suggested starting range | Placement policy |
| --- | --- | --- |
| Ordinary humanoids | Roughly 1.6–2.1 m body height | Human-use routes and settlements |
| Heavy humanoids | Roughly 2.2–2.7 m body height | Wider paths and visibly stronger silhouettes |
| Giants | Roughly 2.8–3.4 m body height | Sparse, deliberately framed encounters |
| Large bosses | Individually authored; 5 m-plus silhouettes only with suitable staging | Arena, camera, collision, telegraph, and traversal reviewed together |

These ranges do not apply blindly to spiders, quadrupeds, winged creatures, or the rideable dragon. Those require species-appropriate body and clearance measures.

**Acceptance:** a scale report lists measured live dimensions and the intended profile for every outlier; pilots read correctly beside Scarlett and measured architecture; no unexplained parent/import multiplier remains; a giant retains a deliberate encounter role rather than being shrunk indiscriminately.

### ENEMY-02 — Separate movement collision, damage hit targets, and visual clearance

**Evidence:** main-boss mesh collision is disabled and independently authored capsules provide collision/visibility targeting. Infernal's capsule is about 2.94 m tall against a 5.85 m target silhouette; Revenant is 3.36 m against 4.15 m; Reaper is 3.24 m against 4.10 m. A smaller capsule may be appropriate for movement, especially around wings, but it does not describe the entire visible target or animation envelope. [Boss profiles and collision][boss-collision]

Population Heavy role values also share attack reach/radius and health across differently sized bodies. Size, attack contact, and difficulty are not derived from one coherent profile. [Population combat configuration][population-fit]

**Required implementation**

- Keep a locomotion capsule appropriate to stable movement. Do not enlarge it to contain a full wingspan merely to make wing hits register.
- Define intentional damageable body/limb regions and attach valid hit shapes or physics-asset bodies to the actual skeleton. Decide explicitly whether wings, weapons, decorative horns, or armor are damageable.
- Validate ranged traces, melee sweeps, overlap attacks, lock-on aim points, and camera targeting against those hit targets.
- Use a separate visual/action envelope for spawn and arena clearance, including turns, attacks, leaps, and wing extensions. A spawn that fits only the walking capsule is insufficient.
- Give attack reach, sweep shape, impact timing, and movement distances a per-archetype profile aligned with the animation. Do not multiply every combat parameter indiscriminately when resizing a mesh.
- Validate camera framing and obstacle avoidance with the final size. Retain readable attack tells at the player's actual combat distance.

**Acceptance**

- Hits on intended visible body regions register; attacks through solid cover do not. Decorative/non-damageable regions behave consistently with feedback.
- Each attack connects where its animation and telegraph indicate; large enemies do not use implausibly short or long invisible reach.
- Bosses fit their arena during idle, turn, attack, phase change, leap, and defeat, including streaming/spawn placement.
- Collision changes do not destabilize movement, produce duplicate hits, or block Scarlett in invisible wide capsules.

## 9. UX-01 — Finish controls presentation and essential settings

**Evidence:** BeginPlay prints a large multi-line controls message for nine seconds. Some bindings in it conflict. Native controller settings exist; the identified gaps are keyboard/mouse remapping and native audio/video settings, not an absence of all control settings. [Startup help][startup-help] · [Pause menu][pause-menu]

**Required implementation**

- Replace the player-facing debug dump with short contextual prompts and an accessible controls page. Keep detailed debug help behind an explicit developer option.
- Generate action labels from the actual mapping so keyboard and gamepad prompts follow remaps and context.
- Add keyboard/mouse rebinding with conflict reporting, cancel/restore-default behavior, and persistence. Build on INP-01 rather than keeping another independent mapping table.
- Add essential audio settings for the actual mix and essential video/display settings supported by the project. Persist through user settings and include a safe confirmation/revert flow for display-mode changes.
- Preserve existing controller configuration, accessibility-related toggles, kill-cam preference, weapon wheel, and contextual interaction UI.
- Keep the HUD restrained and readable in the established style. Prioritize information needed for the current action; detailed instructions belong in the menu.

**Acceptance:** the first playable view is unobstructed; controls and prompts are accurate after remapping; all settings operate with mouse/keyboard and controller; settings persist across restart; leaving a menu restores gameplay focus and does not fire a buffered action unintentionally.

### PERF-01 — Profile the specific loading and effect-update candidates

This is an optional profiling checkpoint from the audit, not a confirmed performance defect or a mandate to rewrite effects.

- First dragon possession creates components that synchronously load animation clips. Record a cold first approach/mount and first takeoff, then compare a warm repeat. If a material hitch is measured, move required preparation to a suitable earlier or asynchronous phase while preserving readiness and cancellation behavior. [Flight animation initialization][flight-loads]
- Flame/spray/puff effects rebuild instanced-mesh data during active updates. Profile the actual breach, dive, and fire scenarios; only change the update strategy if it contributes meaningfully to frame time. Consider batched instance updates or the existing effects pipeline before introducing another system. [Puff updates][effect-updates]
- Record CPU/GPU frame time, asset-loading events, and the exact capture conditions. Do not invent a hitch duration or FPS improvement from code inspection alone.

**Acceptance if optimized:** the measured cost improves on the same route/settings without missing effects, transform errors, memory growth, broken first use, or streaming regressions. Otherwise record that the candidate did not warrant a change, or explicitly defer profiling.

## 10. Implementation order and review batches

| Batch | Work | Exit condition |
| --- | --- | --- |
| A — Baseline and state integrity | Baseline capture, SAVE-01, SAVE-02, SAVE-03, DRG-01 | No consumable duplication/mixed load state; progression/encounter round trip and dragon recovery pass |
| B — Combat and controls | COM-01, INP-01, PROG-01, COM-02 | Guard/hit/input behavior agrees with feedback; meaningful stat effects |
| C — Water transitions | WAT-01, DRG-02, mounted lifecycle regressions | Late-streamed water and water-to-shore routes work reliably |
| D — Scale and placement foundations | WORLD-01, ENV-01, ENV-02, ENV-03, ENEMY-01 measurement | Stable units, assemblies, terrain support, and valid entrances |
| E — Three complete pilot locations | Keep Market, Whitevein, Infernal arena; ENV-04/05/06 and ENEMY-02 as needed | Continuous playable routes and convincing matched visual captures |
| F — Locomotion and wider rollout | LOC-01, remaining regions/camps, remaining enemy profiles | Foot-contact review and consistent regional placement pass |
| G — Presentation and integrated release check | UX-01, documentation, targeted combined regression | Accurate controls/settings and a current evidence-backed completion report |

Run PERF-01 only as measured follow-up to the baseline/pilot captures; it does not displace the required defect repairs.

The batches express dependencies, not a reason to postpone an isolated critical fix. Parallel work should use separate files/ownership where possible. Reconcile shared save, scale, and placement data before merging.

### Pilot 1 — Keep Market

- Establish human-scale houses, tavern, doors, stairs, forge, and service counter.
- Replace the ordinary-house fallback with a Kingdom palette.
- Fit foundations to final terrain and connect arrivals, street, tavern, forge, and the intended onward route.
- Compare nearby residents, Frost Giant, and Revenant against measured architecture.
- Capture rider-height walking, market approach, overhead arrangement, and service interaction.

### Pilot 2 — Whitevein and Lanternrock

- Fit mine-yard and forge retaining structures to the actual slope.
- Embed the mine entrance plausibly into its rock/terrain setting and connect its approach.
- Preserve snow coverage, physical material, footprints, and sliding where intended.
- Verify that replacement stairs/ramps have working collision and maintain access to services and camp objects.
- Capture the same ground/overhead/approach viewpoints as the saved survey, plus continuous walking footage.

### Pilot 3 — Infernal arena

- Measure the live boss, movement capsule, damage targets, attack envelope, camera, and surrounding architecture.
- Resolve the relationship between the 0.30-scale source environment and the boss's 5.85 m authored silhouette.
- Fit the arena surface and approach, then validate every major attack, phase, aerial move, and defeat.
- Check that a deliberate large silhouette feels formidable without clipping scenery or making combat unreadable.

### Rollout after pilots

Apply the proven contracts to Pirate Beach/Stormwatch, Stormglass/Keelwick, Plains camps, Desert settlements, Volcano settlements, Dragon Cave, Northeast Reach, and Southeast Coast. Include shoreline and cave entrance routes, not just landmark centres. Update the survey only after current captures support the result.

## 11. QA-01 — Verification and evidence requirements

### Existing scripts to reuse and extend selectively

| Area | Existing files | Required additional coverage |
| --- | --- | --- |
| Persistence | Scripts/test_inventory_persistence.py | Consumable/load timing, stat/health/ammo round trip, old-save migration, stale save callbacks, live encounter reconciliation |
| Rider combat | Scripts/test_fab_gameplay.py; test_dual_wield.py; test_thrown_weapons.py | Guard loadout matrix, actual input dispatch conflicts, progression modifiers, obstruction/eligibility |
| Dragon | Scripts/test_dragon_actions.py; test_gamepad_dragon.py; record_dragon_swim_v6.py | Downed mount/dismount recovery, early shore exit, full resurfacing, water takeoff, streamed volumes |
| World terrain | Scripts/test_reference_coast.py | Base elevation, complete assemblies, door routes, final collision grades, repeated streaming |
| Camps/population | Scripts/test_war_camps.py; test_world_population.py | Continuous approach routes, actual structure scale, inaccessible/rejected lots, persistent IDs after relocation |
| Bosses | Scripts/test_world_bosses.py; test_paragon_expansion.py | Measured live scales, hit targets, full action clearance, camera framing |
| Regions/dungeons | Scripts/test_northeast_reach.py; test_southeast_coast.py; test_southeast_flight.py; test_fab_locations.py; test_fab_outposts.py | Final-terrain route continuity, pier supports, entrance transitions, cold stream/unload/reload |
| Story progress | Scripts/test_siege_and_oath.py | No regression to shards, restored sword, boss defeats, cave gates, or save migrations |

These are existing script filenames, not claims that they currently test every case in the right column. Read each harness's setup and execution instructions before running it. Ordinary system Python is not a substitute for Unreal's Python context where a script imports unreal.

### Required evidence by work type

| Work type | Minimum useful evidence |
| --- | --- |
| Native behavior defect | Reproduction before, targeted result after, relevant build/runtime check |
| Persistence | Fixture state before/after, saved version, cold restart result, migration result |
| Input conflict | Real key/button dispatch test and resulting action state, not only direct method calls |
| Scale | World-space measurements, full transform chain, reference lineup, normal gameplay view |
| Placement | Ground, overhead, and approach captures plus a continuous traversal route |
| Materials | Matched lighting/camera before/after, near/far view, snow/physical-material regression |
| Boss/hitboxes | Visible debugging capture plus ordinary gameplay capture, representative attack and hit tests |
| Performance | Repeatable pilot route and settings, comparable frame-time/streaming data on the same machine |

### Suggested review tolerances

These are proposed acceptance targets for the repair work, not measurements of the existing game or universal engine limits. Record any justified per-asset exception.

- **Building contact:** no visible unintended gap at an accessible foundation/threshold; use approximately 3 cm as a close-inspection target where surfaces are intended to meet. Intentional piers, cantilevers, and overhangs need explicit support treatment.
- **Entrance clearance:** test with the actual capsule, equipment, and gameplay camera. A geometric margin must remain; avoid relying on the maximum step height or barely fitting through a bounding box.
- **Routes:** no unplanned jump, crouch, teleport, or collision exploit is required to reach an ordinary door, service, camp cache, or pier.
- **Streaming:** placement transforms and persistent IDs remain stable across repeated region load/unload cycles.
- **Foot contact:** quantify planted-foot drift on selected clips and eliminate visible sliding during a true plant; do not lock feet during intentional slides or non-contact phases.
- **Performance:** compare the same route, camera, settings, and warmed/cold states. Any material or density change with a material regression needs an explicit optimization or documented tradeoff before rollout.

### Completion rules

- A compile does not prove a save exploit is fixed.
- An actor-existence check does not prove a building fits the terrain.
- A teleport-to-cache test does not prove the route is walkable.
- A static screenshot does not prove foot contact, camera behavior, or attack clearance.
- A historical Saved report does not prove the current commit passed.
- A prettier material does not correct an invalid scale or broken doorway.

Stop expanding tests when the concrete risk is resolved and required gates pass. Use the remaining time to complete the planned fixes and evidence.

## 12. Deliverables expected from implementation

1. Focused code/content changes grouped by the batches above, with old behavior and resulting behavior explained.
2. An updated issue register showing implemented, verified, already resolved, blocked, or deliberately deferred status for each ID.
3. A save-schema and migration note listing authoritative owners, field defaults, and compatibility results.
4. A scale inventory for architecture, population, main bosses, and Paragon encounters, including measured live dimensions and normalization ownership.
5. Curated regional asset/assembly data with actual entrance, footing, roof, material, and clearance metadata.
6. Updated architecture survey captures and continuous route footage for the pilots and corrected named sites.
7. Targeted regression results with commit, map, engine/content identity, and exact reproduction conditions.
8. Updated player controls/settings documentation and development status. Remove obsolete claims or label historical results accurately.

Do not mark the plan complete while essential runtime or visual acceptance remains blocked. State the specific missing content or failed case and preserve all completed work.

## 13. Final acceptance checklist

- [ ] Ration use and load cannot combine restored items with retained healing.
- [ ] Stats, upgrade currency, health policy, ammunition, equipment, and world progress survive a consistent save/load cycle.
- [ ] Older saves migrate without losing established progress.
- [ ] Loading reconciles outdoor bosses and shard gates without duplicate actors or rewards.
- [ ] Every advertised guard-capable loadout receives its intended protection.
- [ ] X, M, and right bracket have exclusive, predictable dispatch.
- [ ] Every purchasable stat has a documented active consumer and measurable effect.
- [ ] Downed dragon state survives forced dismount and cannot be overwritten by mounting.
- [ ] Water landing completes after an early shore exit.
- [ ] Water lookup handles streaming, overlap priority, and vertical membership.
- [ ] Dragon melee respects solid obstructions and protected friendly actors.
- [ ] Rider/dragon locomotion matches movement and contact, while intentional surface sliding remains intact.
- [ ] Architecture is measured against Scarlett and functional entrances, not one universal camp width.
- [ ] Structures remain seated on final terrain and reload without accumulating offsets.
- [ ] Modular buildings, piers, bridges, roads, service points, and supports remain coherent.
- [ ] Invalid lots do not silently spawn rejected structures.
- [ ] Regional ordinary-house palettes and fitted roofs match their intended identities.
- [ ] Foundations have believable regional transitions and usable entrances.
- [ ] Terrain has suitable close detail without breaking snow, slide surfaces, water, or performance.
- [ ] Large enemies have measured intentional scale and suitable encounter placement.
- [ ] Movement capsules, damage hit targets, attack reach, and visual clearance agree with each enemy's role.
- [ ] The startup HUD is readable; controls and essential settings work and persist.
- [ ] Pirate Beach respawn remains intentional and safe, or an explicitly adopted checkpoint feature is separately complete.
- [ ] Pilot locations pass current continuous-route and visual review.
- [ ] Completion claims refer to current evidence, with remaining limits stated accurately.
- [ ] Optional performance candidates have measured results or an explicit deferral; no unmeasured improvement is claimed.

## 14. Implementation entry points

Paths below are relative to the repository root. They identify existing implementation owners; they are not a requirement to add every fix to an already large file. Extract focused helpers where appropriate.

| Work | Main files and functions |
| --- | --- |
| Save transactions | Source/Scaleborn/ScalebornProgress.cpp: ApplyProgress, QueueProgressSave, WriteProgress, ScalebornLoad; ScalebornHomestead.cpp: ConsumeHomeSupply; ScalebornPauseMenu.cpp: UseProvision |
| Save schema and resource capture | Source/Scaleborn/ScalebornOathShard.h: UScalebornOathProgress; ScalebornInventory.h/.cpp; ScalebornRiderWeapons.cpp: CaptureEquipment; ScalebornRiderActionComponent.h: ammunition fields |
| Outdoor encounter reconciliation | Source/Scaleborn/ScalebornSiegeSites.cpp: PlaceBoss; ScalebornWorldBoss.cpp: FinishDefeat; ScalebornProgress.cpp: ApplyProgress; ScalebornFabRegions.cpp: region-visible placement |
| Guard policy | Source/Scaleborn/ScalebornRiderGameplayRoutes.cpp: HasGameplayGuard, ModifyIncomingDamage; ScalebornRiderActionComponent.cpp: SetGuarding, TryParry; ScalebornFabGameplay.cpp: OnRiderDamage |
| Input and prompts | Source/Scaleborn/ScalebornPlayerController.cpp: SetupInputComponent, BeginPlay; ScalebornFabGameplay.cpp: BindInput; ScalebornGamepad.cpp; ScalebornPauseMenu.cpp |
| Stats | Source/Scaleborn/ScalebornFabGameplay.cpp: EnsurePackComponents, InitializeBaseAttributes, RefreshStats, UpgradeAttribute; ScalebornRiderActionComponent.cpp; ScalebornRiderFirearms.cpp; vendor BPC_Leveling/BPC_stats assets |
| Dragon lifecycle | Source/Scaleborn/ScalebornDragonActionComponent.cpp/.h; ScalebornRiderAnimationComponent.cpp: BeginMount, TickRideTransition; ScalebornPlayerController.cpp: ToggleDragon |
| Water and flight | Source/Scaleborn/ScalebornFlightAnimComponent.cpp/.h; ScalebornFlightSwimActions.cpp; ScalebornFlightManeuvers.cpp; ScalebornFlightCamera.cpp; ScalebornDragonActionComponent.cpp: WaterAhead |
| Dragon melee | Source/Scaleborn/ScalebornDragonActionComponent.cpp: TickHits; ScalebornPopulationCharacter.cpp: IsFriendly, TakeDamage |
| Locomotion integration | Source/Scaleborn/ScalebornRiderAnimationComponent.cpp; ScalebornRiderAnimationPlayback.cpp; ScalebornRiderGameplayRoutes.cpp; ScalebornDragonAnimInstance.cpp; actual rider/dragon animation graphs and CMC Plus configuration |
| Environment scaling | Source/Scaleborn/ScalebornFabRegions.cpp; ScalebornWorldLayout.h; ScalebornWarCamp.cpp; ScalebornArchiveArchitecture.cpp; ScalebornExpedition.cpp |
| Terrain and assemblies | Source/Scaleborn/ScalebornReferenceCoast.cpp; Scripts/build_reference_coast.py; setup_northeast_reach.py; setup_southeast_coast.py |
| Lots, foundations, palettes | Source/Scaleborn/ScalebornArchiveArchitecture.cpp: FindLot, SeatOnGrade; ScalebornExpedition.cpp: GroundLandmark, VillageHouse, CreateVillage; ScalebornExpeditionSites.inl; ScalebornWarCamp.cpp: BuildCamp |
| Terrain materials/snow | Scripts/import_reference_coast.py; build_snow_materials.py; Source/Scaleborn/ScalebornSnow.cpp; actual M_ReferenceCoast and regional surface assets |
| Enemy measurement and profiles | Scripts/prepare_boss_animations.py; import_paragon_encounters.py; Source/Scaleborn/ScalebornPopulation.cpp; ScalebornPopulationCharacter.cpp; ScalebornWorldBoss.cpp; ScalebornSiegeSites.cpp |
| Respawn policy | Source/Scaleborn/ScalebornPlayerController.cpp: RespawnScarlett; ScalebornGameMode.cpp; ScalebornRiderDefeat.cpp; ScalebornFabGameplay.cpp: RestoreAtCamp |
| Optional performance profiling | Source/Scaleborn/ScalebornFlightAnimComponent.cpp: BeginPlay and active effect updates; ScalebornFlightEffects.cpp; ScalebornDragonActionComponent.cpp: animation initialization |

## 15. Source references and review images

All GitHub references below point to the audited commit. Follow-up implementation must compare against the current checkout. External Epic documentation supports engine concepts; it does not establish that a feature has already been implemented in Scaleborn.

### Primary source files

- [Project setup and asset requirements][setup]
- [Provision consumption][consumption]
- [Progress schema][save-schema]
- [Progress load/save behavior][progress]
- [Boss placement and saved defeat filtering][boss-placement]
- [Dragon recovery condition][dragon-recovery]
- [Dragon rider-transition reactions][dragon-ride]
- [Water-landing completion][water-land]
- [Water discovery and selection][water-discovery]
- [Water surface resolver][water-surface]
- [Dragon melee candidate and hit resolution][dragon-melee]
- [Current respawn destination][respawn]
- [Synchronous flight animation loading][flight-loads]
- [Active puff instance updates][effect-updates]
- [Guard capability, animation routing, and damage modification][guard]
- [Native rider damage handling][rider-damage]
- [Controller setup and bindings][controller-input]
- [Additional gameplay input bindings][gameplay-input]
- [Native derived-stat integration][stats]
- [Startup controls text][startup-help]
- [Pause menu][pause-menu]
- [Region placement scales][region-scale]
- [Population spawning and scale-independent offsets][population-spawn]
- [Camp structure sizing and lot application][camp-scale]
- [Reference terrain preparation][terrain-prepare]
- [Reference coastline generation][coast-build]
- [Reference coastline material generation][coast-material]
- [Southeast modular assemblies and waterfront construction][southeast-assembly]
- [Settlement palette and placement][settlement-placement]
- [Detailed architecture lot survey][lot-survey]
- [Generic foundation implementation][foundation]
- [Runtime snow layers and physical materials][snow]
- [Boss authoring height targets][boss-targets]
- [Population authored heights][population-targets]
- [Population combat and mesh fitting][population-fit]
- [Paragon encounter import][paragon-import]
- [Boss capsules and mesh collision][boss-collision]
- [Architecture survey findings][survey]
- [Verified source model catalog][catalog]

### Saved visual evidence

- [Whitevein mine yard — final ground view][image-whitevein]
- [Lanternrock mine entrance — final approach][image-lanternrock]
- [Stormglass citadel — final approach][image-stormglass]
- [Stormwatch Lighthouse — final ground view][image-stormwatch]
- [Keep Market tavern — final ground view][image-market]

### Engine references

- [Epic: units of measurement][epic-units]
- [Epic: runtime virtual texturing][epic-rvt]

[setup]: https://github.com/DocDamage/newdragongame/blob/fee0d4354e7d248ab87078f4d92d890ab9783cb0/README.md#L218
[consumption]: https://github.com/DocDamage/newdragongame/blob/fee0d4354e7d248ab87078f4d92d890ab9783cb0/Source/Scaleborn/ScalebornHomestead.cpp#L645
[save-schema]: https://github.com/DocDamage/newdragongame/blob/fee0d4354e7d248ab87078f4d92d890ab9783cb0/Source/Scaleborn/ScalebornOathShard.h#L31
[progress]: https://github.com/DocDamage/newdragongame/blob/fee0d4354e7d248ab87078f4d92d890ab9783cb0/Source/Scaleborn/ScalebornProgress.cpp#L127
[boss-placement]: https://github.com/DocDamage/newdragongame/blob/fee0d4354e7d248ab87078f4d92d890ab9783cb0/Source/Scaleborn/ScalebornSiegeSites.cpp#L76
[dragon-recovery]: https://github.com/DocDamage/newdragongame/blob/fee0d4354e7d248ab87078f4d92d890ab9783cb0/Source/Scaleborn/ScalebornDragonActionComponent.cpp#L303
[dragon-ride]: https://github.com/DocDamage/newdragongame/blob/fee0d4354e7d248ab87078f4d92d890ab9783cb0/Source/Scaleborn/ScalebornDragonActionComponent.cpp#L1332
[water-land]: https://github.com/DocDamage/newdragongame/blob/fee0d4354e7d248ab87078f4d92d890ab9783cb0/Source/Scaleborn/ScalebornFlightAnimComponent.cpp#L379
[water-discovery]: https://github.com/DocDamage/newdragongame/blob/fee0d4354e7d248ab87078f4d92d890ab9783cb0/Source/Scaleborn/ScalebornFlightAnimComponent.cpp#L168
[water-surface]: https://github.com/DocDamage/newdragongame/blob/fee0d4354e7d248ab87078f4d92d890ab9783cb0/Source/Scaleborn/ScalebornFlightAnimComponent.cpp#L808
[dragon-melee]: https://github.com/DocDamage/newdragongame/blob/fee0d4354e7d248ab87078f4d92d890ab9783cb0/Source/Scaleborn/ScalebornDragonActionComponent.cpp#L506
[respawn]: https://github.com/DocDamage/newdragongame/blob/fee0d4354e7d248ab87078f4d92d890ab9783cb0/Source/Scaleborn/ScalebornPlayerController.cpp#L766
[flight-loads]: https://github.com/DocDamage/newdragongame/blob/fee0d4354e7d248ab87078f4d92d890ab9783cb0/Source/Scaleborn/ScalebornFlightAnimComponent.cpp#L177
[effect-updates]: https://github.com/DocDamage/newdragongame/blob/fee0d4354e7d248ab87078f4d92d890ab9783cb0/Source/Scaleborn/ScalebornFlightEffects.cpp#L259
[guard]: https://github.com/DocDamage/newdragongame/blob/fee0d4354e7d248ab87078f4d92d890ab9783cb0/Source/Scaleborn/ScalebornRiderGameplayRoutes.cpp#L572
[rider-damage]: https://github.com/DocDamage/newdragongame/blob/fee0d4354e7d248ab87078f4d92d890ab9783cb0/Source/Scaleborn/ScalebornFabGameplay.cpp#L439
[controller-input]: https://github.com/DocDamage/newdragongame/blob/fee0d4354e7d248ab87078f4d92d890ab9783cb0/Source/Scaleborn/ScalebornPlayerController.cpp#L92
[gameplay-input]: https://github.com/DocDamage/newdragongame/blob/fee0d4354e7d248ab87078f4d92d890ab9783cb0/Source/Scaleborn/ScalebornFabGameplay.cpp#L293
[stats]: https://github.com/DocDamage/newdragongame/blob/fee0d4354e7d248ab87078f4d92d890ab9783cb0/Source/Scaleborn/ScalebornFabGameplay.cpp#L548
[startup-help]: https://github.com/DocDamage/newdragongame/blob/fee0d4354e7d248ab87078f4d92d890ab9783cb0/Source/Scaleborn/ScalebornPlayerController.cpp#L41
[pause-menu]: https://github.com/DocDamage/newdragongame/blob/fee0d4354e7d248ab87078f4d92d890ab9783cb0/Source/Scaleborn/ScalebornPauseMenu.cpp
[region-scale]: https://github.com/DocDamage/newdragongame/blob/fee0d4354e7d248ab87078f4d92d890ab9783cb0/Source/Scaleborn/ScalebornFabRegions.cpp#L59
[population-spawn]: https://github.com/DocDamage/newdragongame/blob/fee0d4354e7d248ab87078f4d92d890ab9783cb0/Source/Scaleborn/ScalebornPopulation.cpp#L216
[camp-scale]: https://github.com/DocDamage/newdragongame/blob/fee0d4354e7d248ab87078f4d92d890ab9783cb0/Source/Scaleborn/ScalebornWarCamp.cpp#L238
[terrain-prepare]: https://github.com/DocDamage/newdragongame/blob/fee0d4354e7d248ab87078f4d92d890ab9783cb0/Source/Scaleborn/ScalebornReferenceCoast.cpp#L186
[coast-build]: https://github.com/DocDamage/newdragongame/blob/fee0d4354e7d248ab87078f4d92d890ab9783cb0/Scripts/build_reference_coast.py#L14
[coast-material]: https://github.com/DocDamage/newdragongame/blob/fee0d4354e7d248ab87078f4d92d890ab9783cb0/Scripts/import_reference_coast.py#L19
[southeast-assembly]: https://github.com/DocDamage/newdragongame/blob/fee0d4354e7d248ab87078f4d92d890ab9783cb0/Scripts/setup_southeast_coast.py#L147
[settlement-placement]: https://github.com/DocDamage/newdragongame/blob/fee0d4354e7d248ab87078f4d92d890ab9783cb0/Source/Scaleborn/ScalebornExpedition.cpp#L172
[lot-survey]: https://github.com/DocDamage/newdragongame/blob/fee0d4354e7d248ab87078f4d92d890ab9783cb0/Source/Scaleborn/ScalebornArchiveArchitecture.cpp#L202
[foundation]: https://github.com/DocDamage/newdragongame/blob/fee0d4354e7d248ab87078f4d92d890ab9783cb0/Source/Scaleborn/ScalebornArchiveArchitecture.cpp#L247
[snow]: https://github.com/DocDamage/newdragongame/blob/fee0d4354e7d248ab87078f4d92d890ab9783cb0/Source/Scaleborn/ScalebornSnow.cpp#L350
[boss-targets]: https://github.com/DocDamage/newdragongame/blob/fee0d4354e7d248ab87078f4d92d890ab9783cb0/Scripts/prepare_boss_animations.py#L22
[population-targets]: https://github.com/DocDamage/newdragongame/blob/fee0d4354e7d248ab87078f4d92d890ab9783cb0/Source/Scaleborn/ScalebornPopulation.cpp#L58
[population-fit]: https://github.com/DocDamage/newdragongame/blob/fee0d4354e7d248ab87078f4d92d890ab9783cb0/Source/Scaleborn/ScalebornPopulationCharacter.cpp#L250
[paragon-import]: https://github.com/DocDamage/newdragongame/blob/fee0d4354e7d248ab87078f4d92d890ab9783cb0/Scripts/import_paragon_encounters.py#L41
[boss-collision]: https://github.com/DocDamage/newdragongame/blob/fee0d4354e7d248ab87078f4d92d890ab9783cb0/Source/Scaleborn/ScalebornWorldBoss.cpp#L317
[survey]: https://github.com/DocDamage/newdragongame/blob/fee0d4354e7d248ab87078f4d92d890ab9783cb0/Docs/Architecture%20Survey/README.md
[catalog]: https://github.com/DocDamage/newdragongame/blob/fee0d4354e7d248ab87078f4d92d890ab9783cb0/Docs/Architecture%20Survey/Zip%20Catalog/Verified%20source%20models.json
[image-whitevein]: https://github.com/DocDamage/newdragongame/blob/fee0d4354e7d248ab87078f4d92d890ab9783cb0/Docs/Architecture%20Survey/Final/SouthwestIsland/Whitevein_Mine_Construction_Site_ground.jpg
[image-lanternrock]: https://github.com/DocDamage/newdragongame/blob/fee0d4354e7d248ab87078f4d92d890ab9783cb0/Docs/Architecture%20Survey/Final/SouthwestIsland/Camp.SouthwestIsland_Lanternrock_Mine_Entrance_approach.jpg
[image-stormglass]: https://github.com/DocDamage/newdragongame/blob/fee0d4354e7d248ab87078f4d92d890ab9783cb0/Docs/Architecture%20Survey/Final/NorthwestIsland/Camp.NorthwestIsland_Blue_Stone_Citadel_Ruins_approach.jpg
[image-stormwatch]: https://github.com/DocDamage/newdragongame/blob/fee0d4354e7d248ab87078f4d92d890ab9783cb0/Docs/Architecture%20Survey/Final/PirateBeach/Landmark_Stormwatch_Lighthouse_ground.jpg
[image-market]: https://github.com/DocDamage/newdragongame/blob/fee0d4354e7d248ab87078f4d92d890ab9783cb0/Docs/Architecture%20Survey/Final/MedievalKingdom/KeepMarket_Medieval_Tavern_Blue_ground.jpg
[epic-units]: https://dev.epicgames.com/documentation/en-us/unreal-engine/units-of-measurement-in-unreal-engine
[epic-rvt]: https://dev.epicgames.com/documentation/unreal-engine/runtime-virtual-texturing-in-unreal-engine
