# SCALEBORN — Grounded Locomotion Overhaul

**Implementation handoff | December 1, 2026**  
Repository: https://github.com/DocDamage/newdragongame  
Baseline branch: `main` | Engine: Unreal Engine 5.9 | Budget: $0 additional software

## 1. Mission and constraints

Eliminate visible skating, foot drift, abrupt turns and inconsistent movement weight for Scarlett and, in a separate phase, the dragon. Preserve the existing game, character models, CMC Plus, animation catalog, combat, inventory, mounting, flight, swimming, traversal and scripted interactions. Do not restart, replace the movement framework, or introduce placeholder features. Use a feature branch, small reviewable changes and modular files (target 300–500 lines where practical). Do not merge or alter unrelated assets without approval. Do not enable a new locomotion framework merely to fix foot sliding.

The prior repository scan was a static source review, not a runtime diagnosis. Binary Animation Blueprints, local third-party plugins and animation assets were not fully inspectable. Before implementation, establish the current commit, actual engine build, local plugin inventory and active skeletal mesh/animation graph. No source modifications or plugin installations have been performed by this handoff.

## 2. Existing evidence and likely failure modes

| Source | Observation | Implication |
|---|---|---|
| `Scaleborn.uproject` | Engine association 5.9 | Test plugin compilation on this exact local build. |
| `ScalebornRiderParagon.cpp:993–1156` | Input intent derives from acceleration; custom gait routing; fixed sprint rates | Stops can begin while capsule still moves; rates may not match actual stride. |
| `ScalebornRiderParagon.cpp:883–901` | Saves/restores MaxWalkSpeed and rotation policy | Multiple overrides must share a clear ownership contract. |
| `ScalebornRiderAnimationComponent.cpp:219–275` | Dynamic DefaultSlot montages, fixed initial rate, normalized-time cycle transfer, optional root-motion suppression | Need contact-aware phase and live rate correction; montage ownership must be preserved. |
| `ScalebornFirearmLocomotion.cpp:47–147` | Loop rate 1.0, root motion disabled, fixed speeds and transition durations | Clear candidate for stride mismatch. |
| `Scripts/build_rider_animations.py:222–230` | Bakes IK target transforms from animated feet | IK target alignment is not equivalent to locking feet in world space. |
| `ScalebornRiderActionComponent.cpp:1639–1645` | Paragon routing before weapon fallback | Existing priority hierarchy must remain explicit. |

Observed settings, not recommended defaults: sneak 145 cm/s; skip 120; backward jog up to 320; sprint at least 625; Run Like Hell at least 1000; firearm walk 275, run 485, sprint 710, aimed 165. Sprint start/loop/stop rates 2.2/1.1/2.6. Do not blindly replace these values: measure the clips, then adjust profiles to preserve responsive gameplay. Ordinary forward movement may fall through to the template graph; audit that path before claiming a specific cause.

## 3. Dependencies and acquisition

| Tool | Source | Role | Decision |
|---|---|---|---|
| Foot Contact Curves | https://github.com/thecodebrozilla/FootContactCurves | Editor bake of `contact_l`, `contact_r` | Primary biped contact curves |
| FootSyncMarkerGenerator | https://github.com/HaJH/FootSyncMarkerGenerator | Contact-event markers, optional debug curves, biped/quadruped/custom presets | Primary marker tool; evaluate for dragon |
| FreeAnimHelpers | https://github.com/AntiAnti/FreeAnimHelpers | Potential IK/root/pelvis asset utilities | Optional; inspect actual features and license first |
| Animation Modifiers | Built-in | Reversible asset preprocessing | Required editor tooling |
| Animation Warping | Built-in | Stride/orientation correction | Enable after graph audit |
| Animation Locomotion Library | Built-in | Distance matching | Enable for transition phase |
| Control Rig / IK Rig | Built-in | Skeletal mapping and pose correction | Use existing graph where possible |
| CMC Plus | Existing project dependency | Movement authority | Retain |
| Game Animation Sample / Lyra | Epic samples | Reference graphs and test patterns | Reference only, no wholesale migration |

