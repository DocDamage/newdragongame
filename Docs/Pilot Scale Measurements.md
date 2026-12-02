# Pilot scale measurements

These measurements come from Pirate Beach PIE on Unreal 5.9.0, changelist 60351404. The observer staged each region to allow streaming. Dimensions are centimetres. Skeletal mesh dimensions are the component's world-aligned bounds in the sampled frame and include visual extensions. They can vary with orientation and animation. The capsule dimensions are diameter by height.

| Encounter | Mesh width × depth × height | Movement capsule | Mesh world scale |
| --- | ---: | ---: | ---: |
| Scarlett | 129 × 126 × 190 | 70 × 180 | 1.000 |
| Abyssal Reaper | 594 × 496 × 366 | 176 × 324 | 0.893 |
| Abyssal Empress | 207 × 137 × 318 | 128 × 276 | 0.996 |
| Bloodfrost Revenant | 424 × 444 × 378 | 198 × 336 | 0.911 |
| Infernal Dragon Demon | 882 × 720 × 336 | 234 × 294 | 0.466 |
| Tideback | 303 × 413 × 239 | 220 × 290 | 1.000 |
| Hollow Tollkeeper | 323 × 281 × 351 | 164 × 274 | 1.000 |
| Ironhide | 269 × 331 × 267 | 168 × 264 | 1.000 |
| Briarbreaker | 277 × 236 × 261 | 158 × 252 | 1.000 |
| Ashbound Marksman | 126 × 82 × 198 | 96 × 210 | 0.843 |

The Blender preparation script targets evaluated idle heights for the main bosses. The current runtime boss fitter caps imported vertical bounds at movement capsule height plus 42 cm and leaves actor scale at 1. Infernal's world scale of 0.466 comes from that component fit. Its sampled mesh bounds and the authored 585 cm idle silhouette use different measurements. Paragon imports start at vendor size and share the runtime cap. Population fitting targets imported mesh bounds by role. Resident capsule heights measured 176 cm and their mesh bounds measured 184–193 cm, including residents whose source meshes need a component scale of 98–106. Reaper and Infernal mesh bounds both extend beyond their locomotion capsules.

| Pilot landmark | Mesh world bounds | Evidence |
| --- | ---: | --- |
| Keep Market forge | 367 × 265 × 222 | Live expedition service mesh |
| Keep Market tavern | 815 × 854 × 603 | Live expedition plaza mesh |
| Whitevein mine construction | 752 × 835 × 349 | Live resident plaza mesh |
| Lanternrock mine entrance | 829 × 817 × 304 | Live camp shelter mesh |

The Keelwick forge uses its 330 × 171 cm oriented footprint on the surveyed Northwest shelf. Nine live probes on the reference terrain measured 91.74 cm of relief, within the 95 cm placement limit. The old search anchor measured 109.67 cm of relief and its clearance traces hit a house at boot and chest height. The forge and footing spawned on the surveyed shelf in Editor44. Scarlett walked 295.85 cm without leaving the ground, saw the forge prompt, and used E to refill the round she had fired. See `KeelwickForgeSurveyLive.log` and `KeelwickForgeGameplayEditor44.log` under `Saved/PlanVerification`.

The Editor44 Northwest survey found one accepted Keelwick house and no Gale Watch houses at their standard lots. It tested 196 native candidates for Keelwick's four rejected lots and 147 for the three logged Gale Watch lots. A wider search out to 960 cm also found no eligible replacement. Footing and terrain relief caused most rejections. See `Saved/PlanVerification/ScalebornNorthwestHouseVerification-89109c9c/Saved/PlanVerification/northwest_house_lots.json`.

The subsequent Gale Watch pilot fitted Stone Cottage B at 414 × 470 × 507 cm on the surveyed terrace. At 85.30 cm of relief the runtime built a level foundation and two treads. In Editor47, Scarlett climbed 129.07 cm on a continuous 4.26 m path across those treads and onto the cottage's own stoop. The final collision contact was 0.16 cm above the measured sill. Her capsule center stopped 55.42 cm axially from the recessed closed panel, outside the fixture's 50 cm tolerance. See `Saved/PlanVerification/ScalebornGaleWatchCottageVerification-bb43aeba.json`.

The Editor47 Southeast Harbor pier retained all 47 attached members, including 11 visual boards, 11 deck colliders, 22 piles, and three cargo pieces. Each deck collider measures 352 × 475 × 58 cm and tops out at Z 564 cm, 1 cm below the visible boards. At the landward edge, the live `SM_MedievalKingdom` replacement floor measured Z 572.43, 587.23, and 606.28 cm across the western, center, and eastern lanes. The dedicated Southeast terrain was hidden with collision disabled. Scarlett walked from land across the seam to the second deck segment and back in each lane. All 193 movement samples were grounded, and the largest measured rise was 30.03 cm. The run covered the landward seam and first two deck segments. [Editor47 seam measurements](../Saved/PlanVerification/ScalebornSoutheastPierVerification-c4f116b4.json)

