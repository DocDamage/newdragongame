# Next ground locomotion captures

Start with the existing recorder's fixture, its 0.45-second simulated settling period, and two repeats per setting. Keep the equipment, animation binding, input and camera direction identical between a control and a pilot. Separate rate calibration from foot locking for the first comparison. Record the requested cap and observed frame rate. The last 120-cap dragon run sustained 67–74 FPS.

For each route, confirm the active clip and its resolved sequence path, whether movement and the montage both stay grounded, and which supported contact intervals the visible rig completes. Keep the entry and release samples. Record floor-relative stance drift, capsule acceleration and braking, and reentry after a change of direction or equipment. Include toe clearance when the visible pad differs from the ankle used by the solver.

## Missing clips on the shared ground-loop path

`UScalebornRiderAnimationComponent::UpdateGroundLoopRate` is the common rate and pose ownership entry point for the following routes. Metadata is looked up by the sequence that actually plays. On Paragon routes, a root-motion-enabled loop still needs an explicit CMC-owned playback route before the correction can apply.

| Route | Next capture | Metadata gap |
| --- | --- | --- |
| Paragon sprint and backward jog | Reuse `test_paragon_expansion.py` input routes. Capture `LeftShift+W` on the flat and at ±12°, then release and reverse. Capture backward movement with `S`, add `A` or `D` for circles, and repeat with a drawn blade. | `SprintLoop` and `RunLikeHell` failed support qualification. `SprintUphill`, `SprintDownhill`, and the other nine backward-jog loops still need a bake. The only qualified backward-jog loop is unarmed `JogBack`. |
| Paragon sneak and skip | Hold `LeftControl` and drive W, S, A, D separately. Hold `RightShift+W` for skipping. Double-press `LeftShift` within 0.33 seconds while driving forward for `RunLikeHell`. | Four moving `Sneak` clips and `Locomotion/Skipping` share the update path. Stationary crouch enters through a separate posture function. |
| Single pistol and rifle | Capture eight-way un-aimed walk and run, forward sprint, and crouch. Repeat movement with right mouse held and with right mouse plus `LeftControl`, then exercise moving release, reload and firing through the existing weapon tests. | Neutral pistol run excludes back-left and forward-right. Neutral rifle run excludes back-left, forward-left and forward-right. Aimed movement selects `Mannequin/Pistol` or `Mannequin/Rifle` walk sequences that still need a bake. Crouched aim currently uses those same aimed sequence routes. |
| Dual pistols, daggers and chain knives | Use `LeftShift+Comma`, `LeftShift+Hyphen`, and `LeftShift+Backslash` for the three loadouts. Compare the five unqualified run directions against the matching walk and crouch clips. Include aimed and crouched aim with paired pistols. | Each run set has the same five exclusions: back, back-left, back-right, forward-right and right. Forward, forward-left and left are qualified. |
| Single blade, axe, bow, greatsword and sword and shield | Use the existing profile sweep and add single blade (`R`) and axe (`2`). Check slow diagonals and full-speed direction changes, then draw, stow, aim or cancel while moving. | Single-blade `RunF`, `RunB` and `RunLB` failed qualification. Axe walk forward-right selects the forward source in the current route. The qualified bow and heavy sword loops still need recorded movement and rendered grip checks. |
| Torch and alternate spear grips | Equip the torch with `L`. Equip spear with `1`, then use `CapsLock` for a grip change. Record walk and run before and after the change with the visible prop. | Torch standing/crouch movement and the alternate-grip spear gait use `TickGameplayLocomotion`. Their selected body clips still need a bake. |

### First bake candidate

The next allowlist addition covers the four moving Paragon sneak loops. `TickParagonLocomotion` selects them from grounded velocity while `LeftControl` is held. It plays each as a loop and passes the live clip to `UpdateGroundLoopRate`. The existing Paragon catalog registers the destinations below and builds all four with CMC translation ownership.

| Input | Active clip | Resolved sequence |
| --- | --- | --- |
| `LeftControl+W` | `Fab/Paragon/SneakForward` | `/Game/Scaleborn/Rider/Fab/Paragon/SneakForward.SneakForward` |
| `LeftControl+S` | `Fab/Paragon/SneakBack` | `/Game/Scaleborn/Rider/Fab/Paragon/SneakBack.SneakBack` |
| `LeftControl+A` | `Fab/Paragon/SneakLeft` | `/Game/Scaleborn/Rider/Fab/Paragon/SneakLeft.SneakLeft` |
| `LeftControl+D` | `Fab/Paragon/SneakRight` | `/Game/Scaleborn/Rider/Fab/Paragon/SneakRight.SneakRight` |

