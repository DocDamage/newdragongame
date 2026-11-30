# Fatal Executions — plan

**Status** The execution system, nine unarmed moves, and the boss final-hit camera are installed. The Capoeira catalogue uses the matched shoulder throw and the available paired counter. Six katana executions still need matched sword choreography for both actors. The solo katana FBXs supply regular attack and preview clips in Scarlett’s animation browser. Sentries and 15 compatible upright population rigs have paired clips. Rigs with different body proportions or without the required humanoid chains still need their own staging.

## Context
You want each fighting style and weapon style to have a few unique "fatal executions". These are epic paired kill moves. The camera cuts in, follows the weapon or fist to the point of impact, and shows the kill up close.

Decisions so far:
- **Trigger: both.** Some executions play automatically on a killing blow. A stronger set is prompted on enemies that are staggered or low on health.
- **Victim animation: true paired clips**, with synced attacker and victim halves.
- **First pass:** katana (single and dual) and the unarmed styles (Default, Boxing, Capoeira).
- **Targets:** beach sentries and population enemies (Quick/Heavy/Mystic). On a boss's final hit, only the camera kill-cam plays. There is no paired boss move.

Baseline before implementation:
- **Combat** is hand-coded C++ in `UScalebornRiderActionComponent`. Moves are `FScalebornCombatMove` constants (`ScalebornRiderActionComponent.cpp:55-210`). `ApplyAttackImpact()` sweeps and calls `ApplyPointDamage`.
- **Clips** are looked up by FName through `UScalebornRiderAnimationLibrary` DataAssets.
- **Paired sentry actions** use `ScalebornRiderPairedActions.cpp`, the `PairedMoveSpecs[]` table, `FindPairedTarget`, `StartPairedStage`, `TickPairedAction`, `AScalebornBeachSentry::PlayPairedAnimation`, and `Animation->GetPairedAnimation()`. These contextual moves are bound to E / Y.
- **Chain-knife grapples** already synchronize Scarlett with sentries and supported regional humanoids during pulls, holds, slams, throws, and releases. Their target gating and cleanup are relevant to the execution design.
- **Execution camera** is pending. The controller already blends view targets, and Scarlett’s normal gameplay uses the spring arm in `BP_ThirdPersonCharacter`. The execution shot, hit-stop, and camera reset are part of this plan.
  - Usable vendor assets: `Content/Hyper/.../BP_CameraModifier_FinishKill`, `M_GloryKill` post-process and `PDA_Screenshake`.
- **Paired clips:**
  - In the project: Mixamo unarmed and dagger pairs under `Rider/Retargeted/Mixamo/MX_Paired_Actions_*`.
  - Outside the project, not yet imported:
    - `Rider/Quinn - failed/animations/Ramsterz…/Paired/`: SneakNeckBreak, PalmStrike counter, GroinKick, PressUpThrow, ForceChoke, KidneyAndNeck.
    - `FreeAnim…/Counter-Finisher/`: Finisher_Attack/Victim_05, Counter_Attack/Victim_01 and _08.
  - The paired katana moves still need compatible source clips or authored pairs.

## Design

### 1. Data: `UScalebornExecutionSet` (new DataAsset)
This lets you add executions without touching C++. It holds a `TArray<FScalebornExecution>`. Each entry has:
- **Identity:** `Name`, `Style` (enum covering Unarmed Default/Boxing/Capoeira, Blades Single/Dual, and other weapons later) and `Trigger` (Auto, Prompted).
- **Clips:** `AttackerClip`, plus `VictimClip` keyed per victim skeleton. This is a `TMap<FName SkeletonKey, TSoftObjectPtr<UAnimSequence>>`, because sentries and each population rig use different skeletons.
- **Alignment:**
  - `bFromBehind` / `bFront`
  - `AlignDistance` (generalises the hard-coded 92 cm)
  - `AlignYawOffset`
  - `MaxHeightDelta`
  - `ClearanceRadius`, for the capsule sweep that checks there is room for the move
- **Timing:**
  - `ImpactTimes[]`, as normalised progress (same convention as `FScalebornCombatMove::Impact`)
  - `FatalImpactIndex`
  - `Duration`
- **Camera:**
  - `TrackSocket`: the attacker's weapon tip or fist bone, e.g. `katana_tip` or `hand_r`
  - `VictimImpactBone`
  - a `CameraShot` struct: orbit side, start and end distance, FOV, slow-motion scale, hit-stop length, shake asset and post-process material
- **Gating:** `Weight`, `Cooldown` and `MinEnemyRole` filters.