Editor49 repeated the full west-lane route from the actual landing marker to the outer deck and back after native region removal. The two walks measured 89.09 m and 101.77 m, with all 302 and 122 movement samples grounded. Scarlett contacted all 11 deck colliders in each run. The final capsule center rested 79.95 cm and 75.58 cm back from the seaward lip on the outer collider. The reloaded map created a new assembly actor with matching transforms and collision responses for all 47 members. Both walks used NullRHI. [Editor49 full walk and reload](../Saved/PlanVerification/ScalebornSoutheastPierReload-595a6a5f.json)

The Fjordstead source survey found seven deck colliders at Z 598 cm below the owner-6 reference surface at Z 1,216 cm across the full 21.02 m deck. The occupied plaza also stands on that terrace. Its present approach is 44.20 m, and the nearest surveyed dry shoreline is 394.15 m from the plaza. A candidate that fits only the dry side would extend that approach to 388.29 m and move the pier 343.31 m. The source contains no underwater footing data for any screened site. [Fjordstead source survey](../Saved/PlanVerification/FjordsteadPierSourceSurvey/Fjordstead%20Pier%20Source%20and%20Test.md)

The Editor50 visit verified the 618 cm obstruction on the installed pier. The active reference mesh supported Scarlett at the landing, first deck segment, and outer segment. Layer-filtered queries identified all 21 deck centers beneath that floor, while the separate authored terrain had collision disabled. No lane qualified for a continuous walk. All 28 assembly members and the map hash survived the visit. A waterfront placement still needs an approach and live seabed support. [Fjordstead live collision report](../Saved/PlanVerification/ScalebornNortheastPierBaseline-f862f4ac.json)

The later maritime survey found the live coast edge at Z 188.005 cm. The positive control swam in the actual Pirate Beach physics volume. That volume ends at 320,000 cm on both horizontal axes and the tested Fjordstead pier orientations extend beyond it. All eight offshore rider samples were in `DefaultPhysicsVolume`. Each orientation had four supported landward piles and ten unsupported offshore piles. None of the 50 offshore footing rays per orientation hit WorldStatic down to Z −34,000 cm. The source map retained its exact SHA-256. The fixture's separate in-memory snapshot comparison failed after gathering the measurements. [Live maritime survey](../Saved/PlanVerification/FjordsteadMaritime-4602afb3/fjordstead_maritime.json)

The Southeast Harbor Inn's original floor support was at Z 768 cm. Editor54 measured active owner-5 terrain at Z 1,202.94 in the room and Z 1,207.17 near the hearth, burying the floor by 434.94 and 439.17 cm. The doorway terrain was 99.63 cm above its header. Four stationary CMC checks were supported by reference terrain. The installed map now gives all 23 original inn actors a shared root. The narrow migration retained their authored transforms and the Northeast map hash. [Original collision report](../Saved/PlanVerification/ScalebornSoutheastHarborInnBaseline-578cfa22.json) · [Serialized migration](../Saved/PlanVerification/HarborInnMigration-a2c00d36.json)

The active terrain lifted all 23 pieces by 455.68 cm and supported the masonry foundation and both new treads. The final replay observed the full rest animation and movement release at 29.14 game seconds, then left the region and confirmed its removal. A distinct level instance restored all 23 authored members and the same floor and treads without duplicating a component. Scarlett walked 8.94 m on the first approach and 16.96 m on the return, with every recorded sample grounded and a largest measured floor change of 36.44 cm. The hearth restored 45 health on both visits. [Repaired route and reload](../Saved/PlanVerification/ScalebornSoutheastHarborInnRepair-bc9bc100.json) · [Project replay launcher](../Scripts/verify_southeast_harbor_inn.ps1)

An offline check of all 80 authored Southeast road pieces found 70 below the reference terrain by more than 10 cm, eight above it by more than 10 cm, and two within that band. The harbor-to-cemetery route reached 4.50 m of predicted burial and 2.70 m above grade. A plane fitted to each road piece's nine terrain samples left up to 41.24 cm of vertical error on that route. The harbor-to-arena and shrine-overlook routes had maximum errors of 8.01 and 5.41 cm. These source measurements describe the visual paving. The live route surface and junctions still need individual checks. [Road source survey](../Saved/PlanVerification/SoutheastRoadSourceFit.json)

