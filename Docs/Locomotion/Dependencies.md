# Ground locomotion dependencies

The pilot runs on Unreal Engine 5.9.0, changelist 60351404, with MSVC 14.44.35227 and Windows SDK 10.0.26100.0. The local project uses CMC Plus 1.0.5. UnrealBuildTool reports the existing CMC Plus editor dependency warning for PluginUtils.

The editor baker uses Unreal's Animation Blueprint Library pose evaluator and PythonScriptPlugin. It reads the local Scarlett and dragon meshes and their deployed animation sequences. It writes a separate versioned ground-motion Data Asset. Foot Contact Curves, FootSyncMarkerGenerator, and FreeAnimHelpers are absent from the local setup. The pilot has no dependency on those tools or their licenses. No third-party code was added.

The visible Scarlett mesh in PIE is `/Game/Characters/Scarlett/Scarlett`. It uses `ABP_Unarmed` and has no separate post-process instance in the recorded run. The mesh directly owns the rider montages. Standard forward and lateral motion used the template graph. The measured reverse and sprint routes used Paragon montages. The dragon uses `ABP_Dragon_Locomotion` and `ABP_Dragon_PostProcess`. Its support chains end at `DEF-hand_L/R` in front and `DEF-foot_L/R` behind. Footstep Kit Lite 1.0 remains independent.

The graph inventory under `Saved/PlanVerification/animation_graphs.json` identifies the `BS_Idle_Walk_Run` player in Scarlett's Walk / Run state, plus a Control Rig and `DefaultSlot` in the root graph. It identifies separate grounded and flight blendspaces in the dragon's root graph and a Control Rig in its post-process graph. The authored blendspace player rates were 1.0 in the inspected nodes.

## Reproduce the pilot

1. Build `ScalebornEditor` for Win64 Development.
2. Run `Scripts/bake_ground_motion.py` with the 5.9 Python commandlet. Default mode writes `Saved/PlanVerification/ground_motion_metadata.json`. Set `SCALEBORN_GROUND_MOTION_WRITE=1` to regenerate `/Game/Scaleborn/Rider/Locomotion/DA_GroundMotion`. Set `SCALEBORN_GROUND_BLENDSPACE_WRITE=1` to generate the two calibrated blendspace copies. Rebuild after reimporting an allowed animation and compare the recorded SHA-256 fingerprints.
3. Use `Scripts/record_grounded_locomotion.py` with the full editor. Set `SCALEBORN_LOCOMOTION_CORRECTION=1` for the flagged capture and provide a distinct `SCALEBORN_LOCOMOTION_RUN` suffix. Select frame caps with `SCALEBORN_LOCOMOTION_FPS_CAPS` and the number of repeats per route with `SCALEBORN_LOCOMOTION_REPEATS`. The recorder retries a route after a simulation hitch, teleport, or change of floor, and lists all rejected attempts. Actual frame rates in each capture govern the comparison.
4. Run `Scripts/summarize_grounded_locomotion.py` with the capture JSON and `--metadata Saved/PlanVerification/ground_motion_metadata.json`. Compare the same scenario, actual frame rate, contact windows, and montage rates.

The pilot switches `scaleborn.Locomotion.RiderRate`, `scaleborn.Locomotion.RiderFootLock`, `scaleborn.Locomotion.DragonRate`, `scaleborn.Locomotion.DragonFootLock`, and `scaleborn.Locomotion.DragonCalibratedSpeed` default to zero. The recorder enables the last switch when `SCALEBORN_LOCOMOTION_DRAGON_SPEED=1`. It applies to the two slow dragon postures. The development-only `scaleborn.Locomotion.Debug` draws contact anchors. Rate and lock paths require explicit ground montage ownership and valid metadata. The existing movement and animation routes still own action selection.