The asset is `Content/Scaleborn/Rider/Executions/DA_ScarlettExecutions`, built by script (see section 5).

### 2. Victim side: `IScalebornExecutable` interface (new)
This generalises the sentry-only paired code. Both `AScalebornBeachSentry` and `AScalebornPopulationCharacter` implement it:
- `CanBeExecuted(bool bPrompted)`: alive, not already paired, and either low (≤25% HP) or staggered when prompted.
- `WouldDieFrom(float Damage)`: used for auto triggers. Each enemy already tracks its own health inside its `TakeDamage` override.
- `GetExecutionSkeletonKey()`
- `BeginExecutionVictim(Attacker, Clip, Duration)`: disables AI, movement and collision with the attacker, then plays the clip. This reuses the body of `PlayPairedAnimation`.
- `OnExecutionImpact(index, bFatal)`: blood through the existing `SpawnBlood` path, a hit sound, and death on the fatal hit.
- `EndExecutionVictim()`: on the fatal hit, either hold the final death pose or ragdoll with an impulse along the strike direction.

`BeachSentry::PlayPairedAnimation` / `EndPairedAnimation` are then routed through this interface, so the existing E takedowns keep working unchanged.

### 3. Attacker side: `ScalebornRiderExecutions.cpp` (new partial file of `UScalebornRiderActionComponent`)
It follows the same pattern as `ScalebornRiderPairedActions.cpp` and reuses `BeginCombat`, `LockMovement`, `TraversalPathClear` and `FinishTechnique`.
- **`ChooseExecution(Target, Trigger)`:**
  - filters the set by current style (`HasDrawnBlades()` + `EScalebornBladeStyle`, or `UnarmedStyle`), trigger type, front or behind, and whether a victim clip exists for the target's skeleton
  - runs the clearance sweep and a camera line-of-sight trace
  - makes a weighted random pick that avoids repeating the last one used
- **Auto trigger:** a hook in `ApplyAttackImpact()`, just before damage is applied. It fires if all of these hold:
  - the target is executable
  - `WouldDieFrom(damage)`
  - the target is the only enemy within about 6 m (otherwise there is a chance roll)
  - the cooldown has run out (about 20 s)
  - a pick succeeds

  The damage is then skipped, the current strike blends out over 0.1 s, and `StartExecution` runs. If no execution fits, the normal kill happens.
- **Prompted trigger:** in `TryWorldInteraction` (E / Y), checked before `TryPairedAction`, so a low or staggered enemy shows "E / Y Execute". The blades-drawn block in `FindPairedTarget` does not apply to this path. The HUD prompt goes through the existing `GetPairedActionPrompt` plumbing.
- **`StartExecution` / `TickExecution`:**
  - snaps both actors' rotation, then slides the player to `AlignDistance`, as `TickPairedAction` already does
  - fires `OnExecutionImpact` and the camera beats at each `ImpactTimes` value
  - applies lethal damage at `FatalImpactIndex` through `ApplyDamage`, so the existing kill rewards (`AwardDefeat`) still fire
  - makes the player invulnerable for the whole execution
  - cancels cleanly if the victim becomes invalid

### 4. Kill-cam: `UScalebornKillCamComponent` (new, added at runtime next to RiderActions)
It owns a spawned `ACameraActor`. The player controller blends to it with `SetViewTargetWithBlend`, the same call `ScalebornPlayerController.cpp:346` already uses, and blends back to the spring arm at the end. It runs the shot in phases:
1. **Wind-up** (0 → first impact minus 0.25):
   - The camera cuts or blends (0.15 s) to a wide three-quarter orbit of both fighters, on the side set by `CameraShot`.
   - Global time dilation eases down to the slow-motion scale (about 0.35).
2. **Follow:**
   - The camera dollies in and aims at a point between `TrackSocket` and the victim's `VictimImpactBone`, so it rides the blade or fist toward the target.
   - It moves with real (undilated) delta time and a spring to stay smooth.
3. **Impact:**
   - The camera is close on the impact point.
   - Hit-stop: dilation 0.02 for about 0.08 s.
   - It plays the shake, flashes `M_GloryKill` / `BP_CameraModifier_FinishKill`, and triggers blood.
   - Non-fatal hits get a smaller version.
4. **Release:**
   - Dilation ramps back to 1.
   - The camera eases out and blends back to the spring arm over 0.4 s.

