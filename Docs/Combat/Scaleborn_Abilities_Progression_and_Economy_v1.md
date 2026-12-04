# Scaleborn: Abilities, Progression and Economy v1

**Design specification — no runtime tuning applied.** Source baseline: `03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca`; authored 4 December 2026. This package proposes concrete action budgets, optional practice/bond progression, prices, reinforcement costs and save-safe rewards. It keeps source observations separate from proposals. The companion JSON is the complete machine-readable ledger.

Dani is 21, retains all ancestral knowledge, and travels with Onyx. Progression measures execution, coordination and access to maintained equipment. All existing actions and saved/seeded equipment remain accessible under their current context requirements. Only the eight additional sidegrades have new optional milestone flags. [S38]

| Coverage | Count | Meaning |
| --- | --- | --- |
| Ability records | 107 | Combat, defense, traversal, utility, companion interaction and preview are explicitly distinguished. |
| Native rider techniques | 23 | Every EScalebornRiderTechnique enum has an entry. |
| Aerobatic tricks | 6 | Every EScalebornTrick enum has an entry. |
| Source move records | 139 | Named native fixed damage/contact definitions, not 139 separately purchasable abilities. |
| Equipment price/profile rows | 142 | Every item in the approved equipment catalog; source IDs remain exact. |
| Reward classes | 9 | Stable class IDs for encounter/quest integration. |
| Reinforcement materials | 3 | Existing Timber and HempFiber; proposed IronStock only. |

## 1. Evidence and boundaries

| Label | What it means |
| --- | --- |
| documented_working_PIE | Specific behavior is documented as verified in repository PIE evidence; not freshly rerun here and not a universal packaged-runtime claim. |
| source_defined | Native route/definition exists and was read; runtime asset loading and full behavior were not verified in this design pass. |
| preview_only | Animation/content preview exists without an authorized gameplay action budget. |
| proposed | New authored rule or sidegrade; not native behavior. |

The repository checkpoint documents mounted Magic attacks at 32/44.8 damage for channel attributes 10/30 and verified Onyx bite/combination/wing hit routing in PIE. Those observations support the marked rows; this design pass did not launch Unreal or re-run packaged combat. Merely finding a clip or a native function does not establish that its asset loads or that its behavior works in a packaged game. [S2], [S13], [S33]

**Health stays an observed runtime value.** The native player snapshot fallback is 250, and the implementation history records a loaded plugin maximum of 2,100. Accordingly, 250 HP appears only as a paper calibration reference. No save is rewritten to 250, no balance claim assumes 250 is live, and implementing this package does not require a new health-normalization project. Existing food retains fixed healing values; their live usefulness must be measured against the actual maximum. [S25], [S33]

**No new stamina or mana bar.** Actions retain animation commitment, context checks, ammunition where already finite, and the explicit additional cooldowns below. A listed cooldown of 0 means no extra cooldown beyond the normal authored action/recovery; it does not mean an action can execute instantaneously.

## 2. Shared combat contract

### Damage and posture

The approved equipment rules remain authoritative. For each weapon damage component, use the item component × action coefficient × its existing attribute-channel scale × weapon reinforcement × the capped conditional bonus. Never multiply old flat move damage by new item damage. Native flat values become reference ratios where specified; bodily actions and explicitly fixed grapples remain separate budgets. [S19], [S37]

```text
AttributeScale = 1 + clamp((channelAttribute - 10) × 0.02, 0, 0.50)
WeaponReinforcement = 1 + 0.06 × rank        (rank 0–5)
ArmorRatingReinforcement = 1 + 0.04 × rank  (rank 0–5)
FixedSpell = FixedBase × MagicAttributeScale × (1 + Focus) × (1 + ConditionalBonus)
```

Focus caps at +25%. Conditional direct-damage bonuses cap at +25%, including at most +10% from wearables. These are independent pools, so their maximum combined multiplier is 1.5625. The strongest duplicate named perk applies once. **Staff reinforcement raises the staff item’s melee components only; it never enters a fixed-base spell.** Focus also does not raise Impact, status damage or Onyx’s output. Conditional Impact has its own +25% cap with at most +10% from wearables. [S37]

Each action/cast owns one complete damage, Impact and buildup budget. Divide that budget among authored contacts. A cleave can apply its direct budget once per eligible target, with explicit target limits where given; item status affects the first eligible target only. A pistol bullet is its own budget because each bullet consumes a round. The three-contact Onyx bite is one 100-damage action split 30 + 30 + 40. A repeated overlap or particle is never an extra action. [S37]

**Data field distinction:** the existing `FScalebornCombatMove.Impact` is a fractional animation contact time. The new `impact` object in this package is the posture budget. `proposed_impact` is a convenience number for fixed budgets and `null` when the amount depends on the selected item/family. Do not import the native timing fraction as posture damage. [S1], [S2]

Onyx’s fixed damage does not inherit Dani’s attributes, reinforcement or Focus. His four-second Wing Guard is bounded by three seconds of recovery; this package defers an Onyx posture-capacity/break system and does not invent an airborne posture crash. Mounting, swapping or changing possession cannot reset the guard timer. Ward reduces direct incoming damage by 20% for eight seconds; one strongest ward instance combines with a valid 75% frontal wing block to leave 20% incoming direct damage.

### Status rules

| Status | At 100 buildup | Duration / protection |
| --- | --- | --- |
| Bleed | 18 Physical, three ticks of 6 | 3 s, then 3 s retrigger lockout |
| Burn | 20 Fire, four ticks of 5 | 4 s, then 3 s retrigger lockout |
| Frost | Ordinary movement −15%; bosses instead receive +8% incoming Impact | 4 s; no boss movement/animation slow; then 3 s lockout |
| Venom | 24 Venom, eight ticks of 3 | 8 s, then 3 s retrigger lockout |

After three seconds without new buildup of that type, decay at 20 points per second. On proc, reset the meter; it cannot accumulate again until the effect and its three-second lockout have ended. Repeated hits do not refresh duration. Tick damage receives matching defense/resistance once, bypasses frontal guard, and receives no attributes, reinforcement, Focus or conditional item bonuses. Fire/Frost/Storm/Arcane/Venom/Corruption damage types do not automatically create statuses. Storm, Arcane and Corruption have no extra status in this pass. [S37]

The current Onyx actor-burning component applies 8 DPS and supports refreshing/spreading fire. It must not coexist with the canonical 20-over-4-seconds Burn. Gameplay actors need one status authority. Scenery flame propagation may remain visual; any damaging environmental patch needs a separately authored finite hazard budget. [S14], [S15], [S31], [S32]

### Cooldown and eligibility ownership

Single-action cooldowns start when the action commits, apply on a miss, and survive weapon/model/sidegrade switching. Breath recovery starts when the flame stops. A cancellation before commitment may avoid a cost only if it produced no output. Shared cooldowns below use the selected action’s listed duration, recorded on the family token; changing variants does not shorten an active timer.

| Shared family | Abilities |
| --- | --- |
| Dani.GroundSigils | `Dani.Technique.GroundCast`, `Optional.CinderSigil`, `Optional.RimeSigil`, `Optional.StormSigil`, `Optional.VenomSigil` |
| Onyx.BreathFamily | `Onyx.Breath`, `Onyx.FireSweep`, `Optional.NarrowFlame` |
| Dani.DiveFamily | `Dani.Technique.DiveAttack`, `Dani.Technique.ShieldDive` |
| Dani.PairedFamily | `Dani.Paired.Takedown`, `Dani.Paired.Throw`, `Dani.Paired.Stealth`, `Dani.Paired.Brutal`, `Dani.Paired.Subdue`, `Dani.Paired.Slam`, `Dani.Paired.Restrain`, `Dani.Paired.FlyingThrow`, `Dani.AuthoredPair` |
| Dani.SetAndRecall | `Dani.Technique.PlantSword`, `Optional.MeasuredRecall` |
| Dani.DistractionFamily | `Dani.Technique.Distraction`, `Optional.ClearChime` |
| Onyx.WingFamily | `Onyx.Wing`, `Optional.ClearingWings` |

Protection/eligibility checks apply before output. Bosses, residents and story-protected actors cannot be grappled, carried or paired by ordinary humanoid finishers. Talon eligibility must be explicit rather than inferred from small bounds. Final story transitions remain protected from fatal status ticks, Onyx, generic executions and the wrong weapon. A completed evade is a real movement completion event; a parry is the existing authoritative successful-parry event. No new guessed parry window is introduced. [S5], [S10], [S11], [S12], [S17], [S37]

## 3. Weapon-family conversion

The damage ratios below are proposed bridges from native fixed move values to the approved item budgets. Impact coefficients are newly authored posture budgets. Dedicated ability rows override family defaults. The source move register preserves exact original numbers for review. Staff strikes remain Melee; staff spells are Magic; bow/firearm/shuriken actions are Ranged. [S2], [S5], [S6], [S7], [S8], [S9], [S37]

| Family | Native reference | Normal / heavy / aerial damage coefficient | Normal / heavy / aerial Impact coefficient | Special rule |
| --- | --- | --- | --- | --- |
| Katana | 24 | 1 / 1.75 / 7/6 (1.16667…) | 1 / 1.35 / 1.2 | CrowdSpin30/24; DashSlash29/24; dual guard-break34/24 and finisher42/24; all two-contact actions split the declared total. |
| SwordShield | 26 | 1 / 19/13 (1.46154…) / 1 | 1 / 1.35 / 1.2 | Kick18 fixed Physical, no sword component; shield bash uses the selected shield record. |
| GreatSword | 26 | 1 / 19/13 (1.46154…) / 1 | 1 / 1.35 / 1.2 | Dedicated SwordSweepHeavy42/26 when that explicit move is selected; kick18 fixed. |
| ShatteredOath | 38 | 1 / 21/19 (1.10526…) / 1 | 1 / 1.35 / 1.2 | Native Oath strike38; explicit heavy sweep42; +0 completed sword remains finale-eligible. |
| Axe | 28 | 1 / 41/28 (1.46429…) / 17/14 (1.21429…) | 1 / 1.35 / 1.2 | FollowThrough31/28; Finisher37/28; AxeChase33/28. |
| Polearm | 25 | 1 / 1.48 / 1.12 | 1 / 1.35 / 1.2 | Lunge36/25; sweep28/25; rising30/25; one-hand25/25 and two-hand grip30/25; shove18 fixed. |
| Staff | 22 | 1 / 15/11 (1.36364…) / 14/11 (1.27273…) | 1 / 1.35 / 1.2 | Middle strike26/22; staff Focus does not scale its melee channel. |
| Hammer | 34 | 1 / 25/17 (1.47059…) / 1 | 1 / 1.35 / 1.2 | Second38/34; third42/34; selectable hammer-take39/34. |
| Knife | 19 | 1 / 24/19 (1.26316…) / 23/19 (1.21053…) | 1 / 1.35 / 1.2 | Second21/19; paired knife styles use the explicit1.00/1.40 whole-pair proposal instead of copying both legacy contacts. |
| DualDaggers | — | 1 / 1.4 / 1.1 | 1 / 1.35 / 1.2 | New normalization contract; source per-contact values retained in current descriptions. Riposte1.20; weight2× single knife. |
| ChainKnives | — | 1 / 1.4 / 1.1 | 1 / 1.35 / 1.2 | Pair catalog already includes both knives. Spiral1.45; parry counter1.20; no extra status per link. |
| Bow | 32 | 1 / 55/32 (1.71875…) / 1 | 1 / 1.25 / 1 | Mounted1.00; rapid1.00; no cloned full-damage multi-arrow cast. |
| Pistol | 28 | 1 / 1 / — | 1 / 1 / — | Twin volley2 bullets, 2 rounds, per-bullet1.00; no extra melee coefficient. |
| Rifle | 45 | 1 / 1 / — | 1 / 1 / — | One round per shot; no charged rifle action is invented. |
| Shuriken | 20 | 1 / — / — | 1 / — / — | Replace fixed 20 with chosen12–18 item and Ranged scaling; native no-stock-decrement preserved explicitly. |
| Torch | — | 1 / — / — | 1 / — / — | Use modest torch action from equipment data; inspection has 0 damage. |

For other named weapon variants in the source register, divide their current fixed damage by that family’s native reference, apply the result once to the complete action, and split contacts afterward. Do not infer a new attack from an unused preview clip. The paired-dagger/chain rules deliberately normalize legacy per-contact values; they are explicit proposals rather than a claim that the old values already describe whole actions. Only CurvedDagger and ButcherKnife currently have ordinary twin-dagger model support. [S9], [S37]

## 4. Full ability catalog

Every row below keeps current evidence and proposed behavior separate. `ExistingDefault` preserves existing access and physical/context prerequisites; it does not remove the need to hold a bow, be airborne, reach a valid grapple anchor, or complete the five existing sword fragments. It never creates a new progression gate.

### 4.1 Dani: core combat and handling

#### Practiced Strike — `Dani.WeaponAction`

**Current evidence: Source route.** Native move tables contain different fixed damage values and timed contacts; item data is not yet authoritative. [S2], [S5], [S9], [S37]

**Proposed rule.** Use the equipped item's ordinary action budget once per eligible target. Directional and animation variants use the exact coefficients listed in the move conversion table.

**Budget:** 1 × item action damage. **Impact:** Family conversion table. **Additional cooldown:** 0 s. **Channel:** Melee. **Resource:** None.
**Access:** `ExistingDefault`. **Source bindings:** `Attack`, `BeginAttack`, `BeginStrike`.

#### Close Quarters — `Dani.Unarmed`

**Current evidence: Source route.** Jab10, cross12, hook14, counter15, uppercut18; kicks17–23, knee20, elbow17 and sweep21 are source-defined before Melee scaling. [S2], [S35]

**Proposed rule.** Retain each named bodily action's fixed base damage from the source move register; grant 8 Impact for punches, 12 for kicks/elbow/knee, and 16 for the committed sweep. Weapon reinforcement and elemental damage do not enter these actions.

**Budget:** Named fixed source move register. **Impact:** punch 8; kick elbow knee 12; committed sweep 16. **Additional cooldown:** 0 s. **Channel:** Melee. **Resource:** None.
**Access:** `ExistingDefault`. **Source bindings:** `Punch`, `Kick`, `Default`, `Boxing`, `Capoeira`.

#### Set Guard — `Dani.Guard`

**Current evidence: Source route.** Native frontal multipliers: sword/shield0.20, eligible blades/polearm/hammer0.50, knife0.50, unarmed0.68; bow/firearm/torch and currently axe/Shattered Oath have no native guard profile. [S5], [S37]

**Proposed rule.** Use the selected shield's equipment guard values exactly once. Nonshield native guards retain their documented multipliers until a separate guard rebalance; posture pressure follows equipment rules and unsupported families gain no implied guard.

**Budget:** 0. **Impact:** 0. **Additional cooldown:** 0 s. **Channel:** None. **Resource:** None.
**Access:** `ExistingDefault`. **Source bindings:** `SetGuarding`, `GetGuardProfile`.

#### Meet the Blow — `Dani.Parry`

**Current evidence: Source route.** TryParry is routed only for supported guard profiles; single Knife currently has no parry. [S2], [S5], [S37]

**Proposed rule.** Keep the authoritative successful-parry event and source timing. It cancels the qualifying guardable hit once and may trigger equipped parry perks; it adds no free counter hit or boss time freeze.

**Budget:** 0. **Impact:** 0. **Additional cooldown:** 0 s. **Channel:** None. **Resource:** None.
**Access:** `ExistingDefault`. **Source bindings:** `TryParry`.

#### Clear the Line — `Dani.Evade`

**Current evidence: Source route.** Native directional, backward, acrobatic and style-specific evade routes exist; their animations own movement. [S2], [S35], [S37]

**Proposed rule.** Keep the actual movement/contact timing and the equipment burden recovery multipliers. Completed evades may arm one-action equipment perks; evasion itself deals0 damage and grants no new invulnerability beyond verified source behavior.

**Budget:** 0. **Impact:** 0. **Additional cooldown:** 0 s. **Channel:** None. **Resource:** None.
**Access:** `ExistingDefault`. **Source bindings:** `EvadeOrCancel`, `BackEvade`, `BeginAcrobaticEvade`.

#### Loose Arrow — `Dani.BowShot`

**Current evidence: Source route.** FireBow creates one projectile at 32 base Ranged damage; mounted and airborne routes share the shot path. No arrow inventory decrement exists in the inspected native launch path. [S6], [S8]

**Proposed rule.** One launched arrow uses 1.00× bow base damage and 1.00× bow Impact. Keep current noncounted native arrow behavior explicitly as a compatibility rule, pending any separately authorized finite-ammo system.

**Budget:** 1 × item action damage. **Impact:** 1 × item Impact. **Additional cooldown:** 0 s. **Channel:** Ranged. **Resource:** None.
**Access:** `ExistingDefault`. **Source bindings:** `BowDraw`, `BowAim`, `BowFire`, `MountedBowEquip`.

#### Full Draw — `Dani.BowCharged`

**Current evidence: Source route.** Charged on-foot shot uses 55 versus normal32, with a separate draw/hold/fire route. [S6], [S37]

**Proposed rule.** One completed charged shot uses 55/32=1.71875× bow damage and 1.25× bow Impact; its extra output requires the full authored draw and is not available by switching animations.

**Budget:** 55/32 (1.71875…) × item action damage. **Impact:** 1.25 × item Impact. **Additional cooldown:** 0 s. **Channel:** Ranged. **Resource:** None.
**Access:** `ExistingDefault`. **Source bindings:** `SetChargedBow`, `PowerDraw`, `PowerFire`.

#### Running String — `Dani.BowFollowUp`

**Current evidence: Source route.** Native rapid follow-up changes draw/release animations and rate; it still launches one ordinary32-damage arrow per release. [S6]

**Proposed rule.** Every release is one1.00× ordinary shot. There is no multiarrow clone, free charged shot or damage multiplier for the faster presentation.

**Budget:** 1 × item action damage. **Impact:** 1 × item Impact. **Additional cooldown:** 0 s. **Channel:** Ranged. **Resource:** None.
**Access:** `ExistingDefault`. **Source bindings:** `bRapidBowShot`, `BowVolley`.

#### Hand Cannon Shot — `Dani.PistolShot`

**Current evidence: Source route.** Pistol shot28; magazine6, reserve30 shared by both pistols. A native loaded round is consumed per emitted bullet. [S7], [S25]

**Proposed rule.** Use 1.00× pistol item damage per bullet. Initial cadence target 0.80 s minimum between same-gun shots; defer to the longer valid animation commitment.

**Budget:** 1 × item action damage. **Impact:** 1 × item Impact. **Additional cooldown:** 0.8 s. **Channel:** Ranged. **Resource:** 1 loaded pistol round per emitted bullet.
**Access:** `ExistingDefault`. **Source bindings:** `RequestFirearmShot`.

#### Lever Rifle Shot — `Dani.RifleShot`

**Current evidence: Source route.** Rifle shot45; magazine5, reserve25. [S7], [S25]

**Proposed rule.** Use 1.00× rifle item damage per bullet; initial cadence target 1.30 s minimum between shots, subject to the longer valid animation.

**Budget:** 1 × item action damage. **Impact:** 1 × item Impact. **Additional cooldown:** 1.3 s. **Channel:** Ranged. **Resource:** 1 loaded rifle round.
**Access:** `ExistingDefault`. **Source bindings:** `GunFire`.

#### Twin Report — `Dani.TwinVolley`