The first two GitHub projects advertise MIT licenses; preserve notices. Foot Contact Curves was tested upstream on UE 5.7; FootSyncMarkerGenerator requires 5.7+. Neither has been compiled here against this project's 5.9 build. Fab's obsolete listing is not needed. Verify availability, license, module descriptors and source before installation. Do not download unauthorized mirrors. FreeAnimHelpers is optional, not verified against 5.9. Do not install all tools blindly.

### 3.1 Local setup (PowerShell, from project root)

```powershell
git status --short
git rev-parse HEAD
git switch -c feat/grounded-locomotion
New-Item -ItemType Directory -Force Plugins | Out-Null
# Inspect existing folders first; never overwrite local plugin changes.
git clone https://github.com/thecodebrozilla/FootContactCurves.git Plugins/FootContactCurves
git clone https://github.com/HaJH/FootSyncMarkerGenerator.git Plugins/FootSyncMarkerGenerator
# Optional, only after reviewing source and license:
# git clone https://github.com/AntiAnti/FreeAnimHelpers.git Plugins/FreeAnimHelpers
```

These commands are for a fresh checkout without those folders. If present, inspect rather than re-clone. Record each plugin commit SHA, upstream URL, license and local patches in `Docs/Locomotion/Dependencies.md`. Decide whether to vendor permitted sources or use pinned submodules in accordance with existing repository policy; avoid accidentally committing nested Git repositories or redistributing licensed marketplace content. Check descriptor names, editor/runtime module types and dependencies. Enable plugins via editor or merge entries into the existing `.uproject` plugin array; do not replace the array. Regenerate project files, build `ScalebornEditor` Win64 Development with the installed 5.9 toolchain, restart editor and verify modifiers appear. If one plugin fails, isolate it, patch only necessary API changes or implement a native animation modifier fallback. Package a development build to verify editor-only modules do not leak into runtime.

## 4. Milestone LCOM-00 — Baseline and architecture audit

- Record clean commit, editor version, compiler, loaded plugins and content availability. Run existing test scripts with their documented invocation, including rider animation catalog, gameplay routes, dual wield, traversal, and dragon actions. Record failures that predate this work.
- Resolve the driver mesh and visible Scarlett mesh (including any leader/copy-pose relationship); identify exact active AnimBP, post-process graph, DefaultSlot location, existing Control Rig, IK bones, retarget scale, mesh offset, tick order and animation update policy. Inspect CMC Plus source/settings locally. Determine which system writes velocity, MaxWalkSpeed and rotation in every state.
- Capture identical flat-ground walk/jog/sprint, strafe, reverse, stop and pivot clips at 30/60/120 FPS. Capture capsule position, speed, animation ID, rate and planted foot positions. Repeat for one weapon and dragon walk. Record slope/stair behavior separately. Distinguish sliding from deliberate sand/ash/snow slides.
- Add a read-only diagnostic first; no tuning until baseline is saved.

**Gate:** reproducible skating, source-of-truth map, baseline metrics and asset inventory. If binary assets are missing, request the specific assets from the user rather than inventing a graph.

## 5. Milestone LCOM-01 — Animation metadata pipeline

### 5.1 Inventory and classification

Enumerate actual referenced locomotion clips and skeletons, not every animation indiscriminately. Classify each as loop, start, stop, pivot, turn-in-place, stair, deliberate slide, root-motion action or non-locomotion. Record source pack, clip path, duration, direction, gait, skeleton, root-motion settings, foot bones, contacts and authored speed. Keep attack, execution and interaction sequences out of bulk processing.