Run the baker in report-only mode before writing the runtime library. Verify both foot tracks, direction, sequence fingerprint, skeleton, playback duration and disabled extraction of root motion. Reuse the `sneak()` sequence in `test_paragon_expansion.py` to verify all four active clips. Record each loop on flat ground with the current rate and with rate calibration alone. Repeat at low analog speed and during a direction change while still crouched, then release movement and leave crouch. Check the capsule speed, contact drift and the return to normal movement before considering a default switch.

## Routes with their own pose ownership

1. Record normal forward and lateral unarmed motion through `ABP_Unarmed` at keyboard and analog speeds. Verify the current ground blendspace sample before judging the calibrated copy. The ordinary blendspace and the assigned single-sequence test binding exercise different pose owners.
2. Capture the fallback `TickWeaponLocomotion` routes for hammer (`0`), default spear (`1`) and staff (`/`). Verify the actual active clip and grip. Grip-specific spear movement on the shared route is a separate test from the default pose.
3. Cycle unarmed combat style with `Shift+M`. Capture boxing walk and capoeira forward, backward and side ginga. Record combat idles and technique interruption separately from moving footwork.
4. Use the existing gameplay, traversal and farm tests for stairs, crawl, cover, crate carry and wheelbarrow. Record transitions before adding a profile-specific contact solve. Check prop alignment during starts, turns and cancellation.
5. Repeat selected routes with release and renewed input, equipment changes, pause, death/respawn, locked target and gamepad analog motion. Use the input, collision and footing recorded by the actual visible character to evaluate the original plan's drift and responsiveness thresholds.

## Dragon follow-up

Repeat the 12° stalk-entry comparison after the orientation pilot is available and verify the rear-right ankle and visible toe in the first 0.25-second blend. Then exercise the native walk/run blendspace, both mounted bow strafes, reverse, charge, circles, mount/dismount and flight/swim transitions. Capture saddle and rider alignment alongside all four support points. The baked charge and turn intervals are candidates for measurement and require route-specific validation before they can drive correction.

## Shoreline clearance

Editor39 cleared the Pirate Beach bank with the rider mounted and the shoreline switch enabled. The bounded Y4100 approach reached the X−9280 destination tolerance at 5.313 seconds. It switched from swimming to walking with Swim_ToWade at 3.85 seconds, and the clip had finished by the 4.94-second sample. The capsule rose 325.55 cm between the two samples around the switch. The longer route proceeded 18.7 m from the landing before the capsule hit a solid pier post. The Y3100 control remained blocked by a pier plank and returned to swimming with Wade_ToSwim.

| Capture | Report in Saved/PlanVerification |
| --- | --- |
| Bounded beach exit | dragon_shore_clearance_editor39_4100_bounded.json |
| Continued walking and pier post | dragon_shore_clearance_editor39_4100.json |
| Direct pier control | dragon_shore_clearance_editor39_3100.json |
| Original seam stall | dragon_shore_before_wade_fix.json |

The capsule moves into clearance in one tick. The existing 1.05-second clip blends the body and forelimbs toward the walk pose. The dedicated MeshDrop compensation belongs to the ground-landing phase. The shoreline switch remains off by default pending a rendered comparison of the mesh, feet, attached rider, and normal camera. Repeat the closed route with low headroom and held dive input before considering wider enablement.

The separate `scaleborn.Dragon.ShoreIncremental` switch defaults to zero and requires `ShoreClearance` to be enabled. The first Editor50 settled beach replay used 17 swept steps at fixed 30 Hz to cover the previously atomic 323.63 cm rise and forward movement. Each vertical step was at most 40 cm. The engine assigned the exact screened bank component as the walking floor and movement base, and the dragon walked onto dry ground with Scarlett still mounted. The DirectX 12 repeat from the active mounted camera matched all 166 fixed-step intervals and saved five distinct phase images. The background rectangle comes from the fixture's starting platform. See `Saved/PlanVerification/dragon_shore_matrix_beach_mounted_1_Editor50IncSteadyMountedRetry-61e24900_incremental_check.json`. Repeat at 60 Hz and verify obstruction, dive and dismount before evaluating wider enablement.