**Current evidence: Source route.** DualPistols can alternate hands or fire both loaded guns; each has 6 loaded rounds and the pair shares30 reserve. [S7], [S37]

**Proposed rule.** Two emitted bullets each use 1.00× pistol damage and consume one round from their own hand. If only one gun is loaded, the action resolves as one shot, and both-gun effects never count the same bullet twice.

**Budget:** 1 × item per bullet; at most 2 bullets. **Impact:** 1 × item Impact. **Additional cooldown:** 1.2 s. **Channel:** Ranged. **Resource:** 1 round per fired hand;2 for a complete volley.
**Access:** `ExistingDefault`. **Source bindings:** `DualPistols`, `RequestFirearmShot(true)`.

#### Reload — `Dani.Reload`

**Current evidence: Source route.** Native reload transfers finite reserve to the selected magazine(s) when the reload path completes. [S7], [S25]

**Proposed rule.** Target complete reloads2.6 s pistol and 3.2 s rifle; twin reload uses each hand's completion and cannot duplicate shared reserve. Cancelled reloads commit only transfers whose authored completion already occurred.

**Budget:** 0. **Impact:** 0. **Additional cooldown:** 0 s. **Channel:** None. **Resource:** Existing shared pistol reserve or rifle reserve.
**Additional limits:** duration 2.6 s.
**Access:** `ExistingDefault`. **Source bindings:** `ReloadFirearm`, `GunReload`.

#### Leaf Cast — `Dani.Shuriken`

**Current evidence: Source route.** LaunchShuriken currently uses fixed 20, 0.65× arrow speed, 0.15 gravity scale and 2.4 s lifespan; native throw path contains no stock decrement and omits Ranged scaling. [S8], [S45], [S37]

**Proposed rule.** Use the selected shuriken item's12–18 base damage, apply Ranged once, and retain current explicitly noncounted throws for compatibility. This action applies no new status and has a0.85 s minimum action commitment.

**Budget:** 1 × item action damage. **Impact:** 1 × item Impact. **Additional cooldown:** 0.85 s. **Channel:** Ranged. **Resource:** None.
**Access:** `ExistingDefault`. **Source bindings:** `ShurikenThrow`, `LaunchShuriken`.

#### Twin Knife Sequence — `Dani.DualDaggers`

**Current evidence: Source route.** Native dagger strings have one/two contacts with 17 default per-contact damage, selected contacts15–23. Current normal paired model support covers CurvedDagger and ButcherKnife. [S9], [S37]

**Proposed rule.** Treat the equipped pair as one ordinary item budget:1.00× normal, 1.40× heavy, 1.20× riposte, split equally between two contacts where present. Pair weight doubles the single knife; no automatic support is claimed for the other four knife meshes.

**Budget:** 1 × item action damage. **Impact:** normal 1; heavy 1.35; riposte 1.2; aerial 1.2. **Additional cooldown:** 0 s. **Channel:** Melee. **Resource:** None.
**Access:** `ExistingDefault`. **Source bindings:** `DualDaggers`, `BeginDualDaggerStrike`.

#### Linked Blades — `Dani.ChainKnives`

**Current evidence: Source route.** Chain move tables define cast, arc, reverse, rising, overhead, low and orbit sweeps, including two-hand contacts. [S9], [S37]

**Proposed rule.** Use the catalog's whole-pair budget:1.00× ordinary, 1.40× heavy, 1.20× parry counter, 1.45× spiral finisher. Divide damage/Impact/buildup across the complete action; status is limited to the first eligible target.

**Budget:** 1 × item action damage. **Impact:** normal 1; heavy 1.35; riposte 1.2; aerial 1.2; spiral 1.5. **Additional cooldown:** 0 s. **Channel:** Melee. **Resource:** None.
**Access:** `ExistingDefault`. **Source bindings:** `ChainKnives`, `BeginChainKnifeStrike`.

#### Draw and Break — `Dani.ChainSlam`

**Current evidence: Source route.** Chain grapple stagesCast/Miss/Pull/Hold/Slam/Throw/Release; slam54 and throw41 are native fixed values on a paired target. [S11]

**Proposed rule.** Retain 54 Physical for slam or 41 for throw, 24 Impact, and a7 s shared grapple-finisher cooldown. Require eligible ordinary humanoids and clear staging; bosses, residents and story-protected actors cannot be pulled or paired.

**Budget:** Slam 54; Throw 41. **Impact:** 24. **Additional cooldown:** 7 s. **Channel:** Melee. **Resource:** None.
**Access:** `ExistingDefault`. **Source bindings:** `TryChainGrapple`, `FinishChainGrapple`.

#### Saddle Pulse — `Dani.MountedCast`

**Current evidence: PIE evidence.** Mounted melee-impact path is a32-base Magic-channel trace toward camera aim up to 35 m. Two native animation variants are documented to produce one attributed hit at 32/44.8 for Casting10/30 in PIE. [S2], [S33]

**Proposed rule.** Retain 32 Arcane base and 12 Impact per cast, a1.5 s shared cast commitment, and exactly one rider-owned Magic calculation even while Onyx is possessed. Keep the trace implementation until a projectile conversion is independently designed.

**Budget:** 32 Arcane base. **Impact:** 12. **Additional cooldown:** 1.5 s. **Channel:** Magic. **Resource:** None.
**Additional limits:** range 35 m.
**Access:** `ExistingDefault`. **Source bindings:** `MountedAttack`, `Riding/Magic/AS_Attack_1`, `Riding/Magic/AS_Attack_2`.

#### Rise Through — `Dani.KnockdownCounter`

**Current evidence: Source route.** A recovery input within 0.75 s of the down state can select GroundCounter; its area hit is 32 at radius 1.55 m. [S2], [S4]

**Proposed rule.** Use 32 Physical and 18 Impact once, cooldown 6 s, only during the actual recovery window. A successful use does not reset posture-break immunity or extend the victim's break.

**Budget:** 32 Physical base. **Impact:** 18. **Additional cooldown:** 6 s. **Channel:** Melee. **Resource:** None.
**Access:** `ExistingDefault`. **Source bindings:** `GroundCounter`, `Knockdown`.

#### Hold a Target — `Dani.TargetLock`

**Current evidence: Source route.** Native target acquisition uses 21 m and line of sight; lock maintenance has its own occlusion handling. [S19]

**Proposed rule.** Retain target selection as aiming assistance with 0 damage, 0 cost and no automatic hit or enemy stat change.

**Budget:** 0. **Impact:** 0. **Additional cooldown:** 0 s. **Channel:** None. **Resource:** None.
**Additional limits:** range 21 m.
**Access:** `ExistingDefault`. **Source bindings:** `ToggleLock`, `CycleLockTarget`.

#### Change Grip — `Dani.QuickSwap`

**Current evidence: Source route.** Two owned loadout slots and combo-aware swap windows exist. [S23], [S37]

**Proposed rule.** Preserve the supported timing and current owned access; swapping grants0 damage, health, ammo, posture refill or cooldown reset.

**Budget:** 0. **Impact:** 0. **Additional cooldown:** 0 s. **Channel:** None. **Resource:** None.
**Access:** `ExistingDefault`. **Source bindings:** `QuickSwapLoadout`, `CanComboToQuickSwap`.

### 4.2 Dani: all 23 native named techniques

#### Committed Blow — `Dani.Technique.HeavyAttack`

**Current evidence: Source route.** Context dispatch selects family heavy actions, charged bow, firearm volley or other equipped routes. [S2], [S5], [S9]

**Proposed rule.** Use the family-specific coefficients in move_conversion. Weapon-heavy actions have no extra resource bar or universal cooldown; their recovery commitment and item Tempo remain authoritative.

**Budget:** Family conversion table. **Impact:** Family conversion table. **Additional cooldown:** 0 s. **Channel:** ContextFromFamily. **Resource:** None.
**Access:** `ExistingDefault`. **Source bindings:** `HeavyAttack`.

#### Falling Edge — `Dani.Technique.DiveAttack`

**Current evidence: Source route.** Ordinary dive35 radius 1.9 m; single-katana ground pound36 radius 1.7 m. [S3]

**Proposed rule.** Use 1.45× equipped melee weapon damage and 1.35× its Impact once on landing; unarmed fallback35 Physical/20 Impact. Maximum radius 1.9 m; 6 s cooldown starts at launch, and a failed landing grants no hit.

**Budget:** 1.45 × item action damage. **Impact:** 1.35 × item Impact; unarmed 20. **Additional cooldown:** 6 s. **Channel:** Melee. **Resource:** None.
**Access:** `ExistingDefault`. **Source bindings:** `DiveAttack`.

#### Ground Sigil — `Dani.Technique.GroundCast`

**Current evidence: Source route.** Surface-targeted area spell32, 24 m target trace and 2.1 m hit radius; hold auto-releases after 3 s. [S3]

**Proposed rule.** Cast32 Arcane damage and 12 Impact to at most4 eligible enemies in the 2.1 m radius with line of sight.2.5 s cooldown; committing a cast snapshots Magic, active staff Focus and conditional output once.

**Budget:** 32 Arcane base. **Impact:** 12. **Additional cooldown:** 2.5 s. **Channel:** Magic. **Resource:** None.
**Additional limits:** range 24 m.
**Access:** `ExistingDefault`. **Source bindings:** `GroundCast`.

#### Hover Pulse — `Dani.Technique.HoverCast`

**Current evidence: Source route.** Grounded input creates a hover/landing area hit30 in 2.6 m; the same input while airborne redirects toAirBrake. [S3]

**Proposed rule.** On ground, deal30 Arcane/18 Impact once to at most6 eligible enemies in 2.6 m, cooldown 5 s. Airborne input retains Featherfall Brake instead of producing a free second pulse.

**Budget:** 30 Arcane base. **Impact:** 18. **Additional cooldown:** 5 s. **Channel:** Magic. **Resource:** None.
**Access:** `ExistingDefault`. **Source bindings:** `HoverCast`.

#### Returning Edge — `Dani.Technique.SwordThrow`

**Current evidence: Source route.** Dual-blade throw uses 36 area damage in 0.95 m at up to 15 m; blade detaches and returns. [S3]

**Proposed rule.** Use 1.50× the katana action damage and 1.00× its Impact on the outward impact, no second return hit; 6 s cooldown and one detached blade per cast. Preserve dual-style and valid-prop prerequisites.

**Budget:** 1.5 × item action damage. **Impact:** 1 × item Impact. **Additional cooldown:** 6 s. **Channel:** Melee. **Resource:** None.
**Additional limits:** range 15 m.
**Access:** `ExistingDefault`. **Source bindings:** `SwordThrow`.

#### Anchor Line — `Dani.Technique.Grapple`

**Current evidence: Source route.** Targets tagged grapple anchors within 16 m; ground pull and aerial swing/kickoff have collision-aware routes. [S3]

**Proposed rule.** Retain tagged-anchor movement, 0 damage and no new unlock or resource cost. Grapple movement cannot independently bypass a closed campaign gate.

**Budget:** 0. **Impact:** 0. **Additional cooldown:** 0 s. **Channel:** None. **Resource:** None.
**Additional limits:** range 16 m.
**Access:** `ExistingDefault`. **Source bindings:** `Grapple`.

#### Return to Roost — `Dani.Technique.Recall`

**Current evidence: Source route.** Teleports to a captured roost after a short looping stage; obstruction can reject the destination. [S3]

**Proposed rule.** Retain existing access with a proposed 30 s cooldown and 1.5 s interruptible commitment. Validate the saved destination and region before travel; no health/ammo refill or quest completion is attached.

**Budget:** 0. **Impact:** 0. **Additional cooldown:** 30 s. **Channel:** None. **Resource:** None.
**Additional limits:** duration 1.5 s.
**Access:** `ExistingDefault`. **Source bindings:** `Recall`.

#### Quiet Practice — `Dani.Technique.Meditate`

**Current evidence: Source route.** Meditation/ground-rest animation only; no explicit heal, stat reward or regained ancestral knowledge. [S3]

**Proposed rule.** Retain 0 damage, 0 Mastery payout and 0 combat buff. This is a quiet presentation action; optional training rewards belong to authored one-time drills.

**Budget:** 0. **Impact:** 0. **Additional cooldown:** 0 s. **Channel:** None. **Resource:** None.
**Access:** `ExistingDefault`. **Source bindings:** `Meditate`.

#### Take a Seat — `Dani.Technique.Wait`

**Current evidence: Source route.** Standing, ground-rest, katana-seated and furniture transitions are routed. [S3]

**Proposed rule.** Retain rest presentation without a free healing tick or clock-skip promise. Existing designated hearth restoration remains separate.

**Budget:** 0. **Impact:** 0. **Additional cooldown:** 0 s. **Channel:** None. **Resource:** None.
**Access:** `ExistingDefault`. **Source bindings:** `Wait`.

#### Quiet Signal — `Dani.Technique.QuietSignal`

**Current evidence: Source route.** Starts the QuietSignal emote; no native stealth modifier is assigned. [S3]

**Proposed rule.** Retain a silent gesture with 0 damage and 0 stealth-stat bonus.

**Budget:** 0. **Impact:** 0. **Additional cooldown:** 0 s. **Channel:** None. **Resource:** None.
**Access:** `ExistingDefault`. **Source bindings:** `QuietSignal`.

#### Shield Descent — `Dani.Technique.ShieldDive`

**Current evidence: Source route.** Airborne shield dive42, radius 2.3 m; currently creates a cylinder shield placeholder. [S3]

**Proposed rule.** Retain 42 Physical/30 Impact on landing, 6 s shared cooldown with Falling Edge; one eligible hit per target. Require an owned/equipped shield for the physical variant after proper shield integration; preserve the existing ability action with a nonshield fallback rather than deleting access.

**Budget:** 42 Physical base. **Impact:** 30. **Additional cooldown:** 6 s. **Channel:** Melee. **Resource:** None.
**Access:** `ExistingDefault`. **Source bindings:** `ShieldDive`.

#### Blade Flourish — `Dani.Technique.DaggerFlourish`

**Current evidence: Source route.** The enum route checks dual BladeStyle and starts a flourish emote; its name does not imply dual-dagger damage. [S3]

**Proposed rule.** Retain a0-damage flourish. Combat dagger flourish remains part of the separately normalized dagger attack family.

**Budget:** 0. **Impact:** 0. **Additional cooldown:** 0 s. **Channel:** None. **Resource:** None.
**Access:** `ExistingDefault`. **Source bindings:** `DaggerFlourish`.

#### Bow Balance — `Dani.Technique.BowBalance`

**Current evidence: Source route.** Bow-equipped balance animation only. [S3]

**Proposed rule.** Retain 0 damage and 0 accuracy bonus; the action is available whenever its existing bow condition is met.

**Budget:** 0. **Impact:** 0. **Additional cooldown:** 0 s. **Channel:** None. **Resource:** None.
**Access:** `ExistingDefault`. **Source bindings:** `BowBalance`.

#### Salute — `Dani.Technique.Salute`

**Current evidence: Source route.** Native salute emote. [S3]

**Proposed rule.** Retain 0 damage and no automatic faction-reputation change.

**Budget:** 0. **Impact:** 0. **Additional cooldown:** 0 s. **Channel:** None. **Resource:** None.
**Access:** `ExistingDefault`. **Source bindings:** `Salute`.

#### Celebrate — `Dani.Technique.Celebrate`

**Current evidence: Source route.** Native celebration can select the Capoeira routine. [S3]

**Proposed rule.** Retain expressive movement with 0 damage, 0 reward and no knowledge gate.

**Budget:** 0. **Impact:** 0. **Additional cooldown:** 0 s. **Channel:** None. **Resource:** None.
**Access:** `ExistingDefault`. **Source bindings:** `Celebrate`.

#### Resonant Channel — `Dani.Technique.Portal`

**Current evidence: Source route.** Native channel pulses12 every 0.42 s for up to 3.5 s at range 23.5 m/radius 1.7 m; ApplyAreaImpact currently routes it through Melee, not Magic. It is not a travel portal. [S3], [S4]

**Proposed rule.** Replace with 6 equal10-Arcane pulses over2.4 s, total 60 per target, total 18 Impact, at most4 enemies per pulse; 8 s cooldown. Route through Magic once, preserve cover checks and keep one cast token across the six pulses.

**Budget:** 60 total = 6 contacts/pulses with the declared total split among them. **Impact:** 18. **Additional cooldown:** 8 s. **Channel:** Magic. **Resource:** None.
**Additional limits:** duration 2.4 s; range 23.5 m.
**Access:** `ExistingDefault`. **Source bindings:** `Portal`.

#### Ward for Onyx — `Dani.Technique.Ward`

**Current evidence: Source route.** Native ward lasts10 s and multiplies incoming Onyx damage by 0.45; wing shield can additionally multiply by 0.25. [S4], [S13]

**Proposed rule.** Proposed ward reduces Onyx's incoming direct health damage by 20% for 8 s, cooldown 18 s, range 22.5 m; one ward instance refreshes only on a new paid cooldown. It does not heal, grant extra lives or strengthen Dani's armor.

**Budget:** 0. **Impact:** 0. **Additional cooldown:** 18 s. **Channel:** None. **Resource:** None.
**Additional limits:** duration 8 s; range 22.5 m.
**Access:** `ExistingDefault`. **Source bindings:** `Ward`.

#### Thrown Chime — `Dani.Technique.Distraction`

**Current evidence: Source route.** A thrown marker calls HearDistraction on sentries after a surface aim within 15.5 m. [S4]

**Proposed rule.** One sound stimulus at the marked point, 0 damage, 8 s cooldown. Only actors whose perception rules permit investigation respond; active boss attacks and protected scenes are unaffected.

**Budget:** 0. **Impact:** 0. **Additional cooldown:** 8 s. **Channel:** None. **Resource:** None.
**Additional limits:** range 15.5 m.
**Access:** `ExistingDefault`. **Source bindings:** `Distraction`.

#### Set and Recall — `Dani.Technique.PlantSword`

**Current evidence: Source route.** Dual blades can plant one sword on valid ground; recalling within 20 m deals34 along a0.7 m-radius path, with no explicit attribute scaling in that helper. [S4]

**Proposed rule.** Planting deals0; recalling deals1.40× katana damage and 1.00× Impact once per eligible target along the clear path, cooldown 6 s per complete plant/recall cycle. Snapshot the source weapon on plant and never replace the story sword.

**Budget:** 1.4 × item action damage. **Impact:** 1 × item Impact. **Additional cooldown:** 6 s. **Channel:** Melee. **Resource:** None.
**Additional limits:** range 20 m.
**Access:** `ExistingDefault`. **Source bindings:** `PlantSword`.

#### Closing Shadow — `Dani.Technique.Shadowstrike`

**Current evidence: Source route.** Marks an eligible target within 6.6 m, moves through swept collision and hits42 in a1.38 m area. [S4]

**Proposed rule.** Retain 42 Physical and 20 Impact, cooldown 7 s, on at most3 eligible enemies at the arrival point. It closes ground without teleporting through barriers or forcing boss relocation.

**Budget:** 42 Physical base. **Impact:** 20. **Additional cooldown:** 7 s. **Channel:** Melee. **Resource:** None.
**Additional limits:** range 6.6 m.
**Access:** `ExistingDefault`. **Source bindings:** `Shadowstrike`.

#### A Familiar Gesture — `Dani.Technique.CrewGesture`

**Current evidence: Source route.** Cycles four gestures and can greet an eligible crew sentry within 4.1 m. [S4]

**Proposed rule.** Retain contextual greeting, 0 damage, 0 combat command and 0 repeatable reward.