The first bake measured JogBack at 417.1 cm/s, rifle walk at 212.0, rifle run at 529.9, rifle sprint at 741.9, dragon stalk at 59.2, and dragon back-walk at 71.4. The expanded bake measured 179 clips across unarmed, firearms, paired weapons, sword, axe, bow, and dragon gaits. Dragon walk measured 132.2 cm/s, run measured 716.0 cm/s, and each of the two built strafes measured 132.0 cm/s with four valid contact tracks. It excluded 28 clips, including Paragon SprintLoop and RunLikeHell, that lacked reliable contacts or eligible source data. The metadata also contains candidate low-foot intervals for the dragon's charge, turns, and walk/run transitions. The current one-shot action routes continue to own playback.

| Replay at the 30 FPS cap | Original P95 stance drift | Pilot P95 stance drift | Complete contact windows |
| --- | ---: | ---: | --- |
| Rifle walk | 8.49 cm | 0.31 cm | 1 original, 2 pilot |
| Dragon stalk | 259.37 cm | 1.16 cm | 5 original, 5 pilot |
| Dragon reverse | 232.45 cm | 2.51 cm | 5 original, 5 pilot |

The dragon numbers use both contact switches and the separate speed switch. The stalk measured 13.09 cm P95 at 51.52 FPS and 10.11 cm at 47.59 FPS. The replay did not sustain 120 FPS. The prescribed slope, uneven-ground, moving-base, equipment, and visual checks remain open.

`scaleborn.Locomotion.TemplateBlend` is a separate switch for the unarmed and dragon ground blendspaces. The recorder uses it when `SCALEBORN_LOCOMOTION_TEMPLATE=1`. PIE selected both copies on the actual animation instances. The unarmed copy changes the rate of 15 ground samples within the specified bounds. The dragon copy moves the walk and first run coordinates from 450 and 1,400 cm/s to 132 and 716 cm/s. The template comparison uses low-foot stance estimates in `metrics_native_baseline.json` and `metrics_native_template.json`. Observed frame rates and contact counts varied, and the comparison has yet to establish a drift improvement. This switch defaults to zero.

The metadata baker measured twelve rifle start and stop clips at 60 samples per second. The forward walk stops had 277.3 and 288.0 cm of source root travel and zero notifies. In the valid frames from the earlier static-floor test, the capsule moved 20–22 cm from the last input frame to stationary. The first matching implementation ran the full animation at its 4.375× rate limit. It still showed a peak fore/aft foot excursion above 350 cm relative to the capsule. Both 30 FPS cap captures had discontinuities during braking.

`scaleborn.Locomotion.RifleWalkStop` plays the generated in-place variant of each measured, notify-free walk stop. Both travel curves settle by 1.40 seconds. Playback starts at an authored position within the travelling segment, based on predicted CMC braking distance. It adjusts playback against observed capsule travel and cancels matching on renewed input or loss of a fixed floor. The source assets retain their original root data. Set `SCALEBORN_LOCOMOTION_RIFLE_ONLY=1` and compare matching runs with `SCALEBORN_LOCOMOTION_RIFLE_STOP` set to 0 and 1. The stop summary reports start position, capsule braking time and distance, the range of montage rates, idle timing, and fore/aft excursion relative to the capsule. The recorder includes the actual montage sequence path and visible body motion.

Set `SCALEBORN_LOCOMOTION_RIFLE_ALT=1` to exercise the alternate forward walk stop. The recorder completes a first walk and stop on the fixture, then records a consecutive walk without resetting the movement mode. It verifies the alternate montage was selected.

The first four-repeat replay of the generated clips confirmed the montage was driven from offsets of 1.243–1.256 seconds. It also exposed a constant −277.3 cm animation-root offset inherited from the source's first frame. The baker now locks each stop to the skeleton reference and checks the absolute root offset as well as the travel between frames. The captured results from both modes are in `Saved/PlanVerification/locomotion_rifle_braking_intervals_comparison.json`.

The reference-root rerun validated both generated variants, with two repeats at each cap. Both variants had a 7.07 cm peak fore/aft root excursion relative to the capsule, down 97.5% from the 284.38 cm control. Capsule stopping distances remained 23.33 cm at the 30 cap and 21.11 cm at the 60 cap.