Proposed metadata schema (`FScalebornLocomotionClipMetadata` or equivalent): asset soft reference, skeleton identity, schema version, clip fingerprint, gait, direction, duration, authored speed cm/s, stride distance cm, confidence, movement authority, curve names, contact marker times, transition distance curve and validity flags. Store in project data assets or a generated manifest with deterministic ordering. Do not hard-reference every animation or load assets each tick. Version changes and invalidate stale metadata on reimport.

### 5.2 Bake contact curves and markers

1. Duplicate a representative walk/jog/strafe clip into a test folder or use a controlled asset revision. Back up preexisting curve and marker data.
2. Use Foot Contact Curves with actual skeleton foot names (verify `foot_l`, `foot_r`); begin with upstream settings: 30 Hz, height threshold 6 cm, vertical speed threshold 30 cm/s, linear interpolation. Try 60 Hz for fast clips. These are initial values, not universally valid.
3. Inspect the foot trajectory and contact plateau frame by frame. Low foot height and vertical speed alone cannot distinguish every sliding or shuffling foot. Add horizontal motion checks in reconstructed ground space, hysteresis, minimum dwell and loop-seam handling where needed. Use toe/heel data if available. Never force contact on a jumping foot.
4. Use FootSyncMarkerGenerator Composite mode to derive contact events. Disable guaranteed markers for clips where no reliable contact exists. Define one project-wide naming convention (e.g. `LeftPlant`, `RightPlant`) and map tool output to it. Avoid duplicate markers or conflicting curve writes. Debug distance/velocity curves are not automatically valid transition distance curves.
5. Batch only approved locomotion clips. Preserve hand-authored metadata, produce a dry-run report, make reapplication idempotent and support reverting generated fields. Validate cooked curves on the actual runtime skeleton and driver mesh.

### 5.3 Authored speed estimation

For root-motion source loops, integrate planar root travel along the intended direction over the usable cycle, respecting source units and retarget scale. For in-place loops, estimate forward travel from the negative component-space foot velocity during stable stance, projected along clip direction; use robust statistics across both feet, exclude swing and transitions, account for root/pelvis motion and convert to cm/s on the target rig. For lateral/backward clips use their correct axes. Reject low-confidence or near-zero results; manually inspect and approve rather than divide by zero. Preserve source root-motion data before converting clips in-place. Do not treat root-locked zero displacement as zero authored walk speed.

**Gate:** representative curves and markers agree with visible foot contact; all approved clips have valid metadata or explicitly reported exclusions. Re-running generation creates no duplicate fields or unrelated changes.

## 6. Milestone LCOM-02 — Shared correction architecture

Proposed files (adapt names to existing conventions):

- `ScalebornRiderLocomotionComponent.h/.cpp`: gameplay-thread observation, profile selection, correction targets and state gating.
- `ScalebornLocomotionTypes.h`: metadata, profile and immutable frame snapshot types.
- `ScalebornLocomotionCalibration.h/.cpp`: pure calculations and validation.
- `ScalebornLocomotionDiagnostics.h/.cpp`: debug drawing, metrics, capture.
- Editor-only modifier or script under `Scripts/` for metadata baking and reports.

Data flow: input intent + CMC actual movement -> existing gait/router -> active clip and authority -> metadata -> bounded correction -> AnimBP/slot pose -> IK/foot lock -> final pose. Existing action component remains responsible for action eligibility and clip selection. Avoid a second component independently changing movement mode, MaxWalkSpeed or combat montage state. Use explicit registration of active gait, clip, montage instance and authority; handle ownership transitions in one place.

Separate desired velocity, acceleration, measured planar velocity, local movement heading and floor-relative velocity. For moving platforms subtract base movement when computing gait speed. Capture values after movement simulation; pass a thread-safe snapshot to animation evaluation rather than accessing mutable actor state from worker threads. Confirm tick prerequisites and avoid circular dependencies. Use existing graph inputs where possible.

### 6.1 Correction math (implementation pseudocode, not drop-in Unreal API)