**Budget:** 0. **Impact:** 0. **Additional cooldown:** 0 s. **Channel:** None. **Resource:** None.
**Additional limits:** range 4.1 m.
**Access:** `ExistingDefault`. **Source bindings:** `CrewGesture`.

#### Rest by the Fire — `Dani.Technique.Camp`

**Current evidence: Source route.** Within3.4 m of a campfire, warm-hands is cosmetic; Shift+Camp calls RestoreAtCamp immediately, filling health and firearms. [S4], [S19]

**Proposed rule.** Preserve existing designated rest/refill service; target a3 s out-of-danger completion animation before committing restoration, cancel on damage. No currency, materials or repeated Mastery reward is granted.

**Budget:** 0. **Impact:** 0. **Additional cooldown:** 0 s. **Channel:** None. **Resource:** None.
**Additional limits:** duration 3 s; range 3.4 m.
**Access:** `ExistingDefault`. **Source bindings:** `Camp`.

#### Featherfall Brake — `Dani.Technique.AirBrake`

**Current evidence: Source route.** Airborne use below-140 cm/s vertical speed clamps descent to no faster than-190 cm/s once per fall. [S4]

**Proposed rule.** Retain the native once-per-airborne-sequence rule and movement values, 0 damage and 0 resource. Landing resets availability; equipment switching does not.

**Budget:** 0. **Impact:** 0. **Additional cooldown:** 0 s. **Channel:** None. **Resource:** One use per airborne sequence; restored by legitimate landing.
**Access:** `ExistingDefault`. **Source bindings:** `AirBrake`.

### 4.3 Dani: paired actions and executions

#### Double-leg Takedown — `Dani.Paired.Takedown`

**Current evidence: Source route.** Native paired sentry route: 46 fixed damage, 2.85 s duration, front positioning; compatible paired clips are required. [S10]

**Proposed rule.** Retain 46 fixed Physical damage once at the authored contact, shared 8 s paired-action cooldown, and approved ordinary-humanoid targets only. No weapon/Focus/reinforcement multiplier or boss auto-kill; releasing a restraint deals0 damage.

**Budget:** 46 Physical base. **Impact:** 0. **Additional cooldown:** 8 s. **Channel:** None. **Resource:** None.
**Additional limits:** duration 2.85 s.
**Access:** `ExistingDefault`. **Source bindings:** `Takedown`.

#### Shoulder Throw — `Dani.Paired.Throw`

**Current evidence: Source route.** Native paired sentry route: 48 fixed damage, 2.75 s duration, front positioning; compatible paired clips are required. [S10]

**Proposed rule.** Retain 48 fixed Physical damage once at the authored contact, shared 8 s paired-action cooldown, and approved ordinary-humanoid targets only. No weapon/Focus/reinforcement multiplier or boss auto-kill; releasing a restraint deals0 damage.

**Budget:** 48 Physical base. **Impact:** 0. **Additional cooldown:** 8 s. **Channel:** None. **Resource:** None.
**Additional limits:** duration 2.75 s.
**Access:** `ExistingDefault`. **Source bindings:** `Throw`.

#### Silent Takedown — `Dani.Paired.Stealth`

**Current evidence: Source route.** Native paired sentry route: 200 fixed damage, 2.95 s duration, rear positioning; compatible paired clips are required. [S10]

**Proposed rule.** Retain 200 fixed Physical damage once at the authored contact, shared 8 s paired-action cooldown, and approved ordinary-humanoid targets only. No weapon/Focus/reinforcement multiplier or boss auto-kill; releasing a restraint deals0 damage.

**Budget:** 200 Physical base. **Impact:** 0. **Additional cooldown:** 8 s. **Channel:** None. **Resource:** None.
**Additional limits:** duration 2.95 s.
**Access:** `ExistingDefault`. **Source bindings:** `Stealth`.

#### Dagger Takedown — `Dani.Paired.Brutal`

**Current evidence: Source route.** Native paired sentry route: 200 fixed damage, 2.45 s duration, rear positioning; compatible paired clips are required. [S10]

**Proposed rule.** Retain 200 fixed Physical damage once at the authored contact, shared 8 s paired-action cooldown, and approved ordinary-humanoid targets only. No weapon/Focus/reinforcement multiplier or boss auto-kill; releasing a restraint deals0 damage.

**Budget:** 200 Physical base. **Impact:** 0. **Additional cooldown:** 8 s. **Channel:** None. **Resource:** None.
**Additional limits:** duration 2.45 s.
**Access:** `ExistingDefault`. **Source bindings:** `Brutal`.

#### Subdue — `Dani.Paired.Subdue`

**Current evidence: Source route.** Native paired sentry route: 92 fixed damage, 4.2 s duration, rear positioning; compatible paired clips are required. [S10]

**Proposed rule.** Retain 92 fixed Physical damage once at the authored contact, shared 8 s paired-action cooldown, and approved ordinary-humanoid targets only. No weapon/Focus/reinforcement multiplier or boss auto-kill; releasing a restraint deals0 damage.

**Budget:** 92 Physical base. **Impact:** 0. **Additional cooldown:** 8 s. **Channel:** None. **Resource:** None.
**Additional limits:** duration 4.2 s.
**Access:** `ExistingDefault`. **Source bindings:** `Subdue`.

#### Guard Slam — `Dani.Paired.Slam`

**Current evidence: Source route.** Native paired sentry route: 57 fixed damage, 2.3 s duration, front positioning; compatible paired clips are required. [S10]

**Proposed rule.** Retain 57 fixed Physical damage once at the authored contact, shared 8 s paired-action cooldown, and approved ordinary-humanoid targets only. No weapon/Focus/reinforcement multiplier or boss auto-kill; releasing a restraint deals0 damage.

**Budget:** 57 Physical base. **Impact:** 0. **Additional cooldown:** 8 s. **Channel:** None. **Resource:** None.
**Additional limits:** duration 2.3 s.
**Access:** `ExistingDefault`. **Source bindings:** `Slam`.

#### Hold and Release — `Dani.Paired.Restrain`

**Current evidence: Source route.** Native paired sentry route: 0 fixed damage, 1.65 s duration, rear positioning; compatible paired clips are required. [S10]

**Proposed rule.** Retain 0 fixed Physical damage once at the authored contact, shared 8 s paired-action cooldown, and approved ordinary-humanoid targets only. No weapon/Focus/reinforcement multiplier or boss auto-kill; releasing a restraint deals0 damage.

**Budget:** 0 None base. **Impact:** 0. **Additional cooldown:** 8 s. **Channel:** None. **Resource:** None.
**Additional limits:** duration 1.65 s.
**Access:** `ExistingDefault`. **Source bindings:** `Restrain`.

#### Turning Throw — `Dani.Paired.FlyingThrow`

**Current evidence: Source route.** Native paired sentry route: 52 fixed damage, 2.9 s duration, front positioning; compatible paired clips are required. [S10]

**Proposed rule.** Retain 52 fixed Physical damage once at the authored contact, shared 8 s paired-action cooldown, and approved ordinary-humanoid targets only. No weapon/Focus/reinforcement multiplier or boss auto-kill; releasing a restraint deals0 damage.

**Budget:** 52 Physical base. **Impact:** 0. **Additional cooldown:** 8 s. **Channel:** None. **Resource:** None.
**Additional limits:** duration 2.9 s.
**Access:** `ExistingDefault`. **Source bindings:** `FlyingThrow`.

#### Close Tackle — `Dani.AuthoredPair`

**Current evidence: Source route.** Additional paired authored scenes use shove12, tackle36 or takedown46 and explicit guard-break damage. [S10]

**Proposed rule.** Retain the chosen12/36/46 fixed Physical action budget and 20 Impact; share the 8 s paired-action cooldown and the target compatibility checks.

**Budget:** Shove 12; Tackle 36; Takedown 46. **Impact:** 20. **Additional cooldown:** 8 s. **Channel:** None. **Resource:** None.
**Access:** `ExistingDefault`. **Source bindings:** `TryAuthoredPairedAction`.

#### Decisive Finish — `Dani.Execution`

**Current evidence: Source route.** Data-driven executions select compatible style/target skeletons and one fatal impact; auto selection requires the hit would already kill. Per-entry default cooldown 20 s. [S12], [S34], [S41]

**Proposed rule.** Preserve the fatal authorization on an already eligible ordinary target, one death/reward receipt and existing paired-scene safety. No finite HP damage stat, boss bypass or Shattered Oath finale substitution is assigned.

**Budget:** One authorized fatal event; no invented damage number. **Impact:** 0. **Additional cooldown:** 20 s. **Channel:** None. **Resource:** None.
**Access:** `ExistingDefault`. **Source bindings:** `Auto`, `Prompted`, `DoubleLegSlam`, `PalmStrikeCounter`, `NeckSnap`, `BoxingCounter`, `GroinKick`, `BoxingFinisher05`, `ShoulderThrow`, `CapoeiraCounter`, `PressUpThrow`.

### 4.4 Onyx: combat and defensive actions

#### Quick Bite — `Onyx.BiteFast`

**Current evidence: PIE evidence.** Tap bite; current native damage 30. [S13], [S33]

**Proposed rule.** Use 30 total Physical damage and 18 Impact per complete action. Keep the native contact geometry, deduplicate each authored contact and prohibit boss translation or repeated launch locks.

**Budget:** 30 Physical base. **Impact:** 18. **Additional cooldown:** 0 s. **Channel:** None. **Resource:** None.
**Access:** `ExistingDefault`. **Source bindings:** `Bite_Fast`.

#### Crushing Bite — `Onyx.BiteHeavy`

**Current evidence: Source route.** Hold bite at least 0.32 s; current native damage 75. [S13], [S33]

**Proposed rule.** Use 75 total Physical damage and 40 Impact per complete action. Keep the native contact geometry, deduplicate each authored contact and prohibit boss translation or repeated launch locks.

**Budget:** 75 Physical base. **Impact:** 40. **Additional cooldown:** 2.5 s. **Channel:** None. **Resource:** None.
**Access:** `ExistingDefault`. **Source bindings:** `Bite_Heavy`.

#### Threefold Bite — `Onyx.BiteCombo`

**Current evidence: PIE evidence.** Native scheduled contacts30+30+40; documented once per contact window in PIE. [S13], [S33]

**Proposed rule.** Use 100 total Physical damage and 45 Impact per complete action. Keep the native contact geometry, deduplicate each authored contact and prohibit boss translation or repeated launch locks.

**Budget:** 100 total = 30 + 30 + 40. **Impact:** 45. **Additional cooldown:** 4 s. **Channel:** None. **Resource:** None.
**Access:** `ExistingDefault`. **Source bindings:** `Bite_Combo`.

#### Raking Claw — `Onyx.Claw`

**Current evidence: Source route.** Alternating ground claw; current damage 40 with 2.6 m sphere centered3.3 m forward. [S13], [S33]

**Proposed rule.** Use 40 total Physical damage and 24 Impact per complete action. Keep the native contact geometry, deduplicate each authored contact and prohibit boss translation or repeated launch locks.

**Budget:** 40 Physical base. **Impact:** 24. **Additional cooldown:** 1.4 s. **Channel:** None. **Resource:** None.
**Access:** `ExistingDefault`. **Source bindings:** `Claw_Swipe_L`, `Claw_Swipe_R`.

#### Tail Reversal — `Onyx.Tail`

**Current evidence: Source route.** Native rear sweep50; center5.2 m behind and 3.3 m radius. [S13], [S33]

**Proposed rule.** Use 50 total Physical damage and 30 Impact per complete action. Keep the native contact geometry, deduplicate each authored contact and prohibit boss translation or repeated launch locks.

**Budget:** 50 Physical base. **Impact:** 30. **Additional cooldown:** 3.5 s. **Channel:** None. **Resource:** None.
**Access:** `ExistingDefault`. **Source bindings:** `Tail_Whip`.

#### Grounding Stomp — `Onyx.Stomp`

**Current evidence: Source route.** Native stomp45 within 4.8 m sphere centered1.5 m forward. [S13], [S33]

**Proposed rule.** Use 45 total Physical damage and 35 Impact per complete action. Keep the native contact geometry, deduplicate each authored contact and prohibit boss translation or repeated launch locks.

**Budget:** 45 Physical base. **Impact:** 35. **Additional cooldown:** 4 s. **Channel:** None. **Resource:** None.
**Access:** `ExistingDefault`. **Source bindings:** `Stomp`.

#### Wing Buffet — `Onyx.Wing`

**Current evidence: PIE evidence.** Native damage 15, wide6.2 m sphere and large physical impulse; PIE verified eligible nonphysics siege damage. [S13], [S33]

**Proposed rule.** Use 15 total Physical damage and 32 Impact per complete action. Keep the native contact geometry, deduplicate each authored contact and prohibit boss translation or repeated launch locks.

**Budget:** 15 Physical base. **Impact:** 32. **Additional cooldown:** 5 s. **Channel:** None. **Resource:** None.
**Access:** `ExistingDefault`. **Source bindings:** `Wing_Buffet`.

#### Pouncing Strike — `Onyx.Pounce`

**Current evidence: Source route.** Native pounce has one90-damage hit and a forward launch; its clip name does not prove a persistent pin system. [S13], [S33]

**Proposed rule.** Use 90 total Physical damage and 45 Impact per complete action. Keep the native contact geometry, deduplicate each authored contact and prohibit boss translation or repeated launch locks.

**Budget:** 90 Physical base. **Impact:** 45. **Additional cooldown:** 8 s. **Channel:** None. **Resource:** None.
**Access:** `ExistingDefault`. **Source bindings:** `Pounce_Pin`.

#### Driving Charge — `Onyx.Charge`

**Current evidence: Source route.** Native charge damage 60, speed scale2.2 and one scheduled hit. [S13], [S33]

**Proposed rule.** Use 60 total Physical damage and 36 Impact per complete action. Keep the native contact geometry, deduplicate each authored contact and prohibit boss translation or repeated launch locks.

**Budget:** 60 Physical base. **Impact:** 36. **Additional cooldown:** 6 s. **Channel:** None. **Resource:** None.
**Access:** `ExistingDefault`. **Source bindings:** `Charge`.

#### Swoop Bite — `Onyx.Swoop`

**Current evidence: Source route.** Fast-flight bite60; hover variant instead selects claw45. [S13], [S33]

**Proposed rule.** Use 60 total Physical damage and 32 Impact per complete action. Keep the native contact geometry, deduplicate each authored contact and prohibit boss translation or repeated launch locks.

**Budget:** 60 Physical base. **Impact:** 32. **Additional cooldown:** 4 s. **Channel:** None. **Resource:** None.
**Access:** `ExistingDefault`. **Source bindings:** `Swoop_Bite`.

#### Hover Claw — `Onyx.HoverClaw`

**Current evidence: Source route.** Hover/flying claw native damage 45. [S13], [S33]

**Proposed rule.** Use 45 total Physical damage and 26 Impact per complete action. Keep the native contact geometry, deduplicate each authored contact and prohibit boss translation or repeated launch locks.

**Budget:** 45 Physical base. **Impact:** 26. **Additional cooldown:** 2 s. **Channel:** None. **Resource:** None.
**Access:** `ExistingDefault`. **Source bindings:** `Hover_Claw`.

#### Onyx's Flame — `Onyx.Breath`

**Current evidence: Source route.** Ground and flight breath apply 25 Fire DPS on0.1 s hit checks; native burning adds 8 DPS and refreshes/spreads separately. Native hold has no authored maximum session in this path. [S13], [S14], [S15], [S31], [S32]

**Proposed rule.** Proposed session:25 Fire DPS for at most3 s, maximum 75 direct damage per target, total 24 Impact, 6 s recovery cooldown after flame ends. Cap at 6 eligible targets and apply at most24 Burn buildup to the first eligible target across the whole session; use canonical Burn, not the legacy actor-burn component.

**Budget:** 25 DPS; maximum 75 per target/session. **Impact:** 24. **Additional cooldown:** 6 s. **Channel:** None. **Resource:** None.
**Additional limits:** duration 3 s; range 11 m; status buildup {"Burn": 24, "scope": "first_target_per_session"}.
**Access:** `ExistingDefault`. **Source bindings:** `Fire_Start`, `Fire_Loop`, `Fire_End`, `FlyFireLoop`.

#### Sweeping Flame — `Onyx.FireSweep`

**Current evidence: Source route.** Fire_Sweep turns on the same breath emitter from 0.9 s until0.7 s before clip end; damage depends on actual exposure. [S13], [S14], [S15]

**Proposed rule.** Use the same25 DPS with a2 s maximum damaging window, 50 total direct damage and 20 Impact per target; share the breath family6 s recovery. Burn buildup20 total to the first target per sweep; never clone one full budget per visual flame particle.

**Budget:** 25 DPS; maximum 50 per target/session. **Impact:** 20. **Additional cooldown:** 6 s. **Channel:** None. **Resource:** None.
**Additional limits:** duration 2 s; range 11 m; status buildup {"Burn": 20, "scope": "first_target_per_session"}.
**Access:** `ExistingDefault`. **Source bindings:** `Fire_Sweep`.

#### Cinder Spit — `Onyx.Fireball`

**Current evidence: Source route.** Ground Fireball emits breath only from 42–58% of the clip; Hover_Fireball uses 45–60%. There is no separate ballistic fireball in this route. [S13], [S14]

**Proposed rule.** Keep the existing short emitter and budget30 Fire damage/16 Impact once per target in its pulse, cooldown 4 s shared by ground/air versions. Burn buildup20 to the first target only; a detached projectile is a later optional VFX/gameplay change.

**Budget:** 30 Fire base. **Impact:** 16. **Additional cooldown:** 4 s. **Channel:** None. **Resource:** None.
**Additional limits:** range 11 m; status buildup {"Burn": 20, "scope": "first_target_per_action"}.
**Access:** `ExistingDefault`. **Source bindings:** `Fireball`, `Hover_Fireball`.

#### Folded Wing Guard — `Onyx.WingShield`

**Current evidence: Source route.** Held Wing_Shield currently multiplies all incoming damage by 0.25 in React, without a directional check. [S13]

**Proposed rule.** Retain 75% reduction only for correctly facing guardable direct hits after an explicit facing check; hold maximum 4 s and recovery3 s. Onyx posture capacity/break response is deferred; this guard grants no posture refill, and mounting or swapping never clears its hold limit/cooldown. It does not block rear hits, status ticks, lava or other unguardable hazards.

**Budget:** 0. **Impact:** 0. **Additional cooldown:** 3 s. **Channel:** None. **Resource:** None.
**Additional limits:** duration 4 s.
**Access:** `ExistingDefault`. **Source bindings:** `Wing_Shield`.

#### Ground Sidestep — `Onyx.GroundDodge`

**Current evidence: Source route.** Dodge_L/R launches laterally using450 cm target distance plus 320 cm/s upward speed. [S13], [S42]

**Proposed rule.** Retain native movement and collision; 1.5 s reuse cooldown. No damage, added invulnerability or automatic dodge reward is implied.

**Budget:** 0. **Impact:** 0. **Additional cooldown:** 1.5 s. **Channel:** None. **Resource:** None.
**Access:** `ExistingDefault`. **Source bindings:** `Dodge_L`, `Dodge_R`.

#### Bank Clear — `Onyx.AirEvade`

**Current evidence: Source route.** Fly_Evade_L/R performs a flying evade route. [S13]

**Proposed rule.** Retain flight trajectory with 2 s reuse cooldown and 0 damage. It shares no arbitrary invulnerability with an aerobatic animation.