| Trial | Peak fore/aft excursion of either foot | Observed FPS |
| --- | ---: | ---: |
| Original, 30 cap | 350.07–367.67 cm | 29.17–29.62 |
| Matched primary, 30 cap | 21.45 cm | 30.00 |
| Original, 60 cap | 374.07 cm | 60.00 |
| Matched primary, 60 cap | 18.85–24.38 cm | 41.11–60.00 |
| Matched alternate, both caps | 31.14–33.98 cm | 29.95–60.00 |

The alternate took two retries after simulation hitches. The results are in `Saved/PlanVerification/locomotion_rifle_reference_root_comparison.json`. The rifle switch stays off for wider movement and visual checks.

`scaleborn.Locomotion.FootTerrain` adds bounded height and foot rotation corrections at each stance contact when the rider or dragon foot-lock switch is active. To collect a grade-specific sample, set `SCALEBORN_LOCOMOTION_SLOPE=12` and compare `SCALEBORN_LOCOMOTION_FOOT_TERRAIN` at 0 and 1 with the same correction switches. The recorder exports each sampled CMC floor component and normal. The terrain adjustment defaults to zero.

`SCALEBORN_LOCOMOTION_MOVING_BASE=1` translates the fixture sideways at 65 cm/s. The recorder preserves the platform origin for each frame and the summary measures stance drift relative to that platform. Use static-floor runs to compare rifle distance matching.

`scaleborn.Locomotion.RiderStride` and `scaleborn.Locomotion.DragonStride` scale the authored stride from the thigh along verified ground travel when the final pose belongs to a measured ground montage. They can run independently of stance anchoring. `scaleborn.Locomotion.BodySupport` lowers Scarlett's pelvis when a planted leg needs reach. On the dragon it also uses pairs of front/rear and left/right contacts to calculate bounded body pitch and roll. The dragon rig probe confirms that all four limb chains and the `DEF-chest` saddle socket are descendants of `DEF-pelvis`. The recorder enables the stride switches via `SCALEBORN_LOCOMOTION_STRIDE=1` and body support via `SCALEBORN_LOCOMOTION_BODY_SUPPORT=1`. Body support requires terrain and stance anchoring. All three switches default to zero.

Set `SCALEBORN_LOCOMOTION_BODY_COMPARE=1` along with correction and foot terrain to capture both body support states in one PIE session. `SCALEBORN_LOCOMOTION_LOCK_COMPARE=1` captures both foot-lock states in one session, including on the moving base. Use `SCALEBORN_LOCOMOTION_CASES` with comma-separated route names to focus the comparison. For example, the uphill body test can use `rifle_uphill,dragon_stalk,dragon_reverse` and the moving-base lock test can use `rifle_forward,dragon_stalk,dragon_reverse`.

Both support sessions recorded all 24 planned cases, with two repeats at caps of 30 and 60 FPS. On a 12° grade, rifle stance P95 remained below 1 cm across both body settings. The dragon's median pelvis-to-chest pitch in stalk shifted from −1.64…−1.36° to 2.58…3.07° with body support. On the translating platform, the rifle's 30 FPS stance P95 fell from 2.30 to 0.32 cm with foot locking. Dragon reverse dropped from 4.18–4.35 to 2.39 cm at 30 FPS. The platform's median sampled translation was 64.19 cm/s. The 60-cap rifle comparisons included frames below the cap.

The dragon's 60 FPS stalk entry exposed a mismatch between the baked right-rear contact and the visible pose. The first contact overlapped the 0.25-second slot blend, with 37.56–49.83 cm ankle excursion on the slope and 44.15–49.25 cm on the moving platform. In the slope samples, the visible toe started as high as 155 cm above the floor, and only 4–5 of the 11 tagged frames met the near-floor criterion. The later rear-right stance measured 0.0014 cm on the slope, and 0.0326 cm without the lock and about 0.0014 cm with it on the moving platform. The logs and metrics are in `Saved/PlanVerification/locomotion_slope_body_metrics.json`, `Saved/PlanVerification/locomotion_moving_lock_metrics.json`, and `Saved/PlanVerification/locomotion_dragon_stalk_right_rear_transition.json`.