```cpp
if (!IsGroundedLocomotionOwner || !Metadata.IsValid || IsSpecialAction)
    return NeutralCorrectionAndReleaseLocks();
float speed = GroundRelativeVelocity.Size();
float ratio = speed / Max(Metadata.AuthoredSpeed, Epsilon);
float rate = Clamp(ratio, Profile.MinRate, Profile.MaxRate);
float stride = Clamp(ratio / Max(rate, Epsilon), Profile.MinStride, Profile.MaxStride);
return SmoothAndValidate(rate, stride, DeltaTime);
```

Initial experimental bounds: rate 0.8–1.25, stride 0.8–1.25; tune by gait and never apply the full speed ratio to both. Near zero speed select stop/idle rather than freeze a walking clip. Large sustained mismatch should choose a better clip or calibrated movement profile, not stretch legs indefinitely. Smooth with frame-rate-independent response; avoid lag that reintroduces drift. For native graph mode, verify whether the node calculates scaling from root motion itself; use manual scaling for in-place clips if needed, and avoid double correction.

Expose a safe method on `UScalebornRiderAnimationComponent` to update only the active owned locomotion montage's rate (e.g. use `Montage_SetPlayRate` after validating the active instance). Template graph locomotion should receive its own rate input. Do not alter attacks or one-shot action timing. Preserve original requested rate for rollback and distinguish loop phase from transition time.

**Gate:** unarmed movement on flat ground shows lower drift without foot-locking masking bad speed calibration. Existing gameplay responsiveness remains acceptable.

## 7. Milestone LCOM-03 — AnimBP integration and planted-foot IK

Inspect actual graph before editing. Ensure the correction is applied to the final ground locomotion pose, including relevant DefaultSlot montage overrides; applying it only before a full-body slot may have no effect. A typical candidate order is locomotion/slot pose -> orientation/stride warping -> terrain/foot placement and pelvis solve -> final pose. Adapt to existing Control Rig and avoid multiple solvers fighting the same bones.

- Connect native Stride Warping using actual gait direction, authored speed and valid IK foot definitions. Validate pelvis, IK foot root and FK feet. Check direction on backwards/lateral clips and use orientation warping only where authored direction permits. Do not twist knees during sharp pivots.
- Consume baked `contact_l`/`contact_r` curves; verify evaluated curves survive montage blending and retarget/copy-pose. Capture the final desired foot transform when contact begins. Keep anchor in world space or movement-base local space for moving platforms. Convert to current component space every evaluation; do not re-anchor every frame.
- Suggested contact hysteresis: enter at 0.75, exit at 0.35, with short dwell; tune from actual data. Release on swing, invalid ground, excessive stretch, teleports, large corrections, jump, mount, animation ownership loss and deliberate slides. Blend lock weights to prevent popping. Clamp reach; never keep a foot pinned so far that knees invert or capsule motion is blocked.
- Ground trace only relevant feet; reject steep/nonwalkable surfaces, avoid self-hits, and filter unstable hits. Align foot to terrain normal with limits, compensate pelvis vertically, preserve joint bend and avoid double-solving existing IK. Prevent ground IK from dragging feet through stair risers. Keep gameplay capsule authority unchanged.
- Footstep effects can consume validated contact events; do not play duplicate sounds from old notifies plus new markers. Existing Footstep Kit Lite remains independent of foot planting.

**Gate:** stable planted feet on flat ground and slopes, no knee snapping, toe penetration or permanent locks. Verify with actual visible Scarlett mesh, not only hidden driver.

## 8. Milestone LCOM-04 — Starts, stops, direction and phase

Use actual speed to decide when stopping finishes; input intent triggers desired transitions but is not proof that the character is stationary. Replace fixed 2.2/2.6 rate assumptions only after measuring transition clips. Predict braking distance using the actual CMC braking/friction behavior; simple `v*v/(2*a)` is an approximation, not authoritative on slopes or under nonlinear friction. Use measured distance traveled/remaining to drive native distance matching where suitable. Generate monotonic transition curves from source root travel or validated reconstructed distance for in-place sources. Handle zero distance, reversals and missing curves with an explicit safe fallback.