**Budget:** 0. **Impact:** 0. **Additional cooldown:** 2 s. **Channel:** None. **Resource:** None.
**Access:** `ExistingDefault`. **Source bindings:** `Fly_Evade_L`, `Fly_Evade_R`.

### 4.5 Traversal, utility and companionship

#### Guiding Hand — `Dani.Force`

**Current evidence: Source route.** Native/plugin psychokinesis grabs a physics prop within 17 m and releases with an impulse; the adapter assigns no fixed impact damage. [S19]

**Proposed rule.** Retain object handling with 0 guaranteed damage. If combat prop damage is later enabled, use one explicit20-Physical/12-Impact hit per released approved prop and a4 s launch cooldown; do not turn arbitrary mass or velocity into unbounded boss damage.

**Budget:** 0. **Impact:** 0. **Additional cooldown:** 0 s. **Channel:** None. **Resource:** None.
**Access:** `ExistingDefault`. **Source bindings:** `BeginForce`, `EndForce`.

#### Roar — `Onyx.Roar`

**Current evidence: Source route.** Native input selects a Plain/Flight action clip; no damage, fear, taunt threat or rage multiplier is assigned. [S13]

**Proposed rule.** Retain this expressive action with 0 damage and 0 combat buff. Any future enemy attention response must be an explicitly authored optional command.

**Budget:** 0. **Impact:** 0. **Additional cooldown:** 0 s. **Channel:** None. **Resource:** None.
**Access:** `ExistingDefault`. **Source bindings:** `Roar`.

#### Rising Roar — `Onyx.Roar_Rage`

**Current evidence: Source route.** Native input selects a Plain/Flight action clip; no damage, fear, taunt threat or rage multiplier is assigned. [S13]

**Proposed rule.** Retain this expressive action with 0 damage and 0 combat buff. Any future enemy attention response must be an explicitly authored optional command.

**Budget:** 0. **Impact:** 0. **Additional cooldown:** 0 s. **Channel:** None. **Resource:** None.
**Access:** `ExistingDefault`. **Source bindings:** `Roar_Rage`.

#### Sky Call — `Onyx.Hover_Roar`

**Current evidence: Source route.** Native input selects a Plain/Flight action clip; no damage, fear, taunt threat or rage multiplier is assigned. [S13]

**Proposed rule.** Retain this expressive action with 0 damage and 0 combat buff. Any future enemy attention response must be an explicitly authored optional command.

**Budget:** 0. **Impact:** 0. **Additional cooldown:** 0 s. **Channel:** None. **Resource:** None.
**Access:** `ExistingDefault`. **Source bindings:** `Hover_Roar`.

#### Defiant Display — `Onyx.Taunt`

**Current evidence: Source route.** Native input selects a Plain/Flight action clip; no damage, fear, taunt threat or rage multiplier is assigned. [S13]

**Proposed rule.** Retain this expressive action with 0 damage and 0 combat buff. Any future enemy attention response must be an explicitly authored optional command.

**Budget:** 0. **Impact:** 0. **Additional cooldown:** 0 s. **Channel:** None. **Resource:** None.
**Access:** `ExistingDefault`. **Source bindings:** `Taunt`.

#### Travel on Foot — `Dani.Locomotion`

**Current evidence: Source route.** Walk/run/sprint, sneak, crawl, skip and unarmed-style locomotion have native action/context routes. [S1], [S2], [S35]

**Proposed rule.** Retain current access, geometry checks and movement calibration. Assign0 direct damage, 0 progression cost and no automatic combat benefit to these movement animations.

**Budget:** 0. **Impact:** 0. **Additional cooldown:** 0 s. **Channel:** None. **Resource:** None.
**Access:** `ExistingDefault`. **Source bindings:** `SetSprinting`, `SetSneaking`, `ToggleCrawl`, `SetSkipping`.

#### Read the Ground — `Dani.Traversal`

**Current evidence: Source route.** Vault, ledge grab/hold/shimmy/hop/climb/drop and directional traversal use native geometry checks. [S40], [S5]

**Proposed rule.** Retain current access, geometry checks and movement calibration. Assign0 direct damage, 0 progression cost and no automatic combat benefit to these movement animations.

**Budget:** 0. **Impact:** 0. **Additional cooldown:** 0 s. **Channel:** None. **Resource:** None.
**Access:** `ExistingDefault`. **Source bindings:** `TryTraversal`, `TryClimbDown`, `TryTraversalJump`, `TryTraversalDrop`.

#### Rope and Swing — `Dani.Rope`

**Current evidence: Source route.** Native tagged swing ropes and installed DynamicRope capture/pull/release are separate systems. [S36], [S5]

**Proposed rule.** Retain current access, geometry checks and movement calibration. Assign0 direct damage, 0 progression cost and no automatic combat benefit to these movement animations.

**Budget:** 0. **Impact:** 0. **Additional cooldown:** 0 s. **Channel:** None. **Resource:** None.
**Access:** `ExistingDefault`. **Source bindings:** `RopeSwing`, `ToggleDynamicRope`, `SetDynamicRopePull`.

#### Leave the Saddle — `Dani.Aerial`

**Current evidence: Source route.** Native aerial dismount, aerial roll/landing recovery, grapple kickoff and air-brake paths are separately constrained. [S44], [S2], [S3]

**Proposed rule.** Retain current access, geometry checks and movement calibration. Assign0 direct damage, 0 progression cost and no automatic combat benefit to these movement animations.

**Budget:** 0. **Impact:** 0. **Additional cooldown:** 0 s. **Channel:** None. **Resource:** None.
**Access:** `ExistingDefault`. **Source bindings:** `AerialDismount`, `LandingRoll`, `LandingDraw`, `KickOffGrapple`.

#### Cross the Water — `Dani.Swim`

**Current evidence: Source route.** Native swim idle/forward/left/right animation routes and water movement. [S1], [S5]

**Proposed rule.** Retain current access, geometry checks and movement calibration. Assign0 direct damage, 0 progression cost and no automatic combat benefit to these movement animations.

**Budget:** 0. **Impact:** 0. **Additional cooldown:** 0 s. **Channel:** None. **Resource:** None.
**Access:** `ExistingDefault`. **Source bindings:** `SwimIdle`, `SwimForward`, `SwimLeft`, `SwimRight`.

#### Take Wing — `Onyx.Takeoff`

**Current evidence: Source route.** Ground/water takeoff, hover, controlled landing and cliff launch have native movement routes. [S14], [S15], [S18]

**Proposed rule.** Retain current access, geometry checks and movement calibration. Assign0 direct damage, 0 progression cost and no automatic combat benefit to these movement animations.

**Budget:** 0. **Impact:** 0. **Additional cooldown:** 0 s. **Channel:** None. **Resource:** None.
**Access:** `ExistingDefault`. **Source bindings:** `TryTakeOff`, `Land_Hard`, `Land_Dive`, `Cliff_Launch`.

#### Ride the Air — `Onyx.Flight`

**Current evidence: Source route.** Flight, fast start, boost, air brake, bank and snap-turn are native movement actions. [S13], [S14], [S15]

**Proposed rule.** Retain current access, geometry checks and movement calibration. Assign0 direct damage, 0 progression cost and no automatic combat benefit to these movement animations.

**Budget:** 0. **Impact:** 0. **Additional cooldown:** 0 s. **Channel:** None. **Resource:** None.
**Access:** `ExistingDefault`. **Source bindings:** `Fly_Fast_Start`, `Fly_Boost`, `Fly_AirBrake`, `Fly_SnapTurn_L`, `Fly_SnapTurn_R`, `Fly_HardTurn_L`, `Fly_HardTurn_R`.

#### Move Together — `Onyx.GroundTravel`

**Current evidence: Source route.** Ground stalk/back-up/strafe/leap, turns, ledge climb and perch are native. [S13], [S42]

**Proposed rule.** Retain current access, geometry checks and movement calibration. Assign0 direct damage, 0 progression cost and no automatic combat benefit to these movement animations.

**Budget:** 0. **Impact:** 0. **Additional cooldown:** 0 s. **Channel:** None. **Resource:** None.
**Access:** `ExistingDefault`. **Source bindings:** `Stalk`, `Walk_Back`, `Strafe_L`, `Strafe_R`, `Leap`, `Climb_Up`, `Perch`.

#### Beneath the Surface — `Onyx.WaterTravel`

**Current evidence: Source route.** Native high dive, plunge, underwater propulsion, surface/resurface/wade transition, brake and pivot. [S16], [S18]

**Proposed rule.** Retain current access, geometry checks and movement calibration. Assign0 direct damage, 0 progression cost and no automatic combat benefit to these movement animations.

**Budget:** 0. **Impact:** 0. **Additional cooldown:** 0 s. **Channel:** None. **Resource:** None.
**Access:** `ExistingDefault`. **Source bindings:** `Swim_Stroke`, `Swim_Glide`, `Swim_Surface`, `Swim_Resurface`, `Swim_ToWade`, `Wade_ToSwim`, `Swim_Brake`, `Swim_Pivot_L`, `Swim_Pivot_R`.

#### Inside Loop — `Onyx.Trick.Loop`

**Current evidence: Source route.** Full vertical loop; duration 2π×LoopRadius/max(TrickSpeed×0.85, 1). [S14], [S16], [S29]

**Proposed rule.** Retain the native flight phase and clearance prerequisites, 0 damage and no purchased unlock. Successful aerobatics can satisfy one-time optional bond drills but cannot be farmed for currency.

**Budget:** 0. **Impact:** 0. **Additional cooldown:** 0 s. **Channel:** None. **Resource:** None.
**Access:** `ExistingDefault`. **Source bindings:** `Loop`.

#### Aileron Roll — `Onyx.Trick.AileronRoll`

**Current evidence: Source route.** Straight-axis roll; native target 0.9 s. [S14], [S16], [S29]

**Proposed rule.** Retain the native flight phase and clearance prerequisites, 0 damage and no purchased unlock. Successful aerobatics can satisfy one-time optional bond drills but cannot be farmed for currency.

**Budget:** 0. **Impact:** 0. **Additional cooldown:** 0 s. **Channel:** None. **Resource:** None.
**Access:** `ExistingDefault`. **Source bindings:** `AileronRoll`.

#### Barrel Roll — `Onyx.Trick.BarrelRoll`

**Current evidence: Source route.** Corkscrew path; native target 2.4 s. [S14], [S16], [S29]

**Proposed rule.** Retain the native flight phase and clearance prerequisites, 0 damage and no purchased unlock. Successful aerobatics can satisfy one-time optional bond drills but cannot be farmed for currency.

**Budget:** 0. **Impact:** 0. **Additional cooldown:** 0 s. **Channel:** None. **Resource:** None.
**Access:** `ExistingDefault`. **Source bindings:** `BarrelRoll`.

#### Climbing Reversal — `Onyx.Trick.Immelmann`

**Current evidence: Source route.** Half loop plus half roll; native durationπ×R/v+0.8 s. [S14], [S16], [S29]

**Proposed rule.** Retain the native flight phase and clearance prerequisites, 0 damage and no purchased unlock. Successful aerobatics can satisfy one-time optional bond drills but cannot be farmed for currency.

**Budget:** 0. **Impact:** 0. **Additional cooldown:** 0 s. **Channel:** None. **Resource:** None.
**Access:** `ExistingDefault`. **Source bindings:** `Immelmann`.

#### Descending Reversal — `Onyx.Trick.SplitS`

**Current evidence: Source route.** Half roll into downward half loop; native minimum clearance32 m. [S14], [S16], [S29]

**Proposed rule.** Retain the native flight phase and clearance prerequisites, 0 damage and no purchased unlock. Successful aerobatics can satisfy one-time optional bond drills but cannot be farmed for currency.

**Budget:** 0. **Impact:** 0. **Additional cooldown:** 0 s. **Channel:** None. **Resource:** None.
**Access:** `ExistingDefault`. **Source bindings:** `SplitS`.

#### Stall Turn — `Onyx.Trick.Hammerhead`

**Current evidence: Source route.** Climb/pivot/dive reversal; native 4.2 s and minimum clearance32 m. [S14], [S16], [S29]

**Proposed rule.** Retain the native flight phase and clearance prerequisites, 0 damage and no purchased unlock. Successful aerobatics can satisfy one-time optional bond drills but cannot be farmed for currency.

**Budget:** 0. **Impact:** 0. **Additional cooldown:** 0 s. **Channel:** None. **Resource:** None.
**Access:** `ExistingDefault`. **Source bindings:** `Hammerhead`.

#### Carry in the Talons — `Onyx.Talons`

**Current evidence: Source route.** Native talons carry a size-qualified actor and drop/throw it with flight velocity; native selection lacks an explicit boss/resident/story exclusion. No guaranteed drop-damage stat is authored. [S17]

**Proposed rule.** Require explicit CarryEligible tagging, exclude all bosses, residents and protected objects, and retain a safe restore of collision/mobility on every release. Assign0 guaranteed damage; only separately authored prop impacts may hurt enemies.

**Budget:** 0. **Impact:** 0. **Additional cooldown:** 0 s. **Channel:** None. **Resource:** None.
**Access:** `ExistingDefault`. **Source bindings:** `ToggleTalons`, `GrabNearest`, `DropHeld`.

#### Catch a Fish — `Onyx.Fish`

**Current evidence: Source route.** Underwater Z selects left/right catch animation and calls the school/group capture method within 4.2 m and clear sight. [S18]

**Proposed rule.** Retain the existing fish interaction with 0 combat damage and 0 bounty. It neither spends nor generates reinforcement materials.

**Budget:** 0. **Impact:** 0. **Additional cooldown:** 0 s. **Channel:** None. **Resource:** None.
**Access:** `ExistingDefault`. **Source bindings:** `Swim_CatchFish_L`, `Swim_CatchFish_R`.

#### Rest and Recover — `Onyx.Rest`

**Current evidence: Source route.** Native lie-down/sleep/rest-with-rider; watering-trough service restores health toMaxHealth. Native downing revives after 6 s; broader unload/load recovery remains an open validation item. [S13], [S42], [S33]

**Proposed rule.** Preserve the bond and existing recovery paths; no sacrifice, permadeath upgrade or currency fee. Combat downing is not a repeatable mastery source; health is read from actual runtimeMaxHealth.

**Budget:** 0. **Impact:** 0. **Additional cooldown:** 0 s. **Channel:** None. **Resource:** None.
**Access:** `ExistingDefault`. **Source bindings:** `Lie_Down`, `Sleep`, `Rest_WithRider`, `Get_Up`, `RestAtWateringTrough`.

#### Small Moments — `Onyx.Companion`

**Current evidence: Source route.** Bow, Nuzzle, Happy, Eat, Drink, Check_Rider, Scratch, Yawn and Shake_Off are routed personality/passive clips. [S13], [S18]

**Proposed rule.** Retain these interactions and 0 mechanical damage/buff/reward. Bond progression records a finite authored shared moment, not repetitive petting or feeding.

**Budget:** 0. **Impact:** 0. **Additional cooldown:** 0 s. **Channel:** None. **Resource:** None.
**Access:** `ExistingDefault`. **Source bindings:** `Bow`, `Nuzzle`, `Happy`, `Eat`, `Drink`, `Check_Rider`, `Scratch`, `Yawn`, `Shake_Off`.

#### Keep the Catch — `Dani.Fishing`

**Current evidence: Source route.** Fishing has equip/cast/wait/bite/reel/land/lost/stow phases; a successful land adds 1 FreshFish if inventory accepts it. [S1], [S2]

**Proposed rule.** Retain all phases and the single accepted-item award; cancel/full-bag/reload cannot duplicate a catch. No combat damage or kill bounty.

**Budget:** 0. **Impact:** 0. **Additional cooldown:** 0 s. **Channel:** None. **Resource:** None.
**Access:** `ExistingDefault`. **Source bindings:** `Idle`, `Equipping`, `Casting`, `Waiting`, `Bite`, `Reeling`, `Landing`, `Lost`, `Stowing`.

#### Provision the Journey — `Dani.Homestead`

**Current evidence: Source route.** Timber gathering, planting/watering/harvesting, cooking/drying/smoking, building, storage, milking and wheelbarrow actions are source-defined. [S21], [S48]

**Proposed rule.** Keep the current finite inventory transactions and recipe quantities documented in this package. These support actions have 0 combat damage and no repeatable Mastery payout.

**Budget:** 0. **Impact:** 0. **Additional cooldown:** 0 s. **Channel:** None. **Resource:** None.
**Access:** `ExistingDefault`. **Source bindings:** `Build`, `Plant`, `Water`, `Harvest`, `Process`, `Store`, `Milk`, `Wheelbarrow`.

#### Hands at Work — `Dani.WorldUse`

**Current evidence: Source route.** Door/lever/torch inspection, carrying/setting/throwing crates, furniture, crop actions and context interactions have native routes. [S5], [S39]

**Proposed rule.** Retain their world effects and 0 guaranteed combat damage. Any crate-impact attack must use an explicit released-prop damage definition, not unbounded physics.

**Budget:** 0. **Impact:** 0. **Additional cooldown:** 0 s. **Channel:** None. **Resource:** None.
**Access:** `ExistingDefault`. **Source bindings:** `Door`, `Lever`, `TorchInspect`, `CrateLift`, `CratePlace`, `CrateThrow`, `Furniture`.

#### Quiet Smoke — `Dani.Cannabis`

**Current evidence: Source route.** CuredCannabis consumes 1 item per 10-puff joint with persistent lit state; no healing effect is defined. [S21]

**Proposed rule.** Retain the existing optional presentation interaction, no combat stat bonus or progression gate, and no conversion into a cure or combat currency.

**Budget:** 0. **Impact:** 0. **Additional cooldown:** 0 s. **Channel:** None. **Resource:** None.
**Access:** `ExistingDefault`. **Source bindings:** `StartSmokingCannabis`, `ConsumeCannabisPuff`.

### 4.6 Preview boundary

#### Animation Library Preview — `Preview.AnimationLibrary`

**Current evidence: Preview only.** PlayCatalogAnimation enters CatalogMotion; previews can display props but do not authorize ordinary attack damage. Only explicit gameplay role bindings route clips into mechanics. [S30], [S46]

**Proposed rule.** Previewed clips remain noncombat until bound to a reviewed gameplay role and its existing action budget. Never market an imported animation, duplicate hammer take or execution pilot as a new working skill.

**Budget:** 0. **Impact:** 0. **Additional cooldown:** 0 s. **Channel:** None. **Resource:** None.
**Access:** `ExistingDefault`. **Source bindings:** `CatalogMotion`, `WeaponPackMotion`, `MixamoMotion`.

### 4.7 Eight optional sidegrades

#### Cinder Sigil — `Optional.CinderSigil`

**Current evidence: New proposal.** No native spell variant registry or typed version is claimed; new data/gameplay proposal. [S3], [S37]

**Proposed rule.** Replace Ground Sigil's one cast with 30 Fire direct damage and 10 Impact in the same2.1 m area; at most4 eligible enemies. Apply 20 Burn buildup to the first eligible target only.

**Budget:** 30 Fire base. **Impact:** 10. **Additional cooldown:** 3.5 s. **Channel:** Magic. **Resource:** None.
**Additional limits:** status buildup {"Burn": 20, "scope": "first_target_per_cast"}.
**Access:** `Practice.CastingControl`. **Source bindings:** .

#### Rime Sigil — `Optional.RimeSigil`

**Current evidence: New proposal.** No native spell variant registry or typed version is claimed; new data/gameplay proposal. [S3], [S37]