The Editor56 Harbor Plaza to Arena Approach replay walked 26.97 m and finished 29 cm from the approach marker. All 116 recorded samples were grounded on the persistent reference terrain and the walk crossed all nine authored cobblestone footprints. At 81 live probes those collision-disabled panels lay 3.84–4.44 m below the terrain. Their `ground` slots still used `MI_Cobblestone_A` with the original material parent and tile values. The map fingerprint matched before and after the run. The visual paving refit and the route onward to the arena entrance remain open. [Live road replay](../Saved/PlanVerification/ScalebornSoutheastHarborArenaRoad-a589ee24.json)

The six-region combined inventory under `Saved/PlanVerification/pilot_scale_combined.json` records the observed mesh paths, raw and world dimensions where available, component and parent scales, and population rows. Doorways, individual body height, animated clearance, and structures approached on foot need their own measurements. The two world bounds columns above establish the scale difference to investigate in the Infernal arena and at the named buildings.

The Editor47 coastal census completed after the player was grounded and each regional stream had settled. The report includes each region's live encounter, population, and selected architecture records.

| Region | Bosses | Population | Architecture records |
| --- | ---: | ---: | ---: |
| Pirate Beach | 2 | 6 | 2 |
| Northwest Island | 0 | 2 | 6 |
| Northeast Reach | 3 | 1 | 1 |
| Southeast Coast | 2 | 1 | 3 |

The possessed Scarlett capsule measured 70 × 180 cm. The attached `BP_Scarlett_Warrior_B` outfit reported a separate 84 × 192 cm capsule and eight visible skeletal sections sharing a 90 × 89 × 178 cm component box. See `Saved/PlanVerification/pilot_scale_coastal_editor47.json` for exact dimensions and assets.

The rendered Tidemark route exposed oversized Shepherd and Orc Raider poses. The source meshes measure 1.8 and 1.7 cm in their imported space. Their component scales of 97.778 and 107.647 produce normal character height in the reference pose. The evaluated `Hips` scale rose from approximately 0.0001 in the reference skeleton to 0.01 or 0.011765 in affected sequences. The root translations used the same larger units. The live offenders played Shepherd `A_GatherIdle` and the Orc `A_Walking` and `A_GatherIdle`.

`Scripts/repair_population_animation_units.py` measured 40 clips and corrected 25 root tracks. It scaled the root translation and scale keys together, preserved the key rotations, and left the other bones and clip durations intact. The source packages are backed up under `Saved/PlanVerification/PopulationAnimationOriginals`. The import path checks the two surveyed rigs before baking their subsequent clips. The rendered regression in `routes/TidemarkShore/RenderOverheadRegression` measured Shepherd heights of 188.5–188.7 cm and Orc heights of 167.2–172.5 cm at the original component scales. Scarlett finished the grounded route 162.9 cm from the hearth. The remaining regions still need their own rendered scale check.

Run `Scripts/audit_pilot_scale.py` with the full editor. `SCALEBORN_SCALE_REGIONS` selects a comma-separated subset. `SCALEBORN_BOSS_HIT_TARGETS=1` enables the visibility-hit pilot before its encounters stream in. Infernal and Ironhide each registered eleven query capsules and their movement capsules ignored visibility. Rays hit Infernal's upper body, left forearm, and left calf, and hit Ironhide's torso, right arm and forearm, and both legs and calves. Wings, horns, and gear have no dedicated target shapes. Melee contact and camera clearance still need an encounter replay.

The Editor47 Infernal encounter recorded 1,211 frames across 19 actions. At a component scale of 0.46631, the component box stayed 336 cm tall. The outer wing joints were 192.50–232.95 cm apart during the sampled idle and 125.49–252.47 cm apart during the combo break. The lowest foot joint was approximately 15–16 cm above the capsule base at idle. This run completed the combo and rush and ended while waiting for the aerial rise. See `Saved/PlanVerification/world_boss_envelope_Infernal_extended_editor47_before_evaluated_mesh.json`.

The Editor48 replay measured 13,081 LOD0 skinned vertices per sample from the live, current pose. Across 13 samples, measured mesh height was 250.83–343.61 cm. The lowest vertex was 0.01–0.02 cm above the movement capsule base at idle. It reached 87.40 cm below the capsule base during ascent and 15.22 cm below it early in the landing animation. The fixture exercised 23 actions and verified that the native aerial dive hit Scarlett and returned to the ground. It placed Scarlett repeatedly to stay in aerial range, then failed to reach the phase transition after following the boss toward the edge of the arena. Clearance against the terrain below each vertex and a normal-camera comparison remain open. See `Saved/PlanVerification/InfernalEvaluatedBossBoundsEditor48.log` and `Saved/PlanVerification/world_boss_envelope_Infernal_extended_editor48_evaluated_aerial.json`.