Epic's distance-matching functions commonly work with Sequence Evaluators/animation node functions. Do not assume they can simply be attached to dynamic montages. For grounded transition clips, either implement a dedicated evaluator layer within the existing graph or a validated montage-specific distance-to-time adapter that respects notify semantics and ownership. Keep combat/traversal montages unchanged. Never repeatedly seek a gameplay-critical montage across events.

Transfer normalized phase only as fallback. Match left/right planted markers and interpolate between adjacent contact events; preserve foot identity, direction and cyclic wrap. Verify marker sync on the actual player mechanism: ordinary AnimBP sync groups do not automatically synchronize independent dynamic montages. If necessary compute explicit montage start offsets. Blend transitions without snapping contact anchors.

Tune acceleration, braking, ground friction and yaw rate per gait using baseline measurements, not generic settings. Add step-aware turn-in-place and pivots; distribute rotation across appropriate foot release phases, avoid abrupt actor yaw at the end of a turn. Ensure analog input, keyboard, camera-relative movement and target lock remain responsive.

**Gate:** stops align with capsule deceleration; reversing does not slide planted feet across the ground; no double firing/missing notifies or delayed player input.

## 9. Milestone LCOM-05 — Integrate all rider movement profiles

Roll out incrementally, one profile at a time; do not enable a global correction that changes every action simultaneously.

| Profile | Required checks |
|---|---|
| Unarmed standard | Walk/jog/sprint, analog speed, diagonal motion, turn/stop |
| Paragon | Sprint variants, backward jog, sneak, Run Like Hell, skipping |
| Katana and dual wield | Draw/stow, combat strafes, sprint attacks, phase continuity |
| Greatsword, axe, hammer, spear, staff | Verify actual routes, stance-specific speed, weapon grips, fallback graph |
| Bow, pistol and rifle | Aimed/un-aimed, reload and fire, crouch, eight-way movement, upper body stability |
| Boxing and capoeira | Footwork contacts, intentional weight shifts, no forced planting during techniques |
| Stairs, crawl, cover | Dedicated contact models and transition boundaries; do not apply biped walking corrections indiscriminately |
| Carrying and farm interactions | Crate, wheelbarrow, torch and other movement-enabled interactions; preserve prop alignment |

Audit `ScalebornRiderDualWield.cpp`, `ScalebornRiderUnarmedStyle.cpp`, `ScalebornRiderStairs.cpp`, `ScalebornRiderGameplayRoutes.cpp`, `ScalebornFirearmLocomotion.cpp` and all related callers. Centralize profile values, not game-specific routing decisions. Any new animation binding selected through the existing animation catalog must look up its own metadata; do not inherit the speed of the clip it replaces. Missing metadata should log once and use the legacy safe playback path.

For every state entry/exit test cancellation, interruption, changing equipment while moving, releasing sprint, simultaneous inputs, controller disconnect, pause/resume and character respawn. Verify restored movement parameters even when the original action is interrupted or an asset fails to load. Preserve all existing gameplay timing and root-motion behavior for attacks, evasion, executions and paired sequences.

**Gate:** every supported ground profile passes a recorded movement test; no combat or traversal regressions.

## 10. Milestone LCOM-06 — Dragon ground locomotion

Do not reuse Scarlett's two-foot assumptions. Inspect `ScalebornDragonAnimInstance.cpp/.h`, `ScalebornDragonActionComponent.cpp/.h`, actual dragon ground animation assets, controller and skeletal hierarchy. Map front-left, front-right, rear-left and rear-right feet; include separate toe/claw bones if necessary. Wings and tail must not be treated as support limbs unless a specific authored action requires it.