**Proposed rule.** Replace Ground Sigil's one cast with 26 Frost direct damage and 14 Impact in the same2.1 m area; at most4 eligible enemies. Apply 20 Frost buildup to the first eligible target only.

**Budget:** 26 Frost base. **Impact:** 14. **Additional cooldown:** 3.5 s. **Channel:** Magic. **Resource:** None.
**Additional limits:** status buildup {"Frost": 20, "scope": "first_target_per_cast"}.
**Access:** `Practice.CastingControl`. **Source bindings:** .

#### Storm Sigil — `Optional.StormSigil`

**Current evidence: New proposal.** No native spell variant registry or typed version is claimed; new data/gameplay proposal. [S3], [S37]

**Proposed rule.** Replace Ground Sigil's one cast with 28 Storm direct damage and 20 Impact in the same2.1 m area; at most4 eligible enemies. Apply no automatic status.

**Budget:** 28 Storm base. **Impact:** 20. **Additional cooldown:** 3.5 s. **Channel:** Magic. **Resource:** None.
**Access:** `Practice.CastAndMove`. **Source bindings:** .

#### Venom Sigil — `Optional.VenomSigil`

**Current evidence: New proposal.** No native spell variant registry or typed version is claimed; new data/gameplay proposal. [S3], [S37]

**Proposed rule.** Replace Ground Sigil's one cast with 24 Venom direct damage and 10 Impact in the same2.1 m area; at most4 eligible enemies. Apply 24 Venom buildup to the first eligible target only.

**Budget:** 24 Venom base. **Impact:** 10. **Additional cooldown:** 4 s. **Channel:** Magic. **Resource:** None.
**Additional limits:** status buildup {"Venom": 24, "scope": "first_target_per_cast"}.
**Access:** `Practice.CastAndMove`. **Source bindings:** .

#### Narrow Flame — `Optional.NarrowFlame`

**Current evidence: New proposal.** New optional breath-shape sidegrade; the native broad flame remains accessible. [S14], [S37]

**Proposed rule.** Focus the breath to 0.50 m hit radius and 10 m reach:35 Fire DPS for at most2 s, 70 direct damage and 18 Impact total, 16 Burn buildup to first target; share6 s breath recovery with the standard breath.

**Budget:** 35 DPS; maximum 70 per target/session. **Impact:** 18. **Additional cooldown:** 6 s. **Channel:** None. **Resource:** None.
**Additional limits:** duration 2 s; range 10 m; status buildup {"Burn": 16, "scope": "first_target_per_session"}.
**Access:** `Bond.FirstCircuit`. **Source bindings:** .

#### Clearing Wings — `Optional.ClearingWings`

**Current evidence: New proposal.** New optional Wing Buffet sidegrade; no new animation is required. [S13], [S37]

**Proposed rule.** Trade direct damage for pressure:10 Physical damage and 40 Impact to eligible targets in the existing buffet geometry, cooldown 6 s. Ordinary eligible enemies may be displaced at most1 m; bosses receive the listed health damage and Impact without displacement.

**Budget:** 10 Physical base. **Impact:** 40. **Additional cooldown:** 6 s. **Channel:** None. **Resource:** None.
**Access:** `Bond.HeldTheLine`. **Source bindings:** .

#### Measured Recall — `Optional.MeasuredRecall`

**Current evidence: New proposal.** New optional sword-plant return sidegrade; baseline plant/recall remains accessible. [S4], [S37]

**Proposed rule.** Recall a planted katana with 1.10× weapon damage and 1.40× weapon Impact, cooldown 6 s; one hit per eligible target. This replaces the standard return coefficients for that cast and does not increase path radius.

**Budget:** 1.1 × item action damage. **Impact:** 1.4 × item Impact. **Additional cooldown:** 6 s. **Channel:** Melee. **Resource:** None.
**Access:** `Practice.WeaponControl`. **Source bindings:** .

#### Clear Chime — `Optional.ClearChime`

**Current evidence: New proposal.** New optional distraction refinement. [S4]

**Proposed rule.** Place a distraction at up to 18 m, cooldown 10 s, 0 damage. The stimulus lasts2 s longer for actors already permitted to investigate, never overrides combat/boss state and uses the same single-stimulus token.

**Budget:** 0. **Impact:** 0. **Additional cooldown:** 10 s. **Channel:** None. **Resource:** None.
**Additional limits:** range 18 m.
**Access:** `Practice.Approach`. **Source bindings:** .

## 5. Progression without lost knowledge

Dani is 21 with full ancestral knowledge. Progress measures practiced execution, coordination with Onyx and access to maintained equipment; it never teaches her forgotten ancestry.

### The two existing pools

| Pool | Evidence | Proposal |
| --- | --- | --- |
| Trade credits | `UScalebornOathProgress.TradeCredits` starts at 2; `AwardTradeCredit` increments by one and stops at 999. [S24], [S23] | Keep the field and 999 cap. Spend on goods, optional commissions and reinforcement. |
| Upgrade currency → UI label “Mastery” | Snapshot stores `UpgradeCurrency` and `UpgradeCost`; native defeat path awards 50 via the installed leveling component. The price is supplied by plugin `neededupgradecurrnecy`. [S25], [S19] | Mastery is a proposed display alias for this same pool, never a third currency. Use only for optional attribute improvement. |

For an **AuthoredV1 new campaign only**, the next supported +1 channel-attribute purchase costs `60 + 10 × N`, where N is the number of completed attribute purchases in this economy version. First prices: 60, 70, 80, 90, 100. Apply this to verified Melee/Ranged/Magic mappings; avoid guessed vendor labels. Damage benefits cap at effective attribute 35 under the existing curve, so block a purchase that would grant no supported effect. Preserve previously saved values above 35. Other health/utility attribute effects are outside this price proposal and keep their current policy. [S19], [S25]

Old saves use **LegacyCompatible**: preserve the saved attributes, Level, UpgradeCurrency and UpgradeCost and the plugin’s existing upgrade-price behavior. The new optional reinforcement/cure prices can coexist with that mode. No migration silently converts prices, re-awards old enemies or re-locks a base technique.

### Optional practice and bond milestones

| Milestone ID | Finite requirement | New sidegrades | Cost / payout |
| --- | --- | --- | --- |
| Practice.CastingControl | Finish one optional safe drill: hit three designated targets with Ground Sigil and complete one grounded Hover Pulse. Training hits give no bounty. | Optional.CinderSigil, Optional.RimeSigil | 0 Mastery / 0 Mastery |
| Practice.CastAndMove | Finish an optional casting-and-evade drill with four validated casts and two completed evades; no main-story gate. | Optional.StormSigil, Optional.VenomSigil | 0 Mastery / 0 Mastery |
| Practice.WeaponControl | Complete one plant/recall drill and one single/twin style normalization demonstration at an ordinary practice space. | Optional.MeasuredRecall | 0 Mastery / 0 Mastery |
| Practice.Approach | Complete an optional marked approach exercise using a distraction and a clear escape route; no resident is used as a combat target. | Optional.ClearChime | 0 Mastery / 0 Mastery |
| Bond.FirstCircuit | Complete one optional shared flight circuit and an authored Dani/Onyx rest exchange. Flight and default breath are already available. | Optional.NarrowFlame | 0 Mastery / 0 Mastery |
| Bond.HeldTheLine | Complete one optional joint drill alternating one ward and one Onyx buffet, followed by an authored check-in. Ward and buffet remain available beforehand. | Optional.ClearingWings | 0 Mastery / 0 Mastery |

Bond is a set of finite authored milestone flags, not a spendable currency, hunger meter or petting grind. Dani and Onyx both survive with their bond intact. No bond rank increases raw HP/damage in this pass.

A player may complete these new optional exercises in either a new or migrated campaign. Success records a milestone once. Failure, replaying the drill, petting Onyx or repeatedly striking a dummy generates no currency. The four typed sigils change a known action’s handling; they do not create new ancestry, forgotten spell schools or revelations Dani lacked.

## 6. Bounty classes and exactly-once rewards

These stable IDs are the integration contract for enemy and quest data. In AuthoredV1 they **replace the native award for the same event**. An ordinary enemy does not pay 50 native currency plus 8 proposed Mastery. A native +1 trade-credit completion does not also receive the entire proposed class for that same completion. Distinct completed activities may each own a receipt: an enemy defeat, a cave objective, and a newly authored civic branch are different events. [S19], [S23], [S27], [S47]

| Class ID | Mastery | Trade credits | Materials | Receipt / repeat rule |
| --- | --- | --- | --- | --- |
| Bounty.None | 0 | 0 | None | No payout for friendly actors, fish, props, training dummies or previews. |
| Bounty.Ordinary | 8 | 0 | None | Once per authoritative hostileSpawnId+lifeGeneration; persistent actors cannot pay again on streaming/load. |
| Bounty.Elite | 24 | 0 | None | Same once-per-life receipt; no simultaneous Ordinary payout. |
| Bounty.CampLeader | 40 | 4 | IronStock × 3 | One first-clear receipt per camp; any authorized fresh respawn uses Elite only, not this first-clear award. |
| Bounty.ShardGuardian | 160 | 8 | IronStock × 4 | One receipt per Oath gate; shard delivery remains independent and must not fail for economy capacity. |
| Bounty.OptionalBoss | 120 | 6 | IronStock × 4 | One receipt per optional boss; repeat/rematch uses no unique payout unless a new explicit rematch contract exists. |
| Bounty.CaveClear | 40 | 2 | IronStock × 1 | One receipt per cave completion; Rime Warden belongs to Frostbound cave award and gives no shard or extra boss payout. |
| Bounty.LocalTask | 24 | 2 | None | One receipt per new authored branch objective, independent of choice. Existing primary cache/clear rewards keep their separate activity receipt; LocalTask pays only the new branch objective. If a class is assigned to the same native event, replace/merge its old award instead of adding a second payout. |
| Bounty.ArenaFirstClear | 50 | 3 | IronStock × 2 | Existing Arena sends AwardDefeat50 at clear in addition to defeated enemies. New economy replaces that one clear event; total arena payouts are not assumed to be50. |

A new branch uses `Bounty.LocalTask` once, independently of which supported outcome is chosen. The existing cache/cave primary activity keeps its distinct receipt. Only assigning a class to that same primary event requires replacing/merging its old award. Returning to dialogue, loading an earlier screen, or switching outcomes after completion does not pay again. The Rime Warden belongs to the Frostbound cave contract and grants no sword fragment or extra unique boss bounty.

The arena currently sends a generic 50-currency award at clear in addition to awards from the defeated enemies; historical documentation of 300 total includes those enemies. `Bounty.ArenaFirstClear` replaces the clear event only. Training dummies, fish, friendly actors, props and infinitely repeatable summons default to `Bounty.None`. [S19], [S33], [S47]

## 7. Goods, ammunition and existing services

### Current service baseline

| Service | Current price | Current result | Source |
| --- | --- | --- | --- |
| Supply ammunition refill | 1 trade credit(s) | Set two pistol magazines6 each and shared reserve30; rifle5+25. | S22/S7 |
| Supply healing draught | 1 trade credit(s) | Calls RestoreAtCamp: fills runtime health and also refills firearms; not a portable item. | S22/S19 |
| Inn/Hearth | 0 trade credit(s) | Current service calls RestoreAtCamp and resupply. | S27 |
| Smith | 0 trade credit(s) | Current village service refills firearms; reinforcement is new proposal. | S27 |

The current shop “healing draught” is an immediate service calling `RestoreAtCamp`; it also refills firearms. It is not the new portable Field Draught. Preserve existing free designated rest and existing service access; the proposed purchase validator prevents charging for an ammunition refill when no eligible ammunition is missing, or for combined recovery when both health and ammunition are already full. No new restock timer or paywall is imposed on returning home. [S22], [S19], [S27]

### Catalog and prices

Prices below are proposed trade-credit prices. A bundle is atomic: grant the full displayed quantity for the listed price or charge nothing. Sale prices are all zero/disabled; repeatable farming therefore cannot be converted into an accidental merchant resale loop. Weight uses the inventory’s own units, not an asserted real-world kilogram conversion. Existing supplies keep their native stack values; proposed portable medicine/cures use stacks of six. [S20], [S21]

| Stable item ID / name | Existing or proposed | Buy quantity / credits | Weight / stack | Healing or explicit use |
| --- | --- | --- | --- | --- |
| Timber — Timber | source_defined | 6 / 1 | 0.75 / 24 | Existing crafting supply; woodpile awards 6, then waits48 real-world seconds. |
| Berries — Berries | source_defined | 6 / 1 | 0.12 / 24 | Existing raw crop; 2 make 1 TrailRation in 14 s; no direct healing value. |
| FreshFish — Fresh Fish | source_defined | 3 / 1 | 0.38 / 24 | Existing catch; 1 dries to DriedFish in 14 s or smokes to SmokedFish in 20 s. |
| HempFiber — Hemp Fiber | source_defined | 4 / 1 | 0.18 / 24 | Existing crop and building alternative; no direct healing. |
| CannabisFlower — Cannabis Flower | source_defined | Not stocked | 0.1 / 24 | Existing crop; 1 cures to 1 CuredCannabis in 18 s; no combat modifier. |
| TrailRation — Berry Trail Ration | source_defined | 2 / 1 | 0.22 / 24 | Retain 45 fixed HP, capped at runtime maximum; 1.5 s use, 8 s shared consumable cooldown after commit. No consume at full HP. |
| DriedFish — Dried Fish | source_defined | 3 / 1 | 0.22 / 24 | Retain 30 fixed HP, capped at runtime maximum; 1.5 s use and 8 s shared cooldown. |
| SmokedFish — Smoked Fish | source_defined | 1 / 1 | 0.25 / 24 | Retain 70 fixed HP, capped at runtime maximum; 1.5 s use and 8 s shared cooldown. |
| CuredCannabis — Cured Cannabis | source_defined | Not stocked | 0.1 / 24 | Retain the presentation use and 10-puff accounting; no combat status, buff or cure. |
| Milk — Milk | source_defined | 2 / 1 | 0.5 / 8 | Retain as a provision/interaction item with 0 combat healing; an eventual recipe must be explicit. |
| IronStock — Inspected Iron Stock | proposed | 2 / 1 | 0.5 / 24 | Reinforcement material only; register a persistent item definition before rewards/vendors use it. |
| FieldDraught — Field Draught | proposed | 1 / 2 | 0.2 / 6 | Heal60 fixed HP after 1.5 s use, capped at runtime maximum; consume 1, shared 8 s cooldown. No ammo refill. |
| Clotwrap — Clotwrap | proposed | 1 / 1 | 0.15 / 6 | Remove the activeBleed effect and clear its buildup on Dani after 1.5 s; consume 1 and share8 s consumable cooldown. The remaining original retrigger lockout still applies; no extra immunity and no HP heal. |
| CoolingSalve — Cooling Salve | proposed | 1 / 1 | 0.15 / 6 | Remove the activeBurn effect and clear its buildup on Dani after 1.5 s; consume 1 and share8 s consumable cooldown. The remaining original retrigger lockout still applies; no extra immunity and no HP heal. |
| WarmingTonic — Warming Tonic | proposed | 1 / 1 | 0.15 / 6 | Remove the activeFrost effect and clear its buildup on Dani after 1.5 s; consume 1 and share8 s consumable cooldown. The remaining original retrigger lockout still applies; no extra immunity and no HP heal. |
| Antivenom — Antivenom | proposed | 1 / 1 | 0.15 / 6 | Remove the activeVenom effect and clear its buildup on Dani after 1.5 s; consume 1 and share8 s consumable cooldown. The remaining original retrigger lockout still applies; no extra immunity and no HP heal. |

Healing and cures use a 1.5-second commitment and share an eight-second post-commit consumable cooldown. Commit the item spend and effect together; interruption before completion spends nothing and applies nothing. Do not consume a heal at full health or a cure when its target status has neither buildup nor an active effect. A cure removes that one effect and clears that meter but preserves the remaining original retrigger lockout; it grants no new immunity. Cures and Field Draught are bought finished, with no new ingredient family or unsupported crafting recipe.

Merchant stock aliases are explicit: `all_food` means Berries, FreshFish, TrailRation, DriedFish, SmokedFish and Milk; the `all_cures` medicine group contains Clotwrap, CoolingSalve, WarmingTonic, Antivenom and FieldDraught. CannabisFlower and CuredCannabis retain current cultivation/presentation routes and are not added to a new shop or combat system.

### Ammunition

| Type | Source-supported stock | Proposed service/policy |
| --- | --- | --- |
| Pistol | 6 loaded per hand; 30 shared reserve, persisted/clamped on restore. [S7], [S25] | 1 existing supply-service credit refills the firearm loadout to its targets. Each emitted bullet consumes one round; a complete twin volley consumes two. |
| Rifle | 5 loaded; 25 reserve, persisted/clamped on restore. [S7], [S25] | Same existing 1-credit loadout refill; one bullet consumes one round. |
| Bow arrows | Inspected native FireBow launch contains no inventory decrement. [S6] | Preserve this explicit compatibility behavior. No finite arrow-shop stock or additional ammunition economy is claimed. |
| Shuriken | Native launch contains no stock decrement and currently omits Ranged scaling. [S8], [S45] | Preserve noncounted tool availability, impose the authored action commitment, and apply item/Ranged damage once. These two catalog tools apply no new status. |

Reload transfers `min(missing magazine, available reserve)` exactly once at the authored transfer event. Proposed cadence targets are 0.80 seconds for a pistol and 1.30 for the rifle; proposed complete reload targets are 2.6 and 3.2 seconds respectively. A longer necessary animation commitment wins. Twin reloads share the same finite pistol reserve and keep independent hand completion. These times are proposals, not newly measured live timings. [S7]

### Existing recipes and support outputs

| Input | Output | Time | Current requirement |
| --- | --- | --- | --- |
| Berries × 2 | TrailRation × 1 | 14 s | Existing appropriate processing station |
| FreshFish × 1 | DriedFish × 1 | 14 s | Existing appropriate processing station |
| FreshFish × 1 | SmokedFish × 1 | 20 s | TideCave fish-smoker plan |
| CannabisFlower × 1 | CuredCannabis × 1 | 18 s | Existing appropriate processing station |

The existing woodpile yields six Timber with a 48-second real-time cooldown. Current homestead building costs and crop/processing timers remain current support behavior; this package neither pays Mastery for farming nor consumes quest fragments as materials. Successful fishing grants one FreshFish only if the inventory accepts the catch. [S2], [S21], [S48]

## 8. Reinforcement from +1 through +5

All rank costs are **incremental** for that step. An owned item begins at +0 unless its own saved reinforcement exists. Materials are exactly Timber, HempFiber and the proposed persistent item IronStock. All other existing food/crop items retain their support roles and are not additional reinforcement materials. Tier changes the optional acquisition price, not this common reinforcement ladder.

| Material | Native/proposed | Purchase bundle | Role |
| --- | --- | --- | --- |
| Timber | Existing [S21] | 6 for 1 credit | Wooden shaft/frame maintenance |
| HempFiber | Existing [S21] | 4 for 1 credit | Cloth, padding and binding |
| IronStock | New inventory definition proposal | 2 for 1 credit | Inspected fittings and metal reinforcement |

### Metal weapons and shield bash

| New rank | Credits for this step | Materials for this step | Resulting damage/rating multiplier |
| --- | --- | --- | --- |
| +1 | 1 | IronStock × 1 | 1.06 × |
| +2 | 2 | IronStock × 2 | 1.12 × |
| +3 | 3 | IronStock × 3 | 1.18 × |
| +4 | 5 | IronStock × 5 | 1.24 × |
| +5 | 7 | IronStock × 8 | 1.3 × |