The replay now settles for 0.45 simulation seconds after each landing. `SCALEBORN_LOCOMOTION_STALK_ENTRY_COMPARE=1` compares both states of the `scaleborn.Locomotion.DragonStalkEntry` pilot. The optional early correction uses a support trace from the visible right-rear toe and ramps IK influence with montage ownership. Stride, torso support, and other feet use the regular ownership threshold. The entry summary reports the toe's vertical clearance, near-floor frame count, and ankle and toe excursion during that interval.

In the 12-case follow-up, every tagged frame had a near-floor toe and no attempt was rejected. The pilot reduced ankle excursion at every measured frame rate. Toe excursion improved at 30 FPS and increased in the faster trials, so the pilot remains gated. The results are in `Saved/PlanVerification/locomotion_stalk_entry_metrics.json`.

| Cap | Observed FPS | Ankle excursion, control → pilot | Toe excursion, control → pilot |
| ---: | ---: | ---: | ---: |
| 30 | 30.00 | 9.59–9.64 → 0.82–1.02 cm | 9.63–9.69 → 4.59–5.39 cm |
| 60 | 59.54–59.99 | 2.87–9.15 → 0.76–1.62 cm | 4.24–9.62 → 19.23–19.63 cm |
| 120 | 67.39–73.97 | 3.06–8.46 → 1.11–1.32 cm | 4.34–13.44 → 20.01–20.81 cm |

`SCALEBORN_LOCOMOTION_PROFILE_SWEEP=1` adds separate forward, reverse, and lateral trials through the existing pistol, dual-pistol, bow, greatsword, and sword-and-shield equipment controls. The dragon replay covers forward travel, turning, stalk, reverse, and charge. Compare foot measurements by route and capture the equipped weapon or saddle from the same camera for visual acceptance.

## Profile coverage

| Gameplay profile | Ground motion evidence | Remaining acceptance |
| --- | --- | --- |
| Standard unarmed | Fourteen template clips measured. Forward, sprint, strafe, and reverse have replay routes. | Repeat stable directional and analog tests, establish a blendspace improvement, and verify visible turns. |
| Paragon | `JogBack` measured. Forward sprint and `RunLikeHell` failed contact qualification. Sneak, stairs, and skipping still use their own action and pose logic. | Measure supported sprint and special gaits, including direction changes. |
| Single blade and paired equipment | Nine single-blade clips, 35 paired-pistol clips, and 19 each for daggers and chain knives qualified. Rates and stance correction are available through owned loops. | Draw, stance changes, aims, cancels, attacks, and rendered hand–weapon alignment. |
| Greatsword, sword and shield, axe, hammer, staff, spear | Five greatsword, five sword-and-shield, and nine axe clips qualified. Hammer, staff, and spear have existing equipment-specific or fallback routes. | Recorded equipment movement and interruptions. Dedicated calibrated hammer, staff, and spear data. |
| Pistol, rifle, bow | Twenty-five pistol, 24 rifle, and eight bow loops qualified. The rifle includes a flat stopping comparison. | Aim movement, eight directions, equipment changes, reload, crouch, and shot timing. |
| Boxing and capoeira | The style-specific locomotion route maintains its catalog loops and technique ownership. | Measure the intended footwork and verify weight shifts. |
| Stairs, crawl, cover | The specialized routes maintain their own pose selection. | Measure with dedicated contact models and transition tests. |
| Farm, crate, torch | Push and carry paths keep prop alignment under their own action ownership. Torch movement uses the equipment route. | Capture hands, props and feet while turning, changing speed, and cancelling. |
| Dragon | Six quadruped loops have four independent contact tracks. The pilot exercised stalk and reverse. The bake reports candidate support intervals for charge, turns and transitions. | Validate strafe and native forward gaits, charge and pivots, saddle alignment, and flight and swim transitions. |

The rider's marker-matched handoff can retain stance anchors briefly across owned blends with the same direction and skeleton. The reach guard, movement mode and new contact track determine which anchors survive. Unreal automation verified distance interpolation and the stopping plateau with `Scaleborn.Locomotion.StopDistance`, and verified marker matching at the cyclic seam and reversal fallback with `Scaleborn.Locomotion.ContactPhase`. Both passed in `Saved/PlanVerification/LocomotionMathAutomation.log`.