- Evaluate FootSyncMarkerGenerator's quadruped/custom preset using actual dragon bone names and manually check contacts. Its quadruped marker support is documented, but successful dragon-specific detection is not established.
- Implement a separate quadruped contact curve modifier if the biped Foot Contact Curves plugin cannot produce four independent tracks. Proposed curve names: `contact_fl`, `contact_fr`, `contact_rl`, `contact_rr`.
- Bake and validate walk, stalk, backward movement, turning and charge. Preserve distinct footfall patterns and gait transitions; do not force left/right biped alternation. Estimate stride using stable stance windows across all four legs.
- Add a dragon-specific correction profile and four-leg ground solve. Consider torso pitch/roll and front/rear body support, reach limits, terrain normals and claw contact. A rigid biped pelvis-only solution is not sufficient. Avoid unnatural torso deformation, wing motion and tail clipping.
- Apply correction only in supported grounded locomotion; blend it out for takeoff, flight, landing, water entry, swimming, breath attacks, grabs and mounting transitions. Preserve existing flight and swim animation graphs. Ensure rider saddle attachment and mounted pose remain stable during body corrections.
- Test flat ground, incline, uneven ground, reverse, circles, charge, rider mounted/unmounted and transitions to/from flight and water. Test large dragon dimensions and frame-rate independence separately from biped tolerances.

**Gate:** all four feet exhibit stable stance contact, gait remains anatomically plausible and rider/saddle alignment is preserved. No flight, swim or combat regression.

## 11. Diagnostics and acceptance testing

### Debugging tools

Proposed runtime toggle: `scaleborn.Locomotion.Debug 1` (implement and document; not an existing command). Show active driver, state, clip, motion authority, measured/desired/authored speed, current/target montage rate, stride scale, orientation, contact values, marker phase, foot anchors, actual FK foot positions, ground normals, pelvis compensation, lock release reason and fallback status. Color contact anchors differently from swing trajectories. Use development-only drawing and bounded capture buffers; no per-frame spam or shipping overhead.

Export CSV/JSON recordings containing simulation timestamp, frame dt, actor/capsule transform, ground-relative velocity, floor/base ID, active clip, normalized phase, each foot contact and anchor, actual visible foot position, rate and stride. Measure horizontal displacement during the central stable contact window relative to ground/moving platform, not global displacement of a moving platform. Exclude intentional slides and explicitly label transition/release windows. Capture video using the same route, camera and input replay before/after.

### Quantitative targets (proposed, calibrate after baseline)

| Metric | Initial target |
|---|---|
| Biped flat-ground planted foot drift | Median <= 2 cm, P95 <= 5 cm per stable contact; aim for >= 70% reduction where baseline exceeds target |
| Biped uneven terrain drift | P95 <= 8 cm; no obvious penetration or stretched limbs |
| Dragon grounded drift | Establish size-normalized threshold after measuring foot size/stride; aim for >= 70% reduction on failing baseline |
| Start/stop | No sustained visible slide after animation enters idle; input response no worse than baseline without explicit approval |
| Frame-rate stability | Meet tolerances at 30/60/120 FPS; document actual measured FPS |
| Performance | Measure animation and game-thread cost in Unreal Insights; target <= 0.5 ms incremental total for local rider+dragon at 60 FPS on target PC, revisit with evidence if needed |
| Stability | No crash, NaN, missing bones, stale montage ownership, duplicate footsteps or blocked input |

These are proposed engineering acceptance targets, not proven measurements. Adjust only with documented baseline, visual evidence and rationale. Do not hide a failure by excluding difficult clips or changing the benchmark route.

### Regression matrix