**Total +0 → +5:** TradeCredits × 18, IronStock × 19.

### Weapons with wooden frames or hafts

| New rank | Credits for this step | Materials for this step | Resulting damage/rating multiplier |
| --- | --- | --- | --- |
| +1 | 1 | IronStock × 1, Timber × 1 | 1.06 × |
| +2 | 2 | IronStock × 2, Timber × 1 | 1.12 × |
| +3 | 3 | IronStock × 3, Timber × 2 | 1.18 × |
| +4 | 5 | IronStock × 5, Timber × 2 | 1.24 × |
| +5 | 7 | IronStock × 8, Timber × 3 | 1.3 × |

**Total +0 → +5:** TradeCredits × 18, IronStock × 19, Timber × 9.

### Metal armor

| New rank | Credits for this step | Materials for this step | Resulting damage/rating multiplier |
| --- | --- | --- | --- |
| +1 | 1 | IronStock × 1 | 1.04 × |
| +2 | 1 | IronStock × 2, HempFiber × 1 | 1.08 × |
| +3 | 2 | IronStock × 3, HempFiber × 1 | 1.12 × |
| +4 | 3 | IronStock × 4, HempFiber × 2 | 1.16 × |
| +5 | 5 | IronStock × 6, HempFiber × 2 | 1.2 × |

**Total +0 → +5:** TradeCredits × 12, IronStock × 16, HempFiber × 6.

### Fabric/leather armor

| New rank | Credits for this step | Materials for this step | Resulting damage/rating multiplier |
| --- | --- | --- | --- |
| +1 | 1 | HempFiber × 1 | 1.04 × |
| +2 | 1 | HempFiber × 2 | 1.08 × |
| +3 | 2 | HempFiber × 3, IronStock × 1 | 1.12 × |
| +4 | 3 | HempFiber × 4, IronStock × 1 | 1.16 × |
| +5 | 5 | HempFiber × 6, IronStock × 2 | 1.2 × |

**Total +0 → +5:** TradeCredits × 12, HempFiber × 16, IronStock × 4.

Weapon +5 is +30% listed Physical/elemental components; armor +5 is +20% Physical Defense, Ward and named resistance ratings. Tempo, Impact, Focus, poise, status buildup, perk percentages, burden and weight do not grow. Shields reinforce only their own bash damage, never guard percentages. Staff reinforcement does not raise fixed spell bases. Keep calculations in floating point and round only in display. [S37]

The price/profile appendix assigns an explicit profile to every equipment ID. It also carries `upgrade_identity`: single/twin modes and cosmetic cape aliases share an equipment identity where the approved catalog requires it. An upgrade changes that identity once; selecting another color or mode neither duplicates the rank nor charges again.

**Shattered Oath remains a five-fragment story completion with zero forge fee, zero material cost and no extra component.** Optional reinforcement is separate and cannot be required for its finale-authorized strike. A complete +0 sword remains eligible. Starter katana and the story sword cannot be repurchased or sold. [S37], [S38]

## 9. Merchant and service anchors

The native settlement service enum establishes the anchor. Added stock and reinforcement are proposals; a bible resident is not silently promoted into an already shipped shopkeeper. Named commissions below are alternate acquisition proposals and never remove existing recovery/owned access. [S26], [S27], [S38]

| Service ID / place | Contact and status | Stock | Reinforcement |
| --- | --- | --- | --- |
| Service.Reedcross — Reedcross | Tavi Reed; existing_anchor_proposed_stock | all_food, all_cures, ammo_service, Timber, HempFiber | None |
| Service.GaleWatch — Gale Watch | Viggo Galeson; existing_anchor_proposed_stock | all_food, all_cures, ammo_service, IronStock | None |
| Service.CopperWall — Copper Wall | Tarek Rivet; existing_anchor_proposed_stock | all_food, all_cures, ammo_service, IronStock, Timber, HempFiber | None |
| Service.Whitevein — Whitevein | Edda Deepcut; existing_anchor_proposed_reinforcement | IronStock, metal_weapon_commissions | metal_weapon, wood_weapon, metal_armor, fabric_armor through +5 |
| Service.Emberforge — Emberforge | Branka Cinders; existing_anchor_proposed_reinforcement | IronStock, weapon_commissions | metal_weapon, wood_weapon, metal_armor, fabric_armor through +5 |
| Service.Keelwick — Keelwick | Anwen Keel; existing_anchor_proposed_reinforcement | Timber, HempFiber, wood_weapon_commissions | wood_weapon, fabric_armor through +5 |
| Service.KeepMarket — Keep Market | Odel Frost is the existing contact; Fenna Bale is a bible-proposed cloth specialist; existing_service_bible_proposed_specialist | HempFiber, fabric_armor_commissions | fabric_armor through +5 |
| Service.InnsHearths — Rimeharbor, Shelterpine, Basalt Watch, Plains Village, Saltglass, Three Wells, Fjordstead, Tidemark; Last Ash retains its existing unattended hearth only | Existing settlement contacts; existing_restore_service | rest_and_firearm_refill | None |
| Service.ThreeWellsDragon — Three Wells | Samira; Hadi/Rana only after their return conditions; existing_conditional_support | Onyx_watering_full_runtime_health | None |

Whitevein and Emberforge can perform every listed reinforcement profile at all five ranks. Keelwick specializes in wood/cloth and Keep Market’s proposed cloth service in fabric. No new guardian or forge quest gates a paid rank. Existing Last Ash remains an unattended hearth, with no permanent vendor invented. Eren, Hadi and Rana retain their existing return conditions; optional dialogue or service flavor must not make them appear early. [S26], [S27], [S38]

## 10. Transactions and migration

**Stable receipt key.** CampaignGuid + EconomyVersion + RewardSourceType + stableSourceId + objectiveOrLifeGeneration

**Economy-mode separation.** LegacyCompatible preserves existing native payouts and records their receipts without layering these authored bounty classes. AuthoredV1 replaces each mapped native payout at its authority. Distinct events (enemy defeat, cave completion, new civic branch) may each pay once only when their separate activity is actually completed.

**Resolve one event.** Resolve one class per hostile/clear event. Remove or route the old AwardDefeat50 and AwardTradeCredit+1 call through the same resolver; never add the new class on top. Only new branch objectives with new IDs receive LocalTask after an already completed primary quest.

**Commit atomically.** Validate source authority, eligibility, nonexisting receipt, counts, caps and destination capacity; stage wallet, inventory/materials and receipt in one candidate; commit once. On disk failure keep a pending transaction marker or roll back all live changes, never spend without granting.

**Keep overflow claimable.** TradeCredits remain capped999; credited amount=min(requested, 999-balance), overflow is recorded in a nonspendable pending payout claim by receipt, not discarded or converted. Inventory rewards blocked by capacity remain in the same durable pending claim. Claim retry transfers remaining amounts only and cannot replay completed amounts.

**Purchase once.** Validate not already owned, full bundle capacity and wallet before one atomic debit/grant. No partial charged bundles, no charge at full ammo/health, no buying/restocking an already-owned unique or quest item. No equipment sellback in this pass; repeatable farm goods have 0 sale price.

**Reinforce once.** Require owned stableID, nextRank=oldRank+1<=5 and valid service/profile; stage exact materials+TC debit and new rank together. Repeat request uses the same transaction token; double-click, reconnect or save retry cannot spend/grant twice.

**Transfer ammunition once.** Refill sets magazine/reserve targets, never adds beyond capacity. Reload transfers min(missingMagazine, reserve) once at the authored transfer event. Save pending magazine transaction safely and never replay a committed transfer after load.

**Separate streaming from a new life.** Streaming is not a new life. Persistent spawn IDs and life generations survive unload/save. Authored encounter resets advance generation once only after full reset; summons that can be created repeatedly default to Bounty.None unless explicitly budgeted.

**Stock availability.** Existing rest/ammo services remain available. Proposed basic consumables/materials use unlimited merchant availability but finite prices, inventory and wallet; there is no resell profit, so no real-time restock or reload exploit is introduced. Unique commissions are one owned identity.

**Protect story completion.** Five fragments complete Shattered Oath for 0 credits and 0 materials. Any upgrade is optional; hilt/fragments/sword cannot be sold, consumed or used as recipe ingredients. Economy failure cannot block fragment restoration or the+0 finale action.

A durable pending claim is an accounting record of unpaid value, not a third spendable wallet. It retains the receipt’s remaining amounts while the ordinary TradeCredits field stays capped at 999. Partial claim delivery records what was transferred; retries transfer only the remainder. Inventory-capacity failure must never discard a fragment or duplicate a currency/material grant.

### Migration sequence

1. **Read and validate the entire candidate save.** Use the existing staged candidate/previous-save/legacy-backup workflow. A future schema is not overwritten. Both an invalid primary and an invalid backup must fail safely. [S23]

2. **Retain the current state.** Preserve inventory IDs, loadout/outfit/cape modes, quick-swap slots, actual health policy, attributes/level/currency/price, all firearm rounds/reserves, all shard/defeat/discovery flags, homestead stacks/timers, resident memory and cannabis puffs. [S23], [S25]

3. **Add proposed version fields.** Native progress version is 2; proposed progress version 3 adds EconomyVersion 1 and the new ledgers. This is a schema proposal, not a claim that version 3 exists. [S24]

4. **Select compatibility mode.** Migrated saves get LegacyCompatible; new authored campaigns get AuthoredV1. Legacy payout/attribute-price paths are not silently replaced.

5. **Initialize only missing optional fields.** Owned equipment identities start +0, new material count is zero, sidegrade milestones empty. No ammo/HP/currency/duplicate-gear migration gift and no missing-field reset of existing ownership.

6. **Seed completion receipts.** Use reliable defeated-gate, optional-boss, cave/cache and camp state. Unknown legacy history is marked unknown rather than paid retroactively. A genuinely new branch may pay under its own new stable objective ID.

7. **Keep base actions available.** Every native technique remains accessible under existing context rules. Optional drills add sidegrades; they never restore supposedly forgotten ancestral knowledge.

8. **Commit the staged result once.** Persist save version, balances, inventory, rank maps, milestones, life generations, receipts and pending claims together. Failed persistence rolls back or records a recoverable pending transaction; it does not consume materials without a rank.

9. **Protect the ending.** Persist the final encounter transition and finish receipt. The story-authorized Shattered Oath finish is single-use and cannot be stolen by a delayed status tick, duplicate load or companion attack.

Proposed additional fields: `EconomyVersion`, `EconomyMode`, `RewardReceipts`, `PendingRewardClaims`, `EquipmentReinforcementByStableId`, `OptionalAbilityMilestones`, `ActorLifeGenerations`, `EconomyTransactionReceipts`.

## 11. Illustrative affordability check

This is an arithmetic check of an optional route, not a required campaign encounter count or a live time-to-complete claim. It uses 120 ordinary defeats, 10 elites, two first camp clears, two shard guardians, two cave clears and three newly authored local branches.

| Income or spend | Mastery | Credits | IronStock |
| --- | --- | --- | --- |
| Income including 2 starting credits | 1752 | 36 | 16 |
| One metal weapon to +3 | — | 6 | 6 |
| One metal armor identity to +3 | — | 4 | 6 |
| Six food purchases | — | 6 | 0 |
| Four cure purchases | — | 4 | 0 |
| Remaining after those purchases | — | 16 | 4 |

The armor also needs two HempFiber, obtainable through the existing crop route or the stated four-for-one-credit bundle. If bought, subtract one more credit from the displayed balance and retain the two unused fibers. Under the new attribute formula, this income can afford 14 supported +1 purchases for 1,750 Mastery, leaving 2. This does not establish final live pacing; it shows that basic food/cures and a useful +3 weapon/armor pair can coexist with optional attribute practice.

## 12. Ability, UI, VFX and sound needs

These are integration requirements for the broader asset audit. Reuse shipped clips, materials, weapon meshes and UI foundations where listed. The existence of a candidate asset still requires load/retarget/runtime verification. No broad animation purchase is implied by this design.

| Need ID | Required result | Reuse evidence / candidates | Work |
| --- | --- | --- | --- |
| Asset.AbilityCards | Data-driven ability card, cooldown indicator, per-action cost/ammo readout, current/proposed debug comparison | UScalebornFabWeaponWheel, UScalebornPauseMenu, AScalebornHUD [S22], [S28] | UI/data integration; optional icon art only |
| Asset.StatusSet | Four readable status icons and finite buildup/effect meters for Bleed/Burn/Frost/Venom; boss Frost Impact indicator | existing HUD, existing damage indicator widget [S19], [S37] | New small UI icon set or authored vector shapes, plus gameplay state binding; no new status families |
| Asset.Ward | Replace debug circle with production ward effect and start/expire audio | WardPrepare/WardHold/WardCast clips, existing simple-glow/fire materials as authoring references [S4], [S13] | Author/reuse one ward ring/material and two sound cues; attach to correct Onyx bounds |
| Asset.CastSet | Ground/channel hit markers and typed casting variants with distinct silhouettes, impact sounds and cooldown-ready feedback | GroundCast/Hover/Portal animation routes, existing FireJet material, current blood and hitmarker effects [S3], [S4], [S31], [S34] | Author compact Arcane/Fire/Frost/Storm/Venom variants from reusable emitters; all four optional sigils may share cast animation |
| Asset.PlaceholderProps | Replace PortalFocus/NoiseCharm bobber stand-ins and ShieldDive engine cylinder with intentional assets | existing shield meshes, existing fishing bobber only as sizing reference, existing small metal props if suitable [S3], [S4] | Prop reuse/fit pass; no broad weapon pack purchase |
| Asset.OnyxFire | Canonical actor Burn integration without legacy duplicate DoT; finite breath session feedback; Cinder Spit reads as short spit until projectile work exists | /Game/Scaleborn/FX/M_SB_FireJet, /Game/Dragon/Animations/AS_Dragon_Fireball, Hover_Fireball, existing breath sound/FX if verified [S13], [S14], [S15], [S31] | Damage routing and VFX timing; detached fireball is optional new projectile work, not currently implemented |
| Asset.Economy | Reinforcement preview, exact debit breakdown, durable pending claim and insufficient-capacity feedback | existing inventory/item cards, existing settlement shop, existing TradeCredits and plugin currency display [S20], [S22], [S23] | Code/data and icon reuse; at most one new IronStock icon plus four cure icons |
| Asset.Audio | Distinct parry/posture-break cues, four status apply/end cues, ward expiry, spell cast/contact, safe reload commit cues | /Game/Hyper/ResourcePack/Audio/Sounds/Weapons/Hitmarker_Sound, /Game/PIrateIsland/Demo/FPWeapon/Audio/FirstPersonTemplateWeaponFire02 [S7], [S34] | Audit existing cue palette then author only missing identities; surface/native footsteps remain separate |
| Asset.Executions | Compatible victim clips and precise impact/release timing for each supported humanoid skeleton | Scripts/build_executions.py, existing retargeted attacker/victim pairs and native staging [S12], [S34], [S41] | Validate existing assets before expansion; do not buy fatalities to cover a state/eligibility bug |

The minimum new identity art is small: four status icons, one IronStock icon and four cure icons, with optional icon treatment for ability cards. Ground/channel spells need distinct contact/readability variants, and the Ward needs a production effect in place of the debug circle. The existing Fireball clip currently emits a short breath segment, so the proposed Cinder Spit name fits what the route does; a detached projectile would be separate code/VFX work. [S4], [S13]

## 13. Implementation order and validation

1. Bind stable item/action definitions to the existing authoritative damage paths, retaining fixed bodily/paired budgets and current contact ownership.

2. Correct the Portal Magic dispatch, Shuriken channel routing and mounted spell ownership; normalize complete multi-contact budgets.

3. Implement posture/status authority and canonical actor Burn, with eligibility/finale protections and explicit item/cast caps.

4. Add per-family cooldown tokens and the optional sidegrade selection data; keep every base action accessible.

5. Add IronStock/item medicine definitions, merchant price previews and atomic reinforcement/purchase/reward receipts.

6. Add the staged save migration and economy-mode separation, then author the finite optional drills and compact UI/VFX/audio bindings.

### Concrete integration gaps

- Portal calls ApplyAreaImpact but that helper recognizes onlyGroundCast/HoverCast asMagic; fix dispatch before staff Focus.
- Legacy Onyx actorBurn8DPS/feed/spread must not coexist with canonicalBurn20/4s. Route gameplay actors through one status authority; leave scenery flames visual-only unless separately authored environmental hazard budgets are specified.
- Shuriken native20 launch omits Ranged scaling and native stocks are uncounted; data integration must be deliberate.
- PlantSword path damage and paired/grapple fixed damage have inconsistent attribute handling; keep the explicit model per entry and never multiply weapon base twice.
- Talons need explicit carry eligibility; size alone can select protected/friendly actors.
- Ward visual is a debug circle; Portal/Distraction/ShieldDive use placeholders.
- Existing service/quest/kill payout calls must be replaced or merged transactionally, not layered.
- Existing current health and pluginMaxHealth must be logged before any HP-dependent balance claims.

### Required verification

- Cover every native rider technique and all six aerobatic enums exactly once.
- Validate all ability IDs, source refs, shared cooldown references, reward IDs, material IDs and all142 equipment price/profile rows.
- Verify single/multi-contact budgets, mounted Magic one-owner scaling, finite breath session, and actorBurn cannot double tick.
- Verify manual and auto execution eligibility; final boss cannot die to Onyx, generic execution, status or wrong sword.
- Verify reload transfers, cancelled consumable use, one-time quest receipts, full inventory/wallet pending claims and failed disk writes.
- Migrate a populatedv2 save; preserve actual health, attributes, currencies, ammo, inventory, shards, residents and homestead; no base action becomes locked.
- Inspect abilities at actual runtimeMaxHealth and enemy budgets before changing any values; paper250 tests do not establish live tuning.

Structural checks executed for this document pass: 107 unique ability IDs; all 23 native technique enums; all six flight trick enums; valid source references; all 142 unique equipment price/profile IDs; three reinforcement material types; valid shared-cooldown and milestone references; nonnegative cooldowns; allowed status types. The readable renderer also verifies that every ability appears exactly once in its catalog section. No Unreal gameplay verification, packaging, runtime tuning or save migration was performed.

## Appendix A. Complete equipment acquisition-price and reinforcement-profile ledger

Amounts are proposed alternate commission prices; existing owned and camp/rack access remains. A blank price means protected/starter equipment is not repurchased. “Sell 0” is disabled resale. Profile costs are the exact incremental ladders in section 8.