The mounted trace kept `Swim_Surface` through the first forward step. `Swim_ToWade` first played on the Walking handoff. At the sampled rise, both front hand bones and the left toe traced to the bank while below its surface. At the sampled forward step, the front hands were 58–62 cm above the bank and the left toe was 20 cm above it. Scarlett's saddle-relative position stayed within the measurement precision. The next pose trial should check the reach during forward motion as well as the final bank support.

The separate `scaleborn.Dragon.ShoreWadeLead` pilot starts a manually positioned `Swim_ToWade` pose at the first verified forward sweep. Editor52 identified a 0.267-second animation jump at the walking handoff when the preview used a zero playback rate. Unreal was accumulating montage time during each preview tick. Editor53 paused the same montage during the seeks and resumed it at normal playback once the exact screened bank became the walking base. The live handoff advanced from 0.2800 to 0.3133 seconds in one 30 Hz tick. All 17 actual sweeps, the 40 cm maximum and the dry endpoint matched the original incremental replay. [Editor53 positive](../../Saved/PlanVerification/dragon_shore_matrix_beach_headless_1_Editor53PausedWadePositive-97094321_incremental_check.json)

Actual LeftControl dive input after 90 cm of forward movement stopped the preview at 0.112 seconds and canceled that generation one tick later. The dragon briefly fell, then reached ordinary walking on the nearby bank with Scarlett still mounted. The observed interval contained no submerged pose. Per-paw rise clearance and the mounted gameplay camera remain open for the corrected preview. [Editor53 dive interruption](../../Saved/PlanVerification/dragon_shore_matrix_beach_headless_1_Editor53PausedWadeDive-f3137425_incremental_check.json)

Editor56 mounted normally at 30 Hz, then switched the isolated fixture to a measured 60 Hz before the water approach. All 326 adjacent shoreline ticks matched 60 Hz. The dragon took 32 sweeps, 17 rising and 15 forward, over 0.533 seconds. The largest step was 20 cm. The screened bank remained the exact walking floor and base, and the dry endpoint was 13.88 cm from the 30 Hz endpoint. The same wade montage advanced from 0.2800 to 0.2967 seconds on the walking handoff, one measured tick. Scarlett remained mounted in every sample. The earlier fixed-60 startup attempts did not complete their mount staging. The 60 Hz shore replay covers a mount performed at 30 Hz and leaves mounting at 60 Hz, mounted rendering, and paw clearance open. [Editor56 cadence and shoreline](../../Saved/PlanVerification/dragon_shore_matrix_beach_headless_1_Editor56ShoreWade30To60-cc2a819d_incremental_check.json)

The Editor56 mounted DirectX 12 repeat verified six synchronized gameplay-camera phases at fixed 30 Hz. It hid the temporary fixture cube and retained its BlockAll collision. At the 120 cm rise checkpoint, the left and right front hand bones and left rear toe were 158.87, 163.07 and 170.61 cm below the screened bank. At the first forward sweep they were 56.42, 61.05 and 18.20 cm above it. All four measured bones cleared the bank in late forward movement and at the walking handoff. Scarlett stayed mounted in 167 samples, and the measured saddle-relative drift stayed below 0.000001 cm. The visible early-rise overlap remains open. [Synchronized pawn, camera and paw evidence](../../Saved/PlanVerification/dragon_shore_matrix_beach_mounted_1_Editor56WadeMounted30-5b4f5330_incremental_check.json)

A separate real E press after 90 cm of forward travel interrupted the held preview at 0.112 seconds. The exact montage and movement generation stopped on the next tick. The last committed swept center was retained. Scarlett used the mid-air dismount clip and regained possession one second after E. The dragon returned to ordinary walking. [Dismount interruption](../../Saved/PlanVerification/dragon_shore_matrix_beach_headless_1_Editor56WadeDismount30-9870fbc2_incremental_check.json)


## Mounted bow and native dragon gait audit

A mounted rider draws the bow with 3. Holding aim enables camera-facing dragon steering. The grounded router reads local movement input and selects a 0.20-second DefaultSlot blend for Strafe_L, Strafe_R, or Walk_Back. Forward input leaves the native GroundBS player in control. The input must exceed 0.5 on the relevant local axis to select the directional montage. All three aimed montages set the capsule speed cap to 0.60 of BaseWalkSpeed. The aimed Walk_Back uses the strafe action kind, so the calibrated speed switch used by the separate BackUp action does not regulate it.