Safety:
- A sphere sweep keeps the camera out of walls.
- If there is no clear angle, the shot falls back to the other orbit side, then to the gameplay camera with slow-motion only.
- Executions are blocked while mounted or swimming.
- A settings toggle turns the kill-cam off.

**Bosses:** on a boss's final hit (`AScalebornWorldBoss::FinishDefeat` path), only the camera phases run, aimed at the boss's impact bone.

### 5. Content pipeline: `Scripts/build_executions.py` (new)
It follows `import_mixamo_animations.py` and `build_paragon_combat.py`:
1. Import the attacker and victim FBX halves.
2. Retarget the attacker half to Scarlett's driver skeleton.
3. Retarget the victim half to the sentry skeleton and to each population rig listed in `rig_population_enemies.py`, through IK Retargeter batch.
4. Register the attacker clips in a rider animation library.
5. Write `DA_ScarlettExecutions` entries.

### 6. First-pass catalogue (3 per style: 2 auto + 1 prompted)

| Style | Auto 1 | Auto 2 | Prompted (stronger) | Clip source |
|---|---|---|---|---|
| Unarmed Default | Palm-strike counter kill | Double-leg slam → stomp | Neck snap from behind | Ramsterz PalmStrike + SneakNeckBreak; Mixamo Double_Leg |
| Boxing | Liver shot → uppercut | Groin kick → hook | FreeAnim Finisher_05 combo | Ramsterz GroinKick; FreeAnim Counter-Finisher |
| Capoeira | Flying shoulder throw kill | Counter-sweep → spinning heel | Press-up throw | Mixamo Flying_Shoulder_Throw; FreeAnim Counter_01/08; Ramsterz PressUpThrow |
| Katana single | Impale → kick off blade | Iaido draw-cut past enemy | Overhead split from guard-break | **Needs a paired sword pack (FAB) or authoring** |
| Katana dual | X-cross cut | Twin impale and lift | Spinning cut-through behind | **Needs a paired dual-sword pack (FAB) or authoring** |

Unarmed can be built entirely from clips you already have. Katana is blocked on sourcing paired clips. I'll search FAB for paired sword finisher packs and bring you options and prices. I won't buy anything. FAB downloads go through the existing vault-cache workflow on D:.

## Build order
1. Framework: the data asset, the interface on sentries, the execution partial and the kill-cam. Prove it with the existing Mixamo Double_Leg and Flying_Shoulder_Throw pairs on sentries, as auto plus prompted.
2. Import the Ramsterz and FreeAnim paired packs and fill out the three unarmed styles.
3. Population enemies: retarget the victim clips and implement the interface.
4. Katana: you pick a FAB pack, then I import, retarget and add the 6 blade executions.
5. Boss camera-only final-hit kill-cam.

## Critical files
- **Modify:**
  - `Source/Scaleborn/ScalebornRiderActionComponent.h`: new state, partial-file declarations
  - `ScalebornRiderActionComponent.cpp`: the `ApplyAttackImpact` hook
  - `ScalebornRiderWorldInteraction.cpp`: the prompted path
  - `ScalebornBeachSentry.h/.cpp`
  - `ScalebornPopulationCharacter.h/.cpp`
  - `ScalebornWorldBoss.cpp`: final-hit camera
  - `ScalebornOutfitComponent.cpp:92-103`: add the KillCam component
  - `ScalebornPlayerController.cpp`: view-target blend
  - `Scaleborn.Build.cs`: no new modules expected
- **New:**
  - `ScalebornExecutionTypes.h`
  - `ScalebornExecutable.h` (interface)
  - `ScalebornRiderExecutions.cpp`
  - `ScalebornKillCamComponent.h/.cpp`
  - `Scripts/build_executions.py`
  - `Scripts/test_executions.py`
- **Docs:** a README section on executions and controls.

## Verification
- Build the C++ module and open the project in UE 5.9.
- `Scripts/test_executions.py` is a PIE playtest in the same style as `test_dual_wield.py`. For each style × execution it:
  - spawns a sentry or population enemy
  - sets its HP low or staggers it, then forces that execution
  - checks the victim dies, `AwardDefeat` fires, the camera returns to the spring arm and time dilation is back to 1
- Edge cases to cover:
  - against a wall, so the camera falls back
  - on a slope or ledge, so the execution is rejected
  - two enemies nearby
  - the victim killed by something else mid-execution
- For each execution, record a capture of the kill-cam plus a 360° turnaround of both fighters at the impact frame. These check hand-to-body contact, blade penetration and foot sliding.
- Contact or sliding problems found in review get fixed (align offsets, impact times, retarget chains) before I report.