| Stable equipment ID | Player-facing name | Kind / tier | Buy credits | Profile | Shared upgrade identity |
| --- | --- | --- | --- | --- | --- |
| Katana | Dani's Wayfarer Blades | Katana / 1 | — | metal_weapon | Katana |
| ShatteredOath | Shattered Oath | ShatteredOath / 4 | — | metal_weapon | ShatteredOath |
| Torch | Tidemark Watchtorch | Torch / 1 | 1 | metal_weapon | Torch |
| marrow_tide | Marrow Tide | SwordShield / 2 | 5 | metal_weapon | marrow_tide |
| dusk_current | Dusk Current | SwordShield / 2 | 5 | metal_weapon | dusk_current |
| Pumpkin_Blade | Lanternharvest | SwordShield / 1 | 3 | metal_weapon | Pumpkin_Blade |
| iron_briar | Iron Briar | SwordShield / 2 | 5 | metal_weapon | iron_briar |
| thorn_choir | Thorn Choir | SwordShield / 3 | 9 | metal_weapon | thorn_choir |
| Excalibur | Crownward | SwordShield / 3 | 9 | metal_weapon | Excalibur |
| crownspite | Crownspite | SwordShield / 3 | 9 | metal_weapon | crownspite |
| oathbreaker | Oathbreaker | SwordShield / 3 | 9 | metal_weapon | oathbreaker |
| Radiance_Sword | Dawnwarden | SwordShield / 3 | 9 | metal_weapon | Radiance_Sword |
| hollow_sun | Hollow Sun | SwordShield / 3 | 9 | metal_weapon | hollow_sun |
| red_quarry | Red Quarry | SwordShield / 2 | 5 | metal_weapon | red_quarry |
| grave_bell | Grave Bell | SwordShield / 3 | 9 | metal_weapon | grave_bell |
| Violet_Specter_Sword | Violet Specter | SwordShield / 3 | 9 | metal_weapon | Violet_Specter_Sword |
| ObsidianFang | Obsidian Fang | SwordShield / 3 | 9 | metal_weapon | ObsidianFang |
| emberglass | Emberglass | SwordShield / 3 | 9 | metal_weapon | emberglass |
| cinder_saint | Cinder Saint | SwordShield / 4 | 15 | metal_weapon | cinder_saint |
| Violet_Ruin_Blade | Violet Ruin | SwordShield / 4 | 15 | metal_weapon | Violet_Ruin_Blade |
| mire_fang | Mire Fang | SwordShield / 3 | 9 | metal_weapon | mire_fang |
| gloam_reaver | Gloam Reaver | SwordShield / 3 | 9 | metal_weapon | gloam_reaver |
| Violet_Tempestblade | Violet Tempest | SwordShield / 4 | 15 | metal_weapon | Violet_Tempestblade |
| Rosethorn | Rosethorn | SwordShield / 2 | 5 | metal_weapon | Rosethorn |
| SapphireKatana | Sapphire Wake | SwordShield / 3 | 9 | metal_weapon | SapphireKatana |
| KageRyu | Shadowwake | SwordShield / 3 | 9 | metal_weapon | KageRyu |
| crescent_oath | Crescent Oath | SwordShield / 3 | 9 | metal_weapon | crescent_oath |
| sable_needle | Sable Needle | SwordShield / 3 | 9 | metal_weapon | sable_needle |
| Winged_Victory_Blade | Winged Victory | SwordShield / 4 | 15 | metal_weapon | Winged_Victory_Blade |
| CosmicSword | Astral Verdict | SwordShield / 4 | 15 | metal_weapon | CosmicSword |
| storm_choir | Storm Choir | SwordShield / 4 | 15 | metal_weapon | storm_choir |
| pale_vesper | Pale Vesper | SwordShield / 3 | 9 | metal_weapon | pale_vesper |
| Radiant_Blade | Beacon's Answer | SwordShield / 4 | 15 | metal_weapon | Radiant_Blade |
| frost_line | Frost Line | SwordShield / 3 | 9 | metal_weapon | frost_line |
| Void_Reaper_Blade | Void Reaper | SwordShield / 4 | 15 | metal_weapon | Void_Reaper_Blade |
| AshenOath | Ashen Oath | GreatSword / 4 | 15 | metal_weapon | AshenOath |
| Blackthorn | Blackthorn | GreatSword / 3 | 9 | metal_weapon | Blackthorn |
| CursedGreatsword | Debt of the Unburied | GreatSword / 3 | 9 | metal_weapon | CursedGreatsword |
| VioletShadow | Violet Shadow | GreatSword / 4 | 15 | metal_weapon | VioletShadow |
| ruin_psalm | Ruin Psalm | GreatSword / 3 | 9 | metal_weapon | ruin_psalm |
| atlas_breaker | Atlas Breaker | GreatSword / 4 | 15 | metal_weapon | atlas_breaker |
| Void_Seer_Greatsword | Void Seer's Reckoning | GreatSword / 4 | 15 | metal_weapon | Void_Seer_Greatsword |
| SharkhookSpear | Sharkhook Spear | Polearm / 2 | 5 | wood_weapon | SharkhookSpear |
| HandCannon | Tidemark Hand Cannon | Pistol / 2 | 5 | metal_weapon | HandCannon |
| CurvedDagger | Tidemark Sailknife | Knife / 1 | 3 | metal_weapon | CurvedDagger |
| Thief_Of_Time_Dagger | Thief of Time Dagger | Knife / 3 | 9 | metal_weapon | Thief_Of_Time_Dagger |
| Staff_Goblin_Tinker_Staff | Tidewheel Tinker Staff | Staff / 2 | 5 | wood_weapon | Staff_Goblin_Tinker_Staff |
| axe3 | Wreckers' Boarding Axe | Axe / 2 | 5 | wood_weapon | axe3 |
| AnimalSkinBow | Plains Hidebound Bow | Bow / 1 | 3 | wood_weapon | AnimalSkinBow |
| WoodenStaff | Plains Pathkeeper Staff | Staff / 1 | 3 | wood_weapon | WoodenStaff |
| LeafShuriken | Leaf Shuriken | Shuriken / 1 | 3 | metal_weapon | LeafShuriken |
| Stone_War_Axe | Splitstone War Axe | Axe / 1 | 3 | wood_weapon | Stone_War_Axe |
| Staff_Nature_Channeling_Staff | Reedcross Channeling Staff | Staff / 2 | 5 | wood_weapon | Staff_Nature_Channeling_Staff |
| Staff_Thornbound_Root_Staff | Thornbound Root Staff | Staff / 3 | 9 | wood_weapon | Staff_Thornbound_Root_Staff |
| Stoneblade_Shard | Stoneblade Shard | Knife / 2 | 5 | metal_weapon | Stoneblade_Shard |
| axe2 | Reedcross Cleaver | Axe / 1 | 3 | wood_weapon | axe2 |
| RoyalGuardGoldenAxe | Royal Guard Golden Axe | Axe / 3 | 9 | wood_weapon | RoyalGuardGoldenAxe |
| Staff_Winged_Golden_Staff | Winged Golden Staff | Staff / 3 | 9 | wood_weapon | Staff_Winged_Golden_Staff |
| axe4 | Broken Banner Hatchet | Axe / 2 | 5 | wood_weapon | axe4 |
| OrnamentalSpear | Three Wells Watchspear | Polearm / 1 | 3 | wood_weapon | OrnamentalSpear |
| LeverRifle | Copper Wall Lever Rifle | Rifle / 3 | 9 | metal_weapon | LeverRifle |
| SerratedShuriken | Serrated Shuriken | Shuriken / 2 | 5 | metal_weapon | SerratedShuriken |
| Trident_Of_Power | Cisternkeeper's Trident | Polearm / 3 | 9 | wood_weapon | Trident_Of_Power |
| Staff_Basic_Wooden_Staff | Three Wells Walking Staff | Staff / 1 | 3 | wood_weapon | Staff_Basic_Wooden_Staff |
| Staff_Iron_Reinforced_Staff | Copper Wall Brace Staff | Staff / 2 | 5 | wood_weapon | Staff_Iron_Reinforced_Staff |
| axe5 | Copper Jackal Bite | Axe / 2 | 5 | wood_weapon | axe5 |
| NecromancerStaff | Ossuary Wake Staff | Staff / 3 | 9 | wood_weapon | NecromancerStaff |
| Ritual_Tentacle_Dagger | Ritual Tentacle Dagger | Knife / 3 | 9 | metal_weapon | Ritual_Tentacle_Dagger |
| Skullbound_Armory | Skullbound Knife | Knife / 4 | 15 | metal_weapon | Skullbound_Armory |
| Staff_Bone_Relic_Staff | Bone Relic Staff | Staff / 3 | 9 | wood_weapon | Staff_Bone_Relic_Staff |
| Staff_Undead_Husk_Staff | Huskwarden Staff | Staff / 3 | 9 | wood_weapon | Staff_Undead_Husk_Staff |
| axe6 | Ossuary Gate Axe | Axe / 3 | 9 | wood_weapon | axe6 |
| MoltenFaceHammer | Molten Face Hammer | Hammer / 4 | 15 | wood_weapon | MoltenFaceHammer |
| Wedge_Of_Woe_Axe | Wedge of Woe Axe | Axe / 4 | 15 | wood_weapon | Wedge_Of_Woe_Axe |
| Staff_Reinforced_Battle_Staff | Emberforge Battle Staff | Staff / 2 | 5 | wood_weapon | Staff_Reinforced_Battle_Staff |
| Staff_Twisted_Ironwood_Staff | Twisted Ironwood Staff | Staff / 3 | 9 | wood_weapon | Staff_Twisted_Ironwood_Staff |
| axe7a | Basalt Warning Axe | Axe / 3 | 9 | wood_weapon | axe7a |
| DarkBow | Dark Bow | Bow / 3 | 9 | wood_weapon | DarkBow |
| ForgedDiscMaul | Fjordstead Disc Maul | Hammer / 3 | 9 | wood_weapon | ForgedDiscMaul |
| Staff_Hushfall | Hushfall | Staff / 4 | 15 | wood_weapon | Staff_Hushfall |
| Staff_Twisted_Root_Staff | Fjordroot Staff | Staff / 2 | 5 | wood_weapon | Staff_Twisted_Root_Staff |
| axe8 | Mistbound Toll Axe | Axe / 3 | 9 | wood_weapon | axe8 |
| ChainKnife | Blackwake Chain Knives | ChainKnives / 3 | 9 | metal_weapon | ChainKnife |
| Wreath_Of_Triumph_Spear | Wreath of Triumph Spear | Polearm / 4 | 15 | wood_weapon | Wreath_Of_Triumph_Spear |
| Staff_Wing_Spiral_Staff | Saltglass Spiral Staff | Staff / 3 | 9 | wood_weapon | Staff_Wing_Spiral_Staff |
| Arcanexus | Arcanexus | Staff / 4 | 15 | wood_weapon | Arcanexus |
| EtherealBow | Ethereal Bow | Bow / 4 | 15 | wood_weapon | EtherealBow |
| Staff_Crystalline_Conduit_Staff | Stormglass Conduit | Staff / 3 | 9 | wood_weapon | Staff_Crystalline_Conduit_Staff |
| Staff_Lunar_Wizard_Staff | Gale Watch Moonstaff | Staff / 3 | 9 | wood_weapon | Staff_Lunar_Wizard_Staff |
| Staff_Forgotten_Relic_Staff | Accord Survey Staff | Staff / 4 | 15 | wood_weapon | Staff_Forgotten_Relic_Staff |
| Staff_Small_Crystal_Tip_Staff | Keelwick Prism Staff | Staff / 2 | 5 | wood_weapon | Staff_Small_Crystal_Tip_Staff |
| RuinbreakerHammer | Ruinbreaker Hammer | Hammer / 3 | 9 | wood_weapon | RuinbreakerHammer |
| ButcherKnife | Whitevein Butcher Knife | Knife / 2 | 5 | metal_weapon | ButcherKnife |
| Staff_Stillwinter | Stillwinter | Staff / 4 | 15 | wood_weapon | Staff_Stillwinter |
| Staff_Reinforced_Arcane_Spine_Staff | Whitevein Arcane Spine | Staff / 3 | 9 | wood_weapon | Staff_Reinforced_Arcane_Spine_Staff |
| Staff_Gravehold | Gravehold | Staff / 4 | 15 | wood_weapon | Staff_Gravehold |
| Staff_Battlemage_Alloy_Staff | Whitevein Battlemage Staff | Staff / 3 | 9 | wood_weapon | Staff_Battlemage_Alloy_Staff |
| KrakenShield | Kraken Shield | Shield / 2 | 4 | metal_weapon | KrakenShield |
| KnightShield | Keepwarden Shield | Shield / 1 | 2 | metal_weapon | KnightShield |
| RoyalShield | Royal Shield | Shield / 3 | 7 | metal_weapon | RoyalShield |
| EclipseShield | Eclipse Shield | Shield / 4 | 12 | metal_weapon | EclipseShield |
| Ironbound_Duster | Ironbound Duster | Outfit / 2 | 4 | metal_armor | Ironbound_Duster |
| Jingasa | Reedbrim Wayfarer Hat | Headwear / 1 | 2 | fabric_armor | Jingasa |
| Explorer_s_Outfit | Explorer's Outfit | Outfit / 1 | 2 | fabric_armor | Explorer_s_Outfit |
| PlateArmor | Keepwarden Plate | Outfit / 2 | 4 | metal_armor | PlateArmor |
| RoyalDress | Royal Audience Dress | Outfit / 2 | 4 | fabric_armor | RoyalDress |
| Sanctified_Plate_Armor | Sanctified Plate Armor | Outfit / 4 | 12 | metal_armor | Sanctified_Plate_Armor |
| Knight_s_Valor | Knight's Valor | Outfit / 2 | 4 | metal_armor | Knight_s_Valor |
| Lioncrest_Battle_Armo | Lioncrest Battle Armor | Outfit / 3 | 7 | metal_armor | Lioncrest_Battle_Armo |
| Winged_Golden_Helm | Winged Golden Helm | Headwear / 3 | 7 | metal_armor | Winged_Golden_Helm |
| Guardian_s_Armor | Guardian's Armor | Outfit / 4 | 12 | fabric_armor | Guardian_s_Armor |
| Poncho | Three Wells Road Poncho | Outfit / 1 | 2 | fabric_armor | Poncho |
| Spartan_Bronze_Helmet | Copper Wall Bronze Helm | Headwear / 2 | 4 | metal_armor | Spartan_Bronze_Helmet |
| Crimson_Nomad_Regalia | Crimson Nomad Regalia | Outfit / 2 | 4 | fabric_armor | Crimson_Nomad_Regalia |
| Gilded_Arcane_Legplat | Gilded Arcane Legplates | Outfit / 3 | 7 | metal_armor | Gilded_Arcane_Legplat |
| Skull_Gladiator_Helmet | Skull Gladiator Helm | Headwear / 2 | 4 | metal_armor | Skull_Gladiator_Helmet |
| Dark_Crusader_Vestmen | Dark Crusader Vestments | Outfit / 3 | 7 | fabric_armor | Dark_Crusader_Vestmen |
| ShogunMask | Cinderwatch Mask | Headwear / 2 | 4 | fabric_armor | ShogunMask |
| Shadowed_Lava_Armor | Shadowed Lava Armor | Outfit / 3 | 7 | fabric_armor | Shadowed_Lava_Armor |
| Skull_Armor_Boot | Skullguard Sabaton | Outfit / 2 | 4 | fabric_armor | Skull_Armor_Boot |
| VikingSet | Fjordstead Oathmail | Outfit / 2 | 4 | fabric_armor | VikingSet |
| Raven_Leather_Vest | Raven Leather Vest | Outfit / 2 | 4 | fabric_armor | Raven_Leather_Vest |
| Raven_Feather_Pauldron_Armor | Raven Feather Pauldron Armor | Outfit / 3 | 7 | fabric_armor | Raven_Feather_Pauldron_Armor |
| Wolf_Demon_Mask | Gravewatch Wolf Mask | Headwear / 3 | 7 | fabric_armor | Wolf_Demon_Mask |
| Regal_Warrior_Attire | Regal Warrior Attire | Outfit / 3 | 7 | fabric_armor | Regal_Warrior_Attire |
| Medieval_Ensemble_Tes | Saltglass Wayfarer Garb | Outfit / 1 | 2 | fabric_armor | Medieval_Ensemble_Tes |
| Gilded_Pearl_Gauntlet | Gilded Pearl Gauntlet | Outfit / 3 | 7 | metal_armor | Gilded_Pearl_Gauntlet |
| Crusader_s_Crest_Armo | Crusader's Crest Armor | Outfit / 3 | 7 | fabric_armor | Crusader_s_Crest_Armo |
| BlueCrown | Gale Watch Crown | Headwear / 3 | 7 | fabric_armor | BlueCrown |
| Radiant_Aegis_Armor | Radiant Aegis Armor | Outfit / 4 | 12 | fabric_armor | Radiant_Aegis_Armor |
| Gilded_Filigree_Cuira | Gilded Filigree Cuirass | Outfit / 3 | 7 | metal_armor | Gilded_Filigree_Cuira |
| Gilded_Ivory_Cloak | Gilded Ivory Cloak | Cape / 3 | 7 | fabric_armor | Gilded_Ivory_Cloak |
| Cyber_Pulse_Gauntlets | Stormglass Pulse Gauntlets | Outfit / 3 | 7 | metal_armor | Cyber_Pulse_Gauntlets |
| Constellation_Cape | Constellation Cape | Cape / 3 | 7 | fabric_armor | Constellation_Cape |
| BlueArmor | Whitevein Frostplate | Outfit / 2 | 4 | metal_armor | BlueArmor |
| FantasyHelmet | Rimeharbor Wayguard Helm | Headwear / 2 | 4 | metal_armor | FantasyHelmet |
| Winter_Warrior_Armor | Winter Warrior Armor | Outfit / 3 | 7 | fabric_armor | Winter_Warrior_Armor |
| Warrior | Rider's Warrior Harness | Outfit / 1 | 2 | fabric_armor | Warrior |
| Ranger | Rider's Ranger Kit | Outfit / 1 | 2 | fabric_armor | Ranger |
| Crimson | Rider's Cape — Crimson | Cape / 1 | 2 | fabric_armor | RiderCape |
| Midnight | Rider's Cape — Midnight | Cape / 1 | 2 | fabric_armor | RiderCape |
| Pine | Rider's Cape — Pine | Cape / 1 | 2 | fabric_armor | RiderCape |

## Appendix B. Named native source move register

These are source facts, before proposed item integration. Contact fraction is an animation timing marker and is not posture. Native arrays/takes share attack roles; listing them preserves coverage without turning every imported clip into a new purchased ability. [S2], [S35]