| Measured asset and live owner | Baked one-times speed | Four-foot contact path |
| --- | --- | --- |
| AS_Dragon_Walk and AS_Dragon_Run in native GroundBS | 132.17 and 716.03 cm/s | Four baked tracks each. The native player currently has no single-montage stance owner. |
| AS_SB_Dragon_Strafe_L and AS_SB_Dragon_Strafe_R in mounted aim | 131.95 cm/s each | Four tracks each. The action montage can drive the dragon lock from 0.75 montage weight. |
| AS_Dragon_Walk_Back in mounted aim | 71.39 cm/s | Four tracks. The same montage ownership rule applies. |

The skeleton dump confirms the runtime chain order matches the bake. Front left and right end at DEF-hand_L and DEF-hand_R. Rear left and right end at DEF-foot_L and DEF-foot_R. All four upper bones descend from DEF-pelvis. The rear-right toe is a child of the rear-right foot and serves as the early stalk support pad. The walker and runner have different normalized stance windows. For example, left forefoot contact has no overlap across 240 uniform samples at the solver's 0.75 contact threshold. A native blend needs its live sample phase before using either contact track to anchor the final pose.

The stock GroundBS uses idle at 0, Walk at 450, and the same Run sequence at 1,400 and 2,600 cm/s. The calibrated copy uses the measured 132 and 716 anchors and retains the high Run sample. As a source-data estimate at 132 cm/s on the grounded axis, stock blends about 29% Walk and 71% idle, while the copy selects Walk. At 716 cm/s stock blends about 28% Run and 72% Walk, while the copy selects Run. These estimates describe steady sample coordinates. The previous PIE report measured the resulting feet without exposing the live filtered weights. Both assets evaluate to Run at 1,400 cm/s, so moving the anchors alone cannot establish a full-speed improvement.

The strafe assets derive their limbs from Walk and add neck, spine and tail yaw. Their bake labels the controller's lateral direction. The action turns the visible body by 36° while the actor moves sideways. Measure foot motion and saddle pose before correcting lateral stride, since a lateral controller direction is insufficient evidence of a lateral authored step.

The Editor47 mounted-bow comparison recorded 1,204 live samples over 12 cases at 20.84–30 FPS. At 132 and 716 cm/s, the stock graph used the mixed samples described above and the calibrated graph selected Walk and Run respectively. Both graphs selected Run at 1,400 cm/s after combining duplicate entries for the same sequence and frame. Where a phase-matched hind-foot contact window qualified at full speed, p95 drift measured 103.83/60.60 cm on stock and 79.48/39.15 cm on calibrated. Neither forefoot had a qualifying window at that speed. Held A, D and S used full-weight directional montages at 840 cm/s in both versions and measured 168–338 cm of drift in the available source-phase windows. Scarlett stayed attached at `DEF-chest` with zero measured local drift, and all 12 cases restored the released aim state. See `Saved/PlanVerification/locomotion_mounted_bow_Editor47-61822773_phase_corrected_metrics.json`.

### Default-off and recovery behavior

| Switch | State after returning to 0 |
| --- | --- |
| TemplateBlend | The next bone finalization restores the original blendspace on a player the pilot changed, if both cached assets resolve. UE reinitializes blend sample and filter state on a swap. Missing assets or a skeleton mismatch leave the authored graph selection in place. |
| DragonRate | The next applicable action tick restores the clip's original requested rate. Unqualified sequence metadata uses that rate. |
| DragonCalibratedSpeed | The action tick restores its authored BaseWalkSpeed times MoveScale cap. Ending or releasing the action restores the base cap. The aimed side and reverse routes use their original strafe cap. |
| DragonFootLock and DragonStride | Turning both off resets anchor, contact and body state at the next bone finalization. Either switch can keep its own correction active. |
| FootTerrain, BodySupport, DragonStalkEntry | Each defaults off. Terrain adaptation and body support require a valid supported pose, and body support requires foot lock. The early stalk exception requires DragonFootLock and applies only to the rear-right support. |
| RiderRate | Defaults off. The shared rider player uses the route's existing rate when the switch is off or its exact metadata does not qualify. |

The next comparison repeats the same equipment, inputs, and camera yaw at measured 30 and 60 FPS, with bow stowed and with bow aim held. Settle on the fixture before re-equipping the mounted bow after each reset. Record all four feet, the chest saddle bone, rider attachment, capsule movement, release, and resumption of the native player. Reuse the existing isolated Paragon Sneak audit for the first LCOM-05 rate comparison.