- Movement: flat/slopes/stairs, diagonals, backwards, sustained sprint, immediate release, repeated 180-degree pivots, camera spin, analog slow movement, frame hitch, collision with walls, moving bases where supported.
- Combat: every weapon, combos, attack cancels, dodges, blocks, aim/reload, executions, aerial moves and hit reactions. Verify weapon socket alignment and attack/hit notify timing.
- Specialized: mount/dismount, dragon flight and swim, rider swim, landing, climbing, vaulting, rope, sand/ash/snow slide, farming and object interaction.
- Lifecycle: initial spawn, save/load, death/respawn, pause, animation reimport, missing asset, hot reload and level streaming.
- Build: clean editor compile, applicable existing automation, new pure-math/metadata tests, cooked development and shipping builds as available. Confirm editor-only tooling excluded from cooked runtime.

Existing scripts to review and run as appropriate: `test_rider_animation_catalog.py`, `test_rider_gameplay_routes.py`, `test_advanced_animations.py`, `test_dual_wield.py`, `test_katana_moveset.py`, `test_rider_acrobatics.py`, `test_mixamo_traversal.py`, `test_dragon_actions.py`, `test_dragon_swim.py` if present (otherwise existing swim probes/record scripts), `test_gamepad_dragon.py`, `test_sand_slide.py`, `test_snow.py`. Discover their supported editor invocation instead of assuming standalone Python works. Add a reproducible locomotion replay/metric test rather than relying on existing smoke tests alone.

## 12. Delivery sequence, rollback and completion

| Batch | Deliverable | Merge gate |
|---|---|---|
| 00 | Audit, baseline, ownership diagram | Reproducible measurements |
| 01 | Pinned editor plugins, metadata baker, pilot assets | Builds, deterministic data, verified contacts |
| 02 | Shared correction math and rider integration behind toggle | Flat-ground improvement |
| 03 | Warping, foot locking and terrain IK | Visual and measured stability |
| 04 | Distance-matched transitions and contact-phase sync | Starts/stops/pivots pass |
| 05 | Weapon and special movement profiles | Full rider regression |
| 06 | Quadruped metadata and correction | Dragon and mounted regression |
| 07 | Performance, packaging, documentation | All acceptance gates pass |

Use feature flags for shared correction, stride, foot locks, distance matching and dragon integration, default off until each pilot passes. Preserve original animation assets or version-controlled backups and capture manifest changes. Keep plugin installation separate from runtime implementation. If any phase regresses combat or traversal, disable the affected profile and fix ownership rather than restarting the project. Commit working increments with test evidence; do not mark untested features complete. Deliver a final report listing modified files, exact dependency commits, asset counts, excluded clips, measurements, recordings, test commands/results, remaining limitations and rollback procedure.

## 13. References

- Foot Contact Curves source and usage: https://github.com/thecodebrozilla/FootContactCurves/blob/main/README.md
- FootSyncMarkerGenerator: https://github.com/HaJH/FootSyncMarkerGenerator
- Unreal 5.9 Animation Modifiers: https://dev.epicgames.com/documentation/en-us/unreal-engine/animation-modifiers-in-unreal-engine
- Unreal 5.9 Pose Warping: https://dev.epicgames.com/documentation/unreal-engine/pose-warping-in-unreal-engine
- Unreal 5.9 Distance Matching: https://dev.epicgames.com/documentation/unreal-engine/distance-matching-in-unreal-engine
- Lyra animation architecture: https://dev.epicgames.com/documentation/unreal-engine/animation-in-lyra-sample-game-in-unreal-engine
- Game Animation Sample (reference project): https://www.fab.com/listings/880e319a-a59e-4ed2-b268-b32dac7fa016
- Project source: https://github.com/DocDamage/newdragongame/tree/main/Source/Scaleborn

## 14. Directive to the implementation agent

Start at LCOM-00 and continue in dependency order. Use actual local content and source evidence, not assumptions about the template graph. The goal is measurable grounded movement, not merely installed plugins or enabled IK. Preserve the existing game architecture; do not purchase more assets, replace locomotion wholesale, fabricate runtime test results, or claim completion without recorded validation. Report missing local content or incompatible dependencies explicitly. The plan permits installing free open-source dependencies after license and compatibility review; it does not authorize unrelated project changes.