| Source move | Current base damage | Contact fraction | Play rate / reach cm | Source |
| --- | --- | --- | --- | --- |
| LeadJab | 10 | 0.43 | 1.55 / 130 | [S2] |
| FieldUppercut | 18 | 0.4 | 1.55 / 133 | [S2] |
| Jab | 10 | 0.28 | 1.1 / 130 | [S2] |
| Cross | 12 | 0.3 | 1.25 / 140 | [S2] |
| Hook | 14 | 0.41 | 1.2 / 135 | [S2] |
| Counter | 15 | 0.53 | 1.55 / 145 | [S2] |
| BodyKick | 17 | 0.46 | 1.42 / 163 | [S2] |
| FrontKick | 17 | 0.5 | 1.42 / 176 | [S2] |
| SideKick | 18 | 0.48 | 1.44 / 168 | [S2] |
| BackKick | 18 | 0.52 | 1.48 / 170 | [S2] |
| SpinningKick | 22 | 0.5 | 1.52 / 175 | [S2] |
| HighFrontKick | 19 | 0.49 | 1.45 / 165 | [S2] |
| AxeKick | 23 | 0.61 | 1.5 / 174 | [S2] |
| Roundhouse | 20 | 0.4 | 1.5 / 177 | [S2] |
| Elbow | 17 | 0.4 | 1.45 / 135 | [S2] |
| Knee | 20 | 0.42 | 1.45 / 145 | [S2] |
| Sweep | 21 | 0.38 | 1.35 / 181 | [S2] |
| FieldCross | 12 | 0.56 | 2.55 / 140 | [S2] |
| FieldHook | 14 | 0.58 | 2.55 / 135 | [S2] |
| FieldKick | 17 | 0.54 | 2.45 / 165 | [S2] |
| FieldSweep | 21 | 0.48 | 2.38 / 180 | [S2] |
| FieldSlash | 24 | 0.31 | 2.45 / 215 | [S2] |
| FieldDagger | 26 | 0.4 | 2.55 / 177 | [S2] |
| BladeReverse | 26 | 0.37 | 1.42 / 193 | [S2] |
| AxeChase | 33 | 0.38 | 1.48 / 220 | [S2] |
| BowKick | 18 | 0.46 | 1.48 / 170 | [S2] |
| BowSweep | 20 | 0.38 | 1.48 / 178 | [S2] |
| AirPunch | 15 | 0.36 | 1.5 / 154 | [S2] |
| AirKick | 20 | 0.37 | 1.5 / 186 | [S2] |
| AirSpin | 23 | 0.39 | 1.52 / 185 | [S2] |
| AirAxe | 34 | 0.43 | 1.6 / 230 | [S2] |
| AirBlade | 28 | 0.44 | 1.52 / 220 | [S2] |
| AirSabre | 26 | 0.44 | 1.52 / 203 | [S2] |
| KatanaAerialCombo | 16 | 0.22 | 1.65 / 205 | [S2] |
| DualCross | 27 | 0.48 | 1.4 / 210 | [S2] |
| DualLunge | 28 | 0.34 | 1.45 / 216 | [S2] |
| DualRight | 26 | 0.53 | 1.35 / 208 | [S2] |
| DualLeft | 27 | 0.49 | 1.45 / 208 | [S2] |
| CrowdSpin | 30 | 0.44 | 1.12 / 205 | [S2] |
| SwordSweepHeavy | 42 | 0.48 | 1.22 / 230 | [S2] |
| DashSlash | 29 | 0.52 | 1.12 / 178 | [S2] |
| CountessQuick | 25 | 0.25 | 1.2 / 208 | [S2] |
| CountessBackhand | 28 | 0.22 | 1.25 / 212 | [S2] |
| CountessAir | 28 | 0.28 | 1.3 / 217 | [S2] |
| CrunchCross | 17 | 0.49 | 1.35 / 164 | [S2] |
| CrunchUppercut | 20 | 0.37 | 1.35 / 148 | [S2] |
| GuardBreak | 34 | 0.42 | 1.1 / 200 | [S2] |
| GuardBreakFinisher | 42 | 0.48 | 1.15 / 225 | [S2] |
| AxeHeavy | 41 | 0.52 | 1.5 / 242 | [S2] |
| PolearmLunge | 36 | 0.36 | 1.4 / 330 | [S2] |
| SpearHeavy | 37 | 0.5 | 1.16 / 292 | [S2] |
| HammerHeavy | 50 | 0.56 | 1.02 / 264 | [S2] |
| KnifeAir | 23 | 0.44 | 1.6 / 152 | [S2] |
| PolearmAir | 28 | 0.4 | 1.35 / 265 | [S2] |
| PolearmShove | 18 | 0.42 | 1.3 / 245 | [S2] |
| PolearmDown | 36 | 0.44 | 1.35 / 260 | [S2] |
| SabreStrikes.1 | 23 | 0.27 | 1.4 / 214 | [S2] |
| SabreStrikes.2 | 24 | 0.4 | 1.36 / 235 | [S2] |
| SabreStrikes.3 | 26 | 0.4 | 1.32 / 204 | [S2] |
| SwordStrikes.1 | 28 | 0.43 | 1.36 / 219 | [S2] |
| SwordStrikes.2 | 24 | 0.39 | 1.35 / 235 | [S2] |
| SwordStrikes.3 | 29 | 0.34 | 1.3 / 225 | [S2] |
| MovingBlade.1 | 24 | 0.32 | 1.25 / 205 | [S2] |
| MovingBlade.2 | 26 | 0.27 | 1.25 / 211 | [S2] |
| MovingBlade.3 | 29 | 0.23 | 1.25 / 215 | [S2] |
| MovingBladeFast.1 | 21 | 0.36 | 1.25 / 205 | [S2] |
| MovingBladeFast.2 | 23 | 0.31 | 1.25 / 211 | [S2] |
| MovingBladeFast.3 | 25 | 0.3 | 1.25 / 213 | [S2] |
| MovingBladeFast.4 | 28 | 0.25 | 1.25 / 222 | [S2] |
| MovingBladeHeavy.1 | 32 | 0.25 | 1.22 / 222 | [S2] |
| MovingBladeHeavy.2 | 35 | 0.22 | 1.22 / 227 | [S2] |
| MovingBladeHeavy.3 | 38 | 0.23 | 1.22 / 233 | [S2] |
| MovingBladeHeavy.4 | 42 | 0.28 | 1.22 / 239 | [S2] |
| AxeStrikes.1 | 28 | 0.5 | 1.6 / 223 | [S2] |
| AxeStrikes.2 | 31 | 0.55 | 1.64 / 228 | [S2] |
| AxeStrikes.3 | 37 | 0.48 | 1.52 / 238 | [S2] |
| PolearmStrikes.1 | 25 | 0.28 | 1.35 / 278 | [S2] |
| PolearmStrikes.2 | 28 | 0.33 | 1.35 / 295 | [S2] |
| PolearmStrikes.3 | 31 | 0.39 | 1.32 / 310 | [S2] |
| SpearStrikes.1 | 25 | 0.36 | 1.28 / 305 | [S2] |
| SpearStrikes.2 | 28 | 0.42 | 1.2 / 295 | [S2] |
| SpearStrikes.3 | 30 | 0.43 | 1.25 / 285 | [S2] |
| StaffStrikes.1 | 22 | 0.42 | 1.4 / 256 | [S2] |
| StaffStrikes.2 | 26 | 0.43 | 1.37 / 243 | [S2] |
| StaffStrikes.3 | 30 | 0.5 | 1.34 / 255 | [S2] |
| HammerStrikes.1 | 34 | 0.63 | 1.17 / 250 | [S2] |
| HammerStrikes.2 | 38 | 0.45 | 1.25 / 252 | [S2] |
| HammerStrikes.3 | 42 | 0.54 | 1.12 / 257 | [S2] |
| KnifeStrikes.1 | 19 | 0.27 | 1.72 / 148 | [S2] |
| KnifeStrikes.2 | 21 | 0.4 | 1.68 / 164 | [S2] |
| KnifeStrikes.3 | 24 | 0.4 | 1.58 / 152 | [S2] |
| HammerTake.AS_3-Move1-Take1 | 39 | 0.338 | — / — | [S2] |
| HammerTake.AS_3-Move1-Take2 | 39 | 0.553 | — / — | [S2] |
| HammerTake.AS_3-Move2 | 39 | 0.35 | — / — | [S2] |
| HammerTake.AS_3-Move3 | 39 | 0.529 | — / — | [S2] |
| HammerTake.AS_3-Move4 | 39 | 0.392 | — / — | [S2] |
| HammerTake.AS_3-Move5 | 39 | 0.315 | — / — | [S2] |
| HammerTake.AS_3-Move6 | 39 | 0.396 | — / — | [S2] |
| HammerTake.AS_3-Move7 | 39 | 0.216 | — / — | [S2] |
| HammerTake.AS_3-Move8 | 39 | 0.187 | — / — | [S2] |
| HammerTake.AS_3-Move9 | 39 | 0.567 | — / — | [S2] |
| HammerTake.AS_3-Move10 | 39 | 0.571 | — / — | [S2] |
| HammerTake.AS_3-Move11-Take1 | 39 | 0.531 | — / — | [S2] |
| HammerTake.AS_3-Move11-Take2 | 39 | 0.364 | — / — | [S2] |
| HammerTake.AS_3-Move12 | 39 | 0.556 | — / — | [S2] |
| HammerTake.AS_3-Move13 | 39 | 0.3 | — / — | [S2] |
| HammerTake.AS_3-Move14 | 39 | 0.626 | — / — | [S2] |
| HammerTake.AS_3-Move15 | 39 | 0.287 | — / — | [S2] |
| HammerTake.AS_3-Move16-Take1 | 39 | 0.447 | — / — | [S2] |
| HammerTake.AS_3-Move16-Take2 | 39 | 0.832 | — / — | [S2] |
| HammerTake.AS_3-Move17 | 39 | 0.355 | — / — | [S2] |
| HammerTake.AS_3-Move18 | 39 | 0.617 | — / — | [S2] |
| HammerTake.AS_3-Move19 | 39 | 0.332 | — / — | [S2] |
| HammerTake.AS_3-Move20 | 39 | 0.562 | — / — | [S2] |
| HammerTake.AS_3-Move21-Take1 | 39 | 0.45 | — / — | [S2] |
| HammerTake.AS_3-Move21-Take2 | 39 | 0.423 | — / — | [S2] |
| HammerTake.AS_3-Move22 | 39 | 0.312 | — / — | [S2] |
| HammerTake.AS_3-Move23 | 39 | 0.204 | — / — | [S2] |
| HammerTake.AS_3-Move24 | 39 | 0.545 | — / — | [S2] |
| HammerTake.AS_3-Move25 | 39 | 0.492 | — / — | [S2] |
| Capoeira.Martelo_2 | 15 | 0.39 | — / — | [S35] |
| Capoeira.Queshada_1 | 17 | 0.42 | — / — | [S35] |
| Capoeira.Armada | 18 | 0.49 | — / — | [S35] |
| Capoeira.Meia_Lua_De_Frente | 18 | 0.47 | — / — | [S35] |
| Capoeira.Chapa_Giratoria | 19 | 0.49 | — / — | [S35] |
| Capoeira.Armada_To_Esquiva | 20 | 0.46 | — / — | [S35] |
| Capoeira.Bencao | 17 | 0.44 | — / — | [S35] |
| Capoeira.Pontera | 18 | 0.41 | — / — | [S35] |
| Capoeira.Martelo_3 | 19 | 0.44 | — / — | [S35] |
| Capoeira.Chapa_2 | 20 | 0.48 | — / — | [S35] |
| Capoeira.Rasteira_1 | 16 | 0.46 | — / — | [S35] |
| Capoeira.Meia_Lua_De_Compasso_Back | 20 | 0.53 | — / — | [S35] |
| Capoeira.Rasteira_2 | 18 | 0.44 | — / — | [S35] |
| Capoeira.Queshada_2 | 17 | 0.45 | — / — | [S35] |
| Capoeira.Chapa_Giratoria_2 | 20 | 0.52 | — / — | [S35] |
| Capoeira.Meia_Lua_De_Compasso | 22 | 0.54 | — / — | [S35] |
| Capoeira.Chapaeu_De_Couro | 24 | 0.56 | — / — | [S35] |
| Capoeira.Martelo_Do_Chau | 24 | 0.54 | — / — | [S35] |
| Capoeira.Martelo_Do_Chau_Sem_Mao | 25 | 0.54 | — / — | [S35] |

## Appendix C. Pinned source register

All source facts above refer to the baseline revision named at the top. The equipment and world-bible documents at that revision contain authored proposals; citing those documents does not turn their proposed systems into live runtime behavior.

| Reference | Path |
| --- | --- |
| S1 | [Source/Scaleborn/ScalebornRiderActionComponent.h](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornRiderActionComponent.h) |
| S2 | [Source/Scaleborn/ScalebornRiderActionComponent.cpp](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornRiderActionComponent.cpp) |
| S3 | [Source/Scaleborn/ScalebornRiderParagon.cpp](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornRiderParagon.cpp) |
| S4 | [Source/Scaleborn/ScalebornRiderAdvanced.cpp](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornRiderAdvanced.cpp) |
| S5 | [Source/Scaleborn/ScalebornRiderGameplayRoutes.cpp](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornRiderGameplayRoutes.cpp) |
| S6 | [Source/Scaleborn/ScalebornRiderWeapons.cpp](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornRiderWeapons.cpp) |
| S7 | [Source/Scaleborn/ScalebornRiderFirearms.cpp](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornRiderFirearms.cpp) |
| S8 | [Source/Scaleborn/ScalebornArrow.cpp](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornArrow.cpp) |
| S9 | [Source/Scaleborn/ScalebornRiderDualWield.cpp](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornRiderDualWield.cpp) |
| S10 | [Source/Scaleborn/ScalebornRiderPairedActions.cpp](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornRiderPairedActions.cpp) |
| S11 | [Source/Scaleborn/ScalebornRiderChainGrapple.cpp](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornRiderChainGrapple.cpp) |
| S12 | [Source/Scaleborn/ScalebornRiderExecutions.cpp](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornRiderExecutions.cpp) |
| S13 | [Source/Scaleborn/ScalebornDragonActionComponent.cpp](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornDragonActionComponent.cpp) |
| S14 | [Source/Scaleborn/ScalebornFlightAnimComponent.h](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornFlightAnimComponent.h) |
| S15 | [Source/Scaleborn/ScalebornFlightAnimComponent.cpp](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornFlightAnimComponent.cpp) |
| S16 | [Source/Scaleborn/ScalebornFlightManeuvers.cpp](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornFlightManeuvers.cpp) |
| S17 | [Source/Scaleborn/ScalebornFlightTalons.cpp](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornFlightTalons.cpp) |
| S18 | [Source/Scaleborn/ScalebornFlightSwimActions.cpp](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornFlightSwimActions.cpp) |
| S19 | [Source/Scaleborn/ScalebornFabGameplay.cpp](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornFabGameplay.cpp) |
| S20 | [Source/Scaleborn/ScalebornInventory.cpp](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornInventory.cpp) |
| S21 | [Source/Scaleborn/ScalebornHomestead.cpp](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornHomestead.cpp) |
| S22 | [Source/Scaleborn/ScalebornPauseMenu.cpp](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPauseMenu.cpp) |
| S23 | [Source/Scaleborn/ScalebornProgress.cpp](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornProgress.cpp) |
| S24 | [Source/Scaleborn/ScalebornOathShard.h](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornOathShard.h) |
| S25 | [Source/Scaleborn/ScalebornPlayerSnapshot.h](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPlayerSnapshot.h) |
| S26 | [Source/Scaleborn/ScalebornExpeditionSites.inl](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornExpeditionSites.inl) |
| S27 | [Source/Scaleborn/ScalebornExpedition.cpp](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornExpedition.cpp) |
| S28 | [Source/Scaleborn/ScalebornFabWeaponWheel.cpp](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornFabWeaponWheel.cpp) |
| S29 | [Source/Scaleborn/ScalebornGamepad.cpp](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornGamepad.cpp) |
| S30 | [Source/Scaleborn/ScalebornRiderAnimationPlayback.cpp](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornRiderAnimationPlayback.cpp) |
| S31 | [Source/Scaleborn/ScalebornBurningComponent.cpp](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornBurningComponent.cpp) |
| S32 | [Source/Scaleborn/ScalebornBurningComponent.h](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornBurningComponent.h) |
| S33 | [Docs/Implementation Checkpoint.md](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Docs/Implementation%20Checkpoint.md) |
| S34 | [Scripts/build_executions.py](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Scripts/build_executions.py) |
| S35 | [Source/Scaleborn/ScalebornRiderUnarmedStyle.cpp](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornRiderUnarmedStyle.cpp) |
| S36 | [Source/Scaleborn/ScalebornFabSystems.cpp](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornFabSystems.cpp) |
| S37 | [Docs/Equipment/Scaleborn_Weapons_and_Armor_Catalog_v1.md](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Docs/Equipment/Scaleborn_Weapons_and_Armor_Catalog_v1.md) |
| S38 | [Docs/Scaleborn_World_and_Cast_Bible_v1.md](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Docs/Scaleborn_World_and_Cast_Bible_v1.md) |
| S39 | [Source/Scaleborn/ScalebornRiderWorldInteraction.cpp](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornRiderWorldInteraction.cpp) |
| S40 | [Source/Scaleborn/ScalebornRiderTraversal.cpp](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornRiderTraversal.cpp) |
| S41 | [Source/Scaleborn/ScalebornExecutionTypes.h](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornExecutionTypes.h) |
| S42 | [Source/Scaleborn/ScalebornDragonActionComponent.h](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornDragonActionComponent.h) |
| S43 | [Source/Scaleborn/ScalebornRiderOath.cpp](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornRiderOath.cpp) |
| S44 | [Source/Scaleborn/ScalebornRiderAerial.cpp](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornRiderAerial.cpp) |
| S45 | [Source/Scaleborn/ScalebornRiderThrownWeapons.cpp](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornRiderThrownWeapons.cpp) |
| S46 | [Source/Scaleborn/ScalebornRiderGameplayAnimations.cpp](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornRiderGameplayAnimations.cpp) |
| S47 | [Source/Scaleborn/ScalebornArenaTrial.cpp](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornArenaTrial.cpp) |
| S48 | [Source/Scaleborn/ScalebornRiderFarm.cpp](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornRiderFarm.cpp) |

[S1]: https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornRiderActionComponent.h
[S2]: https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornRiderActionComponent.cpp
[S3]: https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornRiderParagon.cpp
[S4]: https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornRiderAdvanced.cpp
[S5]: https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornRiderGameplayRoutes.cpp
[S6]: https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornRiderWeapons.cpp
[S7]: https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornRiderFirearms.cpp
[S8]: https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornArrow.cpp
[S9]: https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornRiderDualWield.cpp
[S10]: https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornRiderPairedActions.cpp
[S11]: https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornRiderChainGrapple.cpp
[S12]: https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornRiderExecutions.cpp
[S13]: https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornDragonActionComponent.cpp
[S14]: https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornFlightAnimComponent.h
[S15]: https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornFlightAnimComponent.cpp
[S16]: https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornFlightManeuvers.cpp
[S17]: https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornFlightTalons.cpp
[S18]: https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornFlightSwimActions.cpp
[S19]: https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornFabGameplay.cpp
[S20]: https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornInventory.cpp
[S21]: https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornHomestead.cpp
[S22]: https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPauseMenu.cpp
[S23]: https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornProgress.cpp
[S24]: https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornOathShard.h
[S25]: https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPlayerSnapshot.h
[S26]: https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornExpeditionSites.inl
[S27]: https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornExpedition.cpp
[S28]: https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornFabWeaponWheel.cpp
[S29]: https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornGamepad.cpp
[S30]: https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornRiderAnimationPlayback.cpp
[S31]: https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornBurningComponent.cpp
[S32]: https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornBurningComponent.h
[S33]: https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Docs/Implementation%20Checkpoint.md
[S34]: https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Scripts/build_executions.py
[S35]: https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornRiderUnarmedStyle.cpp
[S36]: https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornFabSystems.cpp
[S37]: https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Docs/Equipment/Scaleborn_Weapons_and_Armor_Catalog_v1.md
[S38]: https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Docs/Scaleborn_World_and_Cast_Bible_v1.md
[S39]: https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornRiderWorldInteraction.cpp
[S40]: https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornRiderTraversal.cpp
[S41]: https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornExecutionTypes.h
[S42]: https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornDragonActionComponent.h
[S43]: https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornRiderOath.cpp
[S44]: https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornRiderAerial.cpp
[S45]: https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornRiderThrownWeapons.cpp
[S46]: https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornRiderGameplayAnimations.cpp
[S47]: https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornArenaTrial.cpp
[S48]: https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornRiderFarm.cpp
