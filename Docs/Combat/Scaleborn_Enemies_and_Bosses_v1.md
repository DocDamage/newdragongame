# SCALEBORN — Enemy and Boss Combat Catalogue v1

**Source:** `03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca` · **Status:** complete written design proposal; no runtime change.

This catalogue covers 59 existing hostile design profiles: 41 population model profiles, four sentry roles, one ballista device, twelve native WorldBoss profiles, and the separately identified Rime Warden. Ten camp formations and the ballista operator are mapped variants that reuse those assets. A final antagonist encounter is specified separately as proposed content.

## 1. Combat and continuity contract

**Do not treat 250 HP as the current game.** Dani's 250 HP is a proposed calibration reference. The plugin-loaded MaxHealth has historically been 2,100 and derives from attributes. Reconcile health, damage, armor, healing, upgrades, and saves before enabling these numbers; no live value is changed here.

Proposed ordinary actions deal 20–45 raw damage and boss actions 45–95. The fixed ballista is a deliberate 65-damage siege exception. These are whole-action budgets before defense: divide damage, Impact, and buildup between declared contacts, and never multiply by mesh limbs or repeated overlaps.

### Seven damage channels and mitigation

Physical uses DEF only. Fire, Frost, Storm, Arcane, Venom, and Corruption use WARD plus the matching resistance rating. All final ratings clamp to 0–150, then each typed component is multiplied by `100 / (100 + rating)`. Raised, correctly facing guard mitigation is applied afterward once. A resistance rating is not a percentage immunity. Physical penetration never reduces WARD.

The JSON carries `physical_resistance: null` deliberately: a second Physical resistance field would double-count DEF. Native boss guard multipliers, the Revenant's idle mitigation, the 85-damage heavy threshold, and phase multipliers are documented in current-source fields; they must be explicitly reconciled, never silently stacked with the proposal.

### Status, posture, and timing

Only Bleed, Burn, Frost, and Venom are introduced as buildup statuses. Every meter procs at 100, decays at 20/s after three seconds without buildup, resets on proc, and is locked for its active effect plus three seconds. No active duration refresh is allowed. Elemental damage alone creates no buildup.

| Status | Fixed proc result |
| --- | --- |
| Bleed | 18 Physical over 3 s: three 6-damage ticks. |
| Burn | 20 Fire over 4 s: four 5-damage ticks. |
| Frost | Ordinary movement −15% for 4 s; bosses instead take +8% Impact for 4 s, with no movement or animation slowdown. |
| Venom | 24 Venom over 8 s: eight 3-damage ticks. |

Ticks receive matching armor once, bypass raised guard, and gain no attribute, reinforcement, Focus, perk, critical, or maximum-health multiplier. Protection during narrative transitions and the final killing-blow gate also covers ticks. Buildup is divided between contacts and restricted to the first eligible target of the complete action; every later share remains bound to that target. Matching armor buildup reductions cap at 25% per type and do not come from resistance ratings.

Posture recovers at 20/s after two seconds without a qualifying hit. Break windows are 0.9 s ordinary, 1.2 s elite, and 1.4 s boss, followed by reset and three seconds of break immunity. Explicit profile capacities override the 60/100/200 authoring references. Raised shields multiply incoming Impact by `1 − physical guard / 200`. Existing explicit guard breaks retain authority and must not trigger twice.

Every timing table is proposed seconds, separate from native clip fractions. An action lasts windup + active span + recovery. For N contacts, contact i occurs at `windup + (i−1) × active span/(N−1)`; one-contact impact starts at windup. Divide all budgets evenly. A projectile adds real flight time. If a clip cannot support readable separate contacts, lengthen its action instead of multiplying damage. Parryable attacks use the existing authoritative rider parry event and native timing; no second window or hidden player timing rebalance is introduced. Repeat cooldowns are minimum times between starts, not extra hidden recovery; 999 s marks a once-per-encounter desperation.

### HP and fight-time assumptions

Each boss gives a rough analytical estimate using the equipment formula, a mid-band loadout, 85% successful contacts, and 51–58% damage opportunity. Base HP targets produce about 90–150 seconds of active fighting without cinematic time. Onyx's illustrative +15% DPS is a sensitivity case rather than an implemented multiplier or mandatory contribution. Strong upgrades, maximum attributes, perks, or skilled play can shorten a fight; do not automatically increase HP to cancel progression.

### Rewards and protected story gates

Reward class amounts belong to the progression specification. Replace or merge native reward callbacks once; never pay both native and proposed bounties. No weapon or armor drop is forced here. Exactly five guardians grant the five existing fragment indices. The Rime Warden grants no fragment: its death pays no separate bounty, and Frostbound completion claims its cave-clear reward once after all existing requirements.

Dani is 21, retains her inherited ancestral knowledge, and is the last surviving Dragonborn. Onyx is her dragon. Both survive the hopeful ending. The antagonist's proposed name remains proposed, and he learns Dani survived only at the midpoint. Shattered Oath remains strong but not the strongest weapon and delivers the antagonist's final killing blow through Dani; no sixth part, forge fee, or optional boss is made mandatory.

**Contract sources:** [Docs/Equipment/Scaleborn_Weapons_and_Armor_Catalog_v1.md:47](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Docs/Equipment/Scaleborn_Weapons_and_Armor_Catalog_v1.md#L47-L98) · [Docs/Equipment/Scaleborn_Weapons_and_Armor_Catalog_v1.md:119](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Docs/Equipment/Scaleborn_Weapons_and_Armor_Catalog_v1.md#L119-L162) · [Docs/Progress Snapshot.md:10](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Docs/Progress%20Snapshot.md#L10) · [Docs/Progress Snapshot.md:23](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Docs/Progress%20Snapshot.md#L23) · [Docs/Scaleborn_World_and_Cast_Bible_v1.md:543](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Docs/Scaleborn_World_and_Cast_Bible_v1.md#L543-L551) · [Docs/Fatal Executions Plan.md:3](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Docs/Fatal%20Executions%20Plan.md#L3)

## 2. Coverage overview

| Group | Existing profiles | Variant policy |
| --- | ---: | --- |
| Hostile population models | 41 | Each source ID has one complete proposed profile. |
| Sentry roles | 4 | Sentry, Shield, Archer, Charger; authored guard labels reuse these. |
| Ballista device | 1 | Engine separate from Sentry operator; no duplicate bounty. |
| Native WorldBoss profiles | 12 | Five shard guardians and seven optional bosses. |
| Rime Warden | 1 | Separate encounter, shared Ironhide current mesh/profile. |
| Existing hostile total | **59** | Camp leaders and operators are variants, not new imports. |
| Camp formation variants | 10 | Thirty member placement IDs, including ten leaders. |
| Finale | 1 proposal | Not an existing profile or confirmed proper name. |

Friendly residents, animals, Lookout, and Drummer are excluded from hostile counts. Test fixtures, props, projectiles, and environmental hazards are dependencies rather than additional character profiles. Source/setup coverage does not assert that every referenced binary package exists or is cooked.

## 3. Complete hostile population profiles

The generic native roles currently share 88/145/215 HP and 12/19/30 base Power for Quick/Mystic/Heavy. Their detailed source fields retain every native modifier. The proposed names below never rename source asset packages or persistence IDs.

### Wreckside Goblin

**ID:** `Population.Crouching_Goblin` · **Classification:** ordinary · **Name status:** proposed display name; source identifier is unchanged.

A small wreck scavenger attacks from the edge of the salvage trail, then retreats behind heavier companions. Its low stance conceals a short reach rather than granting an invisible dodge bonus.

**Description status:** proposed local combat characterization, not new campaign canon.

**Current source:** `Crouching_Goblin`, Quick, PirateBeach / `WreckEnemies`; HP 88; raw Strike/AltStrike/FollowUp/PowerStrike 12 / 12 / 8.64 / 15.24. Source display: Crouching Goblin.
**Asset candidates:** `/Game/Scaleborn/World/Population/Enemies/Crouching_Goblin/SK_Model`; `/Game/Scaleborn/World/Population/Enemies/Crouching_Goblin/SM_Model`.

**Proposed stats:** HP **100**, DEF **8**, WARD **0**, posture **60**. Resistance ratings: Fire 0, Frost 0, Storm 0, Arcane 0, Venom 0, Corruption 0. Physical uses DEF alone.

| Proposed action | Raw typed damage / whole action | Impact | Windup / active / recovery (s) | Contacts | Block / parry | Buildup |
| --- | --- | ---: | --- | ---: | --- | --- |
| Low scrap cut | 22 Physical | 13 | 0.55 / 0.14 / 0.6 | 1 | Yes / Yes | None |
| Two-step rake | 26 Physical | 18 | 0.75 / 0.38 / 0.8 | 2 | Yes / Yes | None |
| Desperate overhead | 31 Physical | 28 | 1 / 0.18 / 1 | 1 | Yes / Yes | None |

**Tells and counters:**

- **Low scrap cut:** Shoulders sink before it springs toward the nearest ankle Counter: roll past its weapon side and punish the landing. Repeat-start minimum: 0 s; selection: normal selection.
- **Two-step rake:** Shoulders sink before it springs toward the nearest ankle; the second contact has a separate shoulder or limb reset Counter: roll past its weapon side and punish the landing. Repeat-start minimum: 0 s; selection: normal selection.
- **Desperate overhead:** Shoulders sink before it springs toward the nearest ankle Counter: roll past its weapon side and punish the landing. Repeat-start minimum: 5 s; selection: Use after two ordinary commitments; do not overlap another nearby enemy's heavy tell.

**Behavior:** Shoulders sink before it springs toward the nearest ankle; roll past its weapon side and punish the landing. Allow at most two nearby enemies to commit ordinary attacks together and only one major ground/charge attack; this token policy requires implementation. Respect existing home leashes, camp orders, and line-of-sight; never acquire Dani through a wall or imply pre-midpoint antagonist orders.

**Additional counters:** roll past its weapon side and punish the landing. Low resistance is a relative opening, not a negative-rating damage multiplier or immunity bypass. Posture break follows the shared 20/s recovery and immunity contract; cosmetic hit reactions alone do not count.

**Onyx:** Outdoor encounters allow Onyx to pressure a flank or punish a committed heavy; enemy attacks need mounted-target and body-region validation first. Use actual capsule and camera clearance. In tight Dragon Cave passages Onyx remains outside the local encounter; do not shrink or teleport the dragon to force access. No generic paired finisher on nonhumanoid or incompatible rigs. Existing compatible chain/paired support requires skeleton and height validation. No hidden dragon damage multiplier and no automatic enemy HP increase. Account for Onyx's contributed damage once in encounter tuning.

**Reward class:** `Bounty.Ordinary` — single eligible defeat transaction. Merge or replace native AwardDefeat in the progression integration; never pay both the old native grant and this proposal.

**Implementation hooks:** Stable definition lookup by source model ID plus encounter variant; no asset-package rename. Route all outgoing and incoming typed damage, Impact, and buildup through the equipment combat contract once. Preserve current animation skeleton checks and static-mesh fallback, but static fallback cannot prove combat-animation readiness.

**Asset hooks:**

- **existing referenced meshes:** /Game/Scaleborn/World/Population/Enemies/Crouching_Goblin/SK_Model; /Game/Scaleborn/World/Population/Enemies/Crouching_Goblin/SM_Model
- **existing animation folder:** /Game/Scaleborn/World/Population/Enemies/Crouching_Goblin/
- **reuse first:** A_Strike; A_AltStrike; A_FollowUp; A_PowerStrike; A_Recover; directional hit reactions
- **needs validation or authoring:** Proposed contact windows and recovery timing; readable low-light tells and weapon/limb collision; distinct attack and impact audio
- **paired finisher note:** Compatible upright rigs only; source plan reports 15 compatible population rigs, not universal coverage.
- **human asset request:** No new model purchase established. Provide original licensed source assets only if the existing referenced package is unavailable; commission missing choreography after the animation audit.

**Source:** [Source/Scaleborn/ScalebornPopulation.cpp:41](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulation.cpp#L41) · [Source/Scaleborn/ScalebornPopulationCharacter.cpp:268](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulationCharacter.cpp#L268-L355) · [Source/Scaleborn/ScalebornPopulationCharacter.cpp:580](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulationCharacter.cpp#L580-L617)

### Wreckbone Knight

**ID:** `Population.Skeleton_Knight` · **Classification:** elite · **Name status:** proposed display name; source identifier is unchanged.

A skeletal watchman holds the broad path between broken cargo and the wreck. Its deliberate weapon recovery gives Dani time to work around its guard and keeps the narrow route readable.

**Description status:** proposed local combat characterization, not new campaign canon.

**Current source:** `Skeleton_Knight`, Heavy, PirateBeach / `WreckEnemies`; HP 215; raw Strike/AltStrike/FollowUp/PowerStrike 30 / 30 / 21.6 / 38.1. Source display: Skeleton Knight.
**Asset candidates:** `/Game/Scaleborn/World/Population/Enemies/Skeleton_Knight/SK_Model`; `/Game/Scaleborn/World/Population/Enemies/Skeleton_Knight/SM_Model`.

**Proposed stats:** HP **225**, DEF **32**, WARD **8**, posture **100**. Resistance ratings: Fire 0, Frost 0, Storm 0, Arcane 0, Venom 0, Corruption 0. Physical uses DEF alone.

| Proposed action | Raw typed damage / whole action | Impact | Windup / active / recovery (s) | Contacts | Block / parry | Buildup |
| --- | --- | ---: | --- | ---: | --- | --- |
| Rustblade sweep | 32 Physical | 23 | 0.85 / 0.2 / 0.9 | 1 | Yes / Yes | Bleed 18 |
| Cross-body return | 36 Physical | 27 | 1 / 0.48 / 1.05 | 2 | Yes / Yes | Bleed 22 |
| Graveward cleave | 41 Physical | 38 | 1.25 / 0.22 / 1.25 | 1 | No / No | Bleed 30 |

**Tells and counters:**

- **Rustblade sweep:** The sword draws across the chest before the sweep Counter: circle its unarmed side and punish after the long downward strike. Repeat-start minimum: 0 s; selection: normal selection.
- **Cross-body return:** The sword draws across the chest before the sweep; the second contact has a separate shoulder or limb reset Counter: circle its unarmed side and punish after the long downward strike. Repeat-start minimum: 0 s; selection: normal selection.
- **Graveward cleave:** The sword draws across the chest before the sweep; the long windup is accompanied by the common unblockable ground outline Counter: circle its unarmed side and punish after the long downward strike. Repeat-start minimum: 5 s; selection: Use after two ordinary commitments; do not overlap another nearby enemy's heavy tell.

**Behavior:** The sword draws across the chest before the sweep; circle its unarmed side and punish after the long downward strike. Allow at most two nearby enemies to commit ordinary attacks together and only one major ground/charge attack; this token policy requires implementation. Respect existing home leashes, camp orders, and line-of-sight; never acquire Dani through a wall or imply pre-midpoint antagonist orders.

**Additional counters:** circle its unarmed side and punish after the long downward strike. Low resistance is a relative opening, not a negative-rating damage multiplier or immunity bypass. Posture break follows the shared 20/s recovery and immunity contract; cosmetic hit reactions alone do not count.

**Onyx:** Outdoor encounters allow Onyx to pressure a flank or punish a committed heavy; enemy attacks need mounted-target and body-region validation first. Use actual capsule and camera clearance. In tight Dragon Cave passages Onyx remains outside the local encounter; do not shrink or teleport the dragon to force access. No generic paired finisher on nonhumanoid or incompatible rigs. Existing compatible chain/paired support requires skeleton and height validation. No hidden dragon damage multiplier and no automatic enemy HP increase. Account for Onyx's contributed damage once in encounter tuning.

**Reward class:** `Bounty.Elite` — single eligible defeat transaction. Merge or replace native AwardDefeat in the progression integration; never pay both the old native grant and this proposal.

**Implementation hooks:** Stable definition lookup by source model ID plus encounter variant; no asset-package rename. Route all outgoing and incoming typed damage, Impact, and buildup through the equipment combat contract once. Preserve current animation skeleton checks and static-mesh fallback, but static fallback cannot prove combat-animation readiness.

**Asset hooks:**

- **existing referenced meshes:** /Game/Scaleborn/World/Population/Enemies/Skeleton_Knight/SK_Model; /Game/Scaleborn/World/Population/Enemies/Skeleton_Knight/SM_Model
- **existing animation folder:** /Game/Scaleborn/World/Population/Enemies/Skeleton_Knight/
- **reuse first:** A_Strike; A_AltStrike; A_FollowUp; A_PowerStrike; A_Recover; directional hit reactions
- **needs validation or authoring:** Proposed contact windows and recovery timing; readable low-light tells and weapon/limb collision; distinct attack and impact audio
- **paired finisher note:** Compatible upright rigs only; source plan reports 15 compatible population rigs, not universal coverage.
- **human asset request:** No new model purchase established. Provide original licensed source assets only if the existing referenced package is unavailable; commission missing choreography after the animation audit.

**Source:** [Source/Scaleborn/ScalebornPopulation.cpp:42](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulation.cpp#L42) · [Source/Scaleborn/ScalebornPopulationCharacter.cpp:268](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulationCharacter.cpp#L268-L355) · [Source/Scaleborn/ScalebornPopulationCharacter.cpp:580](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulationCharacter.cpp#L580-L617)

### Headless Wreckguard

**ID:** `Population.Headless_Horseman` · **Classification:** elite · **Name status:** proposed display name; source identifier is unchanged.

The headless wreckguard is a towering foot combatant in its current placement. Broad turns and a committed overhead strike make its facing readable without inventing a mounted enemy system.

**Description status:** proposed local combat characterization, not new campaign canon.

**Current source:** `Headless_Horseman`, Heavy, PirateBeach / `WreckEnemies`; HP 215; raw Strike/AltStrike/FollowUp/PowerStrike 30 / 30 / 21.6 / 38.1. Source display: Headless Horseman.
**Asset candidates:** `/Game/Scaleborn/World/Population/Enemies/Headless_Horseman/SK_Model`; `/Game/Scaleborn/World/Population/Enemies/Headless_Horseman/SM_Model`.

**Proposed stats:** HP **250**, DEF **30**, WARD **15**, posture **100**. Resistance ratings: Fire 0, Frost 0, Storm 0, Arcane 0, Venom 0, Corruption 20. Physical uses DEF alone.

| Proposed action | Raw typed damage / whole action | Impact | Windup / active / recovery (s) | Contacts | Block / parry | Buildup |
| --- | --- | ---: | --- | ---: | --- | --- |
| Neckless cleave | 25 Physical + 10 Corruption | 23 | 0.85 / 0.2 / 0.9 | 1 | Yes / Yes | None |
| Blind-side return | 27 Physical + 12 Corruption | 27 | 1 / 0.48 / 1.05 | 2 | Yes / Yes | None |
| Wreckbreaker | 31 Physical + 13 Corruption | 38 | 1.25 / 0.22 / 1.25 | 1 | No / No | None |

**Tells and counters:**

- **Neckless cleave:** The whole torso turns to acquire a target Counter: step behind the planted foot instead of rolling backward into the broad arc. Repeat-start minimum: 0 s; selection: normal selection.
- **Blind-side return:** The whole torso turns to acquire a target; the second contact has a separate shoulder or limb reset Counter: step behind the planted foot instead of rolling backward into the broad arc. Repeat-start minimum: 0 s; selection: normal selection.
- **Wreckbreaker:** The whole torso turns to acquire a target; the long windup is accompanied by the common unblockable ground outline Counter: step behind the planted foot instead of rolling backward into the broad arc. Repeat-start minimum: 5 s; selection: Use after two ordinary commitments; do not overlap another nearby enemy's heavy tell.

**Behavior:** The whole torso turns to acquire a target; step behind the planted foot instead of rolling backward into the broad arc. Allow at most two nearby enemies to commit ordinary attacks together and only one major ground/charge attack; this token policy requires implementation. Respect existing home leashes, camp orders, and line-of-sight; never acquire Dani through a wall or imply pre-midpoint antagonist orders.

**Additional counters:** step behind the planted foot instead of rolling backward into the broad arc. Low resistance is a relative opening, not a negative-rating damage multiplier or immunity bypass. Posture break follows the shared 20/s recovery and immunity contract; cosmetic hit reactions alone do not count.

**Onyx:** Outdoor encounters allow Onyx to pressure a flank or punish a committed heavy; enemy attacks need mounted-target and body-region validation first. Use actual capsule and camera clearance. In tight Dragon Cave passages Onyx remains outside the local encounter; do not shrink or teleport the dragon to force access. No generic paired finisher on nonhumanoid or incompatible rigs. Existing compatible chain/paired support requires skeleton and height validation. No hidden dragon damage multiplier and no automatic enemy HP increase. Account for Onyx's contributed damage once in encounter tuning.

**Reward class:** `Bounty.Elite` — single eligible defeat transaction. Merge or replace native AwardDefeat in the progression integration; never pay both the old native grant and this proposal.

**Implementation hooks:** Stable definition lookup by source model ID plus encounter variant; no asset-package rename. Route all outgoing and incoming typed damage, Impact, and buildup through the equipment combat contract once. Preserve current animation skeleton checks and static-mesh fallback, but static fallback cannot prove combat-animation readiness.

**Asset hooks:**

- **existing referenced meshes:** /Game/Scaleborn/World/Population/Enemies/Headless_Horseman/SK_Model; /Game/Scaleborn/World/Population/Enemies/Headless_Horseman/SM_Model
- **existing animation folder:** /Game/Scaleborn/World/Population/Enemies/Headless_Horseman/
- **reuse first:** A_Strike; A_AltStrike; A_FollowUp; A_PowerStrike; A_Recover; directional hit reactions
- **needs validation or authoring:** Proposed contact windows and recovery timing; readable low-light tells and weapon/limb collision; distinct attack and impact audio
- **paired finisher note:** Compatible upright rigs only; source plan reports 15 compatible population rigs, not universal coverage.
- **human asset request:** No new model purchase established. Provide original licensed source assets only if the existing referenced package is unavailable; commission missing choreography after the animation audit.

**Source:** [Source/Scaleborn/ScalebornPopulation.cpp:43](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulation.cpp#L43) · [Source/Scaleborn/ScalebornPopulationCharacter.cpp:268](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulationCharacter.cpp#L268-L355) · [Source/Scaleborn/ScalebornPopulationCharacter.cpp:580](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulationCharacter.cpp#L580-L617)

### Bloodbound Skeleton Berserker

**ID:** `Population.Bloodbound_Skeleton_Berserker` · **Classification:** elite · **Name status:** proposed display name; source identifier is unchanged.

This cove berserker crowds the player with a hooked opener and a ragged second cut. A missed heavy leaves it exposed long enough for one deliberate counteraction.

**Description status:** proposed local combat characterization, not new campaign canon.

**Current source:** `Bloodbound_Skeleton_Berserker`, Heavy, PirateBeach / `CoveEnemies`; HP 215; raw Strike/AltStrike/FollowUp/PowerStrike 30 / 30 / 21.6 / 38.1. Source display: Bloodbound Skeleton Berserker.
**Asset candidates:** `/Game/Scaleborn/World/Population/Enemies/Bloodbound_Skeleton_Berserker/SK_Model`; `/Game/Scaleborn/World/Population/Enemies/Bloodbound_Skeleton_Berserker/SM_Model`.

**Proposed stats:** HP **245**, DEF **22**, WARD **8**, posture **95**. Resistance ratings: Fire 0, Frost 0, Storm 0, Arcane 0, Venom 0, Corruption 0. Physical uses DEF alone.

| Proposed action | Raw typed damage / whole action | Impact | Windup / active / recovery (s) | Contacts | Block / parry | Buildup |
| --- | --- | ---: | --- | ---: | --- | --- |
| Bloodbound hook | 34 Physical | 23 | 0.85 / 0.2 / 0.9 | 1 | Yes / Yes | Bleed 18 |
| Ribcage crosscut | 38 Physical | 27 | 1 / 0.48 / 1.05 | 2 | Yes / Yes | Bleed 22 |
| Cove splitter | 43 Physical | 38 | 1.25 / 0.22 / 1.25 | 1 | No / No | Bleed 30 |

**Tells and counters:**

- **Bloodbound hook:** It lifts both shoulders and opens the ribcage before the heavy Counter: block the first cut only if there is posture room, then leave the follow-up lane. Repeat-start minimum: 0 s; selection: normal selection.
- **Ribcage crosscut:** It lifts both shoulders and opens the ribcage before the heavy; the second contact has a separate shoulder or limb reset Counter: block the first cut only if there is posture room, then leave the follow-up lane. Repeat-start minimum: 0 s; selection: normal selection.
- **Cove splitter:** It lifts both shoulders and opens the ribcage before the heavy; the long windup is accompanied by the common unblockable ground outline Counter: block the first cut only if there is posture room, then leave the follow-up lane. Repeat-start minimum: 5 s; selection: Use after two ordinary commitments; do not overlap another nearby enemy's heavy tell.

**Behavior:** It lifts both shoulders and opens the ribcage before the heavy; block the first cut only if there is posture room, then leave the follow-up lane. Allow at most two nearby enemies to commit ordinary attacks together and only one major ground/charge attack; this token policy requires implementation. Respect existing home leashes, camp orders, and line-of-sight; never acquire Dani through a wall or imply pre-midpoint antagonist orders.

**Additional counters:** block the first cut only if there is posture room, then leave the follow-up lane. Low resistance is a relative opening, not a negative-rating damage multiplier or immunity bypass. Posture break follows the shared 20/s recovery and immunity contract; cosmetic hit reactions alone do not count.

**Onyx:** Outdoor encounters allow Onyx to pressure a flank or punish a committed heavy; enemy attacks need mounted-target and body-region validation first. Use actual capsule and camera clearance. In tight Dragon Cave passages Onyx remains outside the local encounter; do not shrink or teleport the dragon to force access. No generic paired finisher on nonhumanoid or incompatible rigs. Existing compatible chain/paired support requires skeleton and height validation. No hidden dragon damage multiplier and no automatic enemy HP increase. Account for Onyx's contributed damage once in encounter tuning.

**Reward class:** `Bounty.Elite` — single eligible defeat transaction. Merge or replace native AwardDefeat in the progression integration; never pay both the old native grant and this proposal.

**Implementation hooks:** Stable definition lookup by source model ID plus encounter variant; no asset-package rename. Route all outgoing and incoming typed damage, Impact, and buildup through the equipment combat contract once. Preserve current animation skeleton checks and static-mesh fallback, but static fallback cannot prove combat-animation readiness.

**Asset hooks:**

- **existing referenced meshes:** /Game/Scaleborn/World/Population/Enemies/Bloodbound_Skeleton_Berserker/SK_Model; /Game/Scaleborn/World/Population/Enemies/Bloodbound_Skeleton_Berserker/SM_Model
- **existing animation folder:** /Game/Scaleborn/World/Population/Enemies/Bloodbound_Skeleton_Berserker/
- **reuse first:** A_Strike; A_AltStrike; A_FollowUp; A_PowerStrike; A_Recover; directional hit reactions
- **needs validation or authoring:** Proposed contact windows and recovery timing; readable low-light tells and weapon/limb collision; distinct attack and impact audio
- **paired finisher note:** Compatible upright rigs only; source plan reports 15 compatible population rigs, not universal coverage.
- **human asset request:** No new model purchase established. Provide original licensed source assets only if the existing referenced package is unavailable; commission missing choreography after the animation audit.

**Source:** [Source/Scaleborn/ScalebornPopulation.cpp:46](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulation.cpp#L46) · [Source/Scaleborn/ScalebornPopulationCharacter.cpp:268](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulationCharacter.cpp#L268-L355) · [Source/Scaleborn/ScalebornPopulationCharacter.cpp:580](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulationCharacter.cpp#L580-L617)

### Splitstone Axe Giant

**ID:** `Population.Axe_Giant_Rigged` · **Classification:** elite · **Name status:** proposed display name; source identifier is unchanged.

A giant patrols the sanctuary-side grassland and can also lead Splitstone's hunting formation. Its axe marks a wide danger lane that rewards closing beside the haft after commitment.

**Description status:** proposed local combat characterization, not new campaign canon.

**Current source:** `Axe_Giant_Rigged`, Heavy, NativeAmericanVillage / `VillageEnemies`; HP 215; raw Strike/AltStrike/FollowUp/PowerStrike 30 / 30 / 21.6 / 38.1. Source display: Axe Giant.
**Asset candidates:** `/Game/Scaleborn/World/Population/Enemies/Axe_Giant_Rigged/SK_Model`; `/Game/Scaleborn/World/Population/Enemies/Axe_Giant_Rigged/SM_Model`.

**Proposed stats:** HP **300**, DEF **25**, WARD **5**, posture **105**. Resistance ratings: Fire 0, Frost 0, Storm 0, Arcane 0, Venom 0, Corruption 0. Physical uses DEF alone.

| Proposed action | Raw typed damage / whole action | Impact | Windup / active / recovery (s) | Contacts | Block / parry | Buildup |
| --- | --- | ---: | --- | ---: | --- | --- |
| Axe gate | 38 Physical | 23 | 0.85 / 0.2 / 0.9 | 1 | Yes / Yes | None |
| Backswing pair | 42 Physical | 27 | 1 / 0.48 / 1.05 | 2 | Yes / Yes | None |
| Trail splitter | 45 Physical | 38 | 1.25 / 0.22 / 1.25 | 1 | No / No | None |

**Tells and counters:**

- **Axe gate:** The axe rises above the outside shoulder with both feet set Counter: move toward the haft side and punish the grounded head. Repeat-start minimum: 0 s; selection: normal selection.
- **Backswing pair:** The axe rises above the outside shoulder with both feet set; the second contact has a separate shoulder or limb reset Counter: move toward the haft side and punish the grounded head. Repeat-start minimum: 0 s; selection: normal selection.
- **Trail splitter:** The axe rises above the outside shoulder with both feet set; the long windup is accompanied by the common unblockable ground outline Counter: move toward the haft side and punish the grounded head. Repeat-start minimum: 5 s; selection: Use after two ordinary commitments; do not overlap another nearby enemy's heavy tell.

**Behavior:** The axe rises above the outside shoulder with both feet set; move toward the haft side and punish the grounded head. Allow at most two nearby enemies to commit ordinary attacks together and only one major ground/charge attack; this token policy requires implementation. Respect existing home leashes, camp orders, and line-of-sight; never acquire Dani through a wall or imply pre-midpoint antagonist orders.

**Additional counters:** move toward the haft side and punish the grounded head. Low resistance is a relative opening, not a negative-rating damage multiplier or immunity bypass. Posture break follows the shared 20/s recovery and immunity contract; cosmetic hit reactions alone do not count.

**Onyx:** Outdoor encounters allow Onyx to pressure a flank or punish a committed heavy; enemy attacks need mounted-target and body-region validation first. Use actual capsule and camera clearance. In tight Dragon Cave passages Onyx remains outside the local encounter; do not shrink or teleport the dragon to force access. No generic paired finisher on nonhumanoid or incompatible rigs. Existing compatible chain/paired support requires skeleton and height validation. No hidden dragon damage multiplier and no automatic enemy HP increase. Account for Onyx's contributed damage once in encounter tuning.

**Reward class:** `Bounty.Elite` — single eligible defeat transaction. Merge or replace native AwardDefeat in the progression integration; never pay both the old native grant and this proposal.

**Implementation hooks:** Stable definition lookup by source model ID plus encounter variant; no asset-package rename. Route all outgoing and incoming typed damage, Impact, and buildup through the equipment combat contract once. Preserve current animation skeleton checks and static-mesh fallback, but static fallback cannot prove combat-animation readiness.

**Asset hooks:**

- **existing referenced meshes:** /Game/Scaleborn/World/Population/Enemies/Axe_Giant_Rigged/SK_Model; /Game/Scaleborn/World/Population/Enemies/Axe_Giant_Rigged/SM_Model
- **existing animation folder:** /Game/Scaleborn/World/Population/Enemies/Axe_Giant_Rigged/
- **reuse first:** A_Strike; A_AltStrike; A_FollowUp; A_PowerStrike; A_Recover; directional hit reactions
- **needs validation or authoring:** Proposed contact windows and recovery timing; readable low-light tells and weapon/limb collision; distinct attack and impact audio
- **paired finisher note:** Compatible upright rigs only; source plan reports 15 compatible population rigs, not universal coverage.
- **human asset request:** No new model purchase established. Provide original licensed source assets only if the existing referenced package is unavailable; commission missing choreography after the animation audit.

**Source:** [Source/Scaleborn/ScalebornPopulation.cpp:59](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulation.cpp#L59) · [Source/Scaleborn/ScalebornPopulationCharacter.cpp:268](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulationCharacter.cpp#L268-L355) · [Source/Scaleborn/ScalebornPopulationCharacter.cpp:580](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulationCharacter.cpp#L580-L617)

### Ridgewatch Giant

**ID:** `Population.Bearded_Giant_Rigged` · **Classification:** elite · **Name status:** proposed display name; source identifier is unchanged.

This heavily built giant watches open slopes and the Rimefang ore road. It uses its weight to deny a straight approach but turns slowly after a committed strike.

**Description status:** proposed local combat characterization, not new campaign canon.

**Current source:** `Bearded_Giant_Rigged`, Heavy, NativeAmericanVillage / `VillageEnemies`; HP 215; raw Strike/AltStrike/FollowUp/PowerStrike 30 / 30 / 21.6 / 38.1. Source display: Bearded Giant.
**Asset candidates:** `/Game/Scaleborn/World/Population/Enemies/Bearded_Giant_Rigged/SK_Model`; `/Game/Scaleborn/World/Population/Enemies/Bearded_Giant_Rigged/SM_Model`.

**Proposed stats:** HP **290**, DEF **22**, WARD **8**, posture **100**. Resistance ratings: Fire 0, Frost 0, Storm 0, Arcane 0, Venom 0, Corruption 0. Physical uses DEF alone.

| Proposed action | Raw typed damage / whole action | Impact | Windup / active / recovery (s) | Contacts | Block / parry | Buildup |
| --- | --- | ---: | --- | ---: | --- | --- |
| Low cudgel sweep | 36 Physical | 23 | 0.85 / 0.2 / 0.9 | 1 | Yes / Yes | None |
| Shoulder return | 40 Physical | 27 | 1 / 0.48 / 1.05 | 2 | Yes / Yes | None |
| Ridgefall | 45 Physical | 38 | 1.25 / 0.22 / 1.25 | 1 | No / No | None |

**Tells and counters:**

- **Low cudgel sweep:** Its beard and chest move with a full torso windup Counter: stay outside the lead foot until the downswing, then cross its rear quarter. Repeat-start minimum: 0 s; selection: normal selection.
- **Shoulder return:** Its beard and chest move with a full torso windup; the second contact has a separate shoulder or limb reset Counter: stay outside the lead foot until the downswing, then cross its rear quarter. Repeat-start minimum: 0 s; selection: normal selection.
- **Ridgefall:** Its beard and chest move with a full torso windup; the long windup is accompanied by the common unblockable ground outline Counter: stay outside the lead foot until the downswing, then cross its rear quarter. Repeat-start minimum: 5 s; selection: Use after two ordinary commitments; do not overlap another nearby enemy's heavy tell.

**Behavior:** Its beard and chest move with a full torso windup; stay outside the lead foot until the downswing, then cross its rear quarter. Allow at most two nearby enemies to commit ordinary attacks together and only one major ground/charge attack; this token policy requires implementation. Respect existing home leashes, camp orders, and line-of-sight; never acquire Dani through a wall or imply pre-midpoint antagonist orders.

**Additional counters:** stay outside the lead foot until the downswing, then cross its rear quarter. Low resistance is a relative opening, not a negative-rating damage multiplier or immunity bypass. Posture break follows the shared 20/s recovery and immunity contract; cosmetic hit reactions alone do not count.

**Onyx:** Outdoor encounters allow Onyx to pressure a flank or punish a committed heavy; enemy attacks need mounted-target and body-region validation first. Use actual capsule and camera clearance. In tight Dragon Cave passages Onyx remains outside the local encounter; do not shrink or teleport the dragon to force access. No generic paired finisher on nonhumanoid or incompatible rigs. Existing compatible chain/paired support requires skeleton and height validation. No hidden dragon damage multiplier and no automatic enemy HP increase. Account for Onyx's contributed damage once in encounter tuning.

**Reward class:** `Bounty.Elite` — single eligible defeat transaction. Merge or replace native AwardDefeat in the progression integration; never pay both the old native grant and this proposal.

**Implementation hooks:** Stable definition lookup by source model ID plus encounter variant; no asset-package rename. Route all outgoing and incoming typed damage, Impact, and buildup through the equipment combat contract once. Preserve current animation skeleton checks and static-mesh fallback, but static fallback cannot prove combat-animation readiness.

**Asset hooks:**

- **existing referenced meshes:** /Game/Scaleborn/World/Population/Enemies/Bearded_Giant_Rigged/SK_Model; /Game/Scaleborn/World/Population/Enemies/Bearded_Giant_Rigged/SM_Model
- **existing animation folder:** /Game/Scaleborn/World/Population/Enemies/Bearded_Giant_Rigged/
- **reuse first:** A_Strike; A_AltStrike; A_FollowUp; A_PowerStrike; A_Recover; directional hit reactions
- **needs validation or authoring:** Proposed contact windows and recovery timing; readable low-light tells and weapon/limb collision; distinct attack and impact audio
- **paired finisher note:** Compatible upright rigs only; source plan reports 15 compatible population rigs, not universal coverage.
- **human asset request:** No new model purchase established. Provide original licensed source assets only if the existing referenced package is unavailable; commission missing choreography after the animation audit.

**Source:** [Source/Scaleborn/ScalebornPopulation.cpp:60](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulation.cpp#L60) · [Source/Scaleborn/ScalebornPopulationCharacter.cpp:268](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulationCharacter.cpp#L268-L355) · [Source/Scaleborn/ScalebornPopulationCharacter.cpp:580](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulationCharacter.cpp#L580-L617)

### Hidebound Hunter

**ID:** `Population.Leather_Giant_Rigged` · **Classification:** elite · **Name status:** proposed display name; source identifier is unchanged.

A leather-clad hunter uses broad swings to push travelers toward another member of its group. It is easier to hurt than a plated giant, but its recovery step changes the next attack's angle.

**Description status:** proposed local combat characterization, not new campaign canon.

**Current source:** `Leather_Giant_Rigged`, Heavy, NativeAmericanVillage / `VillageEnemies`; HP 215; raw Strike/AltStrike/FollowUp/PowerStrike 30 / 30 / 21.6 / 38.1. Source display: Leather Giant.
**Asset candidates:** `/Game/Scaleborn/World/Population/Enemies/Leather_Giant_Rigged/SK_Model`; `/Game/Scaleborn/World/Population/Enemies/Leather_Giant_Rigged/SM_Model`.

**Proposed stats:** HP **270**, DEF **18**, WARD **5**, posture **90**. Resistance ratings: Fire 0, Frost 0, Storm 0, Arcane 0, Venom 0, Corruption 0. Physical uses DEF alone.

| Proposed action | Raw typed damage / whole action | Impact | Windup / active / recovery (s) | Contacts | Block / parry | Buildup |
| --- | --- | ---: | --- | ---: | --- | --- |
| Hideguard sweep | 35 Physical | 23 | 0.85 / 0.2 / 0.9 | 1 | Yes / Yes | None |
| Crossing pursuit | 39 Physical | 27 | 1 / 0.48 / 1.05 | 2 | Yes / Yes | None |
| Hunter's stamp | 44 Physical | 38 | 1.25 / 0.22 / 1.25 | 1 | No / No | None |

**Tells and counters:**

- **Hideguard sweep:** The leading shoulder pulls back while the rear foot plants Counter: draw it away from its partners and counter the fixed landing spot. Repeat-start minimum: 0 s; selection: normal selection.
- **Crossing pursuit:** The leading shoulder pulls back while the rear foot plants; the second contact has a separate shoulder or limb reset Counter: draw it away from its partners and counter the fixed landing spot. Repeat-start minimum: 0 s; selection: normal selection.
- **Hunter's stamp:** The leading shoulder pulls back while the rear foot plants; the long windup is accompanied by the common unblockable ground outline Counter: draw it away from its partners and counter the fixed landing spot. Repeat-start minimum: 5 s; selection: Use after two ordinary commitments; do not overlap another nearby enemy's heavy tell.

**Behavior:** The leading shoulder pulls back while the rear foot plants; draw it away from its partners and counter the fixed landing spot. Allow at most two nearby enemies to commit ordinary attacks together and only one major ground/charge attack; this token policy requires implementation. Respect existing home leashes, camp orders, and line-of-sight; never acquire Dani through a wall or imply pre-midpoint antagonist orders.

**Additional counters:** draw it away from its partners and counter the fixed landing spot. Low resistance is a relative opening, not a negative-rating damage multiplier or immunity bypass. Posture break follows the shared 20/s recovery and immunity contract; cosmetic hit reactions alone do not count.

**Onyx:** Outdoor encounters allow Onyx to pressure a flank or punish a committed heavy; enemy attacks need mounted-target and body-region validation first. Use actual capsule and camera clearance. In tight Dragon Cave passages Onyx remains outside the local encounter; do not shrink or teleport the dragon to force access. No generic paired finisher on nonhumanoid or incompatible rigs. Existing compatible chain/paired support requires skeleton and height validation. No hidden dragon damage multiplier and no automatic enemy HP increase. Account for Onyx's contributed damage once in encounter tuning.

**Reward class:** `Bounty.Elite` — single eligible defeat transaction. Merge or replace native AwardDefeat in the progression integration; never pay both the old native grant and this proposal.

**Implementation hooks:** Stable definition lookup by source model ID plus encounter variant; no asset-package rename. Route all outgoing and incoming typed damage, Impact, and buildup through the equipment combat contract once. Preserve current animation skeleton checks and static-mesh fallback, but static fallback cannot prove combat-animation readiness.

**Asset hooks:**

- **existing referenced meshes:** /Game/Scaleborn/World/Population/Enemies/Leather_Giant_Rigged/SK_Model; /Game/Scaleborn/World/Population/Enemies/Leather_Giant_Rigged/SM_Model
- **existing animation folder:** /Game/Scaleborn/World/Population/Enemies/Leather_Giant_Rigged/
- **reuse first:** A_Strike; A_AltStrike; A_FollowUp; A_PowerStrike; A_Recover; directional hit reactions
- **needs validation or authoring:** Proposed contact windows and recovery timing; readable low-light tells and weapon/limb collision; distinct attack and impact audio
- **paired finisher note:** Compatible upright rigs only; source plan reports 15 compatible population rigs, not universal coverage.
- **human asset request:** No new model purchase established. Provide original licensed source assets only if the existing referenced package is unavailable; commission missing choreography after the animation audit.

**Source:** [Source/Scaleborn/ScalebornPopulation.cpp:61](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulation.cpp#L61) · [Source/Scaleborn/ScalebornPopulationCharacter.cpp:268](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulationCharacter.cpp#L268-L355) · [Source/Scaleborn/ScalebornPopulationCharacter.cpp:580](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulationCharacter.cpp#L580-L617)

### Plainward Ogre

**ID:** `Population.Ogre_Giant_Rigged` · **Classification:** elite · **Name status:** proposed display name; source identifier is unchanged.

The ogre dominates a short patch of the plains with close, heavy blows. Its threat comes from reach and commitment rather than fast pursuit or an unexplained enrage multiplier.

**Description status:** proposed local combat characterization, not new campaign canon.

**Current source:** `Ogre_Giant_Rigged`, Heavy, NativeAmericanVillage / `VillageEnemies`; HP 215; raw Strike/AltStrike/FollowUp/PowerStrike 30 / 30 / 21.6 / 38.1. Source display: Ogre Giant.
**Asset candidates:** `/Game/Scaleborn/World/Population/Enemies/Ogre_Giant_Rigged/SK_Model`; `/Game/Scaleborn/World/Population/Enemies/Ogre_Giant_Rigged/SM_Model`.

**Proposed stats:** HP **285**, DEF **20**, WARD **3**, posture **100**. Resistance ratings: Fire 0, Frost 0, Storm 0, Arcane 0, Venom 0, Corruption 0. Physical uses DEF alone.

| Proposed action | Raw typed damage / whole action | Impact | Windup / active / recovery (s) | Contacts | Block / parry | Buildup |
| --- | --- | ---: | --- | ---: | --- | --- |
| Ogre backhand | 37 Physical | 23 | 0.85 / 0.2 / 0.9 | 1 | Yes / Yes | None |
| Two-fist press | 41 Physical | 27 | 1 / 0.48 / 1.05 | 2 | Yes / Yes | None |
| Earthward smash | 45 Physical | 38 | 1.25 / 0.22 / 1.25 | 1 | No / No | None |

**Tells and counters:**

- **Ogre backhand:** Both hands rise while its knees bend Counter: leave the center and return during the visible effort of standing upright. Repeat-start minimum: 0 s; selection: normal selection.
- **Two-fist press:** Both hands rise while its knees bend; the second contact has a separate shoulder or limb reset Counter: leave the center and return during the visible effort of standing upright. Repeat-start minimum: 0 s; selection: normal selection.
- **Earthward smash:** Both hands rise while its knees bend; the long windup is accompanied by the common unblockable ground outline Counter: leave the center and return during the visible effort of standing upright. Repeat-start minimum: 5 s; selection: Use after two ordinary commitments; do not overlap another nearby enemy's heavy tell.

**Behavior:** Both hands rise while its knees bend; leave the center and return during the visible effort of standing upright. Allow at most two nearby enemies to commit ordinary attacks together and only one major ground/charge attack; this token policy requires implementation. Respect existing home leashes, camp orders, and line-of-sight; never acquire Dani through a wall or imply pre-midpoint antagonist orders.

**Additional counters:** leave the center and return during the visible effort of standing upright. Low resistance is a relative opening, not a negative-rating damage multiplier or immunity bypass. Posture break follows the shared 20/s recovery and immunity contract; cosmetic hit reactions alone do not count.

**Onyx:** Outdoor encounters allow Onyx to pressure a flank or punish a committed heavy; enemy attacks need mounted-target and body-region validation first. Use actual capsule and camera clearance. In tight Dragon Cave passages Onyx remains outside the local encounter; do not shrink or teleport the dragon to force access. No generic paired finisher on nonhumanoid or incompatible rigs. Existing compatible chain/paired support requires skeleton and height validation. No hidden dragon damage multiplier and no automatic enemy HP increase. Account for Onyx's contributed damage once in encounter tuning.

**Reward class:** `Bounty.Elite` — single eligible defeat transaction. Merge or replace native AwardDefeat in the progression integration; never pay both the old native grant and this proposal.

**Implementation hooks:** Stable definition lookup by source model ID plus encounter variant; no asset-package rename. Route all outgoing and incoming typed damage, Impact, and buildup through the equipment combat contract once. Preserve current animation skeleton checks and static-mesh fallback, but static fallback cannot prove combat-animation readiness.

**Asset hooks:**

- **existing referenced meshes:** /Game/Scaleborn/World/Population/Enemies/Ogre_Giant_Rigged/SK_Model; /Game/Scaleborn/World/Population/Enemies/Ogre_Giant_Rigged/SM_Model
- **existing animation folder:** /Game/Scaleborn/World/Population/Enemies/Ogre_Giant_Rigged/
- **reuse first:** A_Strike; A_AltStrike; A_FollowUp; A_PowerStrike; A_Recover; directional hit reactions
- **needs validation or authoring:** Proposed contact windows and recovery timing; readable low-light tells and weapon/limb collision; distinct attack and impact audio
- **paired finisher note:** Compatible upright rigs only; source plan reports 15 compatible population rigs, not universal coverage.
- **human asset request:** No new model purchase established. Provide original licensed source assets only if the existing referenced package is unavailable; commission missing choreography after the animation audit.

**Source:** [Source/Scaleborn/ScalebornPopulation.cpp:62](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulation.cpp#L62) · [Source/Scaleborn/ScalebornPopulationCharacter.cpp:268](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulationCharacter.cpp#L268-L355) · [Source/Scaleborn/ScalebornPopulationCharacter.cpp:580](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulationCharacter.cpp#L580-L617)

### Longstride Troll

**ID:** `Population.Troll_Giant_Rigged` · **Classification:** elite · **Name status:** proposed display name; source identifier is unchanged.

A tall troll patrols the outer slope beyond the village fires. Long forearms reach fleeing targets, but each committed attack leaves a side approach open.

**Description status:** proposed local combat characterization, not new campaign canon.

**Current source:** `Troll_Giant_Rigged`, Heavy, NativeAmericanVillage / `VillageEnemies`; HP 215; raw Strike/AltStrike/FollowUp/PowerStrike 30 / 30 / 21.6 / 38.1. Source display: Troll Giant.
**Asset candidates:** `/Game/Scaleborn/World/Population/Enemies/Troll_Giant_Rigged/SK_Model`; `/Game/Scaleborn/World/Population/Enemies/Troll_Giant_Rigged/SM_Model`.

**Proposed stats:** HP **305**, DEF **18**, WARD **8**, posture **105**. Resistance ratings: Fire 0, Frost 0, Storm 0, Arcane 0, Venom 0, Corruption 0. Physical uses DEF alone.

| Proposed action | Raw typed damage / whole action | Impact | Windup / active / recovery (s) | Contacts | Block / parry | Buildup |
| --- | --- | ---: | --- | ---: | --- | --- |
| Long-arm rake | 38 Physical | 23 | 0.85 / 0.2 / 0.9 | 1 | Yes / Yes | None |
| Crossing reach | 42 Physical | 27 | 1 / 0.48 / 1.05 | 2 | Yes / Yes | None |
| Slope crusher | 45 Physical | 38 | 1.25 / 0.22 / 1.25 | 1 | No / No | None |

**Tells and counters:**

- **Long-arm rake:** The lead elbow points at the player before the rake Counter: close diagonally under the arm rather than running directly away. Repeat-start minimum: 0 s; selection: normal selection.
- **Crossing reach:** The lead elbow points at the player before the rake; the second contact has a separate shoulder or limb reset Counter: close diagonally under the arm rather than running directly away. Repeat-start minimum: 0 s; selection: normal selection.
- **Slope crusher:** The lead elbow points at the player before the rake; the long windup is accompanied by the common unblockable ground outline Counter: close diagonally under the arm rather than running directly away. Repeat-start minimum: 5 s; selection: Use after two ordinary commitments; do not overlap another nearby enemy's heavy tell.

**Behavior:** The lead elbow points at the player before the rake; close diagonally under the arm rather than running directly away. Allow at most two nearby enemies to commit ordinary attacks together and only one major ground/charge attack; this token policy requires implementation. Respect existing home leashes, camp orders, and line-of-sight; never acquire Dani through a wall or imply pre-midpoint antagonist orders.

**Additional counters:** close diagonally under the arm rather than running directly away. Low resistance is a relative opening, not a negative-rating damage multiplier or immunity bypass. Posture break follows the shared 20/s recovery and immunity contract; cosmetic hit reactions alone do not count.

**Onyx:** Outdoor encounters allow Onyx to pressure a flank or punish a committed heavy; enemy attacks need mounted-target and body-region validation first. Use actual capsule and camera clearance. In tight Dragon Cave passages Onyx remains outside the local encounter; do not shrink or teleport the dragon to force access. No generic paired finisher on nonhumanoid or incompatible rigs. Existing compatible chain/paired support requires skeleton and height validation. No hidden dragon damage multiplier and no automatic enemy HP increase. Account for Onyx's contributed damage once in encounter tuning.

**Reward class:** `Bounty.Elite` — single eligible defeat transaction. Merge or replace native AwardDefeat in the progression integration; never pay both the old native grant and this proposal.

**Implementation hooks:** Stable definition lookup by source model ID plus encounter variant; no asset-package rename. Route all outgoing and incoming typed damage, Impact, and buildup through the equipment combat contract once. Preserve current animation skeleton checks and static-mesh fallback, but static fallback cannot prove combat-animation readiness.

**Asset hooks:**

- **existing referenced meshes:** /Game/Scaleborn/World/Population/Enemies/Troll_Giant_Rigged/SK_Model; /Game/Scaleborn/World/Population/Enemies/Troll_Giant_Rigged/SM_Model
- **existing animation folder:** /Game/Scaleborn/World/Population/Enemies/Troll_Giant_Rigged/
- **reuse first:** A_Strike; A_AltStrike; A_FollowUp; A_PowerStrike; A_Recover; directional hit reactions
- **needs validation or authoring:** Proposed contact windows and recovery timing; readable low-light tells and weapon/limb collision; distinct attack and impact audio
- **paired finisher note:** Compatible upright rigs only; source plan reports 15 compatible population rigs, not universal coverage.
- **human asset request:** No new model purchase established. Provide original licensed source assets only if the existing referenced package is unavailable; commission missing choreography after the animation audit.

**Source:** [Source/Scaleborn/ScalebornPopulation.cpp:63](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulation.cpp#L63) · [Source/Scaleborn/ScalebornPopulationCharacter.cpp:268](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulationCharacter.cpp#L268-L355) · [Source/Scaleborn/ScalebornPopulationCharacter.cpp:580](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulationCharacter.cpp#L580-L617)

### Crimson Road Knight

**ID:** `Population.Crimson_Dark_Knight` · **Classification:** ordinary · **Name status:** proposed display name; source identifier is unchanged.

The crimson knight advances in short bursts on the keep road and serves in two camp formations. Its feigned withdrawal invites a rushed attack, while a patient defender can answer the committed second cut.

**Description status:** proposed local combat characterization, not new campaign canon.

**Current source:** `Crimson_Dark_Knight`, Quick, MedievalKingdom / `KeepEnemies`; HP 88; raw Strike/AltStrike/FollowUp/PowerStrike 12 / 12 / 8.64 / 15.24. Source display: Crimson Dark Knight.
**Asset candidates:** `/Game/Scaleborn/World/Population/Enemies/Crimson_Dark_Knight/SK_Model`; `/Game/Scaleborn/World/Population/Enemies/Crimson_Dark_Knight/SM_Model`.

**Proposed stats:** HP **145**, DEF **28**, WARD **12**, posture **75**. Resistance ratings: Fire 0, Frost 0, Storm 0, Arcane 0, Venom 0, Corruption 0. Physical uses DEF alone.

| Proposed action | Raw typed damage / whole action | Impact | Windup / active / recovery (s) | Contacts | Block / parry | Buildup |
| --- | --- | ---: | --- | ---: | --- | --- |
| Crimson cut | 28 Physical | 13 | 0.55 / 0.14 / 0.6 | 1 | Yes / Yes | Bleed 18 |
| Withdrawal return | 32 Physical | 18 | 0.75 / 0.38 / 0.8 | 2 | Yes / Yes | Bleed 22 |
| Road sentence | 37 Physical | 28 | 1 / 0.18 / 1 | 1 | Yes / Yes | Bleed 30 |

**Tells and counters:**

- **Crimson cut:** The retreat step keeps its blade high, signaling the return cut Counter: wait for that blade to pass before answering. Repeat-start minimum: 0 s; selection: normal selection.
- **Withdrawal return:** The retreat step keeps its blade high, signaling the return cut; the second contact has a separate shoulder or limb reset Counter: wait for that blade to pass before answering. Repeat-start minimum: 0 s; selection: normal selection.
- **Road sentence:** The retreat step keeps its blade high, signaling the return cut Counter: wait for that blade to pass before answering. Repeat-start minimum: 5 s; selection: Use after two ordinary commitments; do not overlap another nearby enemy's heavy tell.

**Behavior:** The retreat step keeps its blade high, signaling the return cut; wait for that blade to pass before answering. Allow at most two nearby enemies to commit ordinary attacks together and only one major ground/charge attack; this token policy requires implementation. Respect existing home leashes, camp orders, and line-of-sight; never acquire Dani through a wall or imply pre-midpoint antagonist orders.

**Additional counters:** wait for that blade to pass before answering. Low resistance is a relative opening, not a negative-rating damage multiplier or immunity bypass. Posture break follows the shared 20/s recovery and immunity contract; cosmetic hit reactions alone do not count.

**Onyx:** Outdoor encounters allow Onyx to pressure a flank or punish a committed heavy; enemy attacks need mounted-target and body-region validation first. Use actual capsule and camera clearance. In tight Dragon Cave passages Onyx remains outside the local encounter; do not shrink or teleport the dragon to force access. No generic paired finisher on nonhumanoid or incompatible rigs. Existing compatible chain/paired support requires skeleton and height validation. No hidden dragon damage multiplier and no automatic enemy HP increase. Account for Onyx's contributed damage once in encounter tuning.

**Reward class:** `Bounty.Ordinary` — single eligible defeat transaction. Merge or replace native AwardDefeat in the progression integration; never pay both the old native grant and this proposal.

**Implementation hooks:** Stable definition lookup by source model ID plus encounter variant; no asset-package rename. Route all outgoing and incoming typed damage, Impact, and buildup through the equipment combat contract once. Preserve current animation skeleton checks and static-mesh fallback, but static fallback cannot prove combat-animation readiness.

**Asset hooks:**

- **existing referenced meshes:** /Game/Scaleborn/World/Population/Enemies/Crimson_Dark_Knight/SK_Model; /Game/Scaleborn/World/Population/Enemies/Crimson_Dark_Knight/SM_Model
- **existing animation folder:** /Game/Scaleborn/World/Population/Enemies/Crimson_Dark_Knight/
- **reuse first:** A_Strike; A_AltStrike; A_FollowUp; A_PowerStrike; A_Recover; directional hit reactions
- **needs validation or authoring:** Proposed contact windows and recovery timing; readable low-light tells and weapon/limb collision; distinct attack and impact audio
- **paired finisher note:** Compatible upright rigs only; source plan reports 15 compatible population rigs, not universal coverage.
- **human asset request:** No new model purchase established. Provide original licensed source assets only if the existing referenced package is unavailable; commission missing choreography after the animation audit.

**Source:** [Source/Scaleborn/ScalebornPopulation.cpp:72](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulation.cpp#L72) · [Source/Scaleborn/ScalebornPopulationCharacter.cpp:268](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulationCharacter.cpp#L268-L355) · [Source/Scaleborn/ScalebornPopulationCharacter.cpp:580](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulationCharacter.cpp#L580-L617)

### Azure Road Magister

**ID:** `Population.Azure_Deathlord` · **Classification:** elite · **Name status:** proposed display name; source identifier is unchanged.

The Azure Deathlord marks safe-looking ground on the market approach and leads the Broken Banner watch. Frost-lit preparations advertise a placement attack that can be escaped before it resolves.

**Description status:** proposed local combat characterization, not new campaign canon.

**Current source:** `Azure_Deathlord`, Mystic, MedievalKingdom / `KeepEnemies`; HP 145; raw Strike/AltStrike/FollowUp/PowerStrike 19 / 19 / 13.68 / 24.13. Source display: Azure Deathlord.
**Asset candidates:** `/Game/Scaleborn/World/Population/Enemies/Azure_Deathlord/SK_Model`; `/Game/Scaleborn/World/Population/Enemies/Azure_Deathlord/SM_Model`.

**Proposed stats:** HP **185**, DEF **16**, WARD **28**, posture **85**. Resistance ratings: Fire 0, Frost 20, Storm 0, Arcane 0, Venom 0, Corruption 0. Physical uses DEF alone.

| Proposed action | Raw typed damage / whole action | Impact | Windup / active / recovery (s) | Contacts | Block / parry | Buildup |
| --- | --- | ---: | --- | ---: | --- | --- |
| Rime mark | 20 Physical + 9 Frost | 12 | 0.95 / 0.12 / 0.85 | 1 | Yes / No | Frost 18 |
| Crossing seals | 23 Physical + 10 Frost | 15 | 1.15 / 0.45 / 1 | 2 | Yes / No | Frost 22 |
| Cold writ | 27 Physical + 11 Frost | 24 | 1.35 / 0.18 / 1.2 | 1 | No / No | Frost 30 |

**Tells and counters:**

- **Rime mark:** A blue ring stops following the target when the staff settles Counter: move once after commitment and attack during the spent casting stance. Repeat-start minimum: 0 s; selection: normal selection.
- **Crossing seals:** A blue ring stops following the target when the staff settles; the second contact has a separate shoulder or limb reset Counter: move once after commitment and attack during the spent casting stance. Repeat-start minimum: 0 s; selection: normal selection.
- **Cold writ:** A blue ring stops following the target when the staff settles; the long windup is accompanied by the common unblockable ground outline Counter: move once after commitment and attack during the spent casting stance. Repeat-start minimum: 5 s; selection: Use after two ordinary commitments; do not overlap another nearby enemy's heavy tell.

**Behavior:** A blue ring stops following the target when the staff settles; move once after commitment and attack during the spent casting stance. Allow at most two nearby enemies to commit ordinary attacks together and only one major ground/charge attack; this token policy requires implementation. Respect existing home leashes, camp orders, and line-of-sight; never acquire Dani through a wall or imply pre-midpoint antagonist orders.

**Additional counters:** move once after commitment and attack during the spent casting stance. Low resistance is a relative opening, not a negative-rating damage multiplier or immunity bypass. Posture break follows the shared 20/s recovery and immunity contract; cosmetic hit reactions alone do not count.

**Onyx:** Outdoor encounters allow Onyx to pressure a flank or punish a committed heavy; enemy attacks need mounted-target and body-region validation first. Use actual capsule and camera clearance. In tight Dragon Cave passages Onyx remains outside the local encounter; do not shrink or teleport the dragon to force access. No generic paired finisher on nonhumanoid or incompatible rigs. Existing compatible chain/paired support requires skeleton and height validation. No hidden dragon damage multiplier and no automatic enemy HP increase. Account for Onyx's contributed damage once in encounter tuning.

**Reward class:** `Bounty.Elite` — single eligible defeat transaction. Merge or replace native AwardDefeat in the progression integration; never pay both the old native grant and this proposal.

**Implementation hooks:** Stable definition lookup by source model ID plus encounter variant; no asset-package rename. Route all outgoing and incoming typed damage, Impact, and buildup through the equipment combat contract once. Preserve current animation skeleton checks and static-mesh fallback, but static fallback cannot prove combat-animation readiness.

**Asset hooks:**

- **existing referenced meshes:** /Game/Scaleborn/World/Population/Enemies/Azure_Deathlord/SK_Model; /Game/Scaleborn/World/Population/Enemies/Azure_Deathlord/SM_Model
- **existing animation folder:** /Game/Scaleborn/World/Population/Enemies/Azure_Deathlord/
- **reuse first:** A_Strike; A_AltStrike; A_FollowUp; A_PowerStrike; A_Recover; directional hit reactions
- **needs validation or authoring:** Proposed contact windows and recovery timing; readable low-light tells and weapon/limb collision; distinct attack and impact audio
- **paired finisher note:** Compatible upright rigs only; source plan reports 15 compatible population rigs, not universal coverage.
- **human asset request:** No new model purchase established. Provide original licensed source assets only if the existing referenced package is unavailable; commission missing choreography after the animation audit.

**Source:** [Source/Scaleborn/ScalebornPopulation.cpp:73](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulation.cpp#L73) · [Source/Scaleborn/ScalebornPopulationCharacter.cpp:268](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulationCharacter.cpp#L268-L355) · [Source/Scaleborn/ScalebornPopulationCharacter.cpp:580](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulationCharacter.cpp#L580-L617)

### Azure Iceblade Guardian

**ID:** `Population.Azure_Iceblade_Guardian` · **Classification:** elite · **Name status:** proposed display name; source identifier is unchanged.

This plated guardian holds the keep approach and the Stormglass signal road. It alternates a disciplined blade cut with a slower frost-edged commitment, leaving a rear opening after each turn.

**Description status:** proposed local combat characterization, not new campaign canon.

**Current source:** `Azure_Iceblade_Guardian`, Heavy, MedievalKingdom / `KeepEnemies`; HP 215; raw Strike/AltStrike/FollowUp/PowerStrike 30 / 30 / 21.6 / 38.1. Source display: Azure Iceblade Guardian.
**Asset candidates:** `/Game/Scaleborn/World/Population/Enemies/Azure_Iceblade_Guardian/SK_Model`; `/Game/Scaleborn/World/Population/Enemies/Azure_Iceblade_Guardian/SM_Model`.

**Proposed stats:** HP **270**, DEF **38**, WARD **22**, posture **110**. Resistance ratings: Fire 0, Frost 35, Storm 0, Arcane 0, Venom 0, Corruption 0. Physical uses DEF alone.

| Proposed action | Raw typed damage / whole action | Impact | Windup / active / recovery (s) | Contacts | Block / parry | Buildup |
| --- | --- | ---: | --- | ---: | --- | --- |
| Iceblade cut | 25 Physical + 11 Frost | 23 | 0.85 / 0.2 / 0.9 | 1 | Yes / Yes | Frost 18 |
| Shield-side return | 28 Physical + 12 Frost | 27 | 1 / 0.48 / 1.05 | 2 | Yes / Yes | Frost 22 |
| Winter gate | 31 Physical + 14 Frost | 38 | 1.25 / 0.22 / 1.25 | 1 | No / No | Frost 30 |

**Tells and counters:**

- **Iceblade cut:** Frost gathers along the edge before the heavy Counter: circle the planted shield side and use a guarded counter only after the frost trail ends. Repeat-start minimum: 0 s; selection: normal selection.
- **Shield-side return:** Frost gathers along the edge before the heavy; the second contact has a separate shoulder or limb reset Counter: circle the planted shield side and use a guarded counter only after the frost trail ends. Repeat-start minimum: 0 s; selection: normal selection.
- **Winter gate:** Frost gathers along the edge before the heavy; the long windup is accompanied by the common unblockable ground outline Counter: circle the planted shield side and use a guarded counter only after the frost trail ends. Repeat-start minimum: 5 s; selection: Use after two ordinary commitments; do not overlap another nearby enemy's heavy tell.

**Behavior:** Frost gathers along the edge before the heavy; circle the planted shield side and use a guarded counter only after the frost trail ends. Allow at most two nearby enemies to commit ordinary attacks together and only one major ground/charge attack; this token policy requires implementation. Respect existing home leashes, camp orders, and line-of-sight; never acquire Dani through a wall or imply pre-midpoint antagonist orders.

**Additional counters:** circle the planted shield side and use a guarded counter only after the frost trail ends. Low resistance is a relative opening, not a negative-rating damage multiplier or immunity bypass. Posture break follows the shared 20/s recovery and immunity contract; cosmetic hit reactions alone do not count.

**Onyx:** Outdoor encounters allow Onyx to pressure a flank or punish a committed heavy; enemy attacks need mounted-target and body-region validation first. Use actual capsule and camera clearance. In tight Dragon Cave passages Onyx remains outside the local encounter; do not shrink or teleport the dragon to force access. No generic paired finisher on nonhumanoid or incompatible rigs. Existing compatible chain/paired support requires skeleton and height validation. No hidden dragon damage multiplier and no automatic enemy HP increase. Account for Onyx's contributed damage once in encounter tuning.

**Reward class:** `Bounty.Elite` — single eligible defeat transaction. Merge or replace native AwardDefeat in the progression integration; never pay both the old native grant and this proposal.

**Implementation hooks:** Stable definition lookup by source model ID plus encounter variant; no asset-package rename. Route all outgoing and incoming typed damage, Impact, and buildup through the equipment combat contract once. Preserve current animation skeleton checks and static-mesh fallback, but static fallback cannot prove combat-animation readiness.

**Asset hooks:**

- **existing referenced meshes:** /Game/Scaleborn/World/Population/Enemies/Azure_Iceblade_Guardian/SK_Model; /Game/Scaleborn/World/Population/Enemies/Azure_Iceblade_Guardian/SM_Model
- **existing animation folder:** /Game/Scaleborn/World/Population/Enemies/Azure_Iceblade_Guardian/
- **reuse first:** A_Strike; A_AltStrike; A_FollowUp; A_PowerStrike; A_Recover; directional hit reactions
- **needs validation or authoring:** Proposed contact windows and recovery timing; readable low-light tells and weapon/limb collision; distinct attack and impact audio
- **paired finisher note:** Compatible upright rigs only; source plan reports 15 compatible population rigs, not universal coverage.
- **human asset request:** No new model purchase established. Provide original licensed source assets only if the existing referenced package is unavailable; commission missing choreography after the animation audit.

**Source:** [Source/Scaleborn/ScalebornPopulation.cpp:74](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulation.cpp#L74) · [Source/Scaleborn/ScalebornPopulationCharacter.cpp:268](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulationCharacter.cpp#L268-L355) · [Source/Scaleborn/ScalebornPopulationCharacter.cpp:580](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulationCharacter.cpp#L580-L617)

### Rimefang Frost Giant

**ID:** `Population.Frost_Giant_Rigged` · **Classification:** elite · **Name status:** proposed display name; source identifier is unchanged.

A frost giant controls exposed mountain ground and the Rimefang claim camp. Its long preparation and cold ground strike make the intended escape lane visible even in snow.

**Description status:** proposed local combat characterization, not new campaign canon.

**Current source:** `Frost_Giant_Rigged`, Heavy, MedievalKingdom / `KeepEnemies`; HP 215; raw Strike/AltStrike/FollowUp/PowerStrike 30 / 30 / 21.6 / 38.1. Source display: Frost Giant.
**Asset candidates:** `/Game/Scaleborn/World/Population/Enemies/Frost_Giant_Rigged/SK_Model`; `/Game/Scaleborn/World/Population/Enemies/Frost_Giant_Rigged/SM_Model`.

**Proposed stats:** HP **330**, DEF **32**, WARD **24**, posture **115**. Resistance ratings: Fire 0, Frost 35, Storm 0, Arcane 0, Venom 0, Corruption 0. Physical uses DEF alone.

| Proposed action | Raw typed damage / whole action | Impact | Windup / active / recovery (s) | Contacts | Block / parry | Buildup |
| --- | --- | ---: | --- | ---: | --- | --- |
| Frozen fist | 28 Physical + 12 Frost | 23 | 0.85 / 0.2 / 0.9 | 1 | Yes / Yes | Frost 18 |
| Crossing icefall | 31 Physical + 13 Frost | 27 | 1 / 0.48 / 1.05 | 2 | Yes / Yes | Frost 22 |
| Claimbreaker | 31 Physical + 14 Frost | 38 | 1.25 / 0.22 / 1.25 | 1 | No / No | Frost 30 |

**Tells and counters:**

- **Frozen fist:** A foot stamps before the raised-arm strike, revealing the center Counter: move laterally out of the marked ground and return during the kneeling recovery. Repeat-start minimum: 0 s; selection: normal selection.
- **Crossing icefall:** A foot stamps before the raised-arm strike, revealing the center; the second contact has a separate shoulder or limb reset Counter: move laterally out of the marked ground and return during the kneeling recovery. Repeat-start minimum: 0 s; selection: normal selection.
- **Claimbreaker:** A foot stamps before the raised-arm strike, revealing the center; the long windup is accompanied by the common unblockable ground outline Counter: move laterally out of the marked ground and return during the kneeling recovery. Repeat-start minimum: 5 s; selection: Use after two ordinary commitments; do not overlap another nearby enemy's heavy tell.

**Behavior:** A foot stamps before the raised-arm strike, revealing the center; move laterally out of the marked ground and return during the kneeling recovery. Allow at most two nearby enemies to commit ordinary attacks together and only one major ground/charge attack; this token policy requires implementation. Respect existing home leashes, camp orders, and line-of-sight; never acquire Dani through a wall or imply pre-midpoint antagonist orders.

**Additional counters:** move laterally out of the marked ground and return during the kneeling recovery. Low resistance is a relative opening, not a negative-rating damage multiplier or immunity bypass. Posture break follows the shared 20/s recovery and immunity contract; cosmetic hit reactions alone do not count.

**Onyx:** Outdoor encounters allow Onyx to pressure a flank or punish a committed heavy; enemy attacks need mounted-target and body-region validation first. Use actual capsule and camera clearance. In tight Dragon Cave passages Onyx remains outside the local encounter; do not shrink or teleport the dragon to force access. No generic paired finisher on nonhumanoid or incompatible rigs. Existing compatible chain/paired support requires skeleton and height validation. No hidden dragon damage multiplier and no automatic enemy HP increase. Account for Onyx's contributed damage once in encounter tuning.

**Reward class:** `Bounty.Elite` — single eligible defeat transaction. Merge or replace native AwardDefeat in the progression integration; never pay both the old native grant and this proposal.

**Implementation hooks:** Stable definition lookup by source model ID plus encounter variant; no asset-package rename. Route all outgoing and incoming typed damage, Impact, and buildup through the equipment combat contract once. Preserve current animation skeleton checks and static-mesh fallback, but static fallback cannot prove combat-animation readiness.

**Asset hooks:**

- **existing referenced meshes:** /Game/Scaleborn/World/Population/Enemies/Frost_Giant_Rigged/SK_Model; /Game/Scaleborn/World/Population/Enemies/Frost_Giant_Rigged/SM_Model
- **existing animation folder:** /Game/Scaleborn/World/Population/Enemies/Frost_Giant_Rigged/
- **reuse first:** A_Strike; A_AltStrike; A_FollowUp; A_PowerStrike; A_Recover; directional hit reactions
- **needs validation or authoring:** Proposed contact windows and recovery timing; readable low-light tells and weapon/limb collision; distinct attack and impact audio
- **paired finisher note:** Compatible upright rigs only; source plan reports 15 compatible population rigs, not universal coverage.
- **human asset request:** No new model purchase established. Provide original licensed source assets only if the existing referenced package is unavailable; commission missing choreography after the animation audit.

**Source:** [Source/Scaleborn/ScalebornPopulation.cpp:75](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulation.cpp#L75) · [Source/Scaleborn/ScalebornPopulationCharacter.cpp:268](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulationCharacter.cpp#L268-L355) · [Source/Scaleborn/ScalebornPopulationCharacter.cpp:580](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulationCharacter.cpp#L580-L617)

### Keep-Road Butcher

**ID:** `Population.Halloween_Butcher` · **Classification:** ordinary · **Name status:** proposed display name; source identifier is unchanged.

The butcher uses a deceptively quick approach outside the keep's watched roads. A short chopping chain punishes panic retreat, while its heavier cut offers a clear punish window.

**Description status:** proposed local combat characterization, not new campaign canon.

**Current source:** `Halloween_Butcher`, Quick, MedievalKingdom / `KeepEnemies`; HP 88; raw Strike/AltStrike/FollowUp/PowerStrike 12 / 12 / 8.64 / 15.24. Source display: Halloween Butcher.
**Asset candidates:** `/Game/Scaleborn/World/Population/Enemies/Halloween_Butcher/SK_Model`; `/Game/Scaleborn/World/Population/Enemies/Halloween_Butcher/SM_Model`.

**Proposed stats:** HP **145**, DEF **12**, WARD **5**, posture **65**. Resistance ratings: Fire 0, Frost 0, Storm 0, Arcane 0, Venom 0, Corruption 0. Physical uses DEF alone.

| Proposed action | Raw typed damage / whole action | Impact | Windup / active / recovery (s) | Contacts | Block / parry | Buildup |
| --- | --- | ---: | --- | ---: | --- | --- |
| Butcher's chop | 29 Physical | 13 | 0.55 / 0.14 / 0.6 | 1 | Yes / Yes | Bleed 18 |
| Hook-and-cut | 33 Physical | 18 | 0.75 / 0.38 / 0.8 | 2 | Yes / Yes | Bleed 22 |
| Cleaver fall | 38 Physical | 28 | 1 / 0.18 / 1 | 1 | Yes / Yes | Bleed 30 |

**Tells and counters:**

- **Butcher's chop:** The wrist turns edge-up before a second chop Counter: evade across its front only after the first contact, then punish the final recovery. Repeat-start minimum: 0 s; selection: normal selection.
- **Hook-and-cut:** The wrist turns edge-up before a second chop; the second contact has a separate shoulder or limb reset Counter: evade across its front only after the first contact, then punish the final recovery. Repeat-start minimum: 0 s; selection: normal selection.
- **Cleaver fall:** The wrist turns edge-up before a second chop Counter: evade across its front only after the first contact, then punish the final recovery. Repeat-start minimum: 5 s; selection: Use after two ordinary commitments; do not overlap another nearby enemy's heavy tell.

**Behavior:** The wrist turns edge-up before a second chop; evade across its front only after the first contact, then punish the final recovery. Allow at most two nearby enemies to commit ordinary attacks together and only one major ground/charge attack; this token policy requires implementation. Respect existing home leashes, camp orders, and line-of-sight; never acquire Dani through a wall or imply pre-midpoint antagonist orders.

**Additional counters:** evade across its front only after the first contact, then punish the final recovery. Low resistance is a relative opening, not a negative-rating damage multiplier or immunity bypass. Posture break follows the shared 20/s recovery and immunity contract; cosmetic hit reactions alone do not count.

**Onyx:** Outdoor encounters allow Onyx to pressure a flank or punish a committed heavy; enemy attacks need mounted-target and body-region validation first. Use actual capsule and camera clearance. In tight Dragon Cave passages Onyx remains outside the local encounter; do not shrink or teleport the dragon to force access. No generic paired finisher on nonhumanoid or incompatible rigs. Existing compatible chain/paired support requires skeleton and height validation. No hidden dragon damage multiplier and no automatic enemy HP increase. Account for Onyx's contributed damage once in encounter tuning.

**Reward class:** `Bounty.Ordinary` — single eligible defeat transaction. Merge or replace native AwardDefeat in the progression integration; never pay both the old native grant and this proposal.

**Implementation hooks:** Stable definition lookup by source model ID plus encounter variant; no asset-package rename. Route all outgoing and incoming typed damage, Impact, and buildup through the equipment combat contract once. Preserve current animation skeleton checks and static-mesh fallback, but static fallback cannot prove combat-animation readiness.

**Asset hooks:**

- **existing referenced meshes:** /Game/Scaleborn/World/Population/Enemies/Halloween_Butcher/SK_Model; /Game/Scaleborn/World/Population/Enemies/Halloween_Butcher/SM_Model
- **existing animation folder:** /Game/Scaleborn/World/Population/Enemies/Halloween_Butcher/
- **reuse first:** A_Strike; A_AltStrike; A_FollowUp; A_PowerStrike; A_Recover; directional hit reactions
- **needs validation or authoring:** Proposed contact windows and recovery timing; readable low-light tells and weapon/limb collision; distinct attack and impact audio
- **paired finisher note:** Compatible upright rigs only; source plan reports 15 compatible population rigs, not universal coverage.
- **human asset request:** No new model purchase established. Provide original licensed source assets only if the existing referenced package is unavailable; commission missing choreography after the animation audit.

**Source:** [Source/Scaleborn/ScalebornPopulation.cpp:76](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulation.cpp#L76) · [Source/Scaleborn/ScalebornPopulationCharacter.cpp:268](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulationCharacter.cpp#L268-L355) · [Source/Scaleborn/ScalebornPopulationCharacter.cpp:580](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulationCharacter.cpp#L580-L617)

### Dunepath Devil

**ID:** `Population.Desert_Devil_Rigged` · **Classification:** ordinary · **Name status:** proposed display name; source identifier is unchanged.

The dunepath devil darts between dry cover near the caravan route. It commits to a narrow lunging lane and must recover its balance when the target steps aside.

**Description status:** proposed local combat characterization, not new campaign canon.

**Current source:** `Desert_Devil_Rigged`, Quick, PostApocalypticDesert / `DesertEnemies`; HP 88; raw Strike/AltStrike/FollowUp/PowerStrike 12 / 12 / 8.64 / 15.24. Source display: Desert Devil.
**Asset candidates:** `/Game/Scaleborn/World/Population/Enemies/Desert_Devil_Rigged/SK_Model`; `/Game/Scaleborn/World/Population/Enemies/Desert_Devil_Rigged/SM_Model`.

**Proposed stats:** HP **130**, DEF **10**, WARD **12**, posture **65**. Resistance ratings: Fire 20, Frost 0, Storm 0, Arcane 0, Venom 0, Corruption 0. Physical uses DEF alone.

| Proposed action | Raw typed damage / whole action | Impact | Windup / active / recovery (s) | Contacts | Block / parry | Buildup |
| --- | --- | ---: | --- | ---: | --- | --- |
| Sandline jab | 19 Physical + 8 Fire | 13 | 0.55 / 0.14 / 0.6 | 1 | Yes / Yes | None |
| Hooking return | 22 Physical + 9 Fire | 18 | 0.75 / 0.38 / 0.8 | 2 | Yes / Yes | None |
| Dune lunge | 25 Physical + 11 Fire | 28 | 1 / 0.18 / 1 | 1 | Yes / Yes | None |

**Tells and counters:**

- **Sandline jab:** The back heel digs into the sand before the lunge Counter: wait for the forward burst and sidestep across its lane. Repeat-start minimum: 0 s; selection: normal selection.
- **Hooking return:** The back heel digs into the sand before the lunge; the second contact has a separate shoulder or limb reset Counter: wait for the forward burst and sidestep across its lane. Repeat-start minimum: 0 s; selection: normal selection.
- **Dune lunge:** The back heel digs into the sand before the lunge Counter: wait for the forward burst and sidestep across its lane. Repeat-start minimum: 5 s; selection: Use after two ordinary commitments; do not overlap another nearby enemy's heavy tell.

**Behavior:** The back heel digs into the sand before the lunge; wait for the forward burst and sidestep across its lane. Allow at most two nearby enemies to commit ordinary attacks together and only one major ground/charge attack; this token policy requires implementation. Respect existing home leashes, camp orders, and line-of-sight; never acquire Dani through a wall or imply pre-midpoint antagonist orders.

**Additional counters:** wait for the forward burst and sidestep across its lane. Low resistance is a relative opening, not a negative-rating damage multiplier or immunity bypass. Posture break follows the shared 20/s recovery and immunity contract; cosmetic hit reactions alone do not count.

**Onyx:** Outdoor encounters allow Onyx to pressure a flank or punish a committed heavy; enemy attacks need mounted-target and body-region validation first. Use actual capsule and camera clearance. In tight Dragon Cave passages Onyx remains outside the local encounter; do not shrink or teleport the dragon to force access. No generic paired finisher on nonhumanoid or incompatible rigs. Existing compatible chain/paired support requires skeleton and height validation. No hidden dragon damage multiplier and no automatic enemy HP increase. Account for Onyx's contributed damage once in encounter tuning.

**Reward class:** `Bounty.Ordinary` — single eligible defeat transaction. Merge or replace native AwardDefeat in the progression integration; never pay both the old native grant and this proposal.

**Implementation hooks:** Stable definition lookup by source model ID plus encounter variant; no asset-package rename. Route all outgoing and incoming typed damage, Impact, and buildup through the equipment combat contract once. Preserve current animation skeleton checks and static-mesh fallback, but static fallback cannot prove combat-animation readiness.

**Asset hooks:**

- **existing referenced meshes:** /Game/Scaleborn/World/Population/Enemies/Desert_Devil_Rigged/SK_Model; /Game/Scaleborn/World/Population/Enemies/Desert_Devil_Rigged/SM_Model
- **existing animation folder:** /Game/Scaleborn/World/Population/Enemies/Desert_Devil_Rigged/
- **reuse first:** A_Strike; A_AltStrike; A_FollowUp; A_PowerStrike; A_Recover; directional hit reactions
- **needs validation or authoring:** Proposed contact windows and recovery timing; readable low-light tells and weapon/limb collision; distinct attack and impact audio
- **paired finisher note:** Compatible upright rigs only; source plan reports 15 compatible population rigs, not universal coverage.
- **human asset request:** No new model purchase established. Provide original licensed source assets only if the existing referenced package is unavailable; commission missing choreography after the animation audit.

**Source:** [Source/Scaleborn/ScalebornPopulation.cpp:79](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulation.cpp#L79) · [Source/Scaleborn/ScalebornPopulationCharacter.cpp:268](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulationCharacter.cpp#L268-L355) · [Source/Scaleborn/ScalebornPopulationCharacter.cpp:580](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulationCharacter.cpp#L580-L617)

### Cistern Ghoul

**ID:** `Population.Desert_Ghoul_Rigged` · **Classification:** ordinary · **Name status:** proposed display name; source identifier is unchanged.

A gaunt ghoul follows the approaches to the desert water stores. Clawing pressure builds Venom only through the explicitly budgeted contacts, giving clean disengagement a useful role.

**Description status:** proposed local combat characterization, not new campaign canon.

**Current source:** `Desert_Ghoul_Rigged`, Quick, PostApocalypticDesert / `DesertEnemies`; HP 88; raw Strike/AltStrike/FollowUp/PowerStrike 12 / 12 / 8.64 / 15.24. Source display: Desert Ghoul.
**Asset candidates:** `/Game/Scaleborn/World/Population/Enemies/Desert_Ghoul_Rigged/SK_Model`; `/Game/Scaleborn/World/Population/Enemies/Desert_Ghoul_Rigged/SM_Model`.

**Proposed stats:** HP **125**, DEF **6**, WARD **12**, posture **60**. Resistance ratings: Fire 0, Frost 0, Storm 0, Arcane 0, Venom 30, Corruption 0. Physical uses DEF alone.

| Proposed action | Raw typed damage / whole action | Impact | Windup / active / recovery (s) | Contacts | Block / parry | Buildup |
| --- | --- | ---: | --- | ---: | --- | --- |
| Dry claw | 17 Physical + 8 Venom | 13 | 0.55 / 0.14 / 0.6 | 1 | Yes / Yes | Venom 18 |
| Raking pair | 20 Physical + 9 Venom | 18 | 0.75 / 0.38 / 0.8 | 2 | Yes / Yes | Venom 22 |
| Hunger lunge | 24 Physical + 10 Venom | 28 | 1 / 0.18 / 1 | 1 | Yes / Yes | Venom 30 |

**Tells and counters:**

- **Dry claw:** Its fingers splay before the double rake Counter: make space after one hit and use cover to let buildup decay. Repeat-start minimum: 0 s; selection: normal selection.
- **Raking pair:** Its fingers splay before the double rake; the second contact has a separate shoulder or limb reset Counter: make space after one hit and use cover to let buildup decay. Repeat-start minimum: 0 s; selection: normal selection.
- **Hunger lunge:** Its fingers splay before the double rake Counter: make space after one hit and use cover to let buildup decay. Repeat-start minimum: 5 s; selection: Use after two ordinary commitments; do not overlap another nearby enemy's heavy tell.

**Behavior:** Its fingers splay before the double rake; make space after one hit and use cover to let buildup decay. Allow at most two nearby enemies to commit ordinary attacks together and only one major ground/charge attack; this token policy requires implementation. Respect existing home leashes, camp orders, and line-of-sight; never acquire Dani through a wall or imply pre-midpoint antagonist orders.

**Additional counters:** make space after one hit and use cover to let buildup decay. Low resistance is a relative opening, not a negative-rating damage multiplier or immunity bypass. Posture break follows the shared 20/s recovery and immunity contract; cosmetic hit reactions alone do not count.

**Onyx:** Outdoor encounters allow Onyx to pressure a flank or punish a committed heavy; enemy attacks need mounted-target and body-region validation first. Use actual capsule and camera clearance. In tight Dragon Cave passages Onyx remains outside the local encounter; do not shrink or teleport the dragon to force access. No generic paired finisher on nonhumanoid or incompatible rigs. Existing compatible chain/paired support requires skeleton and height validation. No hidden dragon damage multiplier and no automatic enemy HP increase. Account for Onyx's contributed damage once in encounter tuning.

**Reward class:** `Bounty.Ordinary` — single eligible defeat transaction. Merge or replace native AwardDefeat in the progression integration; never pay both the old native grant and this proposal.

**Implementation hooks:** Stable definition lookup by source model ID plus encounter variant; no asset-package rename. Route all outgoing and incoming typed damage, Impact, and buildup through the equipment combat contract once. Preserve current animation skeleton checks and static-mesh fallback, but static fallback cannot prove combat-animation readiness.

**Asset hooks:**

- **existing referenced meshes:** /Game/Scaleborn/World/Population/Enemies/Desert_Ghoul_Rigged/SK_Model; /Game/Scaleborn/World/Population/Enemies/Desert_Ghoul_Rigged/SM_Model
- **existing animation folder:** /Game/Scaleborn/World/Population/Enemies/Desert_Ghoul_Rigged/
- **reuse first:** A_Strike; A_AltStrike; A_FollowUp; A_PowerStrike; A_Recover; directional hit reactions
- **needs validation or authoring:** Proposed contact windows and recovery timing; readable low-light tells and weapon/limb collision; distinct attack and impact audio
- **paired finisher note:** Compatible upright rigs only; source plan reports 15 compatible population rigs, not universal coverage.
- **human asset request:** No new model purchase established. Provide original licensed source assets only if the existing referenced package is unavailable; commission missing choreography after the animation audit.

**Source:** [Source/Scaleborn/ScalebornPopulation.cpp:80](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulation.cpp#L80) · [Source/Scaleborn/ScalebornPopulationCharacter.cpp:268](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulationCharacter.cpp#L268-L355) · [Source/Scaleborn/ScalebornPopulationCharacter.cpp:580](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulationCharacter.cpp#L580-L617)

### Dune-Warped Scavenger

**ID:** `Population.Mutated_Humanoid` · **Classification:** ordinary · **Name status:** proposed display name; source identifier is unchanged.

This irregularly shaped scavenger closes quickly on isolated targets near the desert route. Its offset body makes silhouette checks important, but every damaging contact still follows a visible preparation.

**Description status:** proposed local combat characterization, not new campaign canon.

**Current source:** `Mutated_Humanoid`, Quick, PostApocalypticDesert / `DesertEnemies`; HP 88; raw Strike/AltStrike/FollowUp/PowerStrike 12 / 12 / 8.64 / 15.24. Source display: Mutated Humanoid.
**Asset candidates:** `/Game/Scaleborn/World/Population/Enemies/Mutated_Humanoid/SK_Model`; `/Game/Scaleborn/World/Population/Enemies/Mutated_Humanoid/SM_Model`.

**Proposed stats:** HP **150**, DEF **12**, WARD **10**, posture **70**. Resistance ratings: Fire 0, Frost 0, Storm 0, Arcane 0, Venom 0, Corruption 20. Physical uses DEF alone.

| Proposed action | Raw typed damage / whole action | Impact | Windup / active / recovery (s) | Contacts | Block / parry | Buildup |
| --- | --- | ---: | --- | ---: | --- | --- |
| Crooked reach | 20 Physical + 8 Corruption | 13 | 0.55 / 0.14 / 0.6 | 1 | Yes / Yes | None |
| Reverse rake | 22 Physical + 10 Corruption | 18 | 0.75 / 0.38 / 0.8 | 2 | Yes / Yes | None |
| Twisted plunge | 26 Physical + 11 Corruption | 28 | 1 / 0.18 / 1 | 1 | Yes / Yes | None |

**Tells and counters:**

- **Crooked reach:** The longer limb draws away from the target before commitment Counter: judge the shoulder rather than the face and punish the overextended reach. Repeat-start minimum: 0 s; selection: normal selection.
- **Reverse rake:** The longer limb draws away from the target before commitment; the second contact has a separate shoulder or limb reset Counter: judge the shoulder rather than the face and punish the overextended reach. Repeat-start minimum: 0 s; selection: normal selection.
- **Twisted plunge:** The longer limb draws away from the target before commitment Counter: judge the shoulder rather than the face and punish the overextended reach. Repeat-start minimum: 5 s; selection: Use after two ordinary commitments; do not overlap another nearby enemy's heavy tell.

**Behavior:** The longer limb draws away from the target before commitment; judge the shoulder rather than the face and punish the overextended reach. Allow at most two nearby enemies to commit ordinary attacks together and only one major ground/charge attack; this token policy requires implementation. Respect existing home leashes, camp orders, and line-of-sight; never acquire Dani through a wall or imply pre-midpoint antagonist orders.

**Additional counters:** judge the shoulder rather than the face and punish the overextended reach. Low resistance is a relative opening, not a negative-rating damage multiplier or immunity bypass. Posture break follows the shared 20/s recovery and immunity contract; cosmetic hit reactions alone do not count.

**Onyx:** Outdoor encounters allow Onyx to pressure a flank or punish a committed heavy; enemy attacks need mounted-target and body-region validation first. Use actual capsule and camera clearance. In tight Dragon Cave passages Onyx remains outside the local encounter; do not shrink or teleport the dragon to force access. No generic paired finisher on nonhumanoid or incompatible rigs. Existing compatible chain/paired support requires skeleton and height validation. No hidden dragon damage multiplier and no automatic enemy HP increase. Account for Onyx's contributed damage once in encounter tuning.

**Reward class:** `Bounty.Ordinary` — single eligible defeat transaction. Merge or replace native AwardDefeat in the progression integration; never pay both the old native grant and this proposal.

**Implementation hooks:** Stable definition lookup by source model ID plus encounter variant; no asset-package rename. Route all outgoing and incoming typed damage, Impact, and buildup through the equipment combat contract once. Preserve current animation skeleton checks and static-mesh fallback, but static fallback cannot prove combat-animation readiness.

**Asset hooks:**

- **existing referenced meshes:** /Game/Scaleborn/World/Population/Enemies/Mutated_Humanoid/SK_Model; /Game/Scaleborn/World/Population/Enemies/Mutated_Humanoid/SM_Model
- **existing animation folder:** /Game/Scaleborn/World/Population/Enemies/Mutated_Humanoid/
- **reuse first:** A_Strike; A_AltStrike; A_FollowUp; A_PowerStrike; A_Recover; directional hit reactions
- **needs validation or authoring:** Proposed contact windows and recovery timing; readable low-light tells and weapon/limb collision; distinct attack and impact audio
- **paired finisher note:** Compatible upright rigs only; source plan reports 15 compatible population rigs, not universal coverage.
- **human asset request:** No new model purchase established. Provide original licensed source assets only if the existing referenced package is unavailable; commission missing choreography after the animation audit.

**Source:** [Source/Scaleborn/ScalebornPopulation.cpp:81](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulation.cpp#L81) · [Source/Scaleborn/ScalebornPopulationCharacter.cpp:268](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulationCharacter.cpp#L268-L355) · [Source/Scaleborn/ScalebornPopulationCharacter.cpp:580](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulationCharacter.cpp#L580-L617)

### Ironfang Tiger

**ID:** `Population.Neon_Ironfang_Tiger` · **Classification:** ordinary · **Name status:** proposed display name; source identifier is unchanged.

The tiger appears on the desert margins and within Rimefang's claim formation. A low stalking posture precedes a committed pounce, with a clear flank opening after landing.

**Description status:** proposed local combat characterization, not new campaign canon.

**Current source:** `Neon_Ironfang_Tiger`, Quick, PostApocalypticDesert / `DesertEnemies`; HP 88; raw Strike/AltStrike/FollowUp/PowerStrike 12 / 12 / 8.64 / 15.24. Source display: Neon Ironfang Tiger.
**Asset candidates:** `/Game/Scaleborn/World/Population/Enemies/Neon_Ironfang_Tiger/SK_Model`; `/Game/Scaleborn/World/Population/Enemies/Neon_Ironfang_Tiger/SM_Model`.

**Proposed stats:** HP **150**, DEF **15**, WARD **12**, posture **70**. Resistance ratings: Fire 0, Frost 0, Storm 20, Arcane 0, Venom 0, Corruption 0. Physical uses DEF alone.

| Proposed action | Raw typed damage / whole action | Impact | Windup / active / recovery (s) | Contacts | Block / parry | Buildup |
| --- | --- | ---: | --- | ---: | --- | --- |
| Ironfang bite | 20 Physical + 9 Storm | 14 | 0.6 / 0.14 / 0.7 | 1 | Yes / Yes | None |
| Crossing rake | 23 Physical + 10 Storm | 18 | 0.75 / 0.38 / 0.85 | 2 | Yes / Yes | None |
| Lightning pounce | 27 Physical + 11 Storm | 27 | 1.05 / 0.2 / 1.1 | 1 | Yes / Yes | None |

**Tells and counters:**

- **Ironfang bite:** Its shoulders drop and hindquarters compress before the leap Counter: evade to a side, then strike the flank during landing recovery. Repeat-start minimum: 0 s; selection: normal selection.
- **Crossing rake:** Its shoulders drop and hindquarters compress before the leap; the second contact has a separate shoulder or limb reset Counter: evade to a side, then strike the flank during landing recovery. Repeat-start minimum: 0 s; selection: normal selection.
- **Lightning pounce:** Its shoulders drop and hindquarters compress before the leap Counter: evade to a side, then strike the flank during landing recovery. Repeat-start minimum: 5 s; selection: Use after two ordinary commitments; do not overlap another nearby enemy's heavy tell.

**Behavior:** Its shoulders drop and hindquarters compress before the leap; evade to a side, then strike the flank during landing recovery. Allow at most two nearby enemies to commit ordinary attacks together and only one major ground/charge attack; this token policy requires implementation. Respect existing home leashes, camp orders, and line-of-sight; never acquire Dani through a wall or imply pre-midpoint antagonist orders.

**Additional counters:** evade to a side, then strike the flank during landing recovery. Low resistance is a relative opening, not a negative-rating damage multiplier or immunity bypass. Posture break follows the shared 20/s recovery and immunity contract; cosmetic hit reactions alone do not count.

**Onyx:** Outdoor encounters allow Onyx to pressure a flank or punish a committed heavy; enemy attacks need mounted-target and body-region validation first. Use actual capsule and camera clearance. In tight Dragon Cave passages Onyx remains outside the local encounter; do not shrink or teleport the dragon to force access. No generic paired finisher on nonhumanoid or incompatible rigs. Existing compatible chain/paired support requires skeleton and height validation. No hidden dragon damage multiplier and no automatic enemy HP increase. Account for Onyx's contributed damage once in encounter tuning.

**Reward class:** `Bounty.Ordinary` — single eligible defeat transaction. Merge or replace native AwardDefeat in the progression integration; never pay both the old native grant and this proposal.

**Implementation hooks:** Stable definition lookup by source model ID plus encounter variant; no asset-package rename. Route all outgoing and incoming typed damage, Impact, and buildup through the equipment combat contract once. Preserve current animation skeleton checks and static-mesh fallback, but static fallback cannot prove combat-animation readiness.

**Asset hooks:**

- **existing referenced meshes:** /Game/Scaleborn/World/Population/Enemies/Neon_Ironfang_Tiger/SK_Model; /Game/Scaleborn/World/Population/Enemies/Neon_Ironfang_Tiger/SM_Model
- **existing animation folder:** /Game/Scaleborn/World/Population/Enemies/Neon_Ironfang_Tiger/
- **reuse first:** A_Strike; A_AltStrike; A_FollowUp; A_PowerStrike; A_Recover; directional hit reactions
- **needs validation or authoring:** Proposed contact windows and recovery timing; readable low-light tells and weapon/limb collision; distinct attack and impact audio
- **paired finisher note:** Compatible upright rigs only; source plan reports 15 compatible population rigs, not universal coverage.
- **human asset request:** No new model purchase established. Provide original licensed source assets only if the existing referenced package is unavailable; commission missing choreography after the animation audit.

**Source:** [Source/Scaleborn/ScalebornPopulation.cpp:82](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulation.cpp#L82) · [Source/Scaleborn/ScalebornPopulationCharacter.cpp:268](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulationCharacter.cpp#L268-L355) · [Source/Scaleborn/ScalebornPopulationCharacter.cpp:580](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulationCharacter.cpp#L580-L617)

### Twinwatch Giant

**ID:** `Population.Two_Headed_Giant_Rigged` · **Classification:** elite · **Name status:** proposed display name; source identifier is unchanged.

Two heads watch the desert approach while one body commits to each attack. The second head warns of a follow-up rather than granting an extra independent damage roll.

**Description status:** proposed local combat characterization, not new campaign canon.

**Current source:** `Two_Headed_Giant_Rigged`, Heavy, PostApocalypticDesert / `DesertEnemies`; HP 215; raw Strike/AltStrike/FollowUp/PowerStrike 30 / 30 / 21.6 / 38.1. Source display: Two Headed Giant.
**Asset candidates:** `/Game/Scaleborn/World/Population/Enemies/Two_Headed_Giant_Rigged/SK_Model`; `/Game/Scaleborn/World/Population/Enemies/Two_Headed_Giant_Rigged/SM_Model`.

**Proposed stats:** HP **340**, DEF **25**, WARD **10**, posture **115**. Resistance ratings: Fire 0, Frost 0, Storm 0, Arcane 0, Venom 0, Corruption 0. Physical uses DEF alone.

| Proposed action | Raw typed damage / whole action | Impact | Windup / active / recovery (s) | Contacts | Block / parry | Buildup |
| --- | --- | ---: | --- | ---: | --- | --- |
| Twinwatch sweep | 40 Physical | 23 | 0.85 / 0.2 / 0.9 | 1 | Yes / Yes | None |
| Opposed shoulders | 44 Physical | 27 | 1 / 0.48 / 1.05 | 2 | Yes / Yes | None |
| Double-shadow crush | 45 Physical | 38 | 1.25 / 0.22 / 1.25 | 1 | No / No | None |

**Tells and counters:**

- **Twinwatch sweep:** The second head turns before the return swing Counter: wait through both declared contacts and punish the shared recovery. Repeat-start minimum: 0 s; selection: normal selection.
- **Opposed shoulders:** The second head turns before the return swing; the second contact has a separate shoulder or limb reset Counter: wait through both declared contacts and punish the shared recovery. Repeat-start minimum: 0 s; selection: normal selection.
- **Double-shadow crush:** The second head turns before the return swing; the long windup is accompanied by the common unblockable ground outline Counter: wait through both declared contacts and punish the shared recovery. Repeat-start minimum: 5 s; selection: Use after two ordinary commitments; do not overlap another nearby enemy's heavy tell.

**Behavior:** The second head turns before the return swing; wait through both declared contacts and punish the shared recovery. Allow at most two nearby enemies to commit ordinary attacks together and only one major ground/charge attack; this token policy requires implementation. Respect existing home leashes, camp orders, and line-of-sight; never acquire Dani through a wall or imply pre-midpoint antagonist orders.

**Additional counters:** wait through both declared contacts and punish the shared recovery. Low resistance is a relative opening, not a negative-rating damage multiplier or immunity bypass. Posture break follows the shared 20/s recovery and immunity contract; cosmetic hit reactions alone do not count.

**Onyx:** Outdoor encounters allow Onyx to pressure a flank or punish a committed heavy; enemy attacks need mounted-target and body-region validation first. Use actual capsule and camera clearance. In tight Dragon Cave passages Onyx remains outside the local encounter; do not shrink or teleport the dragon to force access. No generic paired finisher on nonhumanoid or incompatible rigs. Existing compatible chain/paired support requires skeleton and height validation. No hidden dragon damage multiplier and no automatic enemy HP increase. Account for Onyx's contributed damage once in encounter tuning.

**Reward class:** `Bounty.Elite` — single eligible defeat transaction. Merge or replace native AwardDefeat in the progression integration; never pay both the old native grant and this proposal.

**Implementation hooks:** Stable definition lookup by source model ID plus encounter variant; no asset-package rename. Route all outgoing and incoming typed damage, Impact, and buildup through the equipment combat contract once. Preserve current animation skeleton checks and static-mesh fallback, but static fallback cannot prove combat-animation readiness.

**Asset hooks:**

- **existing referenced meshes:** /Game/Scaleborn/World/Population/Enemies/Two_Headed_Giant_Rigged/SK_Model; /Game/Scaleborn/World/Population/Enemies/Two_Headed_Giant_Rigged/SM_Model
- **existing animation folder:** /Game/Scaleborn/World/Population/Enemies/Two_Headed_Giant_Rigged/
- **reuse first:** A_Strike; A_AltStrike; A_FollowUp; A_PowerStrike; A_Recover; directional hit reactions
- **needs validation or authoring:** Proposed contact windows and recovery timing; readable low-light tells and weapon/limb collision; distinct attack and impact audio
- **paired finisher note:** Compatible upright rigs only; source plan reports 15 compatible population rigs, not universal coverage.
- **human asset request:** No new model purchase established. Provide original licensed source assets only if the existing referenced package is unavailable; commission missing choreography after the animation audit.

**Source:** [Source/Scaleborn/ScalebornPopulation.cpp:83](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulation.cpp#L83) · [Source/Scaleborn/ScalebornPopulationCharacter.cpp:268](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulationCharacter.cpp#L268-L355) · [Source/Scaleborn/ScalebornPopulationCharacter.cpp:580](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulationCharacter.cpp#L580-L617)

### Passwatch Cyclops

**ID:** `Population.Cyclops_Giant_Rigged` · **Classification:** elite · **Name status:** proposed display name; source identifier is unchanged.

The cyclops guards open ground where the desert path narrows. Its gaze follows the player during preparation, then the heavy strike commits to the last marked lane.

**Description status:** proposed local combat characterization, not new campaign canon.

**Current source:** `Cyclops_Giant_Rigged`, Heavy, PostApocalypticDesert / `DesertEnemies`; HP 215; raw Strike/AltStrike/FollowUp/PowerStrike 30 / 30 / 21.6 / 38.1. Source display: Cyclops Giant.
**Asset candidates:** `/Game/Scaleborn/World/Population/Enemies/Cyclops_Giant_Rigged/SK_Model`; `/Game/Scaleborn/World/Population/Enemies/Cyclops_Giant_Rigged/SM_Model`.

**Proposed stats:** HP **320**, DEF **28**, WARD **10**, posture **110**. Resistance ratings: Fire 0, Frost 0, Storm 0, Arcane 0, Venom 0, Corruption 0. Physical uses DEF alone.

| Proposed action | Raw typed damage / whole action | Impact | Windup / active / recovery (s) | Contacts | Block / parry | Buildup |
| --- | --- | ---: | --- | ---: | --- | --- |
| One-eye swing | 39 Physical | 23 | 0.85 / 0.2 / 0.9 | 1 | Yes / Yes | None |
| Blind-side return | 43 Physical | 27 | 1 / 0.48 / 1.05 | 2 | Yes / Yes | None |
| Passbreaker | 45 Physical | 38 | 1.25 / 0.22 / 1.25 | 1 | No / No | None |

**Tells and counters:**

- **One-eye swing:** The eye fixes ahead as both hands set Counter: break line of sight or sidestep after the lane locks, then close during recovery. Repeat-start minimum: 0 s; selection: normal selection.
- **Blind-side return:** The eye fixes ahead as both hands set; the second contact has a separate shoulder or limb reset Counter: break line of sight or sidestep after the lane locks, then close during recovery. Repeat-start minimum: 0 s; selection: normal selection.
- **Passbreaker:** The eye fixes ahead as both hands set; the long windup is accompanied by the common unblockable ground outline Counter: break line of sight or sidestep after the lane locks, then close during recovery. Repeat-start minimum: 5 s; selection: Use after two ordinary commitments; do not overlap another nearby enemy's heavy tell.

**Behavior:** The eye fixes ahead as both hands set; break line of sight or sidestep after the lane locks, then close during recovery. Allow at most two nearby enemies to commit ordinary attacks together and only one major ground/charge attack; this token policy requires implementation. Respect existing home leashes, camp orders, and line-of-sight; never acquire Dani through a wall or imply pre-midpoint antagonist orders.

**Additional counters:** break line of sight or sidestep after the lane locks, then close during recovery. Low resistance is a relative opening, not a negative-rating damage multiplier or immunity bypass. Posture break follows the shared 20/s recovery and immunity contract; cosmetic hit reactions alone do not count.

**Onyx:** Outdoor encounters allow Onyx to pressure a flank or punish a committed heavy; enemy attacks need mounted-target and body-region validation first. Use actual capsule and camera clearance. In tight Dragon Cave passages Onyx remains outside the local encounter; do not shrink or teleport the dragon to force access. No generic paired finisher on nonhumanoid or incompatible rigs. Existing compatible chain/paired support requires skeleton and height validation. No hidden dragon damage multiplier and no automatic enemy HP increase. Account for Onyx's contributed damage once in encounter tuning.

**Reward class:** `Bounty.Elite` — single eligible defeat transaction. Merge or replace native AwardDefeat in the progression integration; never pay both the old native grant and this proposal.

**Implementation hooks:** Stable definition lookup by source model ID plus encounter variant; no asset-package rename. Route all outgoing and incoming typed damage, Impact, and buildup through the equipment combat contract once. Preserve current animation skeleton checks and static-mesh fallback, but static fallback cannot prove combat-animation readiness.

**Asset hooks:**

- **existing referenced meshes:** /Game/Scaleborn/World/Population/Enemies/Cyclops_Giant_Rigged/SK_Model; /Game/Scaleborn/World/Population/Enemies/Cyclops_Giant_Rigged/SM_Model
- **existing animation folder:** /Game/Scaleborn/World/Population/Enemies/Cyclops_Giant_Rigged/
- **reuse first:** A_Strike; A_AltStrike; A_FollowUp; A_PowerStrike; A_Recover; directional hit reactions
- **needs validation or authoring:** Proposed contact windows and recovery timing; readable low-light tells and weapon/limb collision; distinct attack and impact audio
- **paired finisher note:** Compatible upright rigs only; source plan reports 15 compatible population rigs, not universal coverage.
- **human asset request:** No new model purchase established. Provide original licensed source assets only if the existing referenced package is unavailable; commission missing choreography after the animation audit.

**Source:** [Source/Scaleborn/ScalebornPopulation.cpp:84](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulation.cpp#L84) · [Source/Scaleborn/ScalebornPopulationCharacter.cpp:268](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulationCharacter.cpp#L268-L355) · [Source/Scaleborn/ScalebornPopulationCharacter.cpp:580](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulationCharacter.cpp#L580-L617)

### Ossuary Bone Horror

**ID:** `Population.Hollow_Bone_Horror` · **Classification:** elite · **Name status:** proposed display name; source identifier is unchanged.

The bone horror fills a narrow section of Dragon Cave and supports the Ossuary watch. Its limbs form a wide swing, but the centerline is vulnerable after a committed downward strike.

**Description status:** proposed local combat characterization, not new campaign canon.

**Current source:** `Hollow_Bone_Horror`, Heavy, DragonCave / `CaveEnemies`; HP 215; raw Strike/AltStrike/FollowUp/PowerStrike 30 / 30 / 21.6 / 38.1. Source display: Hollow Bone Horror.
**Asset candidates:** `/Game/Scaleborn/World/Population/Enemies/Hollow_Bone_Horror/SK_Model`; `/Game/Scaleborn/World/Population/Enemies/Hollow_Bone_Horror/SM_Model`.

**Proposed stats:** HP **265**, DEF **24**, WARD **20**, posture **100**. Resistance ratings: Fire 0, Frost 0, Storm 0, Arcane 0, Venom 0, Corruption 20. Physical uses DEF alone.

| Proposed action | Raw typed damage / whole action | Impact | Windup / active / recovery (s) | Contacts | Block / parry | Buildup |
| --- | --- | ---: | --- | ---: | --- | --- |
| Hollow sweep | 25 Physical + 10 Corruption | 23 | 0.85 / 0.2 / 0.9 | 1 | Yes / Yes | None |
| Bone-lattice return | 27 Physical + 12 Corruption | 27 | 1 / 0.48 / 1.05 | 2 | Yes / Yes | None |
| Ossuary fall | 31 Physical + 13 Corruption | 38 | 1.25 / 0.22 / 1.25 | 1 | No / No | None |

**Tells and counters:**

- **Hollow sweep:** The rib structure opens before the swing Counter: do not retreat into another guard, and enter from the cleared flank after commitment. Repeat-start minimum: 0 s; selection: normal selection.
- **Bone-lattice return:** The rib structure opens before the swing; the second contact has a separate shoulder or limb reset Counter: do not retreat into another guard, and enter from the cleared flank after commitment. Repeat-start minimum: 0 s; selection: normal selection.
- **Ossuary fall:** The rib structure opens before the swing; the long windup is accompanied by the common unblockable ground outline Counter: do not retreat into another guard, and enter from the cleared flank after commitment. Repeat-start minimum: 5 s; selection: Use after two ordinary commitments; do not overlap another nearby enemy's heavy tell.

**Behavior:** The rib structure opens before the swing; do not retreat into another guard, and enter from the cleared flank after commitment. Allow at most two nearby enemies to commit ordinary attacks together and only one major ground/charge attack; this token policy requires implementation. Respect existing home leashes, camp orders, and line-of-sight; never acquire Dani through a wall or imply pre-midpoint antagonist orders.

**Additional counters:** do not retreat into another guard, and enter from the cleared flank after commitment. Low resistance is a relative opening, not a negative-rating damage multiplier or immunity bypass. Posture break follows the shared 20/s recovery and immunity contract; cosmetic hit reactions alone do not count.

**Onyx:** Outdoor encounters allow Onyx to pressure a flank or punish a committed heavy; enemy attacks need mounted-target and body-region validation first. Use actual capsule and camera clearance. In tight Dragon Cave passages Onyx remains outside the local encounter; do not shrink or teleport the dragon to force access. No generic paired finisher on nonhumanoid or incompatible rigs. Existing compatible chain/paired support requires skeleton and height validation. No hidden dragon damage multiplier and no automatic enemy HP increase. Account for Onyx's contributed damage once in encounter tuning.

**Reward class:** `Bounty.Elite` — single eligible defeat transaction. Merge or replace native AwardDefeat in the progression integration; never pay both the old native grant and this proposal.

**Implementation hooks:** Stable definition lookup by source model ID plus encounter variant; no asset-package rename. Route all outgoing and incoming typed damage, Impact, and buildup through the equipment combat contract once. Preserve current animation skeleton checks and static-mesh fallback, but static fallback cannot prove combat-animation readiness.

**Asset hooks:**

- **existing referenced meshes:** /Game/Scaleborn/World/Population/Enemies/Hollow_Bone_Horror/SK_Model; /Game/Scaleborn/World/Population/Enemies/Hollow_Bone_Horror/SM_Model
- **existing animation folder:** /Game/Scaleborn/World/Population/Enemies/Hollow_Bone_Horror/
- **reuse first:** A_Strike; A_AltStrike; A_FollowUp; A_PowerStrike; A_Recover; directional hit reactions
- **needs validation or authoring:** Proposed contact windows and recovery timing; readable low-light tells and weapon/limb collision; distinct attack and impact audio
- **paired finisher note:** Compatible upright rigs only; source plan reports 15 compatible population rigs, not universal coverage.
- **human asset request:** No new model purchase established. Provide original licensed source assets only if the existing referenced package is unavailable; commission missing choreography after the animation audit.

**Source:** [Source/Scaleborn/ScalebornPopulation.cpp:91](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulation.cpp#L91) · [Source/Scaleborn/ScalebornPopulationCharacter.cpp:268](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulationCharacter.cpp#L268-L355) · [Source/Scaleborn/ScalebornPopulationCharacter.cpp:580](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulationCharacter.cpp#L580-L617)

### The Wailing Horror

**ID:** `Population.The_Wailing_Horror` · **Classification:** ordinary · **Name status:** proposed display name; source identifier is unchanged.

A cave horror announces a placed attack through breath and a rising audible wail. The player can locate its preparation without mistaking the sound for unavoidable health damage.

**Description status:** proposed local combat characterization, not new campaign canon.

**Current source:** `The_Wailing_Horror`, Mystic, DragonCave / `CaveEnemies`; HP 145; raw Strike/AltStrike/FollowUp/PowerStrike 19 / 19 / 13.68 / 24.13. Source display: The Wailing Horror.
**Asset candidates:** `/Game/Scaleborn/World/Population/Enemies/The_Wailing_Horror/SK_Model`; `/Game/Scaleborn/World/Population/Enemies/The_Wailing_Horror/SM_Model`.

**Proposed stats:** HP **170**, DEF **8**, WARD **32**, posture **75**. Resistance ratings: Fire 0, Frost 0, Storm 0, Arcane 20, Venom 0, Corruption 0. Physical uses DEF alone.

| Proposed action | Raw typed damage / whole action | Impact | Windup / active / recovery (s) | Contacts | Block / parry | Buildup |
| --- | --- | ---: | --- | ---: | --- | --- |
| Wail mark | 20 Physical + 8 Arcane | 12 | 0.95 / 0.12 / 0.85 | 1 | Yes / No | None |
| Echo crossing | 22 Physical + 10 Arcane | 15 | 1.15 / 0.45 / 1 | 2 | Yes / No | None |
| Chamber cry | 26 Physical + 11 Arcane | 24 | 1.35 / 0.18 / 1.2 | 1 | No / No | None |

**Tells and counters:**

- **Wail mark:** The wail rises while a floor mark brightens, then both settle before impact Counter: leave the marked patch and use that cast to close distance. Repeat-start minimum: 0 s; selection: normal selection.
- **Echo crossing:** The wail rises while a floor mark brightens, then both settle before impact; the second contact has a separate shoulder or limb reset Counter: leave the marked patch and use that cast to close distance. Repeat-start minimum: 0 s; selection: normal selection.
- **Chamber cry:** The wail rises while a floor mark brightens, then both settle before impact; the long windup is accompanied by the common unblockable ground outline Counter: leave the marked patch and use that cast to close distance. Repeat-start minimum: 5 s; selection: Use after two ordinary commitments; do not overlap another nearby enemy's heavy tell.

**Behavior:** The wail rises while a floor mark brightens, then both settle before impact; leave the marked patch and use that cast to close distance. Allow at most two nearby enemies to commit ordinary attacks together and only one major ground/charge attack; this token policy requires implementation. Respect existing home leashes, camp orders, and line-of-sight; never acquire Dani through a wall or imply pre-midpoint antagonist orders.

**Additional counters:** leave the marked patch and use that cast to close distance. Low resistance is a relative opening, not a negative-rating damage multiplier or immunity bypass. Posture break follows the shared 20/s recovery and immunity contract; cosmetic hit reactions alone do not count.

**Onyx:** Outdoor encounters allow Onyx to pressure a flank or punish a committed heavy; enemy attacks need mounted-target and body-region validation first. Use actual capsule and camera clearance. In tight Dragon Cave passages Onyx remains outside the local encounter; do not shrink or teleport the dragon to force access. No generic paired finisher on nonhumanoid or incompatible rigs. Existing compatible chain/paired support requires skeleton and height validation. No hidden dragon damage multiplier and no automatic enemy HP increase. Account for Onyx's contributed damage once in encounter tuning.

**Reward class:** `Bounty.Ordinary` — single eligible defeat transaction. Merge or replace native AwardDefeat in the progression integration; never pay both the old native grant and this proposal.

**Implementation hooks:** Stable definition lookup by source model ID plus encounter variant; no asset-package rename. Route all outgoing and incoming typed damage, Impact, and buildup through the equipment combat contract once. Preserve current animation skeleton checks and static-mesh fallback, but static fallback cannot prove combat-animation readiness.

**Asset hooks:**

- **existing referenced meshes:** /Game/Scaleborn/World/Population/Enemies/The_Wailing_Horror/SK_Model; /Game/Scaleborn/World/Population/Enemies/The_Wailing_Horror/SM_Model
- **existing animation folder:** /Game/Scaleborn/World/Population/Enemies/The_Wailing_Horror/
- **reuse first:** A_Strike; A_AltStrike; A_FollowUp; A_PowerStrike; A_Recover; directional hit reactions
- **needs validation or authoring:** Proposed contact windows and recovery timing; readable low-light tells and weapon/limb collision; distinct attack and impact audio
- **paired finisher note:** Compatible upright rigs only; source plan reports 15 compatible population rigs, not universal coverage.
- **human asset request:** No new model purchase established. Provide original licensed source assets only if the existing referenced package is unavailable; commission missing choreography after the animation audit.

**Source:** [Source/Scaleborn/ScalebornPopulation.cpp:92](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulation.cpp#L92) · [Source/Scaleborn/ScalebornPopulationCharacter.cpp:268](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulationCharacter.cpp#L268-L355) · [Source/Scaleborn/ScalebornPopulationCharacter.cpp:580](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulationCharacter.cpp#L580-L617)

### Ossuary Skull Lich

**ID:** `Population.Skull_Lich_Villain` · **Classification:** elite · **Name status:** proposed display name; source identifier is unchanged.

The skull lich holds burial passages through deliberate ground attacks and serves as the Ossuary cantor. Its rituals bind the local combat pattern, without granting it knowledge of Dani's inherited memories.

**Description status:** proposed local combat characterization, not new campaign canon.

**Current source:** `Skull_Lich_Villain`, Mystic, DragonCave / `CaveEnemies`; HP 145; raw Strike/AltStrike/FollowUp/PowerStrike 19 / 19 / 13.68 / 24.13. Source display: Skull Lich Villain.
**Asset candidates:** `/Game/Scaleborn/World/Population/Enemies/Skull_Lich_Villain/SK_Model`; `/Game/Scaleborn/World/Population/Enemies/Skull_Lich_Villain/SM_Model`.

**Proposed stats:** HP **190**, DEF **12**, WARD **35**, posture **90**. Resistance ratings: Fire 0, Frost 0, Storm 0, Arcane 0, Venom 0, Corruption 20. Physical uses DEF alone.

| Proposed action | Raw typed damage / whole action | Impact | Windup / active / recovery (s) | Contacts | Block / parry | Buildup |
| --- | --- | ---: | --- | ---: | --- | --- |
| Grave writ | 22 Physical + 9 Corruption | 12 | 0.95 / 0.12 / 0.85 | 1 | Yes / No | None |
| Crossed epitaph | 25 Physical + 10 Corruption | 15 | 1.15 / 0.45 / 1 | 2 | Yes / No | None |
| Ossuary decree | 28 Physical + 12 Corruption | 24 | 1.35 / 0.18 / 1.2 | 1 | No / No | None |

**Tells and counters:**

- **Grave writ:** A skull-light points down before the mark stops moving Counter: advance between the two declared pulses and attack its long final recovery. Repeat-start minimum: 0 s; selection: normal selection.
- **Crossed epitaph:** A skull-light points down before the mark stops moving; the second contact has a separate shoulder or limb reset Counter: advance between the two declared pulses and attack its long final recovery. Repeat-start minimum: 0 s; selection: normal selection.
- **Ossuary decree:** A skull-light points down before the mark stops moving; the long windup is accompanied by the common unblockable ground outline Counter: advance between the two declared pulses and attack its long final recovery. Repeat-start minimum: 5 s; selection: Use after two ordinary commitments; do not overlap another nearby enemy's heavy tell.

**Behavior:** A skull-light points down before the mark stops moving; advance between the two declared pulses and attack its long final recovery. Allow at most two nearby enemies to commit ordinary attacks together and only one major ground/charge attack; this token policy requires implementation. Respect existing home leashes, camp orders, and line-of-sight; never acquire Dani through a wall or imply pre-midpoint antagonist orders.

**Additional counters:** advance between the two declared pulses and attack its long final recovery. Low resistance is a relative opening, not a negative-rating damage multiplier or immunity bypass. Posture break follows the shared 20/s recovery and immunity contract; cosmetic hit reactions alone do not count.

**Onyx:** Outdoor encounters allow Onyx to pressure a flank or punish a committed heavy; enemy attacks need mounted-target and body-region validation first. Use actual capsule and camera clearance. In tight Dragon Cave passages Onyx remains outside the local encounter; do not shrink or teleport the dragon to force access. No generic paired finisher on nonhumanoid or incompatible rigs. Existing compatible chain/paired support requires skeleton and height validation. No hidden dragon damage multiplier and no automatic enemy HP increase. Account for Onyx's contributed damage once in encounter tuning.

**Reward class:** `Bounty.Elite` — single eligible defeat transaction. Merge or replace native AwardDefeat in the progression integration; never pay both the old native grant and this proposal.

**Implementation hooks:** Stable definition lookup by source model ID plus encounter variant; no asset-package rename. Route all outgoing and incoming typed damage, Impact, and buildup through the equipment combat contract once. Preserve current animation skeleton checks and static-mesh fallback, but static fallback cannot prove combat-animation readiness.

**Asset hooks:**

- **existing referenced meshes:** /Game/Scaleborn/World/Population/Enemies/Skull_Lich_Villain/SK_Model; /Game/Scaleborn/World/Population/Enemies/Skull_Lich_Villain/SM_Model
- **existing animation folder:** /Game/Scaleborn/World/Population/Enemies/Skull_Lich_Villain/
- **reuse first:** A_Strike; A_AltStrike; A_FollowUp; A_PowerStrike; A_Recover; directional hit reactions
- **needs validation or authoring:** Proposed contact windows and recovery timing; readable low-light tells and weapon/limb collision; distinct attack and impact audio
- **paired finisher note:** Compatible upright rigs only; source plan reports 15 compatible population rigs, not universal coverage.
- **human asset request:** No new model purchase established. Provide original licensed source assets only if the existing referenced package is unavailable; commission missing choreography after the animation audit.

**Source:** [Source/Scaleborn/ScalebornPopulation.cpp:93](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulation.cpp#L93) · [Source/Scaleborn/ScalebornPopulationCharacter.cpp:268](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulationCharacter.cpp#L268-L355) · [Source/Scaleborn/ScalebornPopulationCharacter.cpp:580](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulationCharacter.cpp#L580-L617)

### Shardbound Wraith

**ID:** `Population.Shardbound_Wraith` · **Classification:** ordinary · **Name status:** proposed display name; source identifier is unchanged.

This wraith moves through the cave approach with a hovering, uneven silhouette. Its name denotes its imported identity and does not make it another Shattered Oath fragment holder.

**Description status:** proposed local combat characterization, not new campaign canon.

**Current source:** `Shardbound_Wraith`, Mystic, DragonCave / `CaveEnemies`; HP 145; raw Strike/AltStrike/FollowUp/PowerStrike 19 / 19 / 13.68 / 24.13. Source display: Shardbound Wraith.
**Asset candidates:** `/Game/Scaleborn/World/Population/Enemies/Shardbound_Wraith/SK_Model`; `/Game/Scaleborn/World/Population/Enemies/Shardbound_Wraith/SM_Model`.

**Proposed stats:** HP **175**, DEF **8**, WARD **38**, posture **80**. Resistance ratings: Fire 0, Frost 0, Storm 0, Arcane 20, Venom 0, Corruption 0. Physical uses DEF alone.

| Proposed action | Raw typed damage / whole action | Impact | Windup / active / recovery (s) | Contacts | Block / parry | Buildup |
| --- | --- | ---: | --- | ---: | --- | --- |
| Splinter mark | 20 Physical + 9 Arcane | 12 | 0.95 / 0.12 / 0.85 | 1 | Yes / No | None |
| Prismatic crossing | 23 Physical + 10 Arcane | 15 | 1.15 / 0.45 / 1 | 2 | Yes / No | None |
| Hollow flare | 27 Physical + 11 Arcane | 24 | 1.35 / 0.18 / 1.2 | 1 | No / No | None |

**Tells and counters:**

- **Splinter mark:** Fragments converge above one palm before the cast Counter: move out of the converging mark and punish after the light separates again. Repeat-start minimum: 0 s; selection: normal selection.
- **Prismatic crossing:** Fragments converge above one palm before the cast; the second contact has a separate shoulder or limb reset Counter: move out of the converging mark and punish after the light separates again. Repeat-start minimum: 0 s; selection: normal selection.
- **Hollow flare:** Fragments converge above one palm before the cast; the long windup is accompanied by the common unblockable ground outline Counter: move out of the converging mark and punish after the light separates again. Repeat-start minimum: 5 s; selection: Use after two ordinary commitments; do not overlap another nearby enemy's heavy tell.

**Behavior:** Fragments converge above one palm before the cast; move out of the converging mark and punish after the light separates again. Allow at most two nearby enemies to commit ordinary attacks together and only one major ground/charge attack; this token policy requires implementation. Respect existing home leashes, camp orders, and line-of-sight; never acquire Dani through a wall or imply pre-midpoint antagonist orders.

**Additional counters:** move out of the converging mark and punish after the light separates again. Low resistance is a relative opening, not a negative-rating damage multiplier or immunity bypass. Posture break follows the shared 20/s recovery and immunity contract; cosmetic hit reactions alone do not count.

**Onyx:** Outdoor encounters allow Onyx to pressure a flank or punish a committed heavy; enemy attacks need mounted-target and body-region validation first. Use actual capsule and camera clearance. In tight Dragon Cave passages Onyx remains outside the local encounter; do not shrink or teleport the dragon to force access. No generic paired finisher on nonhumanoid or incompatible rigs. Existing compatible chain/paired support requires skeleton and height validation. No hidden dragon damage multiplier and no automatic enemy HP increase. Account for Onyx's contributed damage once in encounter tuning.

**Reward class:** `Bounty.Ordinary` — single eligible defeat transaction. Merge or replace native AwardDefeat in the progression integration; never pay both the old native grant and this proposal.

**Implementation hooks:** Stable definition lookup by source model ID plus encounter variant; no asset-package rename. Route all outgoing and incoming typed damage, Impact, and buildup through the equipment combat contract once. Preserve current animation skeleton checks and static-mesh fallback, but static fallback cannot prove combat-animation readiness.

**Asset hooks:**

- **existing referenced meshes:** /Game/Scaleborn/World/Population/Enemies/Shardbound_Wraith/SK_Model; /Game/Scaleborn/World/Population/Enemies/Shardbound_Wraith/SM_Model
- **existing animation folder:** /Game/Scaleborn/World/Population/Enemies/Shardbound_Wraith/
- **reuse first:** A_Strike; A_AltStrike; A_FollowUp; A_PowerStrike; A_Recover; directional hit reactions
- **needs validation or authoring:** Proposed contact windows and recovery timing; readable low-light tells and weapon/limb collision; distinct attack and impact audio
- **paired finisher note:** Compatible upright rigs only; source plan reports 15 compatible population rigs, not universal coverage.
- **human asset request:** No new model purchase established. Provide original licensed source assets only if the existing referenced package is unavailable; commission missing choreography after the animation audit.

**Source:** [Source/Scaleborn/ScalebornPopulation.cpp:94](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulation.cpp#L94) · [Source/Scaleborn/ScalebornPopulationCharacter.cpp:268](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulationCharacter.cpp#L268-L355) · [Source/Scaleborn/ScalebornPopulationCharacter.cpp:580](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulationCharacter.cpp#L580-L617)

### Stonepass Minotaur

**ID:** `Population.Minotaur_Rigged` · **Classification:** elite · **Name status:** proposed display name; source identifier is unchanged.

The minotaur blocks the deeper cave trail with forceful close swings. Its rush ends at a committed position rather than following Dani through a last-second turn.

**Description status:** proposed local combat characterization, not new campaign canon.

**Current source:** `Minotaur_Rigged`, Heavy, DragonCave / `CaveEnemies`; HP 215; raw Strike/AltStrike/FollowUp/PowerStrike 30 / 30 / 21.6 / 38.1. Source display: Minotaur.
**Asset candidates:** `/Game/Scaleborn/World/Population/Enemies/Minotaur_Rigged/SK_Model`; `/Game/Scaleborn/World/Population/Enemies/Minotaur_Rigged/SM_Model`.

**Proposed stats:** HP **300**, DEF **28**, WARD **10**, posture **110**. Resistance ratings: Fire 0, Frost 0, Storm 0, Arcane 0, Venom 0, Corruption 0. Physical uses DEF alone.

| Proposed action | Raw typed damage / whole action | Impact | Windup / active / recovery (s) | Contacts | Block / parry | Buildup |
| --- | --- | ---: | --- | ---: | --- | --- |
| Hornside sweep | 39 Physical | 23 | 0.85 / 0.2 / 0.9 | 1 | Yes / Yes | None |
| Backhand return | 43 Physical | 27 | 1 / 0.48 / 1.05 | 2 | Yes / Yes | None |
| Stonepass rush | 45 Physical | 38 | 1.25 / 0.22 / 1.25 | 1 | No / No | None |

**Tells and counters:**

- **Hornside sweep:** It lowers one horn and squares both feet before advancing Counter: move across the lane and counter its halted rear quarter. Repeat-start minimum: 0 s; selection: normal selection.
- **Backhand return:** It lowers one horn and squares both feet before advancing; the second contact has a separate shoulder or limb reset Counter: move across the lane and counter its halted rear quarter. Repeat-start minimum: 0 s; selection: normal selection.
- **Stonepass rush:** It lowers one horn and squares both feet before advancing; the long windup is accompanied by the common unblockable ground outline Counter: move across the lane and counter its halted rear quarter. Repeat-start minimum: 5 s; selection: Use after two ordinary commitments; do not overlap another nearby enemy's heavy tell.

**Behavior:** It lowers one horn and squares both feet before advancing; move across the lane and counter its halted rear quarter. Allow at most two nearby enemies to commit ordinary attacks together and only one major ground/charge attack; this token policy requires implementation. Respect existing home leashes, camp orders, and line-of-sight; never acquire Dani through a wall or imply pre-midpoint antagonist orders.

**Additional counters:** move across the lane and counter its halted rear quarter. Low resistance is a relative opening, not a negative-rating damage multiplier or immunity bypass. Posture break follows the shared 20/s recovery and immunity contract; cosmetic hit reactions alone do not count.

**Onyx:** Outdoor encounters allow Onyx to pressure a flank or punish a committed heavy; enemy attacks need mounted-target and body-region validation first. Use actual capsule and camera clearance. In tight Dragon Cave passages Onyx remains outside the local encounter; do not shrink or teleport the dragon to force access. No generic paired finisher on nonhumanoid or incompatible rigs. Existing compatible chain/paired support requires skeleton and height validation. No hidden dragon damage multiplier and no automatic enemy HP increase. Account for Onyx's contributed damage once in encounter tuning.

**Reward class:** `Bounty.Elite` — single eligible defeat transaction. Merge or replace native AwardDefeat in the progression integration; never pay both the old native grant and this proposal.

**Implementation hooks:** Stable definition lookup by source model ID plus encounter variant; no asset-package rename. Route all outgoing and incoming typed damage, Impact, and buildup through the equipment combat contract once. Preserve current animation skeleton checks and static-mesh fallback, but static fallback cannot prove combat-animation readiness.

**Asset hooks:**

- **existing referenced meshes:** /Game/Scaleborn/World/Population/Enemies/Minotaur_Rigged/SK_Model; /Game/Scaleborn/World/Population/Enemies/Minotaur_Rigged/SM_Model
- **existing animation folder:** /Game/Scaleborn/World/Population/Enemies/Minotaur_Rigged/
- **reuse first:** A_Strike; A_AltStrike; A_FollowUp; A_PowerStrike; A_Recover; directional hit reactions
- **needs validation or authoring:** Proposed contact windows and recovery timing; readable low-light tells and weapon/limb collision; distinct attack and impact audio
- **paired finisher note:** Compatible upright rigs only; source plan reports 15 compatible population rigs, not universal coverage.
- **human asset request:** No new model purchase established. Provide original licensed source assets only if the existing referenced package is unavailable; commission missing choreography after the animation audit.

**Source:** [Source/Scaleborn/ScalebornPopulation.cpp:95](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulation.cpp#L95) · [Source/Scaleborn/ScalebornPopulationCharacter.cpp:268](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulationCharacter.cpp#L268-L355) · [Source/Scaleborn/ScalebornPopulationCharacter.cpp:580](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulationCharacter.cpp#L580-L617)

### Basalt Abyss Lord

**ID:** `Population.Abyss_Lord_Demon` · **Classification:** elite · **Name status:** proposed display name; source identifier is unchanged.

The abyss lord controls a volcanic approach through slow, clearly marked casting. Corruption describes its proposed damage channel, without introducing a corruption story meter.

**Description status:** proposed local combat characterization, not new campaign canon.

**Current source:** `Abyss_Lord_Demon`, Mystic, VolcanoLand / `VolcanoEnemies`; HP 145; raw Strike/AltStrike/FollowUp/PowerStrike 19 / 19 / 13.68 / 24.13. Source display: Abyss Lord Demon.
**Asset candidates:** `/Game/Scaleborn/World/Population/Enemies/Abyss_Lord_Demon/SK_Model`; `/Game/Scaleborn/World/Population/Enemies/Abyss_Lord_Demon/SM_Model`.

**Proposed stats:** HP **205**, DEF **20**, WARD **38**, posture **95**. Resistance ratings: Fire 0, Frost 0, Storm 0, Arcane 0, Venom 0, Corruption 20. Physical uses DEF alone.

| Proposed action | Raw typed damage / whole action | Impact | Windup / active / recovery (s) | Contacts | Block / parry | Buildup |
| --- | --- | ---: | --- | ---: | --- | --- |
| Abyss mark | 23 Physical + 10 Corruption | 12 | 0.95 / 0.12 / 0.85 | 1 | Yes / No | None |
| Split decree | 26 Physical + 11 Corruption | 15 | 1.15 / 0.45 / 1 | 2 | Yes / No | None |
| Basalt rupture | 29 Physical + 13 Corruption | 24 | 1.35 / 0.18 / 1.2 | 1 | No / No | None |

**Tells and counters:**

- **Abyss mark:** Its hands spread as a violet ground mark grows Counter: move once the mark locks and pressure the stationary casting recovery. Repeat-start minimum: 0 s; selection: normal selection.
- **Split decree:** Its hands spread as a violet ground mark grows; the second contact has a separate shoulder or limb reset Counter: move once the mark locks and pressure the stationary casting recovery. Repeat-start minimum: 0 s; selection: normal selection.
- **Basalt rupture:** Its hands spread as a violet ground mark grows; the long windup is accompanied by the common unblockable ground outline Counter: move once the mark locks and pressure the stationary casting recovery. Repeat-start minimum: 5 s; selection: Use after two ordinary commitments; do not overlap another nearby enemy's heavy tell.

**Behavior:** Its hands spread as a violet ground mark grows; move once the mark locks and pressure the stationary casting recovery. Allow at most two nearby enemies to commit ordinary attacks together and only one major ground/charge attack; this token policy requires implementation. Respect existing home leashes, camp orders, and line-of-sight; never acquire Dani through a wall or imply pre-midpoint antagonist orders.

**Additional counters:** move once the mark locks and pressure the stationary casting recovery. Low resistance is a relative opening, not a negative-rating damage multiplier or immunity bypass. Posture break follows the shared 20/s recovery and immunity contract; cosmetic hit reactions alone do not count.

**Onyx:** Outdoor encounters allow Onyx to pressure a flank or punish a committed heavy; enemy attacks need mounted-target and body-region validation first. Use actual capsule and camera clearance. In tight Dragon Cave passages Onyx remains outside the local encounter; do not shrink or teleport the dragon to force access. No generic paired finisher on nonhumanoid or incompatible rigs. Existing compatible chain/paired support requires skeleton and height validation. No hidden dragon damage multiplier and no automatic enemy HP increase. Account for Onyx's contributed damage once in encounter tuning.

**Reward class:** `Bounty.Elite` — single eligible defeat transaction. Merge or replace native AwardDefeat in the progression integration; never pay both the old native grant and this proposal.

**Implementation hooks:** Stable definition lookup by source model ID plus encounter variant; no asset-package rename. Route all outgoing and incoming typed damage, Impact, and buildup through the equipment combat contract once. Preserve current animation skeleton checks and static-mesh fallback, but static fallback cannot prove combat-animation readiness.

**Asset hooks:**

- **existing referenced meshes:** /Game/Scaleborn/World/Population/Enemies/Abyss_Lord_Demon/SK_Model; /Game/Scaleborn/World/Population/Enemies/Abyss_Lord_Demon/SM_Model
- **existing animation folder:** /Game/Scaleborn/World/Population/Enemies/Abyss_Lord_Demon/
- **reuse first:** A_Strike; A_AltStrike; A_FollowUp; A_PowerStrike; A_Recover; directional hit reactions
- **needs validation or authoring:** Proposed contact windows and recovery timing; readable low-light tells and weapon/limb collision; distinct attack and impact audio
- **paired finisher note:** Compatible upright rigs only; source plan reports 15 compatible population rigs, not universal coverage.
- **human asset request:** No new model purchase established. Provide original licensed source assets only if the existing referenced package is unavailable; commission missing choreography after the animation audit.

**Source:** [Source/Scaleborn/ScalebornPopulation.cpp:103](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulation.cpp#L103) · [Source/Scaleborn/ScalebornPopulationCharacter.cpp:268](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulationCharacter.cpp#L268-L355) · [Source/Scaleborn/ScalebornPopulationCharacter.cpp:580](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulationCharacter.cpp#L580-L617)

### Goraktul, Four-Armed Warlord

**ID:** `Population.Goraktul_Four_Armed_Warlord` · **Classification:** elite · **Name status:** proposed display name; source identifier is unchanged.

Goraktul combines four visible arms into deliberately budgeted attack actions. Extra limbs change the rhythm and silhouette, never multiply an action's listed damage four times.

**Description status:** proposed local combat characterization, not new campaign canon.

**Current source:** `Goraktul_Four_Armed_Warlord`, Heavy, VolcanoLand / `VolcanoEnemies`; HP 215; raw Strike/AltStrike/FollowUp/PowerStrike 30 / 30 / 21.6 / 38.1. Source display: Goraktul Four Armed Warlord.
**Asset candidates:** `/Game/Scaleborn/World/Population/Enemies/Goraktul_Four_Armed_Warlord/SK_Model`; `/Game/Scaleborn/World/Population/Enemies/Goraktul_Four_Armed_Warlord/SM_Model`.

**Proposed stats:** HP **340**, DEF **32**, WARD **15**, posture **120**. Resistance ratings: Fire 0, Frost 0, Storm 0, Arcane 0, Venom 0, Corruption 0. Physical uses DEF alone.

| Proposed action | Raw typed damage / whole action | Impact | Windup / active / recovery (s) | Contacts | Block / parry | Buildup |
| --- | --- | ---: | --- | ---: | --- | --- |
| High-hand cut | 41 Physical | 23 | 0.85 / 0.2 / 0.9 | 1 | Yes / Yes | Bleed 18 |
| Four-hand crossing | 45 Physical | 27 | 1 / 0.48 / 1.05 | 2 | Yes / Yes | Bleed 22 |
| Warlord's fall | 45 Physical | 38 | 1.25 / 0.22 / 1.25 | 1 | No / No | Bleed 30 |

**Tells and counters:**

- **High-hand cut:** The upper arms rise while the lower pair stop moving Counter: count the two declared contacts and punish only after the shared final recovery. Repeat-start minimum: 0 s; selection: normal selection.
- **Four-hand crossing:** The upper arms rise while the lower pair stop moving; the second contact has a separate shoulder or limb reset Counter: count the two declared contacts and punish only after the shared final recovery. Repeat-start minimum: 0 s; selection: normal selection.
- **Warlord's fall:** The upper arms rise while the lower pair stop moving; the long windup is accompanied by the common unblockable ground outline Counter: count the two declared contacts and punish only after the shared final recovery. Repeat-start minimum: 5 s; selection: Use after two ordinary commitments; do not overlap another nearby enemy's heavy tell.

**Behavior:** The upper arms rise while the lower pair stop moving; count the two declared contacts and punish only after the shared final recovery. Allow at most two nearby enemies to commit ordinary attacks together and only one major ground/charge attack; this token policy requires implementation. Respect existing home leashes, camp orders, and line-of-sight; never acquire Dani through a wall or imply pre-midpoint antagonist orders.

**Additional counters:** count the two declared contacts and punish only after the shared final recovery. Low resistance is a relative opening, not a negative-rating damage multiplier or immunity bypass. Posture break follows the shared 20/s recovery and immunity contract; cosmetic hit reactions alone do not count.

**Onyx:** Outdoor encounters allow Onyx to pressure a flank or punish a committed heavy; enemy attacks need mounted-target and body-region validation first. Use actual capsule and camera clearance. In tight Dragon Cave passages Onyx remains outside the local encounter; do not shrink or teleport the dragon to force access. No generic paired finisher on nonhumanoid or incompatible rigs. Existing compatible chain/paired support requires skeleton and height validation. No hidden dragon damage multiplier and no automatic enemy HP increase. Account for Onyx's contributed damage once in encounter tuning.

**Reward class:** `Bounty.Elite` — single eligible defeat transaction. Merge or replace native AwardDefeat in the progression integration; never pay both the old native grant and this proposal.

**Implementation hooks:** Stable definition lookup by source model ID plus encounter variant; no asset-package rename. Route all outgoing and incoming typed damage, Impact, and buildup through the equipment combat contract once. Preserve current animation skeleton checks and static-mesh fallback, but static fallback cannot prove combat-animation readiness.

**Asset hooks:**

- **existing referenced meshes:** /Game/Scaleborn/World/Population/Enemies/Goraktul_Four_Armed_Warlord/SK_Model; /Game/Scaleborn/World/Population/Enemies/Goraktul_Four_Armed_Warlord/SM_Model
- **existing animation folder:** /Game/Scaleborn/World/Population/Enemies/Goraktul_Four_Armed_Warlord/
- **reuse first:** A_Strike; A_AltStrike; A_FollowUp; A_PowerStrike; A_Recover; directional hit reactions
- **needs validation or authoring:** Proposed contact windows and recovery timing; readable low-light tells and weapon/limb collision; distinct attack and impact audio
- **paired finisher note:** Compatible upright rigs only; source plan reports 15 compatible population rigs, not universal coverage.
- **human asset request:** No new model purchase established. Provide original licensed source assets only if the existing referenced package is unavailable; commission missing choreography after the animation audit.

**Source:** [Source/Scaleborn/ScalebornPopulation.cpp:104](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulation.cpp#L104) · [Source/Scaleborn/ScalebornPopulationCharacter.cpp:268](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulationCharacter.cpp#L268-L355) · [Source/Scaleborn/ScalebornPopulationCharacter.cpp:580](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulationCharacter.cpp#L580-L617)

### Molten Forge Guardian

**ID:** `Population.Molten_Forge_Guardian` · **Classification:** elite · **Name status:** proposed display name; source identifier is unchanged.

The forge guardian holds a hot working route beneath the volcanic heights. Fire-edged strikes force careful timing, while a grounded heavy exposes its cooling joints.

**Description status:** proposed local combat characterization, not new campaign canon.

**Current source:** `Molten_Forge_Guardian`, Heavy, VolcanoLand / `VolcanoEnemies`; HP 215; raw Strike/AltStrike/FollowUp/PowerStrike 30 / 30 / 21.6 / 38.1. Source display: Molten Forge Guardian.
**Asset candidates:** `/Game/Scaleborn/World/Population/Enemies/Molten_Forge_Guardian/SK_Model`; `/Game/Scaleborn/World/Population/Enemies/Molten_Forge_Guardian/SM_Model`.

**Proposed stats:** HP **310**, DEF **40**, WARD **28**, posture **115**. Resistance ratings: Fire 40, Frost 0, Storm 0, Arcane 0, Venom 0, Corruption 0. Physical uses DEF alone.

| Proposed action | Raw typed damage / whole action | Impact | Windup / active / recovery (s) | Contacts | Block / parry | Buildup |
| --- | --- | ---: | --- | ---: | --- | --- |
| Forge sweep | 28 Physical + 12 Fire | 23 | 0.85 / 0.2 / 0.9 | 1 | Yes / Yes | Burn 18 |
| Anvil return | 31 Physical + 13 Fire | 27 | 1 / 0.48 / 1.05 | 2 | Yes / Yes | Burn 22 |
| Slagfall | 31 Physical + 14 Fire | 38 | 1.25 / 0.22 / 1.25 | 1 | No / No | Burn 30 |

**Tells and counters:**

- **Forge sweep:** The joints brighten before the heavy and dim after impact Counter: evade the hot center and attack the dimming recovery without assuming lava immunity. Repeat-start minimum: 0 s; selection: normal selection.
- **Anvil return:** The joints brighten before the heavy and dim after impact; the second contact has a separate shoulder or limb reset Counter: evade the hot center and attack the dimming recovery without assuming lava immunity. Repeat-start minimum: 0 s; selection: normal selection.
- **Slagfall:** The joints brighten before the heavy and dim after impact; the long windup is accompanied by the common unblockable ground outline Counter: evade the hot center and attack the dimming recovery without assuming lava immunity. Repeat-start minimum: 5 s; selection: Use after two ordinary commitments; do not overlap another nearby enemy's heavy tell.

**Behavior:** The joints brighten before the heavy and dim after impact; evade the hot center and attack the dimming recovery without assuming lava immunity. Allow at most two nearby enemies to commit ordinary attacks together and only one major ground/charge attack; this token policy requires implementation. Respect existing home leashes, camp orders, and line-of-sight; never acquire Dani through a wall or imply pre-midpoint antagonist orders.

**Additional counters:** evade the hot center and attack the dimming recovery without assuming lava immunity. Low resistance is a relative opening, not a negative-rating damage multiplier or immunity bypass. Posture break follows the shared 20/s recovery and immunity contract; cosmetic hit reactions alone do not count.

**Onyx:** Outdoor encounters allow Onyx to pressure a flank or punish a committed heavy; enemy attacks need mounted-target and body-region validation first. Use actual capsule and camera clearance. In tight Dragon Cave passages Onyx remains outside the local encounter; do not shrink or teleport the dragon to force access. No generic paired finisher on nonhumanoid or incompatible rigs. Existing compatible chain/paired support requires skeleton and height validation. No hidden dragon damage multiplier and no automatic enemy HP increase. Account for Onyx's contributed damage once in encounter tuning.

**Reward class:** `Bounty.Elite` — single eligible defeat transaction. Merge or replace native AwardDefeat in the progression integration; never pay both the old native grant and this proposal.

**Implementation hooks:** Stable definition lookup by source model ID plus encounter variant; no asset-package rename. Route all outgoing and incoming typed damage, Impact, and buildup through the equipment combat contract once. Preserve current animation skeleton checks and static-mesh fallback, but static fallback cannot prove combat-animation readiness.

**Asset hooks:**

- **existing referenced meshes:** /Game/Scaleborn/World/Population/Enemies/Molten_Forge_Guardian/SK_Model; /Game/Scaleborn/World/Population/Enemies/Molten_Forge_Guardian/SM_Model
- **existing animation folder:** /Game/Scaleborn/World/Population/Enemies/Molten_Forge_Guardian/
- **reuse first:** A_Strike; A_AltStrike; A_FollowUp; A_PowerStrike; A_Recover; directional hit reactions
- **needs validation or authoring:** Proposed contact windows and recovery timing; readable low-light tells and weapon/limb collision; distinct attack and impact audio
- **paired finisher note:** Compatible upright rigs only; source plan reports 15 compatible population rigs, not universal coverage.
- **human asset request:** No new model purchase established. Provide original licensed source assets only if the existing referenced package is unavailable; commission missing choreography after the animation audit.

**Source:** [Source/Scaleborn/ScalebornPopulation.cpp:105](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulation.cpp#L105) · [Source/Scaleborn/ScalebornPopulationCharacter.cpp:268](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulationCharacter.cpp#L268-L355) · [Source/Scaleborn/ScalebornPopulationCharacter.cpp:580](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulationCharacter.cpp#L580-L617)

### Shadowbane Archon

**ID:** `Population.Shadowbane_Archon` · **Classification:** elite · **Name status:** proposed display name; source identifier is unchanged.

The archon watches the volcanic road with long casting preparations and overlapping angles. Its attack boundaries remain readable against ash, so darkness is presentation rather than invisible damage.

**Description status:** proposed local combat characterization, not new campaign canon.

**Current source:** `Shadowbane_Archon`, Mystic, VolcanoLand / `VolcanoEnemies`; HP 145; raw Strike/AltStrike/FollowUp/PowerStrike 19 / 19 / 13.68 / 24.13. Source display: Shadowbane Archon.
**Asset candidates:** `/Game/Scaleborn/World/Population/Enemies/Shadowbane_Archon/SK_Model`; `/Game/Scaleborn/World/Population/Enemies/Shadowbane_Archon/SM_Model`.

**Proposed stats:** HP **205**, DEF **18**, WARD **40**, posture **95**. Resistance ratings: Fire 0, Frost 0, Storm 0, Arcane 20, Venom 0, Corruption 0. Physical uses DEF alone.

| Proposed action | Raw typed damage / whole action | Impact | Windup / active / recovery (s) | Contacts | Block / parry | Buildup |
| --- | --- | ---: | --- | ---: | --- | --- |
| Shadow writ | 22 Physical + 10 Arcane | 12 | 0.95 / 0.12 / 0.85 | 1 | Yes / No | None |
| Crossing edict | 25 Physical + 11 Arcane | 15 | 1.15 / 0.45 / 1 | 2 | Yes / No | None |
| Archon's seal | 29 Physical + 12 Arcane | 24 | 1.35 / 0.18 / 1.2 | 1 | No / No | None |

**Tells and counters:**

- **Shadow writ:** A high hand and a low hand illuminate the two target patches Counter: cross the first spent patch and punish the final cast recovery. Repeat-start minimum: 0 s; selection: normal selection.
- **Crossing edict:** A high hand and a low hand illuminate the two target patches; the second contact has a separate shoulder or limb reset Counter: cross the first spent patch and punish the final cast recovery. Repeat-start minimum: 0 s; selection: normal selection.
- **Archon's seal:** A high hand and a low hand illuminate the two target patches; the long windup is accompanied by the common unblockable ground outline Counter: cross the first spent patch and punish the final cast recovery. Repeat-start minimum: 5 s; selection: Use after two ordinary commitments; do not overlap another nearby enemy's heavy tell.

**Behavior:** A high hand and a low hand illuminate the two target patches; cross the first spent patch and punish the final cast recovery. Allow at most two nearby enemies to commit ordinary attacks together and only one major ground/charge attack; this token policy requires implementation. Respect existing home leashes, camp orders, and line-of-sight; never acquire Dani through a wall or imply pre-midpoint antagonist orders.

**Additional counters:** cross the first spent patch and punish the final cast recovery. Low resistance is a relative opening, not a negative-rating damage multiplier or immunity bypass. Posture break follows the shared 20/s recovery and immunity contract; cosmetic hit reactions alone do not count.

**Onyx:** Outdoor encounters allow Onyx to pressure a flank or punish a committed heavy; enemy attacks need mounted-target and body-region validation first. Use actual capsule and camera clearance. In tight Dragon Cave passages Onyx remains outside the local encounter; do not shrink or teleport the dragon to force access. No generic paired finisher on nonhumanoid or incompatible rigs. Existing compatible chain/paired support requires skeleton and height validation. No hidden dragon damage multiplier and no automatic enemy HP increase. Account for Onyx's contributed damage once in encounter tuning.

**Reward class:** `Bounty.Elite` — single eligible defeat transaction. Merge or replace native AwardDefeat in the progression integration; never pay both the old native grant and this proposal.

**Implementation hooks:** Stable definition lookup by source model ID plus encounter variant; no asset-package rename. Route all outgoing and incoming typed damage, Impact, and buildup through the equipment combat contract once. Preserve current animation skeleton checks and static-mesh fallback, but static fallback cannot prove combat-animation readiness.

**Asset hooks:**

- **existing referenced meshes:** /Game/Scaleborn/World/Population/Enemies/Shadowbane_Archon/SK_Model; /Game/Scaleborn/World/Population/Enemies/Shadowbane_Archon/SM_Model
- **existing animation folder:** /Game/Scaleborn/World/Population/Enemies/Shadowbane_Archon/
- **reuse first:** A_Strike; A_AltStrike; A_FollowUp; A_PowerStrike; A_Recover; directional hit reactions
- **needs validation or authoring:** Proposed contact windows and recovery timing; readable low-light tells and weapon/limb collision; distinct attack and impact audio
- **paired finisher note:** Compatible upright rigs only; source plan reports 15 compatible population rigs, not universal coverage.
- **human asset request:** No new model purchase established. Provide original licensed source assets only if the existing referenced package is unavailable; commission missing choreography after the animation audit.

**Source:** [Source/Scaleborn/ScalebornPopulation.cpp:106](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulation.cpp#L106) · [Source/Scaleborn/ScalebornPopulationCharacter.cpp:268](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulationCharacter.cpp#L268-L355) · [Source/Scaleborn/ScalebornPopulationCharacter.cpp:580](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulationCharacter.cpp#L580-L617)

### Coastal Orc Raider

**ID:** `Population.Orc_Raider` · **Classification:** ordinary · **Name status:** proposed display name; source identifier is unchanged.

An orc raider works the wreck route and several local camp formations. Quick attacks and retreating footwork express a practiced scavenger rather than a universal allegiance for its people.

**Description status:** proposed local combat characterization, not new campaign canon.

**Current source:** `Orc_Raider`, Quick, PirateBeach / `WreckArchive`; HP 88; raw Strike/AltStrike/FollowUp/PowerStrike 12 / 12 / 8.64 / 15.24. Source display: Orc Raider.
**Asset candidates:** `/Game/Scaleborn/World/Population/Enemies/Orc_Raider/SK_Model`; `/Game/Scaleborn/World/Population/Enemies/Orc_Raider/SM_Model`.

**Proposed stats:** HP **135**, DEF **15**, WARD **3**, posture **65**. Resistance ratings: Fire 0, Frost 0, Storm 0, Arcane 0, Venom 0, Corruption 0. Physical uses DEF alone.

| Proposed action | Raw typed damage / whole action | Impact | Windup / active / recovery (s) | Contacts | Block / parry | Buildup |
| --- | --- | ---: | --- | ---: | --- | --- |
| Salvage slash | 27 Physical | 13 | 0.55 / 0.14 / 0.6 | 1 | Yes / Yes | Bleed 18 |
| Hooking return | 31 Physical | 18 | 0.75 / 0.38 / 0.8 | 2 | Yes / Yes | Bleed 22 |
| Raid plunge | 36 Physical | 28 | 1 / 0.18 / 1 | 1 | Yes / Yes | Bleed 30 |

**Tells and counters:**

- **Salvage slash:** It rolls the weapon shoulder back before the lunge Counter: keep the fight away from the camp's heavy member and counter the missed plunge. Repeat-start minimum: 0 s; selection: normal selection.
- **Hooking return:** It rolls the weapon shoulder back before the lunge; the second contact has a separate shoulder or limb reset Counter: keep the fight away from the camp's heavy member and counter the missed plunge. Repeat-start minimum: 0 s; selection: normal selection.
- **Raid plunge:** It rolls the weapon shoulder back before the lunge Counter: keep the fight away from the camp's heavy member and counter the missed plunge. Repeat-start minimum: 5 s; selection: Use after two ordinary commitments; do not overlap another nearby enemy's heavy tell.

**Behavior:** It rolls the weapon shoulder back before the lunge; keep the fight away from the camp's heavy member and counter the missed plunge. Allow at most two nearby enemies to commit ordinary attacks together and only one major ground/charge attack; this token policy requires implementation. Respect existing home leashes, camp orders, and line-of-sight; never acquire Dani through a wall or imply pre-midpoint antagonist orders.

**Additional counters:** keep the fight away from the camp's heavy member and counter the missed plunge. Low resistance is a relative opening, not a negative-rating damage multiplier or immunity bypass. Posture break follows the shared 20/s recovery and immunity contract; cosmetic hit reactions alone do not count.

**Onyx:** Outdoor encounters allow Onyx to pressure a flank or punish a committed heavy; enemy attacks need mounted-target and body-region validation first. Use actual capsule and camera clearance. In tight Dragon Cave passages Onyx remains outside the local encounter; do not shrink or teleport the dragon to force access. No generic paired finisher on nonhumanoid or incompatible rigs. Existing compatible chain/paired support requires skeleton and height validation. No hidden dragon damage multiplier and no automatic enemy HP increase. Account for Onyx's contributed damage once in encounter tuning.

**Reward class:** `Bounty.Ordinary` — single eligible defeat transaction. Merge or replace native AwardDefeat in the progression integration; never pay both the old native grant and this proposal.

**Implementation hooks:** Stable definition lookup by source model ID plus encounter variant; no asset-package rename. Route all outgoing and incoming typed damage, Impact, and buildup through the equipment combat contract once. Preserve current animation skeleton checks and static-mesh fallback, but static fallback cannot prove combat-animation readiness.

**Asset hooks:**

- **existing referenced meshes:** /Game/Scaleborn/World/Population/Enemies/Orc_Raider/SK_Model; /Game/Scaleborn/World/Population/Enemies/Orc_Raider/SM_Model
- **existing animation folder:** /Game/Scaleborn/World/Population/Enemies/Orc_Raider/
- **reuse first:** A_Strike; A_AltStrike; A_FollowUp; A_PowerStrike; A_Recover; directional hit reactions
- **needs validation or authoring:** Proposed contact windows and recovery timing; readable low-light tells and weapon/limb collision; distinct attack and impact audio
- **paired finisher note:** Compatible upright rigs only; source plan reports 15 compatible population rigs, not universal coverage.
- **human asset request:** No new model purchase established. Provide original licensed source assets only if the existing referenced package is unavailable; commission missing choreography after the animation audit.

**Source:** [Source/Scaleborn/ScalebornPopulation.cpp:112](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulation.cpp#L112) · [Source/Scaleborn/ScalebornPopulationCharacter.cpp:268](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulationCharacter.cpp#L268-L355) · [Source/Scaleborn/ScalebornPopulationCharacter.cpp:580](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulationCharacter.cpp#L580-L617)

### Ironbound Orc

**ID:** `Population.Black_Orc` · **Classification:** elite · **Name status:** proposed display name; source identifier is unchanged.

This armored orc holds the salvage yard's front line and can lead its crew. A broad opening cut gives companions room, while a committed overhead exposes the unarmored side.

**Description status:** proposed local combat characterization, not new campaign canon.

**Current source:** `Black_Orc`, Heavy, PirateBeach / `WreckArchive`; HP 215; raw Strike/AltStrike/FollowUp/PowerStrike 30 / 30 / 21.6 / 38.1. Source display: Black Orc.
**Asset candidates:** `/Game/Scaleborn/World/Population/Enemies/Black_Orc/SK_Model`; `/Game/Scaleborn/World/Population/Enemies/Black_Orc/SM_Model`.

**Proposed stats:** HP **280**, DEF **38**, WARD **8**, posture **105**. Resistance ratings: Fire 0, Frost 0, Storm 0, Arcane 0, Venom 0, Corruption 0. Physical uses DEF alone.

| Proposed action | Raw typed damage / whole action | Impact | Windup / active / recovery (s) | Contacts | Block / parry | Buildup |
| --- | --- | ---: | --- | ---: | --- | --- |
| Ironbound sweep | 37 Physical | 23 | 0.85 / 0.2 / 0.9 | 1 | Yes / Yes | None |
| Gateward return | 41 Physical | 27 | 1 / 0.48 / 1.05 | 2 | Yes / Yes | None |
| Salvage breaker | 45 Physical | 38 | 1.25 / 0.22 / 1.25 | 1 | No / No | None |

**Tells and counters:**

- **Ironbound sweep:** The weapon pauses above the head before the drop Counter: circle behind the front line and punish the full recovery. Repeat-start minimum: 0 s; selection: normal selection.
- **Gateward return:** The weapon pauses above the head before the drop; the second contact has a separate shoulder or limb reset Counter: circle behind the front line and punish the full recovery. Repeat-start minimum: 0 s; selection: normal selection.
- **Salvage breaker:** The weapon pauses above the head before the drop; the long windup is accompanied by the common unblockable ground outline Counter: circle behind the front line and punish the full recovery. Repeat-start minimum: 5 s; selection: Use after two ordinary commitments; do not overlap another nearby enemy's heavy tell.

**Behavior:** The weapon pauses above the head before the drop; circle behind the front line and punish the full recovery. Allow at most two nearby enemies to commit ordinary attacks together and only one major ground/charge attack; this token policy requires implementation. Respect existing home leashes, camp orders, and line-of-sight; never acquire Dani through a wall or imply pre-midpoint antagonist orders.

**Additional counters:** circle behind the front line and punish the full recovery. Low resistance is a relative opening, not a negative-rating damage multiplier or immunity bypass. Posture break follows the shared 20/s recovery and immunity contract; cosmetic hit reactions alone do not count.

**Onyx:** Outdoor encounters allow Onyx to pressure a flank or punish a committed heavy; enemy attacks need mounted-target and body-region validation first. Use actual capsule and camera clearance. In tight Dragon Cave passages Onyx remains outside the local encounter; do not shrink or teleport the dragon to force access. No generic paired finisher on nonhumanoid or incompatible rigs. Existing compatible chain/paired support requires skeleton and height validation. No hidden dragon damage multiplier and no automatic enemy HP increase. Account for Onyx's contributed damage once in encounter tuning.

**Reward class:** `Bounty.Elite` — single eligible defeat transaction. Merge or replace native AwardDefeat in the progression integration; never pay both the old native grant and this proposal.

**Implementation hooks:** Stable definition lookup by source model ID plus encounter variant; no asset-package rename. Route all outgoing and incoming typed damage, Impact, and buildup through the equipment combat contract once. Preserve current animation skeleton checks and static-mesh fallback, but static fallback cannot prove combat-animation readiness.

**Asset hooks:**

- **existing referenced meshes:** /Game/Scaleborn/World/Population/Enemies/Black_Orc/SK_Model; /Game/Scaleborn/World/Population/Enemies/Black_Orc/SM_Model
- **existing animation folder:** /Game/Scaleborn/World/Population/Enemies/Black_Orc/
- **reuse first:** A_Strike; A_AltStrike; A_FollowUp; A_PowerStrike; A_Recover; directional hit reactions
- **needs validation or authoring:** Proposed contact windows and recovery timing; readable low-light tells and weapon/limb collision; distinct attack and impact audio
- **paired finisher note:** Compatible upright rigs only; source plan reports 15 compatible population rigs, not universal coverage.
- **human asset request:** No new model purchase established. Provide original licensed source assets only if the existing referenced package is unavailable; commission missing choreography after the animation audit.

**Source:** [Source/Scaleborn/ScalebornPopulation.cpp:113](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulation.cpp#L113) · [Source/Scaleborn/ScalebornPopulationCharacter.cpp:268](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulationCharacter.cpp#L268-L355) · [Source/Scaleborn/ScalebornPopulationCharacter.cpp:580](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulationCharacter.cpp#L580-L617)

### Market-Road Orc Brute

**ID:** `Population.Orc_Brute` · **Classification:** elite · **Name status:** proposed display name; source identifier is unchanged.

The brute ranges beyond the keep market rather than guarding the shard itself. Its forceful body-led swings push Dani toward a clear escape lane if she reads the shoulders.

**Description status:** proposed local combat characterization, not new campaign canon.

**Current source:** `Orc_Brute`, Heavy, MedievalKingdom / `KingdomArchive`; HP 215; raw Strike/AltStrike/FollowUp/PowerStrike 30 / 30 / 21.6 / 38.1. Source display: Orc Brute.
**Asset candidates:** `/Game/Scaleborn/World/Population/Enemies/Orc_Brute/SK_Model`; `/Game/Scaleborn/World/Population/Enemies/Orc_Brute/SM_Model`.

**Proposed stats:** HP **285**, DEF **25**, WARD **8**, posture **100**. Resistance ratings: Fire 0, Frost 0, Storm 0, Arcane 0, Venom 0, Corruption 0. Physical uses DEF alone.

| Proposed action | Raw typed damage / whole action | Impact | Windup / active / recovery (s) | Contacts | Block / parry | Buildup |
| --- | --- | ---: | --- | ---: | --- | --- |
| Brute backhand | 37 Physical | 23 | 0.85 / 0.2 / 0.9 | 1 | Yes / Yes | None |
| Shoulder crossing | 41 Physical | 27 | 1 / 0.48 / 1.05 | 2 | Yes / Yes | None |
| Roadbreaker | 45 Physical | 38 | 1.25 / 0.22 / 1.25 | 1 | No / No | None |

**Tells and counters:**

- **Brute backhand:** A deep shoulder turn precedes the broad backhand Counter: cross toward the free side and retaliate after the final foot plant. Repeat-start minimum: 0 s; selection: normal selection.
- **Shoulder crossing:** A deep shoulder turn precedes the broad backhand; the second contact has a separate shoulder or limb reset Counter: cross toward the free side and retaliate after the final foot plant. Repeat-start minimum: 0 s; selection: normal selection.
- **Roadbreaker:** A deep shoulder turn precedes the broad backhand; the long windup is accompanied by the common unblockable ground outline Counter: cross toward the free side and retaliate after the final foot plant. Repeat-start minimum: 5 s; selection: Use after two ordinary commitments; do not overlap another nearby enemy's heavy tell.

**Behavior:** A deep shoulder turn precedes the broad backhand; cross toward the free side and retaliate after the final foot plant. Allow at most two nearby enemies to commit ordinary attacks together and only one major ground/charge attack; this token policy requires implementation. Respect existing home leashes, camp orders, and line-of-sight; never acquire Dani through a wall or imply pre-midpoint antagonist orders.

**Additional counters:** cross toward the free side and retaliate after the final foot plant. Low resistance is a relative opening, not a negative-rating damage multiplier or immunity bypass. Posture break follows the shared 20/s recovery and immunity contract; cosmetic hit reactions alone do not count.

**Onyx:** Outdoor encounters allow Onyx to pressure a flank or punish a committed heavy; enemy attacks need mounted-target and body-region validation first. Use actual capsule and camera clearance. In tight Dragon Cave passages Onyx remains outside the local encounter; do not shrink or teleport the dragon to force access. No generic paired finisher on nonhumanoid or incompatible rigs. Existing compatible chain/paired support requires skeleton and height validation. No hidden dragon damage multiplier and no automatic enemy HP increase. Account for Onyx's contributed damage once in encounter tuning.

**Reward class:** `Bounty.Elite` — single eligible defeat transaction. Merge or replace native AwardDefeat in the progression integration; never pay both the old native grant and this proposal.

**Implementation hooks:** Stable definition lookup by source model ID plus encounter variant; no asset-package rename. Route all outgoing and incoming typed damage, Impact, and buildup through the equipment combat contract once. Preserve current animation skeleton checks and static-mesh fallback, but static fallback cannot prove combat-animation readiness.

**Asset hooks:**

- **existing referenced meshes:** /Game/Scaleborn/World/Population/Enemies/Orc_Brute/SK_Model; /Game/Scaleborn/World/Population/Enemies/Orc_Brute/SM_Model
- **existing animation folder:** /Game/Scaleborn/World/Population/Enemies/Orc_Brute/
- **reuse first:** A_Strike; A_AltStrike; A_FollowUp; A_PowerStrike; A_Recover; directional hit reactions
- **needs validation or authoring:** Proposed contact windows and recovery timing; readable low-light tells and weapon/limb collision; distinct attack and impact audio
- **paired finisher note:** Compatible upright rigs only; source plan reports 15 compatible population rigs, not universal coverage.
- **human asset request:** No new model purchase established. Provide original licensed source assets only if the existing referenced package is unavailable; commission missing choreography after the animation audit.

**Source:** [Source/Scaleborn/ScalebornPopulation.cpp:117](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulation.cpp#L117) · [Source/Scaleborn/ScalebornPopulationCharacter.cpp:268](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulationCharacter.cpp#L268-L355) · [Source/Scaleborn/ScalebornPopulationCharacter.cpp:580](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulationCharacter.cpp#L580-L617)

### Wieh Scout

**ID:** `Population.Orc_Wieh` · **Classification:** ordinary · **Name status:** proposed display name; source identifier is unchanged.

The Wieh scout appears near the plains settlement and in Splitstone's formation. It uses quick pressure to draw attention while a larger companion controls the route.

**Description status:** proposed local combat characterization, not new campaign canon.

**Current source:** `Orc_Wieh`, Quick, NativeAmericanVillage / `VillageArchive`; HP 88; raw Strike/AltStrike/FollowUp/PowerStrike 12 / 12 / 8.64 / 15.24. Source display: Orc Wieh.
**Asset candidates:** `/Game/Scaleborn/World/Population/Enemies/Orc_Wieh/SK_Model`; `/Game/Scaleborn/World/Population/Enemies/Orc_Wieh/SM_Model`.

**Proposed stats:** HP **135**, DEF **12**, WARD **6**, posture **65**. Resistance ratings: Fire 0, Frost 0, Storm 0, Arcane 0, Venom 0, Corruption 0. Physical uses DEF alone.

| Proposed action | Raw typed damage / whole action | Impact | Windup / active / recovery (s) | Contacts | Block / parry | Buildup |
| --- | --- | ---: | --- | ---: | --- | --- |
| Scout cut | 26 Physical | 13 | 0.55 / 0.14 / 0.6 | 1 | Yes / Yes | None |
| Trail return | 30 Physical | 18 | 0.75 / 0.38 / 0.8 | 2 | Yes / Yes | None |
| Committed jab | 35 Physical | 28 | 1 / 0.18 / 1 | 1 | Yes / Yes | None |

**Tells and counters:**

- **Scout cut:** The scout glances toward its ally before withdrawing Counter: separate it from the giant and counter the straight jab. Repeat-start minimum: 0 s; selection: normal selection.
- **Trail return:** The scout glances toward its ally before withdrawing; the second contact has a separate shoulder or limb reset Counter: separate it from the giant and counter the straight jab. Repeat-start minimum: 0 s; selection: normal selection.
- **Committed jab:** The scout glances toward its ally before withdrawing Counter: separate it from the giant and counter the straight jab. Repeat-start minimum: 5 s; selection: Use after two ordinary commitments; do not overlap another nearby enemy's heavy tell.

**Behavior:** The scout glances toward its ally before withdrawing; separate it from the giant and counter the straight jab. Allow at most two nearby enemies to commit ordinary attacks together and only one major ground/charge attack; this token policy requires implementation. Respect existing home leashes, camp orders, and line-of-sight; never acquire Dani through a wall or imply pre-midpoint antagonist orders.

**Additional counters:** separate it from the giant and counter the straight jab. Low resistance is a relative opening, not a negative-rating damage multiplier or immunity bypass. Posture break follows the shared 20/s recovery and immunity contract; cosmetic hit reactions alone do not count.

**Onyx:** Outdoor encounters allow Onyx to pressure a flank or punish a committed heavy; enemy attacks need mounted-target and body-region validation first. Use actual capsule and camera clearance. In tight Dragon Cave passages Onyx remains outside the local encounter; do not shrink or teleport the dragon to force access. No generic paired finisher on nonhumanoid or incompatible rigs. Existing compatible chain/paired support requires skeleton and height validation. No hidden dragon damage multiplier and no automatic enemy HP increase. Account for Onyx's contributed damage once in encounter tuning.

**Reward class:** `Bounty.Ordinary` — single eligible defeat transaction. Merge or replace native AwardDefeat in the progression integration; never pay both the old native grant and this proposal.

**Implementation hooks:** Stable definition lookup by source model ID plus encounter variant; no asset-package rename. Route all outgoing and incoming typed damage, Impact, and buildup through the equipment combat contract once. Preserve current animation skeleton checks and static-mesh fallback, but static fallback cannot prove combat-animation readiness.

**Asset hooks:**

- **existing referenced meshes:** /Game/Scaleborn/World/Population/Enemies/Orc_Wieh/SK_Model; /Game/Scaleborn/World/Population/Enemies/Orc_Wieh/SM_Model
- **existing animation folder:** /Game/Scaleborn/World/Population/Enemies/Orc_Wieh/
- **reuse first:** A_Strike; A_AltStrike; A_FollowUp; A_PowerStrike; A_Recover; directional hit reactions
- **needs validation or authoring:** Proposed contact windows and recovery timing; readable low-light tells and weapon/limb collision; distinct attack and impact audio
- **paired finisher note:** Compatible upright rigs only; source plan reports 15 compatible population rigs, not universal coverage.
- **human asset request:** No new model purchase established. Provide original licensed source assets only if the existing referenced package is unavailable; commission missing choreography after the animation audit.

**Source:** [Source/Scaleborn/ScalebornPopulation.cpp:120](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulation.cpp#L120) · [Source/Scaleborn/ScalebornPopulationCharacter.cpp:268](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulationCharacter.cpp#L268-L355) · [Source/Scaleborn/ScalebornPopulationCharacter.cpp:580](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulationCharacter.cpp#L580-L617)

### Jil Enforcer

**ID:** `Population.Orc_Jil` · **Classification:** elite · **Name status:** proposed display name; source identifier is unchanged.

The Jil enforcer anchors a group near the plains and the Blackwake customs post. Its heavy swing is predictable on its own, but a partner can use that commitment to close another lane.

**Description status:** proposed local combat characterization, not new campaign canon.

**Current source:** `Orc_Jil`, Heavy, NativeAmericanVillage / `VillageArchive`; HP 215; raw Strike/AltStrike/FollowUp/PowerStrike 30 / 30 / 21.6 / 38.1. Source display: Orc Jil.
**Asset candidates:** `/Game/Scaleborn/World/Population/Enemies/Orc_Jil/SK_Model`; `/Game/Scaleborn/World/Population/Enemies/Orc_Jil/SM_Model`.

**Proposed stats:** HP **260**, DEF **28**, WARD **8**, posture **100**. Resistance ratings: Fire 0, Frost 0, Storm 0, Arcane 0, Venom 0, Corruption 0. Physical uses DEF alone.

| Proposed action | Raw typed damage / whole action | Impact | Windup / active / recovery (s) | Contacts | Block / parry | Buildup |
| --- | --- | ---: | --- | ---: | --- | --- |
| Enforcer sweep | 35 Physical | 23 | 0.85 / 0.2 / 0.9 | 1 | Yes / Yes | None |
| Customs return | 39 Physical | 27 | 1 / 0.48 / 1.05 | 2 | Yes / Yes | None |
| Ledger breaker | 44 Physical | 38 | 1.25 / 0.22 / 1.25 | 1 | No / No | None |

**Tells and counters:**

- **Enforcer sweep:** Both feet plant before the sweeping strike Counter: pull it away from the flankers and take the clear side after commitment. Repeat-start minimum: 0 s; selection: normal selection.
- **Customs return:** Both feet plant before the sweeping strike; the second contact has a separate shoulder or limb reset Counter: pull it away from the flankers and take the clear side after commitment. Repeat-start minimum: 0 s; selection: normal selection.
- **Ledger breaker:** Both feet plant before the sweeping strike; the long windup is accompanied by the common unblockable ground outline Counter: pull it away from the flankers and take the clear side after commitment. Repeat-start minimum: 5 s; selection: Use after two ordinary commitments; do not overlap another nearby enemy's heavy tell.

**Behavior:** Both feet plant before the sweeping strike; pull it away from the flankers and take the clear side after commitment. Allow at most two nearby enemies to commit ordinary attacks together and only one major ground/charge attack; this token policy requires implementation. Respect existing home leashes, camp orders, and line-of-sight; never acquire Dani through a wall or imply pre-midpoint antagonist orders.

**Additional counters:** pull it away from the flankers and take the clear side after commitment. Low resistance is a relative opening, not a negative-rating damage multiplier or immunity bypass. Posture break follows the shared 20/s recovery and immunity contract; cosmetic hit reactions alone do not count.

**Onyx:** Outdoor encounters allow Onyx to pressure a flank or punish a committed heavy; enemy attacks need mounted-target and body-region validation first. Use actual capsule and camera clearance. In tight Dragon Cave passages Onyx remains outside the local encounter; do not shrink or teleport the dragon to force access. No generic paired finisher on nonhumanoid or incompatible rigs. Existing compatible chain/paired support requires skeleton and height validation. No hidden dragon damage multiplier and no automatic enemy HP increase. Account for Onyx's contributed damage once in encounter tuning.

**Reward class:** `Bounty.Elite` — single eligible defeat transaction. Merge or replace native AwardDefeat in the progression integration; never pay both the old native grant and this proposal.

**Implementation hooks:** Stable definition lookup by source model ID plus encounter variant; no asset-package rename. Route all outgoing and incoming typed damage, Impact, and buildup through the equipment combat contract once. Preserve current animation skeleton checks and static-mesh fallback, but static fallback cannot prove combat-animation readiness.

**Asset hooks:**

- **existing referenced meshes:** /Game/Scaleborn/World/Population/Enemies/Orc_Jil/SK_Model; /Game/Scaleborn/World/Population/Enemies/Orc_Jil/SM_Model
- **existing animation folder:** /Game/Scaleborn/World/Population/Enemies/Orc_Jil/
- **reuse first:** A_Strike; A_AltStrike; A_FollowUp; A_PowerStrike; A_Recover; directional hit reactions
- **needs validation or authoring:** Proposed contact windows and recovery timing; readable low-light tells and weapon/limb collision; distinct attack and impact audio
- **paired finisher note:** Compatible upright rigs only; source plan reports 15 compatible population rigs, not universal coverage.
- **human asset request:** No new model purchase established. Provide original licensed source assets only if the existing referenced package is unavailable; commission missing choreography after the animation audit.

**Source:** [Source/Scaleborn/ScalebornPopulation.cpp:121](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulation.cpp#L121) · [Source/Scaleborn/ScalebornPopulationCharacter.cpp:268](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulationCharacter.cpp#L268-L355) · [Source/Scaleborn/ScalebornPopulationCharacter.cpp:580](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulationCharacter.cpp#L580-L617)

### Dune Titan

**ID:** `Population.Desert_Titan` · **Classification:** elite · **Name status:** proposed display name; source identifier is unchanged.

The titan occupies broad desert ground and should be fought where its full preparation fits the camera. Its slow strikes leave generous recovery, keeping size from becoming unavoidable contact damage.

**Description status:** proposed local combat characterization, not new campaign canon.

**Current source:** `Desert_Titan`, Heavy, PostApocalypticDesert / `DuneArchive`; HP 215; raw Strike/AltStrike/FollowUp/PowerStrike 30 / 30 / 21.6 / 38.1. Source display: Desert Titan.
**Asset candidates:** `/Game/Scaleborn/World/Population/Enemies/Desert_Titan/SK_Model`; `/Game/Scaleborn/World/Population/Enemies/Desert_Titan/SM_Model`.

**Proposed stats:** HP **360**, DEF **30**, WARD **15**, posture **125**. Resistance ratings: Fire 0, Frost 0, Storm 0, Arcane 0, Venom 0, Corruption 0. Physical uses DEF alone.

| Proposed action | Raw typed damage / whole action | Impact | Windup / active / recovery (s) | Contacts | Block / parry | Buildup |
| --- | --- | ---: | --- | ---: | --- | --- |
| Dune sweep | 42 Physical | 23 | 0.85 / 0.2 / 0.9 | 1 | Yes / Yes | None |
| Horizon crossing | 45 Physical | 27 | 1 / 0.48 / 1.05 | 2 | Yes / Yes | None |
| Titanfall | 45 Physical | 38 | 1.25 / 0.22 / 1.25 | 1 | No / No | None |

**Tells and counters:**

- **Dune sweep:** The whole torso rises before the downward smash Counter: use the marked outer lane, then close while its weight settles. Repeat-start minimum: 0 s; selection: normal selection.
- **Horizon crossing:** The whole torso rises before the downward smash; the second contact has a separate shoulder or limb reset Counter: use the marked outer lane, then close while its weight settles. Repeat-start minimum: 0 s; selection: normal selection.
- **Titanfall:** The whole torso rises before the downward smash; the long windup is accompanied by the common unblockable ground outline Counter: use the marked outer lane, then close while its weight settles. Repeat-start minimum: 5 s; selection: Use after two ordinary commitments; do not overlap another nearby enemy's heavy tell.

**Behavior:** The whole torso rises before the downward smash; use the marked outer lane, then close while its weight settles. Allow at most two nearby enemies to commit ordinary attacks together and only one major ground/charge attack; this token policy requires implementation. Respect existing home leashes, camp orders, and line-of-sight; never acquire Dani through a wall or imply pre-midpoint antagonist orders.

**Additional counters:** use the marked outer lane, then close while its weight settles. Low resistance is a relative opening, not a negative-rating damage multiplier or immunity bypass. Posture break follows the shared 20/s recovery and immunity contract; cosmetic hit reactions alone do not count.

**Onyx:** Outdoor encounters allow Onyx to pressure a flank or punish a committed heavy; enemy attacks need mounted-target and body-region validation first. Use actual capsule and camera clearance. In tight Dragon Cave passages Onyx remains outside the local encounter; do not shrink or teleport the dragon to force access. No generic paired finisher on nonhumanoid or incompatible rigs. Existing compatible chain/paired support requires skeleton and height validation. No hidden dragon damage multiplier and no automatic enemy HP increase. Account for Onyx's contributed damage once in encounter tuning.

**Reward class:** `Bounty.Elite` — single eligible defeat transaction. Merge or replace native AwardDefeat in the progression integration; never pay both the old native grant and this proposal.

**Implementation hooks:** Stable definition lookup by source model ID plus encounter variant; no asset-package rename. Route all outgoing and incoming typed damage, Impact, and buildup through the equipment combat contract once. Preserve current animation skeleton checks and static-mesh fallback, but static fallback cannot prove combat-animation readiness.

**Asset hooks:**

- **existing referenced meshes:** /Game/Scaleborn/World/Population/Enemies/Desert_Titan/SK_Model; /Game/Scaleborn/World/Population/Enemies/Desert_Titan/SM_Model
- **existing animation folder:** /Game/Scaleborn/World/Population/Enemies/Desert_Titan/
- **reuse first:** A_Strike; A_AltStrike; A_FollowUp; A_PowerStrike; A_Recover; directional hit reactions
- **needs validation or authoring:** Proposed contact windows and recovery timing; readable low-light tells and weapon/limb collision; distinct attack and impact audio
- **paired finisher note:** Compatible upright rigs only; source plan reports 15 compatible population rigs, not universal coverage.
- **human asset request:** No new model purchase established. Provide original licensed source assets only if the existing referenced package is unavailable; commission missing choreography after the animation audit.

**Source:** [Source/Scaleborn/ScalebornPopulation.cpp:124](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulation.cpp#L124) · [Source/Scaleborn/ScalebornPopulationCharacter.cpp:268](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulationCharacter.cpp#L268-L355) · [Source/Scaleborn/ScalebornPopulationCharacter.cpp:580](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulationCharacter.cpp#L580-L617)

### Jackal Fort Bruiser

**ID:** `Population.Orc_Monster` · **Classification:** elite · **Name status:** proposed display name; source identifier is unchanged.

The bruiser patrols desert ground and leads the Copper Jackal toll formation. It tries to pin a traveler near the stores, exposing its back when the player breaks that angle.

**Description status:** proposed local combat characterization, not new campaign canon.

**Current source:** `Orc_Monster`, Heavy, PostApocalypticDesert / `DuneArchive`; HP 215; raw Strike/AltStrike/FollowUp/PowerStrike 30 / 30 / 21.6 / 38.1. Source display: Orc Monster.
**Asset candidates:** `/Game/Scaleborn/World/Population/Enemies/Orc_Monster/SK_Model`; `/Game/Scaleborn/World/Population/Enemies/Orc_Monster/SM_Model`.

**Proposed stats:** HP **290**, DEF **30**, WARD **12**, posture **105**. Resistance ratings: Fire 0, Frost 0, Storm 0, Arcane 0, Venom 0, Corruption 0. Physical uses DEF alone.

| Proposed action | Raw typed damage / whole action | Impact | Windup / active / recovery (s) | Contacts | Block / parry | Buildup |
| --- | --- | ---: | --- | ---: | --- | --- |
| Tollhook sweep | 38 Physical | 23 | 0.85 / 0.2 / 0.9 | 1 | Yes / Yes | None |
| Storeward return | 42 Physical | 27 | 1 / 0.48 / 1.05 | 2 | Yes / Yes | None |
| Copper crush | 45 Physical | 38 | 1.25 / 0.22 / 1.25 | 1 | No / No | None |

**Tells and counters:**

- **Tollhook sweep:** It checks the protected stores before bracing the heavy Counter: move across its line and punish from the side away from the fallback point. Repeat-start minimum: 0 s; selection: normal selection.
- **Storeward return:** It checks the protected stores before bracing the heavy; the second contact has a separate shoulder or limb reset Counter: move across its line and punish from the side away from the fallback point. Repeat-start minimum: 0 s; selection: normal selection.
- **Copper crush:** It checks the protected stores before bracing the heavy; the long windup is accompanied by the common unblockable ground outline Counter: move across its line and punish from the side away from the fallback point. Repeat-start minimum: 5 s; selection: Use after two ordinary commitments; do not overlap another nearby enemy's heavy tell.

**Behavior:** It checks the protected stores before bracing the heavy; move across its line and punish from the side away from the fallback point. Allow at most two nearby enemies to commit ordinary attacks together and only one major ground/charge attack; this token policy requires implementation. Respect existing home leashes, camp orders, and line-of-sight; never acquire Dani through a wall or imply pre-midpoint antagonist orders.

**Additional counters:** move across its line and punish from the side away from the fallback point. Low resistance is a relative opening, not a negative-rating damage multiplier or immunity bypass. Posture break follows the shared 20/s recovery and immunity contract; cosmetic hit reactions alone do not count.

**Onyx:** Outdoor encounters allow Onyx to pressure a flank or punish a committed heavy; enemy attacks need mounted-target and body-region validation first. Use actual capsule and camera clearance. In tight Dragon Cave passages Onyx remains outside the local encounter; do not shrink or teleport the dragon to force access. No generic paired finisher on nonhumanoid or incompatible rigs. Existing compatible chain/paired support requires skeleton and height validation. No hidden dragon damage multiplier and no automatic enemy HP increase. Account for Onyx's contributed damage once in encounter tuning.

**Reward class:** `Bounty.Elite` — single eligible defeat transaction. Merge or replace native AwardDefeat in the progression integration; never pay both the old native grant and this proposal.

**Implementation hooks:** Stable definition lookup by source model ID plus encounter variant; no asset-package rename. Route all outgoing and incoming typed damage, Impact, and buildup through the equipment combat contract once. Preserve current animation skeleton checks and static-mesh fallback, but static fallback cannot prove combat-animation readiness.

**Asset hooks:**

- **existing referenced meshes:** /Game/Scaleborn/World/Population/Enemies/Orc_Monster/SK_Model; /Game/Scaleborn/World/Population/Enemies/Orc_Monster/SM_Model
- **existing animation folder:** /Game/Scaleborn/World/Population/Enemies/Orc_Monster/
- **reuse first:** A_Strike; A_AltStrike; A_FollowUp; A_PowerStrike; A_Recover; directional hit reactions
- **needs validation or authoring:** Proposed contact windows and recovery timing; readable low-light tells and weapon/limb collision; distinct attack and impact audio
- **paired finisher note:** Compatible upright rigs only; source plan reports 15 compatible population rigs, not universal coverage.
- **human asset request:** No new model purchase established. Provide original licensed source assets only if the existing referenced package is unavailable; commission missing choreography after the animation audit.

**Source:** [Source/Scaleborn/ScalebornPopulation.cpp:125](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulation.cpp#L125) · [Source/Scaleborn/ScalebornPopulationCharacter.cpp:268](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulationCharacter.cpp#L268-L355) · [Source/Scaleborn/ScalebornPopulationCharacter.cpp:580](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulationCharacter.cpp#L580-L617)

### Crimson-Eyed Hellhound

**ID:** `Population.Crimson_Eyed_Hellhound` · **Classification:** ordinary · **Name status:** proposed display name; source identifier is unchanged.

The hound hunts volcanic paths and provides the Cinderjaw alpha's current model. Pack pressure comes from alternating commitments, with only one nearby hound starting a major pounce at a time.

**Description status:** proposed local combat characterization, not new campaign canon.

**Current source:** `Crimson_Eyed_Hellhound`, Quick, VolcanoLand / `VolcanoArchive`; HP 88; raw Strike/AltStrike/FollowUp/PowerStrike 12 / 12 / 8.64 / 15.24. Source display: Crimson Eyed Hellhound.
**Asset candidates:** `/Game/Scaleborn/World/Population/Enemies/Crimson_Eyed_Hellhound/SK_Model`; `/Game/Scaleborn/World/Population/Enemies/Crimson_Eyed_Hellhound/SM_Model`.

**Proposed stats:** HP **150**, DEF **12**, WARD **20**, posture **70**. Resistance ratings: Fire 20, Frost 0, Storm 0, Arcane 0, Venom 0, Corruption 0. Physical uses DEF alone.

| Proposed action | Raw typed damage / whole action | Impact | Windup / active / recovery (s) | Contacts | Block / parry | Buildup |
| --- | --- | ---: | --- | ---: | --- | --- |
| Ember bite | 20 Physical + 8 Fire | 14 | 0.6 / 0.14 / 0.7 | 1 | Yes / Yes | Burn 18 |
| Crossing snap | 22 Physical + 10 Fire | 18 | 0.75 / 0.38 / 0.85 | 2 | Yes / Yes | Burn 22 |
| Red-eye pounce | 26 Physical + 11 Fire | 27 | 1.05 / 0.2 / 1.1 | 1 | Yes / Yes | Burn 30 |

**Tells and counters:**

- **Ember bite:** The eyes brighten as the hind legs compress Counter: evade laterally and use the landing to break the pack's spacing. Repeat-start minimum: 0 s; selection: normal selection.
- **Crossing snap:** The eyes brighten as the hind legs compress; the second contact has a separate shoulder or limb reset Counter: evade laterally and use the landing to break the pack's spacing. Repeat-start minimum: 0 s; selection: normal selection.
- **Red-eye pounce:** The eyes brighten as the hind legs compress Counter: evade laterally and use the landing to break the pack's spacing. Repeat-start minimum: 5 s; selection: Use after two ordinary commitments; do not overlap another nearby enemy's heavy tell.

**Behavior:** The eyes brighten as the hind legs compress; evade laterally and use the landing to break the pack's spacing. Allow at most two nearby enemies to commit ordinary attacks together and only one major ground/charge attack; this token policy requires implementation. Respect existing home leashes, camp orders, and line-of-sight; never acquire Dani through a wall or imply pre-midpoint antagonist orders.

**Additional counters:** evade laterally and use the landing to break the pack's spacing. Low resistance is a relative opening, not a negative-rating damage multiplier or immunity bypass. Posture break follows the shared 20/s recovery and immunity contract; cosmetic hit reactions alone do not count.

**Onyx:** Outdoor encounters allow Onyx to pressure a flank or punish a committed heavy; enemy attacks need mounted-target and body-region validation first. Use actual capsule and camera clearance. In tight Dragon Cave passages Onyx remains outside the local encounter; do not shrink or teleport the dragon to force access. No generic paired finisher on nonhumanoid or incompatible rigs. Existing compatible chain/paired support requires skeleton and height validation. No hidden dragon damage multiplier and no automatic enemy HP increase. Account for Onyx's contributed damage once in encounter tuning.

**Reward class:** `Bounty.Ordinary` — single eligible defeat transaction. Merge or replace native AwardDefeat in the progression integration; never pay both the old native grant and this proposal.

**Implementation hooks:** Stable definition lookup by source model ID plus encounter variant; no asset-package rename. Route all outgoing and incoming typed damage, Impact, and buildup through the equipment combat contract once. Preserve current animation skeleton checks and static-mesh fallback, but static fallback cannot prove combat-animation readiness.

**Asset hooks:**

- **existing referenced meshes:** /Game/Scaleborn/World/Population/Enemies/Crimson_Eyed_Hellhound/SK_Model; /Game/Scaleborn/World/Population/Enemies/Crimson_Eyed_Hellhound/SM_Model
- **existing animation folder:** /Game/Scaleborn/World/Population/Enemies/Crimson_Eyed_Hellhound/
- **reuse first:** A_Strike; A_AltStrike; A_FollowUp; A_PowerStrike; A_Recover; directional hit reactions
- **needs validation or authoring:** Proposed contact windows and recovery timing; readable low-light tells and weapon/limb collision; distinct attack and impact audio
- **paired finisher note:** Compatible upright rigs only; source plan reports 15 compatible population rigs, not universal coverage.
- **human asset request:** No new model purchase established. Provide original licensed source assets only if the existing referenced package is unavailable; commission missing choreography after the animation audit.

**Source:** [Source/Scaleborn/ScalebornPopulation.cpp:128](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulation.cpp#L128) · [Source/Scaleborn/ScalebornPopulationCharacter.cpp:268](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulationCharacter.cpp#L268-L355) · [Source/Scaleborn/ScalebornPopulationCharacter.cpp:580](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulationCharacter.cpp#L580-L617)

### Fire Demon

**ID:** `Population.Fire_Demon_Hellhound` · **Classification:** elite · **Name status:** proposed display name; source identifier is unchanged.

The source explicitly displays this taller volcanic ridge enemy as Fire Demon. It remains a Mystic profile in current code, so its proposed casting identity is separate from the smaller hellhounds' bite patterns.

**Description status:** proposed local combat characterization, not new campaign canon.

**Current source:** `Fire_Demon_Hellhound`, Mystic, VolcanoLand / `VolcanoRidgeArchive`; HP 145; raw Strike/AltStrike/FollowUp/PowerStrike 19 / 19 / 13.68 / 24.13. Source display: Fire Demon.
**Asset candidates:** `/Game/Scaleborn/World/Population/Enemies/Fire_Demon_Hellhound/SK_Model`; `/Game/Scaleborn/World/Population/Enemies/Fire_Demon_Hellhound/SM_Model`.

**Proposed stats:** HP **210**, DEF **18**, WARD **40**, posture **95**. Resistance ratings: Fire 40, Frost 0, Storm 0, Arcane 0, Venom 0, Corruption 0. Physical uses DEF alone.

| Proposed action | Raw typed damage / whole action | Impact | Windup / active / recovery (s) | Contacts | Block / parry | Buildup |
| --- | --- | ---: | --- | ---: | --- | --- |
| Cinder mark | 23 Physical + 10 Fire | 12 | 0.95 / 0.12 / 0.85 | 1 | Yes / No | Burn 18 |
| Twin furnace marks | 26 Physical + 11 Fire | 15 | 1.15 / 0.45 / 1 | 2 | Yes / No | Burn 22 |
| Ridge pyre | 29 Physical + 13 Fire | 24 | 1.35 / 0.18 / 1.2 | 1 | No / No | Burn 30 |

**Tells and counters:**

- **Cinder mark:** The chest brightens before a fire mark fixes to the ground Counter: leave the mark and attack during the long release, not through the flame. Repeat-start minimum: 0 s; selection: normal selection.
- **Twin furnace marks:** The chest brightens before a fire mark fixes to the ground; the second contact has a separate shoulder or limb reset Counter: leave the mark and attack during the long release, not through the flame. Repeat-start minimum: 0 s; selection: normal selection.
- **Ridge pyre:** The chest brightens before a fire mark fixes to the ground; the long windup is accompanied by the common unblockable ground outline Counter: leave the mark and attack during the long release, not through the flame. Repeat-start minimum: 5 s; selection: Use after two ordinary commitments; do not overlap another nearby enemy's heavy tell.

**Behavior:** The chest brightens before a fire mark fixes to the ground; leave the mark and attack during the long release, not through the flame. Allow at most two nearby enemies to commit ordinary attacks together and only one major ground/charge attack; this token policy requires implementation. Respect existing home leashes, camp orders, and line-of-sight; never acquire Dani through a wall or imply pre-midpoint antagonist orders.

**Additional counters:** leave the mark and attack during the long release, not through the flame. Low resistance is a relative opening, not a negative-rating damage multiplier or immunity bypass. Posture break follows the shared 20/s recovery and immunity contract; cosmetic hit reactions alone do not count.

**Onyx:** Outdoor encounters allow Onyx to pressure a flank or punish a committed heavy; enemy attacks need mounted-target and body-region validation first. Use actual capsule and camera clearance. In tight Dragon Cave passages Onyx remains outside the local encounter; do not shrink or teleport the dragon to force access. No generic paired finisher on nonhumanoid or incompatible rigs. Existing compatible chain/paired support requires skeleton and height validation. No hidden dragon damage multiplier and no automatic enemy HP increase. Account for Onyx's contributed damage once in encounter tuning.

**Reward class:** `Bounty.Elite` — single eligible defeat transaction. Merge or replace native AwardDefeat in the progression integration; never pay both the old native grant and this proposal.

**Implementation hooks:** Stable definition lookup by source model ID plus encounter variant; no asset-package rename. Route all outgoing and incoming typed damage, Impact, and buildup through the equipment combat contract once. Preserve current animation skeleton checks and static-mesh fallback, but static fallback cannot prove combat-animation readiness.

**Asset hooks:**

- **existing referenced meshes:** /Game/Scaleborn/World/Population/Enemies/Fire_Demon_Hellhound/SK_Model; /Game/Scaleborn/World/Population/Enemies/Fire_Demon_Hellhound/SM_Model
- **existing animation folder:** /Game/Scaleborn/World/Population/Enemies/Fire_Demon_Hellhound/
- **reuse first:** A_Strike; A_AltStrike; A_FollowUp; A_PowerStrike; A_Recover; directional hit reactions
- **needs validation or authoring:** Proposed contact windows and recovery timing; readable low-light tells and weapon/limb collision; distinct attack and impact audio
- **paired finisher note:** Compatible upright rigs only; source plan reports 15 compatible population rigs, not universal coverage.
- **human asset request:** No new model purchase established. Provide original licensed source assets only if the existing referenced package is unavailable; commission missing choreography after the animation audit.

**Source:** [Source/Scaleborn/ScalebornPopulation.cpp:131](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulation.cpp#L131) · [Source/Scaleborn/ScalebornPopulationCharacter.cpp:268](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulationCharacter.cpp#L268-L355) · [Source/Scaleborn/ScalebornPopulationCharacter.cpp:580](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulationCharacter.cpp#L580-L617)

### Cinder Hellhound

**ID:** `Population.Cinder_Hellhound` · **Classification:** ordinary · **Name status:** proposed display name; source identifier is unchanged.

A smaller hound stalks the volcanic foothills and follows the Cinderjaw alpha. It pressures from a side lane but leaves a clear landing pause after a committed leap.

**Description status:** proposed local combat characterization, not new campaign canon.

**Current source:** `Cinder_Hellhound`, Quick, VolcanoLand / `VolcanoFoothillsArchive`; HP 88; raw Strike/AltStrike/FollowUp/PowerStrike 12 / 12 / 8.64 / 15.24. Source display: Cinder Hellhound.
**Asset candidates:** `/Game/Scaleborn/World/Population/Enemies/Cinder_Hellhound/SK_Model`; `/Game/Scaleborn/World/Population/Enemies/Cinder_Hellhound/SM_Model`.

**Proposed stats:** HP **135**, DEF **8**, WARD **18**, posture **65**. Resistance ratings: Fire 20, Frost 0, Storm 0, Arcane 0, Venom 0, Corruption 0. Physical uses DEF alone.

| Proposed action | Raw typed damage / whole action | Impact | Windup / active / recovery (s) | Contacts | Block / parry | Buildup |
| --- | --- | ---: | --- | ---: | --- | --- |
| Cinder nip | 18 Physical + 8 Fire | 14 | 0.6 / 0.14 / 0.7 | 1 | Yes / Yes | Burn 18 |
| Sideways snap | 21 Physical + 9 Fire | 18 | 0.75 / 0.38 / 0.85 | 2 | Yes / Yes | Burn 22 |
| Ash pounce | 25 Physical + 10 Fire | 27 | 1.05 / 0.2 / 1.1 | 1 | Yes / Yes | Burn 30 |

**Tells and counters:**

- **Cinder nip:** Ash shakes from the forelegs before the leap Counter: keep both hounds in view and punish the one whose landing has finished. Repeat-start minimum: 0 s; selection: normal selection.
- **Sideways snap:** Ash shakes from the forelegs before the leap; the second contact has a separate shoulder or limb reset Counter: keep both hounds in view and punish the one whose landing has finished. Repeat-start minimum: 0 s; selection: normal selection.
- **Ash pounce:** Ash shakes from the forelegs before the leap Counter: keep both hounds in view and punish the one whose landing has finished. Repeat-start minimum: 5 s; selection: Use after two ordinary commitments; do not overlap another nearby enemy's heavy tell.

**Behavior:** Ash shakes from the forelegs before the leap; keep both hounds in view and punish the one whose landing has finished. Allow at most two nearby enemies to commit ordinary attacks together and only one major ground/charge attack; this token policy requires implementation. Respect existing home leashes, camp orders, and line-of-sight; never acquire Dani through a wall or imply pre-midpoint antagonist orders.

**Additional counters:** keep both hounds in view and punish the one whose landing has finished. Low resistance is a relative opening, not a negative-rating damage multiplier or immunity bypass. Posture break follows the shared 20/s recovery and immunity contract; cosmetic hit reactions alone do not count.

**Onyx:** Outdoor encounters allow Onyx to pressure a flank or punish a committed heavy; enemy attacks need mounted-target and body-region validation first. Use actual capsule and camera clearance. In tight Dragon Cave passages Onyx remains outside the local encounter; do not shrink or teleport the dragon to force access. No generic paired finisher on nonhumanoid or incompatible rigs. Existing compatible chain/paired support requires skeleton and height validation. No hidden dragon damage multiplier and no automatic enemy HP increase. Account for Onyx's contributed damage once in encounter tuning.

**Reward class:** `Bounty.Ordinary` — single eligible defeat transaction. Merge or replace native AwardDefeat in the progression integration; never pay both the old native grant and this proposal.

**Implementation hooks:** Stable definition lookup by source model ID plus encounter variant; no asset-package rename. Route all outgoing and incoming typed damage, Impact, and buildup through the equipment combat contract once. Preserve current animation skeleton checks and static-mesh fallback, but static fallback cannot prove combat-animation readiness.

**Asset hooks:**

- **existing referenced meshes:** /Game/Scaleborn/World/Population/Enemies/Cinder_Hellhound/SK_Model; /Game/Scaleborn/World/Population/Enemies/Cinder_Hellhound/SM_Model
- **existing animation folder:** /Game/Scaleborn/World/Population/Enemies/Cinder_Hellhound/
- **reuse first:** A_Strike; A_AltStrike; A_FollowUp; A_PowerStrike; A_Recover; directional hit reactions
- **needs validation or authoring:** Proposed contact windows and recovery timing; readable low-light tells and weapon/limb collision; distinct attack and impact audio
- **paired finisher note:** Compatible upright rigs only; source plan reports 15 compatible population rigs, not universal coverage.
- **human asset request:** No new model purchase established. Provide original licensed source assets only if the existing referenced package is unavailable; commission missing choreography after the animation audit.

**Source:** [Source/Scaleborn/ScalebornPopulation.cpp:134](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulation.cpp#L134) · [Source/Scaleborn/ScalebornPopulationCharacter.cpp:268](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulationCharacter.cpp#L268-L355) · [Source/Scaleborn/ScalebornPopulationCharacter.cpp:580](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulationCharacter.cpp#L580-L617)

### Mistbound Road Warden

**ID:** `Population.Orc_Warden` · **Classification:** elite · **Name status:** proposed display name; source identifier is unchanged.

The warden appears on the Northeast Reach road and leads the Mistbound tollhouse. Its controlled advance holds a narrow lane while followers protect the side approaches.

**Description status:** proposed local combat characterization, not new campaign canon.

**Current source:** `Orc_Warden`, Heavy, NortheastReach / `ReachArchive`; HP 215; raw Strike/AltStrike/FollowUp/PowerStrike 30 / 30 / 21.6 / 38.1. Source display: Orc Warden.
**Asset candidates:** `/Game/Scaleborn/World/Population/Enemies/Orc_Warden/SK_Model`; `/Game/Scaleborn/World/Population/Enemies/Orc_Warden/SM_Model`.

**Proposed stats:** HP **285**, DEF **35**, WARD **15**, posture **110**. Resistance ratings: Fire 0, Frost 0, Storm 0, Arcane 0, Venom 0, Corruption 0. Physical uses DEF alone.

| Proposed action | Raw typed damage / whole action | Impact | Windup / active / recovery (s) | Contacts | Block / parry | Buildup |
| --- | --- | ---: | --- | ---: | --- | --- |
| Warden cut | 37 Physical | 23 | 0.85 / 0.2 / 0.9 | 1 | Yes / Yes | None |
| Roadward return | 41 Physical | 27 | 1 / 0.48 / 1.05 | 2 | Yes / Yes | None |
| Tollgate fall | 45 Physical | 38 | 1.25 / 0.22 / 1.25 | 1 | No / No | None |

**Tells and counters:**

- **Warden cut:** The front foot sets across the road before the heavy Counter: use the opposite shoulder lane and counter while the weapon is grounded. Repeat-start minimum: 0 s; selection: normal selection.
- **Roadward return:** The front foot sets across the road before the heavy; the second contact has a separate shoulder or limb reset Counter: use the opposite shoulder lane and counter while the weapon is grounded. Repeat-start minimum: 0 s; selection: normal selection.
- **Tollgate fall:** The front foot sets across the road before the heavy; the long windup is accompanied by the common unblockable ground outline Counter: use the opposite shoulder lane and counter while the weapon is grounded. Repeat-start minimum: 5 s; selection: Use after two ordinary commitments; do not overlap another nearby enemy's heavy tell.

**Behavior:** The front foot sets across the road before the heavy; use the opposite shoulder lane and counter while the weapon is grounded. Allow at most two nearby enemies to commit ordinary attacks together and only one major ground/charge attack; this token policy requires implementation. Respect existing home leashes, camp orders, and line-of-sight; never acquire Dani through a wall or imply pre-midpoint antagonist orders.

**Additional counters:** use the opposite shoulder lane and counter while the weapon is grounded. Low resistance is a relative opening, not a negative-rating damage multiplier or immunity bypass. Posture break follows the shared 20/s recovery and immunity contract; cosmetic hit reactions alone do not count.

**Onyx:** Outdoor encounters allow Onyx to pressure a flank or punish a committed heavy; enemy attacks need mounted-target and body-region validation first. Use actual capsule and camera clearance. In tight Dragon Cave passages Onyx remains outside the local encounter; do not shrink or teleport the dragon to force access. No generic paired finisher on nonhumanoid or incompatible rigs. Existing compatible chain/paired support requires skeleton and height validation. No hidden dragon damage multiplier and no automatic enemy HP increase. Account for Onyx's contributed damage once in encounter tuning.

**Reward class:** `Bounty.Elite` — single eligible defeat transaction. Merge or replace native AwardDefeat in the progression integration; never pay both the old native grant and this proposal.

**Implementation hooks:** Stable definition lookup by source model ID plus encounter variant; no asset-package rename. Route all outgoing and incoming typed damage, Impact, and buildup through the equipment combat contract once. Preserve current animation skeleton checks and static-mesh fallback, but static fallback cannot prove combat-animation readiness.

**Asset hooks:**

- **existing referenced meshes:** /Game/Scaleborn/World/Population/Enemies/Orc_Warden/SK_Model; /Game/Scaleborn/World/Population/Enemies/Orc_Warden/SM_Model
- **existing animation folder:** /Game/Scaleborn/World/Population/Enemies/Orc_Warden/
- **reuse first:** A_Strike; A_AltStrike; A_FollowUp; A_PowerStrike; A_Recover; directional hit reactions
- **needs validation or authoring:** Proposed contact windows and recovery timing; readable low-light tells and weapon/limb collision; distinct attack and impact audio
- **paired finisher note:** Compatible upright rigs only; source plan reports 15 compatible population rigs, not universal coverage.
- **human asset request:** No new model purchase established. Provide original licensed source assets only if the existing referenced package is unavailable; commission missing choreography after the animation audit.

**Source:** [Source/Scaleborn/ScalebornPopulation.cpp:137](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulation.cpp#L137) · [Source/Scaleborn/ScalebornPopulationCharacter.cpp:268](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulationCharacter.cpp#L268-L355) · [Source/Scaleborn/ScalebornPopulationCharacter.cpp:580](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulationCharacter.cpp#L580-L617)

### Tombtrail Monkey King

**ID:** `Population.Monkey_King` · **Classification:** elite · **Name status:** proposed display name; source identifier is unchanged.

The Monkey King is a regular Mystic population enemy on the Northeast tomb trail, not an additional named WorldBoss. Its agile presentation supports deceptive casting preparation while the damage remains tied to explicit ground marks.

**Description status:** proposed local combat characterization, not new campaign canon.

**Current source:** `Monkey_King`, Mystic, NortheastReach / `TombTrailArchive`; HP 145; raw Strike/AltStrike/FollowUp/PowerStrike 19 / 19 / 13.68 / 24.13. Source display: Monkey King.
**Asset candidates:** `/Game/Scaleborn/World/Population/Enemies/Monkey_King/SK_Model`; `/Game/Scaleborn/World/Population/Enemies/Monkey_King/SM_Model`.

**Proposed stats:** HP **190**, DEF **15**, WARD **30**, posture **85**. Resistance ratings: Fire 0, Frost 0, Storm 20, Arcane 0, Venom 0, Corruption 0. Physical uses DEF alone.

| Proposed action | Raw typed damage / whole action | Impact | Windup / active / recovery (s) | Contacts | Block / parry | Buildup |
| --- | --- | ---: | --- | ---: | --- | --- |
| Cloud mark | 21 Physical + 9 Storm | 12 | 0.95 / 0.12 / 0.85 | 1 | Yes / No | None |
| Stafflight crossing | 24 Physical + 10 Storm | 15 | 1.15 / 0.45 / 1 | 2 | Yes / No | None |
| Thunder writ | 27 Physical + 12 Storm | 24 | 1.35 / 0.18 / 1.2 | 1 | No / No | None |

**Tells and counters:**

- **Cloud mark:** The staff lifts vertically before the mark fixes Counter: move after commitment and close before the next preparation begins. Repeat-start minimum: 0 s; selection: normal selection.
- **Stafflight crossing:** The staff lifts vertically before the mark fixes; the second contact has a separate shoulder or limb reset Counter: move after commitment and close before the next preparation begins. Repeat-start minimum: 0 s; selection: normal selection.
- **Thunder writ:** The staff lifts vertically before the mark fixes; the long windup is accompanied by the common unblockable ground outline Counter: move after commitment and close before the next preparation begins. Repeat-start minimum: 5 s; selection: Use after two ordinary commitments; do not overlap another nearby enemy's heavy tell.

**Behavior:** The staff lifts vertically before the mark fixes; move after commitment and close before the next preparation begins. Allow at most two nearby enemies to commit ordinary attacks together and only one major ground/charge attack; this token policy requires implementation. Respect existing home leashes, camp orders, and line-of-sight; never acquire Dani through a wall or imply pre-midpoint antagonist orders.

**Additional counters:** move after commitment and close before the next preparation begins. Low resistance is a relative opening, not a negative-rating damage multiplier or immunity bypass. Posture break follows the shared 20/s recovery and immunity contract; cosmetic hit reactions alone do not count.

**Onyx:** Outdoor encounters allow Onyx to pressure a flank or punish a committed heavy; enemy attacks need mounted-target and body-region validation first. Use actual capsule and camera clearance. In tight Dragon Cave passages Onyx remains outside the local encounter; do not shrink or teleport the dragon to force access. No generic paired finisher on nonhumanoid or incompatible rigs. Existing compatible chain/paired support requires skeleton and height validation. No hidden dragon damage multiplier and no automatic enemy HP increase. Account for Onyx's contributed damage once in encounter tuning.

**Reward class:** `Bounty.Elite` — single eligible defeat transaction. Merge or replace native AwardDefeat in the progression integration; never pay both the old native grant and this proposal.

**Implementation hooks:** Stable definition lookup by source model ID plus encounter variant; no asset-package rename. Route all outgoing and incoming typed damage, Impact, and buildup through the equipment combat contract once. Preserve current animation skeleton checks and static-mesh fallback, but static fallback cannot prove combat-animation readiness.

**Asset hooks:**

- **existing referenced meshes:** /Game/Scaleborn/World/Population/Enemies/Monkey_King/SK_Model; /Game/Scaleborn/World/Population/Enemies/Monkey_King/SM_Model
- **existing animation folder:** /Game/Scaleborn/World/Population/Enemies/Monkey_King/
- **reuse first:** A_Strike; A_AltStrike; A_FollowUp; A_PowerStrike; A_Recover; directional hit reactions
- **needs validation or authoring:** Proposed contact windows and recovery timing; readable low-light tells and weapon/limb collision; distinct attack and impact audio
- **paired finisher note:** Compatible upright rigs only; source plan reports 15 compatible population rigs, not universal coverage.
- **human asset request:** No new model purchase established. Provide original licensed source assets only if the existing referenced package is unavailable; commission missing choreography after the animation audit.

**Source:** [Source/Scaleborn/ScalebornPopulation.cpp:140](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulation.cpp#L140) · [Source/Scaleborn/ScalebornPopulationCharacter.cpp:268](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulationCharacter.cpp#L268-L355) · [Source/Scaleborn/ScalebornPopulationCharacter.cpp:580](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulationCharacter.cpp#L580-L617)

## 4. Sentry roles and siege device

### Coastal Sentry

**ID:** `Sentry.Sentry` · **Classification:** ordinary · **Name status:** proposed role display name; existing role enum retained.

A watchman patrols the starting coast and several authored interior routes. It signals nearby hostiles and cycles clear weapon commitments that teach parry and flank timing.

**Description status:** proposed combat presentation.

**Current source:** `AScalebornBeachSentry`; raw HP 115; raw damage `{"primary": 13, "close_melee": 13}`.

**Proposed stats:** HP **130**, DEF **16**, WARD **4**, posture **65**. Resistance ratings: Fire 0, Frost 0, Storm 0, Arcane 0, Venom 0, Corruption 0. Physical uses DEF alone.

| Proposed action | Raw typed damage / whole action | Impact | Windup / active / recovery (s) | Contacts | Block / parry | Buildup |
| --- | --- | ---: | --- | ---: | --- | --- |
| Patrol slash | 25 Physical | 14 | 0.65 / 0.16 / 0.75 | 1 | Yes / Yes | None |
| Double return | 31 Physical | 18 | 0.85 / 0.38 / 0.95 | 2 | Yes / Yes | None |
| Heavy watch cut | 37 Physical | 34 | 1.1 / 0.2 / 1.2 | 1 | Yes / Yes | None |

**Tells and counters:**

- **Patrol slash:** The weapon shoulder rotates before the cut. Counter: Parry at contact or move to the unguarded side. Repeat-start minimum: 0 s; selection: normal selection.
- **Double return:** The hand resets above the elbow before the return. Counter: Do not attack into the visible return; punish its shared recovery. Repeat-start minimum: 0 s; selection: normal selection.
- **Heavy watch cut:** The feet plant and the weapon or shield rises well above its ordinary guard. Counter: Evade laterally after the plant and counter the committed recovery. Repeat-start minimum: 5 s; selection: normal selection.

**Behavior:** Retain the source role's patrol, signal, and specialist behavior; authored location labels are placements of this same profile. Use the common nearby-attack token policy so archers cannot remove all safe approach windows.

**Additional counters:** Parry at contact or move to the unguarded side. Do not attack into the visible return; punish its shared recovery. Evade laterally after the plant and counter the committed recovery.

**Onyx:** Outdoor sentry encounters may target the mounted dragon after range, projectile, body-region, and damage-owner validation. Interior encounters use actual clearance. Current Arena progression checks require an on-foot player; preserve that rule unless separately redesigned.

**Reward class:** `Bounty.Ordinary` — single eligible defeat transaction per authoritative spawn life. Replace/merge native defeat grant; authored Arena clear uses Bounty.ArenaFirstClear once as a separate idempotent progression event, replacing its native clear grant.

**Proposed guard:** {"physical_reduction_percent": 0, "elemental_reduction_percent": 0, "note": "Proposed raised-facing shield mitigation replaces the native 88% reduction if adopted; do not silently stack both."}

**Implementation hooks:** Resolve source role and location context without cloning an asset per guard name. Reconcile native guard and TryParry events with new ratings and posture once.

**Asset hooks:**

- **existing mesh:** /Game/Characters/Mannequins/Meshes/SKM_Manny_Simple
- **existing props:** native sentry animation library
- **needs validation or authoring:** Final faction-appropriate hostile character appearance to replace the mannequin if desired; Matched role attack/contact and hit-reaction coverage; Shield or bow grip and tell readability
- **human asset request:** The current hostile base is a Manny placeholder. Choose reusable rig-compatible faction outfits/models for final art; this is a visual production need, not proof that the combat prototype lacks a body.

**Source:** [Source/Scaleborn/ScalebornBeachSentry.cpp:29](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornBeachSentry.cpp#L29-L112) · [Source/Scaleborn/ScalebornBeachSentry.cpp:388](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornBeachSentry.cpp#L388-L608)

### Shield Guard

**ID:** `Sentry.Shield` · **Classification:** elite · **Name status:** proposed role display name; existing role enum retained.

The shield guard holds a frontal lane while other enemies work the sides. A visible guard and an exposed recovery make breaking the formation a positioning problem.

**Description status:** proposed combat presentation.

**Current source:** `AScalebornBeachSentry`; raw HP 145; raw damage `{"primary": 32, "close_melee": 32}`.

**Proposed stats:** HP **210**, DEF **28**, WARD **10**, posture **100**. Resistance ratings: Fire 0, Frost 0, Storm 0, Arcane 0, Venom 0, Corruption 0. Physical uses DEF alone.

| Proposed action | Raw typed damage / whole action | Impact | Windup / active / recovery (s) | Contacts | Block / parry | Buildup |
| --- | --- | ---: | --- | ---: | --- | --- |
| Shield-side cut | 30 Physical | 20 | 0.65 / 0.16 / 0.75 | 1 | Yes / Yes | None |
| Guarded return | 36 Physical | 25 | 0.85 / 0.38 / 0.95 | 2 | Yes / Yes | None |
| Committed shield press | 42 Physical | 34 | 1.1 / 0.2 / 1.2 | 1 | Yes / Yes | None |

**Tells and counters:**

- **Shield-side cut:** The weapon shoulder rotates before the cut. Counter: Parry at contact or move to the unguarded side. Repeat-start minimum: 0 s; selection: normal selection.
- **Guarded return:** The hand resets above the elbow before the return. Counter: Do not attack into the visible return; punish its shared recovery. Repeat-start minimum: 0 s; selection: normal selection.
- **Committed shield press:** The feet plant and the weapon or shield rises well above its ordinary guard. Counter: Evade laterally after the plant and counter the committed recovery. Repeat-start minimum: 5 s; selection: normal selection.

**Behavior:** Retain the source role's patrol, signal, and specialist behavior; authored location labels are placements of this same profile. Use the common nearby-attack token policy so archers cannot remove all safe approach windows.

**Additional counters:** Parry at contact or move to the unguarded side. Do not attack into the visible return; punish its shared recovery. Evade laterally after the plant and counter the committed recovery.

**Onyx:** Outdoor sentry encounters may target the mounted dragon after range, projectile, body-region, and damage-owner validation. Interior encounters use actual clearance. Current Arena progression checks require an on-foot player; preserve that rule unless separately redesigned.

**Reward class:** `Bounty.Elite` — single eligible defeat transaction per authoritative spawn life. Replace/merge native defeat grant; authored Arena clear uses Bounty.ArenaFirstClear once as a separate idempotent progression event, replacing its native clear grant.

**Proposed guard:** {"physical_reduction_percent": 70, "elemental_reduction_percent": 25, "note": "Proposed raised-facing shield mitigation replaces the native 88% reduction if adopted; do not silently stack both."}

**Implementation hooks:** Resolve source role and location context without cloning an asset per guard name. Reconcile native guard and TryParry events with new ratings and posture once.

**Asset hooks:**

- **existing mesh:** /Game/Characters/Mannequins/Meshes/SKM_Manny_Simple
- **existing props:** round-shield Cylinder plus wood material
- **needs validation or authoring:** Final faction-appropriate hostile character appearance to replace the mannequin if desired; Matched role attack/contact and hit-reaction coverage; Shield or bow grip and tell readability
- **human asset request:** The current hostile base is a Manny placeholder. Choose reusable rig-compatible faction outfits/models for final art; this is a visual production need, not proof that the combat prototype lacks a body.

**Source:** [Source/Scaleborn/ScalebornBeachSentry.cpp:29](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornBeachSentry.cpp#L29-L112) · [Source/Scaleborn/ScalebornBeachSentry.cpp:388](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornBeachSentry.cpp#L388-L608)

### Deck Archer

**ID:** `Sentry.Archer` · **Classification:** ordinary · **Name status:** proposed role display name; existing role enum retained.

The archer pressures open lanes from the wreck, fortress, and dungeon approaches. A complete draw and visible aim period give Dani or Onyx time to use cover and close ground.

**Description status:** proposed combat presentation.

**Current source:** `AScalebornBeachSentry`; raw HP 90; raw damage `{"primary": 21, "close_melee": 13}`.

**Proposed stats:** HP **110**, DEF **10**, WARD **6**, posture **60**. Resistance ratings: Fire 0, Frost 0, Storm 0, Arcane 0, Venom 0, Corruption 0. Physical uses DEF alone.

| Proposed action | Raw typed damage / whole action | Impact | Windup / active / recovery (s) | Contacts | Block / parry | Buildup |
| --- | --- | ---: | --- | ---: | --- | --- |
| Marked arrow | 28 Physical | 14 | 1.05 / 0.12 / 0.9 | 1 | Yes / No | None |
| Two-arrow measure | 38 Physical | 18 | 1.2 / 0.55 / 1.1 | 2 | Yes / No | None |
| Committed long draw | 42 Physical | 25 | 1.45 / 0.12 / 1.25 | 1 | Yes / No | None |

**Tells and counters:**

- **Marked arrow:** The bow bends fully before a 0.42 s visible hold and release. Counter: Break line of sight with real cover, then close during the release recovery. Repeat-start minimum: 0 s; selection: normal selection.
- **Two-arrow measure:** A second arrow is nocked in view after the first release. Counter: Stay in cover through the second declared contact; punish the long recovery. Repeat-start minimum: 6 s; selection: normal selection.
- **Committed long draw:** The archer plants both feet and raises the fully drawn bow. Counter: Leave the fixed aim lane after commitment and punish the planted stance. Repeat-start minimum: 7 s; selection: normal selection.

**Behavior:** Retain the source role's patrol, signal, and specialist behavior; authored location labels are placements of this same profile. Use the common nearby-attack token policy so archers cannot remove all safe approach windows.

**Additional counters:** Break line of sight with real cover, then close during the release recovery. Stay in cover through the second declared contact; punish the long recovery. Leave the fixed aim lane after commitment and punish the planted stance.

**Onyx:** Outdoor sentry encounters may target the mounted dragon after range, projectile, body-region, and damage-owner validation. Interior encounters use actual clearance. Current Arena progression checks require an on-foot player; preserve that rule unless separately redesigned.

**Reward class:** `Bounty.Ordinary` — single eligible defeat transaction per authoritative spawn life. Replace/merge native defeat grant; authored Arena clear uses Bounty.ArenaFirstClear once as a separate idempotent progression event, replacing its native clear grant.

**Proposed guard:** {"physical_reduction_percent": 0, "elemental_reduction_percent": 0, "note": "Proposed raised-facing shield mitigation replaces the native 88% reduction if adopted; do not silently stack both."}

**Implementation hooks:** Resolve source role and location context without cloning an asset per guard name. Reconcile native guard and TryParry events with new ratings and posture once.

**Asset hooks:**

- **existing mesh:** /Game/Characters/Mannequins/Meshes/SKM_Manny_Simple
- **existing props:** /Game/Scaleborn/Rider/Weapons/BowFlex/SM_AnimalSkinBow
- **needs validation or authoring:** Final faction-appropriate hostile character appearance to replace the mannequin if desired; Matched role attack/contact and hit-reaction coverage; Shield or bow grip and tell readability
- **human asset request:** The current hostile base is a Manny placeholder. Choose reusable rig-compatible faction outfits/models for final art; this is a visual production need, not proof that the combat prototype lacks a body.

**Source:** [Source/Scaleborn/ScalebornBeachSentry.cpp:29](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornBeachSentry.cpp#L29-L112) · [Source/Scaleborn/ScalebornBeachSentry.cpp:388](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornBeachSentry.cpp#L388-L608)

### Deck Charger

**ID:** `Sentry.Charger` · **Classification:** elite · **Name status:** proposed role display name; existing role enum retained.

The charger commits its whole body to a straight approach after a distinct brace. It is most vulnerable when the target leaves that lane and the charge finishes without a hit.

**Description status:** proposed combat presentation.

**Current source:** `AScalebornBeachSentry`; raw HP 160; raw damage `{"primary": 74, "close_melee": 13}`.

**Proposed stats:** HP **200**, DEF **22**, WARD **6**, posture **95**. Resistance ratings: Fire 0, Frost 0, Storm 0, Arcane 0, Venom 0, Corruption 0. Physical uses DEF alone.

| Proposed action | Raw typed damage / whole action | Impact | Windup / active / recovery (s) | Contacts | Block / parry | Buildup |
| --- | --- | ---: | --- | ---: | --- | --- |
| Close strike | 30 Physical | 18 | 0.65 / 0.16 / 0.75 | 1 | Yes / Yes | None |
| Returning blow | 36 Physical | 22 | 0.85 / 0.36 / 0.9 | 2 | Yes / Yes | None |
| Braced charge | 45 Physical | 38 | 1.05 / 0.5 / 1.3 | 1 | Yes / Yes | None |

**Tells and counters:**

- **Close strike:** The lead shoulder pulls back before the close blow. Counter: Parry the declared contact or evade beside the off hand. Repeat-start minimum: 0 s; selection: normal selection.
- **Returning blow:** The charger resets the shoulder before a second declared contact. Counter: Wait through both contacts and punish the shared recovery. Repeat-start minimum: 0 s; selection: normal selection.
- **Braced charge:** A foot scrape, lowered shoulder, and fixed lane precede the rush. Counter: Evade across the lane late in the brace and attack after the stop. Repeat-start minimum: 5 s; selection: normal selection.

**Behavior:** Retain the source role's patrol, signal, and specialist behavior; authored location labels are placements of this same profile. Use the common nearby-attack token policy so archers cannot remove all safe approach windows.

**Additional counters:** Parry the declared contact or evade beside the off hand. Wait through both contacts and punish the shared recovery. Evade across the lane late in the brace and attack after the stop.

**Onyx:** Outdoor sentry encounters may target the mounted dragon after range, projectile, body-region, and damage-owner validation. Interior encounters use actual clearance. Current Arena progression checks require an on-foot player; preserve that rule unless separately redesigned.

**Reward class:** `Bounty.Elite` — single eligible defeat transaction per authoritative spawn life. Replace/merge native defeat grant; authored Arena clear uses Bounty.ArenaFirstClear once as a separate idempotent progression event, replacing its native clear grant.

**Proposed guard:** {"physical_reduction_percent": 0, "elemental_reduction_percent": 0, "note": "Proposed raised-facing shield mitigation replaces the native 88% reduction if adopted; do not silently stack both."}

**Implementation hooks:** Resolve source role and location context without cloning an asset per guard name. Reconcile native guard and TryParry events with new ratings and posture once.

**Asset hooks:**

- **existing mesh:** /Game/Characters/Mannequins/Meshes/SKM_Manny_Simple
- **existing props:** native sentry animation library
- **needs validation or authoring:** Final faction-appropriate hostile character appearance to replace the mannequin if desired; Matched role attack/contact and hit-reaction coverage; Shield or bow grip and tell readability
- **human asset request:** The current hostile base is a Manny placeholder. Choose reusable rig-compatible faction outfits/models for final art; this is a visual production need, not proof that the combat prototype lacks a body.

**Source:** [Source/Scaleborn/ScalebornBeachSentry.cpp:29](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornBeachSentry.cpp#L29-L112) · [Source/Scaleborn/ScalebornBeachSentry.cpp:388](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornBeachSentry.cpp#L388-L608)

### Roadwatch Ballista

**ID:** `Siege.Ballista` · **Classification:** siege device · **Name status:** proposed display name.

The fixed ballista threatens a long approach while a separate sentry operates it. Breaking line of sight, defeating the operator, or destroying the engine creates distinct ways to remove its pressure.

**Description status:** proposed combat presentation.

**Current source:** `AScalebornBallista`; raw HP 125; raw damage `{"bolt": 108}`.

**Proposed stats:** HP **220**, DEF **35**, WARD **0**, posture **100**. Resistance ratings: Fire 0, Frost 0, Storm 0, Arcane 0, Venom 0, Corruption 0. Physical uses DEF alone.

| Proposed action | Raw typed damage / whole action | Impact | Windup / active / recovery (s) | Contacts | Block / parry | Buildup |
| --- | --- | ---: | --- | ---: | --- | --- |
| Braced siege bolt | 65 Physical | 45 | 1.4 / 0.1 / 3.6 | 1 | No / No | None |

**Tells and counters:**

- **Braced siege bolt:** The launcher tracks visibly, the ratchet tightens, and an amber warning brightens before release. Counter: Break the sightline, move across the bolt lane, or attack the operator during reload. Repeat-start minimum: 0 s; selection: normal selection.

**Behavior:** Requires a living assigned operator, clear line of sight, and a mechanically valid firing arc. Destroying the engine stops firing; a surviving operator returns to its Sentry profile. Do not let the operator and engine both fire the same action or award a duplicated defeat bounty.

**Additional counters:** Solid cover stops the bolt. The long reload gives a reliable approach or attack window. Destroy the machine or defeat its separate operator.

**Onyx:** A visible anti-air threat can target Onyx, but must preserve terrain obstruction, firing arcs, and readable warning time from the saddle. Same 65 raw Physical budget; no secret dragon multiplier.

**Reward class:** `Bounty.None` — none for machine destruction. Operator uses Bounty.Ordinary once; engine destruction is tactical progress rather than a second farmable payout.

**Status Override:** This inert machine does not accumulate Bleed, Burn, Frost, or Venom. Typed health damage still uses the seven-channel armor contract; do not infer scenery ignition from Fire hits.

**Posture Override:** A 100-Impact mechanical break jams the engine for 1.2 s, then uses the shared reset and three-second break immunity; this is a proposed device-specific posture response.

**Implementation hooks:** Resolve machine and gunner as separate entities with shared operational state. Use one projectile collision and damage transaction; map machine destruction into current persistent encounter behavior only where already supported.

**Asset hooks:**

- **existing referenced assets:** BallistaBase; BallistaLauncher; SM_WoodArrow
- **needs validation or authoring:** operator hand contacts, crank/reload animation; loaded/unloaded launcher state; ratchet and launch audio; jammed and destroyed visual states
- **human asset request:** Reuse the existing referenced engine. Original source meshes and textures are needed only if unavailable; extra mechanical animation/audio can be authored.

**Source:** [Source/Scaleborn/ScalebornBallista.h:63](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornBallista.h#L63) · [Source/Scaleborn/ScalebornBallista.cpp:15](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornBallista.cpp#L15) · [Source/Scaleborn/ScalebornBallista.cpp:142](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornBallista.cpp#L142-L159) · [Source/Scaleborn/ScalebornSiegeSites.cpp:185](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornSiegeSites.cpp#L185)

### Ballista Operator variant

A coastal sentry takes a fixed operating position behind the ballista. When the engine fails it returns to ordinary sentry combat, so operator and machine remain distinct tactical targets.

**Base:** `Sentry.Sentry`; current HP 115, personal melee 13 raw, engine-owned bolt 108 raw. Proposed stats and detached attacks inherit Coastal Sentry. While operating, the machine owns its 65-damage action, and the operator contributes no second projectile budget.

**Reward:** `Bounty.Ordinary` for the operator once; `Bounty.None` for the engine. Existing operating clips require grip and crank alignment, not a duplicate character purchase.

## 5. Named bosses and separate cave prerequisite

### Abyssal Empress

**ID:** `Boss.Empress` · **Classification:** optional boss · **Name status:** existing source name.

The Abyssal Empress rules a stretch of coast through scepter pressure and marked ground attacks. The world bible proposes a coercive tribute economy beneath her ridge, without making her an Atlantean ruler or a required campaign gate.

**Description status:** combat proposal with world-bible motives explicitly remaining proposed.

**Current source:** `EScalebornBoss::Empress` at Pirate Beach ridge; raw HP 510.0; mesh `/Game/Scaleborn/Bosses/Empress/SK_Empress`.
**Native configured strikes:** Attack: Scepter cut = 92 raw, impact at 0.48 of loaded clip; Special: Abyssal sigil = 139 raw, impact at 0.6 of loaded clip; FollowUp: Scepter riposte = 78 raw, impact at 0.52 of loaded clip; Rush: Abyssal advance = 98 raw, impact at 0.63 of loaded clip; Counter: Scepter deflection = 97 raw, impact at 0.49 of loaded clip; FeintStrike: Veiled crescent = 122 raw, impact at 0.58 of loaded clip; Desperation: Eclipse break = 186 raw, impact at 0.69 of loaded clip.
**Native phase timing:** 46% HP enters phase two; supported super at 34%; desperation at 24%. Ordinary phase-two strike damage ×1.20, selected strike animation rate ×1.15. These native values are **not** multipliers on the proposal.

**Native extended data:** Undertow procession, raw step damage [71.44, 67.68, 97.76, 112.8]; Twin abyssal seals, raw zones [106.0, 128.0] ×1.20; Drowning decree 115; Throne beneath the tide, raw steps [132.0, 182.0]. Actual seconds depend on loaded clips and were not measured.

**Proposed stats:** HP **1500**, DEF **22**, WARD **24**, posture **200**. Resistance ratings: Fire 0, Frost 0, Storm 20, Arcane 0, Venom 0, Corruption 40. Physical uses DEF alone.

| Proposed action | Raw typed damage / whole action | Impact | Windup / active / recovery (s) | Contacts | Block / parry | Buildup |
| --- | --- | ---: | --- | ---: | --- | --- |
| Scepter cut | 38 Physical + 12 Corruption | 25 | 0.78 / 0.18 / 0.9 | 1 | Yes / Yes | None |
| Abyssal sigil | 42 Physical + 28 Corruption | 38 | 1.25 / 0.25 / 1.2 | 1 | No / No | None |
| Scepter riposte | 34 Physical + 11 Corruption | 20 | 0.65 / 0.18 / 0.85 | 1 | Yes / Yes | None |
| Abyssal advance | 44 Physical + 14 Corruption | 32 | 1.05 / 0.18 / 1.15 | 1 | Yes / Yes | None |
| Scepter deflection | 39 Physical + 13 Corruption | 28 | 0.72 / 0.18 / 1 | 1 | Yes / Yes | None |
| Veiled crescent | 46 Physical + 16 Corruption | 30 | 1.12 / 0.18 / 1.1 | 1 | Yes / Yes | None |
| Eclipse break | 51 Physical + 34 Corruption | 48 | 1.65 / 0.25 / 1.65 | 1 | No / No | None |
| Undertow procession | 60 Physical + 20 Corruption | 42 | 1 / 1.45 / 1.5 | 4 | Yes / Yes | None |
| Twin abyssal seals | 45 Physical + 37 Corruption | 42 | 1.35 / 0.75 / 1.5 | 2 | No / No | None |

**Tells and counters:**

- **Scepter cut:** The scepter rises vertically and its head brightens before a seal; a shoulder turn distinguishes the horizontal cut. Counter: Read the planted scepter, move after a seal stops tracking, and use the cleared patch to approach. Repeat-start minimum: 0 s; selection: normal selection.
- **Abyssal sigil:** The scepter rises vertically and its head brightens before a seal; a shoulder turn distinguishes the horizontal cut. The common unblockable floor outline stays visible until the committed impact. Counter: Read the planted scepter, move after a seal stops tracking, and use the cleared patch to approach. Repeat-start minimum: 6 s; selection: normal selection.
- **Scepter riposte:** The scepter rises vertically and its head brightens before a seal; a shoulder turn distinguishes the horizontal cut. Counter: Read the planted scepter, move after a seal stops tracking, and use the cleared patch to approach. Repeat-start minimum: 0 s; selection: normal selection.
- **Abyssal advance:** The scepter rises vertically and its head brightens before a seal; a shoulder turn distinguishes the horizontal cut. Counter: Read the planted scepter, move after a seal stops tracking, and use the cleared patch to approach. Repeat-start minimum: 7 s; selection: normal selection.
- **Scepter deflection:** The scepter rises vertically and its head brightens before a seal; a shoulder turn distinguishes the horizontal cut. Counter: Read the planted scepter, move after a seal stops tracking, and use the cleared patch to approach. Repeat-start minimum: 5 s; selection: after a visible guard bait.
- **Veiled crescent:** The scepter rises vertically and its head brightens before a seal; a shoulder turn distinguishes the horizontal cut. The false preparation deals zero damage, retracts fully, and gives a fresh 0.65 s real-strike tell before contact. Counter: Read the planted scepter, move after a seal stops tracking, and use the cleared patch to approach. Repeat-start minimum: 8 s; selection: normal selection.
- **Eclipse break:** The scepter rises vertically and its head brightens before a seal; a shoulder turn distinguishes the horizontal cut. The common unblockable floor outline stays visible until the committed impact. Counter: Read the planted scepter, move after a seal stops tracking, and use the cleared patch to approach. Repeat-start minimum: 999 s; selection: once below 25% HP.
- **Undertow procession:** The scepter rises vertically and its head brightens before a seal; a shoulder turn distinguishes the horizontal cut. Each contact is separated by a visible reset; the last contact is followed by a guaranteed recovery. Counter: Do not punish the first miss as the end of the chain; evade the last lane and take the full final recovery. Repeat-start minimum: 10 s; selection: phase two and later.
- **Twin abyssal seals:** The scepter rises vertically and its head brightens before a seal; a shoulder turn distinguishes the horizontal cut. Two distinct ground shapes identify the sequence; the second gains a new tell of at least 0.65 s. Counter: Cross into the first spent zone only after its contact, then punish the second zone's final recovery. Repeat-start minimum: 13 s; selection: phase two and later.

**Behavior:** Hold medium range, alternating a scepter commitment with a placed seal; two missed attacks create a deliberate punish window. Only one boss action owns damaging contacts at a time; phased transitions and postures are explicit states, not overlapping damage sources. Keep original optionality and shard prerequisites; no forced equipment loot, payment, or new mandatory revelation is introduced.

**Additional counters:** Read the planted scepter, move after a seal stops tracking, and use the cleared patch to approach. Posture break is 1.4 s followed by three seconds of break immunity; never cancel a protected phase transition. Frost on a boss grants +8% incoming Impact for four seconds and does not slow the boss or its animation.

**Proposed phases:**

- **Read the ground (100–60% HP):** Teach ordinary attack, special, and a single rush with generous recoveries; suppress the extended pressure chain and signature.
- **Contested ground (60–25% HP):** After a 1.8 s protected transition with zero damage, enable the authored pressure chain and signature. Keep every listed damage budget unchanged.
- **Last commitment (25–0% HP):** Permit the named desperation once, then return to phase-two selection with a long final recovery. Do not add a hidden global speed or damage multiplier.

**Onyx:** Ground support and a short flank pass on the open ridge; validate wind-up readability from mounted height. Preserve player-controller attribution for Onyx attacks and status ticks; current boss code rejects other instigators. Neither Onyx nor Dani dies in the intended hopeful ending; no encounter requires a sacrificial dragon move. TTK uses Dani alone. The +15% total DPS sensitivity example shows possible Onyx support without making it a mandatory part of the base HP calculation.

**Reward class:** `Bounty.OptionalBoss` — first eligible defeat, once per existing encounter progress ID. Retain the existing shard pickup/gate lifecycle; the bounty cannot duplicate native reward callbacks. Equipment theming is a reward-matrix proposal, not automatic boss loot.

**Analytical fight-time target:** 34 base Physical × 1.06 reinforcement × 1.08 attribute scale × 100/(100+22) × 1 actions/s × 0.85 hit rate × 0.56 opportunity = **15.19 DPS**; 1500 HP gives **98.8 s**. With illustrative 15% added Onyx DPS: 85.9 s. This is a calculation, not a playtest.

**Proposed guard:** {"physical_reduction_percent": 40, "elemental_reduction_percent": 20, "scope": "Only an authored, raised and facing guard state; never passive because the mesh looks armored.", "migration": "Replace or explicitly reconcile native .43 and Revenant .64 rules before enabling DEF. Do not stack old hidden mitigation with new ratings by accident."}

**Implementation hooks:** Define enemy stats and typed damage without changing live values until health-scale reconciliation is accepted. Replace native phase multipliers with the selected authored contract; never apply native and proposed multipliers together. Bind every proposed action to a compatible clip, damage notify, guard/parry rule, hit region, and tested recovery. Author the extended sequence rows for regional Paragon bosses before claiming the proposed three-phase moves exist. Preserve encounter victory IDs, campaign locks, and idempotent reward/restore behavior.

**Asset hooks:**

- **existing referenced mesh:** /Game/Scaleborn/Bosses/Empress/SK_Empress
- **existing recipe:** {"script": "Scripts/prepare_boss_animations.py", "kind": "generated original-seven boss preparation; source recipe is not proof of current cooked availability"}
- **reuse first:** Existing attacks, phase, hit and death clips; author additional contact choreography only after validating this recipe and cooked package.
- **needs validation or authoring:** phase transition and new sequence timing; readable tell VFX at ordinary and mounted camera heights; distinct attack/impact/roar audio; safe recovery, large-body hit regions, and final-hit camera framing
- **human asset request:** No blanket replacement-model request. Supply licensed missing original sources only after package inventory; approve or commission choreography/audio for gaps that the existing pack cannot cover.

**Source:** [Source/Scaleborn/ScalebornWorldBoss.cpp:66](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornWorldBoss.cpp#L66) · [Source/Scaleborn/ScalebornWorldBoss.cpp:357](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornWorldBoss.cpp#L357-L414) · [Source/Scaleborn/ScalebornWorldBoss.cpp:1181](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornWorldBoss.cpp#L1181-L1202) · [Source/Scaleborn/ScalebornSiegeSites.cpp:289](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornSiegeSites.cpp#L289)

### Abyssal Reaper

**ID:** `Oath.Wreck` · **Classification:** shard guardian · **Name status:** existing source name.

The Abyssal Reaper controls the wreck with patient scythe sweeps that become a crossing harvest. Its proposed salvage-captain history explains possession and confinement while preserving the first existing shard gate.

**Description status:** combat proposal with world-bible motives explicitly remaining proposed.

**Current source:** `EScalebornBoss::Reaper` at Pirate Beach wreck approach; raw HP 610.0; mesh `/Game/Scaleborn/Bosses/Reaper/SK_Reaper`.
**Native configured strikes:** Attack: Scythe sweep = 109 raw, impact at 0.48 of loaded clip; Special: Soul storm = 166 raw, impact at 0.6 of loaded clip; FollowUp: Backhand reap = 91 raw, impact at 0.52 of loaded clip; Rush: Wraith charge = 103 raw, impact at 0.63 of loaded clip; Counter: Reaper's return = 109 raw, impact at 0.49 of loaded clip; FeintStrike: Shrouded reaping = 138 raw, impact at 0.58 of loaded clip; Desperation: Last toll = 199 raw, impact at 0.69 of loaded clip.
**Native phase timing:** 46% HP enters phase two; supported super at 34%; desperation at 24%. Ordinary phase-two strike damage ×1.20, selected strike animation rate ×1.15. These native values are **not** multipliers on the proposal.

**Native extended data:** The four harvests, raw step damage [79.8, 75.6, 109.2, 126.0]; Crossing reaps, raw zones [123.0, 143.0] ×1.20; Reaper's crescent 122; The last harvest, raw steps [145.0, 201.0]. Actual seconds depend on loaded clips and were not measured.

**Proposed stats:** HP **1350**, DEF **20**, WARD **15**, posture **190**. Resistance ratings: Fire 0, Frost 10, Storm 0, Arcane 0, Venom 0, Corruption 35. Physical uses DEF alone.

| Proposed action | Raw typed damage / whole action | Impact | Windup / active / recovery (s) | Contacts | Block / parry | Buildup |
| --- | --- | ---: | --- | ---: | --- | --- |
| Scythe sweep | 39 Physical + 13 Corruption | 25 | 0.78 / 0.18 / 0.9 | 1 | Yes / Yes | Bleed 18 |
| Soul storm | 43 Physical + 29 Corruption | 38 | 1.25 / 0.25 / 1.2 | 1 | No / No | Bleed 28 |
| Backhand reap | 34 Physical + 11 Corruption | 20 | 0.65 / 0.18 / 0.85 | 1 | Yes / Yes | Bleed 15 |
| Wraith charge | 45 Physical + 15 Corruption | 32 | 1.05 / 0.18 / 1.15 | 1 | Yes / Yes | Bleed 20 |
| Reaper's return | 40 Physical + 14 Corruption | 28 | 0.72 / 0.18 / 1 | 1 | Yes / Yes | Bleed 18 |
| Shrouded reaping | 48 Physical + 16 Corruption | 30 | 1.12 / 0.18 / 1.1 | 1 | Yes / Yes | Bleed 22 |
| Last toll | 52 Physical + 34 Corruption | 48 | 1.65 / 0.25 / 1.65 | 1 | No / No | Bleed 35 |
| The four harvests | 60 Physical + 20 Corruption | 42 | 1 / 1.45 / 1.5 | 4 | Yes / Yes | Bleed 28 |
| Crossing reaps | 45 Physical + 37 Corruption | 42 | 1.35 / 0.75 / 1.5 | 2 | No / No | Bleed 32 |
| Gravesky descent | 47 Physical + 31 Corruption | 40 | 1.5 / 0.25 / 1.65 | 1 | No / No | Bleed 28 |

**Tells and counters:**

- **Scythe sweep:** The scythe draws behind the far shoulder; the aerial descent adds a rising silhouette and a fixed landing outline. Counter: Evade toward the scythe's inside shoulder after commitment and punish the landing or last crossing reap. Repeat-start minimum: 0 s; selection: normal selection.
- **Soul storm:** The scythe draws behind the far shoulder; the aerial descent adds a rising silhouette and a fixed landing outline. The common unblockable floor outline stays visible until the committed impact. Counter: Evade toward the scythe's inside shoulder after commitment and punish the landing or last crossing reap. Repeat-start minimum: 6 s; selection: normal selection.
- **Backhand reap:** The scythe draws behind the far shoulder; the aerial descent adds a rising silhouette and a fixed landing outline. Counter: Evade toward the scythe's inside shoulder after commitment and punish the landing or last crossing reap. Repeat-start minimum: 0 s; selection: normal selection.
- **Wraith charge:** The scythe draws behind the far shoulder; the aerial descent adds a rising silhouette and a fixed landing outline. Counter: Evade toward the scythe's inside shoulder after commitment and punish the landing or last crossing reap. Repeat-start minimum: 7 s; selection: normal selection.
- **Reaper's return:** The scythe draws behind the far shoulder; the aerial descent adds a rising silhouette and a fixed landing outline. Counter: Evade toward the scythe's inside shoulder after commitment and punish the landing or last crossing reap. Repeat-start minimum: 5 s; selection: after a visible guard bait.
- **Shrouded reaping:** The scythe draws behind the far shoulder; the aerial descent adds a rising silhouette and a fixed landing outline. The false preparation deals zero damage, retracts fully, and gives a fresh 0.65 s real-strike tell before contact. Counter: Evade toward the scythe's inside shoulder after commitment and punish the landing or last crossing reap. Repeat-start minimum: 8 s; selection: normal selection.
- **Last toll:** The scythe draws behind the far shoulder; the aerial descent adds a rising silhouette and a fixed landing outline. The common unblockable floor outline stays visible until the committed impact. Counter: Evade toward the scythe's inside shoulder after commitment and punish the landing or last crossing reap. Repeat-start minimum: 999 s; selection: once below 25% HP.
- **The four harvests:** The scythe draws behind the far shoulder; the aerial descent adds a rising silhouette and a fixed landing outline. Each contact is separated by a visible reset; the last contact is followed by a guaranteed recovery. Counter: Do not punish the first miss as the end of the chain; evade the last lane and take the full final recovery. Repeat-start minimum: 10 s; selection: phase two and later.
- **Crossing reaps:** The scythe draws behind the far shoulder; the aerial descent adds a rising silhouette and a fixed landing outline. Two distinct ground shapes identify the sequence; the second gains a new tell of at least 0.65 s. Counter: Cross into the first spent zone only after its contact, then punish the second zone's final recovery. Repeat-start minimum: 13 s; selection: phase two and later.
- **Gravesky descent:** The scythe draws behind the far shoulder; the aerial descent adds a rising silhouette and a fixed landing outline. Landing direction locks before descent and the marked boundary remains visible from mounted height. Counter: Leave the fixed landing mark sideways; attack the grounded recovery instead of chasing the ascent. Repeat-start minimum: 15 s; selection: phase two and later; only after a validated takeoff clearance.

**Behavior:** Use long horizontal pressure followed by a visibly committed descent; punish repeated backward evasion with a slow rush, never an instant turn. Only one boss action owns damaging contacts at a time; phased transitions and postures are explicit states, not overlapping damage sources. Keep original optionality and shard prerequisites; no forced equipment loot, payment, or new mandatory revelation is introduced.

**Additional counters:** Evade toward the scythe's inside shoulder after commitment and punish the landing or last crossing reap. Posture break is 1.4 s followed by three seconds of break immunity; never cancel a protected phase transition. Frost on a boss grants +8% incoming Impact for four seconds and does not slow the boss or its animation.

**Proposed phases:**

- **Read the ground (100–60% HP):** Teach ordinary attack, special, and a single rush with generous recoveries; suppress the extended pressure chain and signature.
- **Contested ground (60–25% HP):** After a 1.8 s protected transition with zero damage, enable the authored pressure chain and signature. Keep every listed damage budget unchanged.
- **Last commitment (25–0% HP):** Permit the named desperation once, then return to phase-two selection with a long final recovery. Do not add a hidden global speed or damage multiplier.

**Onyx:** Optional outdoor support can break pressure near the wreck; no dragon-only damage requirement or mandatory aerial finisher. Preserve player-controller attribution for Onyx attacks and status ticks; current boss code rejects other instigators. Neither Onyx nor Dani dies in the intended hopeful ending; no encounter requires a sacrificial dragon move. TTK uses Dani alone. The +15% total DPS sensitivity example shows possible Onyx support without making it a mandatory part of the base HP calculation.

**Reward class:** `Bounty.ShardGuardian` — first eligible defeat, once per existing encounter progress ID. Retain the existing shard pickup/gate lifecycle; the bounty cannot duplicate native reward callbacks. Equipment theming is a reward-matrix proposal, not automatic boss loot.

**Analytical fight-time target:** 32 base Physical × 1.00 reinforcement × 1.06 attribute scale × 100/(100+20) × 1 actions/s × 0.85 hit rate × 0.55 opportunity = **13.21 DPS**; 1350 HP gives **102.2 s**. With illustrative 15% added Onyx DPS: 88.8 s. This is a calculation, not a playtest.

**Proposed guard:** {"physical_reduction_percent": 40, "elemental_reduction_percent": 20, "scope": "Only an authored, raised and facing guard state; never passive because the mesh looks armored.", "migration": "Replace or explicitly reconcile native .43 and Revenant .64 rules before enabling DEF. Do not stack old hidden mitigation with new ratings by accident."}

**Implementation hooks:** Define enemy stats and typed damage without changing live values until health-scale reconciliation is accepted. Replace native phase multipliers with the selected authored contract; never apply native and proposed multipliers together. Bind every proposed action to a compatible clip, damage notify, guard/parry rule, hit region, and tested recovery. Author the extended sequence rows for regional Paragon bosses before claiming the proposed three-phase moves exist. Preserve encounter victory IDs, campaign locks, and idempotent reward/restore behavior.

**Asset hooks:**

- **existing referenced mesh:** /Game/Scaleborn/Bosses/Reaper/SK_Reaper
- **existing recipe:** {"script": "Scripts/prepare_boss_animations.py", "kind": "generated original-seven boss preparation; source recipe is not proof of current cooked availability"}
- **reuse first:** Existing attacks, phase, hit and death clips; author additional contact choreography only after validating this recipe and cooked package.
- **needs validation or authoring:** phase transition and new sequence timing; readable tell VFX at ordinary and mounted camera heights; distinct attack/impact/roar audio; safe recovery, large-body hit regions, and final-hit camera framing
- **human asset request:** No blanket replacement-model request. Supply licensed missing original sources only after package inventory; approve or commission choreography/audio for gaps that the existing pack cannot cover.

**Source:** [Source/Scaleborn/ScalebornWorldBoss.cpp:72](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornWorldBoss.cpp#L72) · [Source/Scaleborn/ScalebornWorldBoss.cpp:357](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornWorldBoss.cpp#L357-L414) · [Source/Scaleborn/ScalebornWorldBoss.cpp:1181](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornWorldBoss.cpp#L1181-L1202) · [Source/Scaleborn/ScalebornSiegeSites.cpp:289](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornSiegeSites.cpp#L289)

### Ammit's Bloodline

**ID:** `Oath.Desert` · **Classification:** shard guardian · **Name status:** existing source name.

Ammit's Bloodline claims the desert pass through claw judgments and distant tomb marks. The proposed encounter dramatizes a judge that always collects, while the existing cistern prerequisite and fourth shard remain unchanged.

**Description status:** combat proposal with world-bible motives explicitly remaining proposed.

**Current source:** `EScalebornBoss::Pharaoh` at Desert pass above the Sealed Cistern; raw HP 630.0; mesh `/Game/Scaleborn/Bosses/Pharaoh/SK_Pharaoh`.
**Native configured strikes:** Attack: Judgment slam = 114 raw, impact at 0.48 of loaded clip; Special: Tomb curse = 178 raw, impact at 0.6 of loaded clip; FollowUp: Twin claw crush = 97 raw, impact at 0.52 of loaded clip; Rush: Sand rush = 111 raw, impact at 0.63 of loaded clip; Counter: Claw reprisal = 114 raw, impact at 0.49 of loaded clip; FeintStrike: Hidden judgment = 142 raw, impact at 0.58 of loaded clip; Desperation: Tomb collapse = 212 raw, impact at 0.69 of loaded clip.
**Native phase timing:** 46% HP enters phase two; supported super at 34%; desperation at 24%. Ordinary phase-two strike damage ×1.20, selected strike animation rate ×1.15. These native values are **not** multipliers on the proposal.

**Native extended data:** Tribunal of claws, raw step damage [76.76, 72.72, 105.04, 121.2]; Graven claws, raw zones [118.0, 145.0] ×1.20; Scales of judgment 149; Devour the unworthy, raw steps [151.0, 209.0]. Actual seconds depend on loaded clips and were not measured.

**Proposed stats:** HP **2500**, DEF **35**, WARD **23**, posture **220**. Resistance ratings: Fire 20, Frost 0, Storm 0, Arcane 35, Venom 0, Corruption 0. Physical uses DEF alone.

| Proposed action | Raw typed damage / whole action | Impact | Windup / active / recovery (s) | Contacts | Block / parry | Buildup |
| --- | --- | ---: | --- | ---: | --- | --- |
| Judgment slam | 46 Physical + 16 Arcane | 25 | 0.78 / 0.18 / 0.9 | 1 | Yes / Yes | None |
| Tomb curse | 49 Physical + 33 Arcane | 38 | 1.25 / 0.25 / 1.2 | 1 | No / No | None |
| Twin claw crush | 38 Physical + 12 Arcane | 20 | 0.65 / 0.18 / 0.85 | 1 | Yes / Yes | None |
| Sand rush | 51 Physical + 17 Arcane | 32 | 1.05 / 0.18 / 1.15 | 1 | Yes / Yes | None |
| Claw reprisal | 45 Physical + 15 Arcane | 28 | 0.72 / 0.18 / 1 | 1 | Yes / Yes | None |
| Hidden judgment | 54 Physical + 18 Arcane | 30 | 1.12 / 0.18 / 1.1 | 1 | Yes / Yes | None |
| Tomb collapse | 55 Physical + 37 Arcane | 48 | 1.65 / 0.25 / 1.65 | 1 | No / No | None |
| Tribunal of claws | 60 Physical + 20 Arcane | 42 | 1 / 1.45 / 1.5 | 4 | Yes / Yes | None |
| Graven claws | 45 Physical + 37 Arcane | 42 | 1.35 / 0.75 / 1.5 | 2 | No / No | None |

**Tells and counters:**

- **Judgment slam:** Both claws rise like balanced scales before a judgment; the ground mark brightens separately before a remote impact. Counter: Bait the mark at medium distance, cross the safe lane after it fixes, and punish the final claw recovery. Repeat-start minimum: 0 s; selection: normal selection.
- **Tomb curse:** Both claws rise like balanced scales before a judgment; the ground mark brightens separately before a remote impact. The common unblockable floor outline stays visible until the committed impact. Counter: Bait the mark at medium distance, cross the safe lane after it fixes, and punish the final claw recovery. Repeat-start minimum: 6 s; selection: normal selection.
- **Twin claw crush:** Both claws rise like balanced scales before a judgment; the ground mark brightens separately before a remote impact. Counter: Bait the mark at medium distance, cross the safe lane after it fixes, and punish the final claw recovery. Repeat-start minimum: 0 s; selection: normal selection.
- **Sand rush:** Both claws rise like balanced scales before a judgment; the ground mark brightens separately before a remote impact. Counter: Bait the mark at medium distance, cross the safe lane after it fixes, and punish the final claw recovery. Repeat-start minimum: 7 s; selection: normal selection.
- **Claw reprisal:** Both claws rise like balanced scales before a judgment; the ground mark brightens separately before a remote impact. Counter: Bait the mark at medium distance, cross the safe lane after it fixes, and punish the final claw recovery. Repeat-start minimum: 5 s; selection: after a visible guard bait.
- **Hidden judgment:** Both claws rise like balanced scales before a judgment; the ground mark brightens separately before a remote impact. The false preparation deals zero damage, retracts fully, and gives a fresh 0.65 s real-strike tell before contact. Counter: Bait the mark at medium distance, cross the safe lane after it fixes, and punish the final claw recovery. Repeat-start minimum: 8 s; selection: normal selection.
- **Tomb collapse:** Both claws rise like balanced scales before a judgment; the ground mark brightens separately before a remote impact. The common unblockable floor outline stays visible until the committed impact. Counter: Bait the mark at medium distance, cross the safe lane after it fixes, and punish the final claw recovery. Repeat-start minimum: 999 s; selection: once below 25% HP.
- **Tribunal of claws:** Both claws rise like balanced scales before a judgment; the ground mark brightens separately before a remote impact. Each contact is separated by a visible reset; the last contact is followed by a guaranteed recovery. Counter: Do not punish the first miss as the end of the chain; evade the last lane and take the full final recovery. Repeat-start minimum: 10 s; selection: phase two and later.
- **Graven claws:** Both claws rise like balanced scales before a judgment; the ground mark brightens separately before a remote impact. Two distinct ground shapes identify the sequence; the second gains a new tell of at least 0.65 s. Counter: Cross into the first spent zone only after its contact, then punish the second zone's final recovery. Repeat-start minimum: 13 s; selection: phase two and later.

**Behavior:** Alternate a close claw judgment with a remote mark; later combinations leave one clearly open route between zones. Only one boss action owns damaging contacts at a time; phased transitions and postures are explicit states, not overlapping damage sources. Keep original optionality and shard prerequisites; no forced equipment loot, payment, or new mandatory revelation is introduced.

**Additional counters:** Bait the mark at medium distance, cross the safe lane after it fixes, and punish the final claw recovery. Posture break is 1.4 s followed by three seconds of break immunity; never cancel a protected phase transition. Frost on a boss grants +8% incoming Impact for four seconds and does not slow the boss or its animation.

**Proposed phases:**

- **Read the ground (100–60% HP):** Teach ordinary attack, special, and a single rush with generous recoveries; suppress the extended pressure chain and signature.
- **Contested ground (60–25% HP):** After a 1.8 s protected transition with zero damage, enable the authored pressure chain and signature. Keep every listed damage budget unchanged.
- **Last commitment (25–0% HP):** Permit the named desperation once, then return to phase-two selection with a long final recovery. Do not add a hidden global speed or damage multiplier.

**Onyx:** Open-pass ground support and bounded airborne attacks; the cistern interior itself does not require Onyx to fit. Preserve player-controller attribution for Onyx attacks and status ticks; current boss code rejects other instigators. Neither Onyx nor Dani dies in the intended hopeful ending; no encounter requires a sacrificial dragon move. TTK uses Dani alone. The +15% total DPS sensitivity example shows possible Onyx support without making it a mandatory part of the base HP calculation.

**Reward class:** `Bounty.ShardGuardian` — first eligible defeat, once per existing encounter progress ID. Retain the existing shard pickup/gate lifecycle; the bounty cannot duplicate native reward callbacks. Equipment theming is a reward-matrix proposal, not automatic boss loot.

**Analytical fight-time target:** 47 base Physical × 1.18 reinforcement × 1.18 attribute scale × 100/(100+35) × 1 actions/s × 0.85 hit rate × 0.56 opportunity = **23.07 DPS**; 2500 HP gives **108.3 s**. With illustrative 15% added Onyx DPS: 94.2 s. This is a calculation, not a playtest.

**Proposed guard:** {"physical_reduction_percent": 40, "elemental_reduction_percent": 20, "scope": "Only an authored, raised and facing guard state; never passive because the mesh looks armored.", "migration": "Replace or explicitly reconcile native .43 and Revenant .64 rules before enabling DEF. Do not stack old hidden mitigation with new ratings by accident."}

**Implementation hooks:** Define enemy stats and typed damage without changing live values until health-scale reconciliation is accepted. Replace native phase multipliers with the selected authored contract; never apply native and proposed multipliers together. Bind every proposed action to a compatible clip, damage notify, guard/parry rule, hit region, and tested recovery. Author the extended sequence rows for regional Paragon bosses before claiming the proposed three-phase moves exist. Preserve encounter victory IDs, campaign locks, and idempotent reward/restore behavior.

**Asset hooks:**

- **existing referenced mesh:** /Game/Scaleborn/Bosses/Pharaoh/SK_Pharaoh
- **existing recipe:** {"script": "Scripts/prepare_boss_animations.py", "kind": "generated original-seven boss preparation; source recipe is not proof of current cooked availability"}
- **reuse first:** Existing attacks, phase, hit and death clips; author additional contact choreography only after validating this recipe and cooked package.
- **needs validation or authoring:** phase transition and new sequence timing; readable tell VFX at ordinary and mounted camera heights; distinct attack/impact/roar audio; safe recovery, large-body hit regions, and final-hit camera framing
- **human asset request:** No blanket replacement-model request. Supply licensed missing original sources only after package inventory; approve or commission choreography/audio for gaps that the existing pack cannot cover.

**Source:** [Source/Scaleborn/ScalebornWorldBoss.cpp:78](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornWorldBoss.cpp#L78) · [Source/Scaleborn/ScalebornWorldBoss.cpp:357](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornWorldBoss.cpp#L357-L414) · [Source/Scaleborn/ScalebornWorldBoss.cpp:1181](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornWorldBoss.cpp#L1181-L1202) · [Source/Scaleborn/ScalebornSiegeSites.cpp:289](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornSiegeSites.cpp#L289)

### Vaelith, Celestial Sentinel

**ID:** `Boss.Vaelith` · **Classification:** optional boss · **Name status:** existing source name.

Vaelith, Celestial Sentinel is an optional disciplined duelist with crosscuts, counters, and an aerial descent. The bible proposes protection hardened into coercive control of a public approach, without requiring her defeat for essential revelations.

**Description status:** combat proposal with world-bible motives explicitly remaining proposed.

**Current source:** `EScalebornBoss::Vaelith` at Plains Village sanctuary approach; raw HP 565.0; mesh `/Game/Scaleborn/Bosses/Vaelith/SK_Vaelith`.
**Native configured strikes:** Attack: Twin-blade cross cut = 101 raw, impact at 0.48 of loaded clip; Special: Starfall lunge = 154 raw, impact at 0.6 of loaded clip; FollowUp: Comet crosscut = 89 raw, impact at 0.52 of loaded clip; Rush: Comet charge = 105 raw, impact at 0.63 of loaded clip; Counter: Starlight parry = 102 raw, impact at 0.49 of loaded clip; FeintStrike: Broken orbit = 130 raw, impact at 0.58 of loaded clip; Desperation: Falling constellation = 193 raw, impact at 0.69 of loaded clip.
**Native phase timing:** 46% HP enters phase two; supported super at 34%; desperation at 24%. Ordinary phase-two strike damage ×1.20, selected strike animation rate ×1.15. These native values are **not** multipliers on the proposal.

**Native extended data:** Fourfold orbit, raw step damage [74.48, 70.56, 101.92, 117.6]; Starfall cross, raw zones [116.0, 141.0] ×1.20; Astral severance 129; Collapse of the heavens, raw steps [135.0, 185.0]. Actual seconds depend on loaded clips and were not measured.

**Proposed stats:** HP **1850**, DEF **25**, WARD **30**, posture **200**. Resistance ratings: Fire 0, Frost 0, Storm 25, Arcane 40, Venom 0, Corruption 0. Physical uses DEF alone.

| Proposed action | Raw typed damage / whole action | Impact | Windup / active / recovery (s) | Contacts | Block / parry | Buildup |
| --- | --- | ---: | --- | ---: | --- | --- |
| Twin-blade cross cut | 40 Physical + 14 Arcane | 25 | 0.78 / 0.18 / 0.9 | 1 | Yes / Yes | None |
| Starfall lunge | 44 Physical + 30 Arcane | 38 | 1.25 / 0.25 / 1.2 | 1 | No / No | None |
| Comet crosscut | 34 Physical + 12 Arcane | 20 | 0.65 / 0.18 / 0.85 | 1 | Yes / Yes | None |
| Comet charge | 46 Physical + 16 Arcane | 32 | 1.05 / 0.18 / 1.15 | 1 | Yes / Yes | None |
| Starlight parry | 44 Physical + 14 Arcane | 28 | 0.72 / 0.18 / 1 | 1 | Yes / Yes | None |
| Broken orbit | 50 Physical + 16 Arcane | 30 | 1.12 / 0.18 / 1.1 | 1 | Yes / Yes | None |
| Falling constellation | 53 Physical + 35 Arcane | 48 | 1.65 / 0.25 / 1.65 | 1 | No / No | None |
| Fourfold orbit | 60 Physical + 20 Arcane | 42 | 1 / 1.45 / 1.5 | 4 | Yes / Yes | None |
| Starfall cross | 45 Physical + 37 Arcane | 42 | 1.35 / 0.75 / 1.5 | 2 | No / No | None |
| Falling star | 47 Physical + 31 Arcane | 40 | 1.5 / 0.25 / 1.65 | 1 | No / No | None |

**Tells and counters:**

- **Twin-blade cross cut:** Twin blades cross at chest height for defense, then separate before the counter; a lifted knee distinguishes the starfall lunge. Counter: Stop attacking when the crossed blades settle into guard, bait the counter, and punish the landing instead of trading into it. Repeat-start minimum: 0 s; selection: normal selection.
- **Starfall lunge:** Twin blades cross at chest height for defense, then separate before the counter; a lifted knee distinguishes the starfall lunge. The common unblockable floor outline stays visible until the committed impact. Counter: Stop attacking when the crossed blades settle into guard, bait the counter, and punish the landing instead of trading into it. Repeat-start minimum: 6 s; selection: normal selection.
- **Comet crosscut:** Twin blades cross at chest height for defense, then separate before the counter; a lifted knee distinguishes the starfall lunge. Counter: Stop attacking when the crossed blades settle into guard, bait the counter, and punish the landing instead of trading into it. Repeat-start minimum: 0 s; selection: normal selection.
- **Comet charge:** Twin blades cross at chest height for defense, then separate before the counter; a lifted knee distinguishes the starfall lunge. Counter: Stop attacking when the crossed blades settle into guard, bait the counter, and punish the landing instead of trading into it. Repeat-start minimum: 7 s; selection: normal selection.
- **Starlight parry:** Twin blades cross at chest height for defense, then separate before the counter; a lifted knee distinguishes the starfall lunge. Counter: Stop attacking when the crossed blades settle into guard, bait the counter, and punish the landing instead of trading into it. Repeat-start minimum: 5 s; selection: after a visible guard bait.
- **Broken orbit:** Twin blades cross at chest height for defense, then separate before the counter; a lifted knee distinguishes the starfall lunge. The false preparation deals zero damage, retracts fully, and gives a fresh 0.65 s real-strike tell before contact. Counter: Stop attacking when the crossed blades settle into guard, bait the counter, and punish the landing instead of trading into it. Repeat-start minimum: 8 s; selection: normal selection.
- **Falling constellation:** Twin blades cross at chest height for defense, then separate before the counter; a lifted knee distinguishes the starfall lunge. The common unblockable floor outline stays visible until the committed impact. Counter: Stop attacking when the crossed blades settle into guard, bait the counter, and punish the landing instead of trading into it. Repeat-start minimum: 999 s; selection: once below 25% HP.
- **Fourfold orbit:** Twin blades cross at chest height for defense, then separate before the counter; a lifted knee distinguishes the starfall lunge. Each contact is separated by a visible reset; the last contact is followed by a guaranteed recovery. Counter: Do not punish the first miss as the end of the chain; evade the last lane and take the full final recovery. Repeat-start minimum: 10 s; selection: phase two and later.
- **Starfall cross:** Twin blades cross at chest height for defense, then separate before the counter; a lifted knee distinguishes the starfall lunge. Two distinct ground shapes identify the sequence; the second gains a new tell of at least 0.65 s. Counter: Cross into the first spent zone only after its contact, then punish the second zone's final recovery. Repeat-start minimum: 13 s; selection: phase two and later.
- **Falling star:** Twin blades cross at chest height for defense, then separate before the counter; a lifted knee distinguishes the starfall lunge. Landing direction locks before descent and the marked boundary remains visible from mounted height. Counter: Leave the fixed landing mark sideways; attack the grounded recovery instead of chasing the ascent. Repeat-start minimum: 15 s; selection: phase two and later; only after a validated takeoff clearance.

**Behavior:** Answer repeated frontal light attacks with a visible guard and delayed counter; alternate short footwork with a fixed-lane lunge. Only one boss action owns damaging contacts at a time; phased transitions and postures are explicit states, not overlapping damage sources. Keep original optionality and shard prerequisites; no forced equipment loot, payment, or new mandatory revelation is introduced.

**Additional counters:** Stop attacking when the crossed blades settle into guard, bait the counter, and punish the landing instead of trading into it. Posture break is 1.4 s followed by three seconds of break immunity; never cancel a protected phase transition. Frost on a boss grants +8% incoming Impact for four seconds and does not slow the boss or its animation.

**Proposed phases:**

- **Read the ground (100–60% HP):** Teach ordinary attack, special, and a single rush with generous recoveries; suppress the extended pressure chain and signature.
- **Contested ground (60–25% HP):** After a 1.8 s protected transition with zero damage, enable the authored pressure chain and signature. Keep every listed damage budget unchanged.
- **Last commitment (25–0% HP):** Permit the named desperation once, then return to phase-two selection with a long final recovery. Do not add a hidden global speed or damage multiplier.

**Onyx:** Plains support is allowed after a mounted-target audit; Vaelith receives no undocumented anti-dragon immunity. Preserve player-controller attribution for Onyx attacks and status ticks; current boss code rejects other instigators. Neither Onyx nor Dani dies in the intended hopeful ending; no encounter requires a sacrificial dragon move. TTK uses Dani alone. The +15% total DPS sensitivity example shows possible Onyx support without making it a mandatory part of the base HP calculation.

**Reward class:** `Bounty.OptionalBoss` — first eligible defeat, once per existing encounter progress ID. Retain the existing shard pickup/gate lifecycle; the bounty cannot duplicate native reward callbacks. Equipment theming is a reward-matrix proposal, not automatic boss loot.

**Analytical fight-time target:** 37 base Physical × 1.12 reinforcement × 1.10 attribute scale × 100/(100+25) × 1 actions/s × 0.85 hit rate × 0.56 opportunity = **17.36 DPS**; 1850 HP gives **106.6 s**. With illustrative 15% added Onyx DPS: 92.7 s. This is a calculation, not a playtest.

**Proposed guard:** {"physical_reduction_percent": 55, "elemental_reduction_percent": 20, "scope": "Only an authored, raised and facing guard state; never passive because the mesh looks armored.", "migration": "Replace or explicitly reconcile native .43 and Revenant .64 rules before enabling DEF. Do not stack old hidden mitigation with new ratings by accident."}

**Implementation hooks:** Define enemy stats and typed damage without changing live values until health-scale reconciliation is accepted. Replace native phase multipliers with the selected authored contract; never apply native and proposed multipliers together. Bind every proposed action to a compatible clip, damage notify, guard/parry rule, hit region, and tested recovery. Author the extended sequence rows for regional Paragon bosses before claiming the proposed three-phase moves exist. Preserve encounter victory IDs, campaign locks, and idempotent reward/restore behavior.

**Asset hooks:**

- **existing referenced mesh:** /Game/Scaleborn/Bosses/Vaelith/SK_Vaelith
- **existing recipe:** {"script": "Scripts/prepare_boss_animations.py", "kind": "generated original-seven boss preparation; source recipe is not proof of current cooked availability"}
- **reuse first:** Existing attacks, phase, hit and death clips; author additional contact choreography only after validating this recipe and cooked package.
- **needs validation or authoring:** phase transition and new sequence timing; readable tell VFX at ordinary and mounted camera heights; distinct attack/impact/roar audio; safe recovery, large-body hit regions, and final-hit camera framing
- **human asset request:** No blanket replacement-model request. Supply licensed missing original sources only after package inventory; approve or commission choreography/audio for gaps that the existing pack cannot cover.

**Source:** [Source/Scaleborn/ScalebornWorldBoss.cpp:84](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornWorldBoss.cpp#L84) · [Source/Scaleborn/ScalebornWorldBoss.cpp:357](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornWorldBoss.cpp#L357-L414) · [Source/Scaleborn/ScalebornWorldBoss.cpp:1181](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornWorldBoss.cpp#L1181-L1202) · [Source/Scaleborn/ScalebornSiegeSites.cpp:289](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornSiegeSites.cpp#L289)

### Bloodfrost Revenant

**ID:** `Oath.Keep` · **Classification:** shard guardian · **Name status:** existing source name.

The Bloodfrost Revenant combines runeblade pressure with a shielded advance and a widening frost ring. Its proposed failed-defense history supports the keep's human aftermath, while the Rime Warden remains a separate prerequisite and this encounter alone holds the keep shard.

**Description status:** combat proposal with world-bible motives explicitly remaining proposed.

**Current source:** `EScalebornBoss::Revenant` at Upper keep after Frostbound Undercroft; raw HP 750.0; mesh `/Game/Scaleborn/Bosses/Revenant/SK_Revenant`.
**Native configured strikes:** Attack: Runeblade cleave = 118 raw, impact at 0.48 of loaded clip; Special: Bloodfrost ring = 180 raw, impact at 0.6 of loaded clip; FollowUp: Runeblade return = 98 raw, impact at 0.52 of loaded clip; Rush: Shield march = 118 raw, impact at 0.63 of loaded clip; Counter: Runic riposte = 119 raw, impact at 0.49 of loaded clip; FeintStrike: False cleave = 147 raw, impact at 0.58 of loaded clip; Desperation: Shattering frost = 223 raw, impact at 0.69 of loaded clip.
**Native phase timing:** 46% HP enters phase two; supported super at 34%; desperation at 24%. Ordinary phase-two strike damage ×1.20, selected strike animation rate ×1.15. These native values are **not** multipliers on the proposal.

**Native extended data:** March of the broken keep, raw step damage [79.04, 74.88, 108.16, 124.8]; Glacial wake, raw zones [128.0, 158.0] ×1.20; Rimebreaker 153; Winter's dominion, raw steps [160.0, 218.0]. Actual seconds depend on loaded clips and were not measured.

**Proposed stats:** HP **2400**, DEF **42**, WARD **28**, posture **225**. Resistance ratings: Fire 0, Frost 45, Storm 0, Arcane 0, Venom 0, Corruption 15. Physical uses DEF alone.

| Proposed action | Raw typed damage / whole action | Impact | Windup / active / recovery (s) | Contacts | Block / parry | Buildup |
| --- | --- | ---: | --- | ---: | --- | --- |
| Runeblade cleave | 45 Physical + 15 Frost | 25 | 0.78 / 0.18 / 0.9 | 1 | Yes / Yes | Frost 18 |
| Bloodfrost ring | 49 Physical + 33 Frost | 38 | 1.25 / 0.25 / 1.2 | 1 | No / No | Frost 28 |
| Runeblade return | 38 Physical + 12 Frost | 20 | 0.65 / 0.18 / 0.85 | 1 | Yes / Yes | Frost 15 |
| Shield march | 50 Physical + 17 Frost | 32 | 1.05 / 0.18 / 1.15 | 1 | Yes / Yes | Frost 20 |
| Runic riposte | 46 Physical + 16 Frost | 28 | 0.72 / 0.18 / 1 | 1 | Yes / Yes | Frost 18 |
| False cleave | 53 Physical + 18 Frost | 30 | 1.12 / 0.18 / 1.1 | 1 | Yes / Yes | Frost 22 |
| Shattering frost | 55 Physical + 37 Frost | 48 | 1.65 / 0.25 / 1.65 | 1 | No / No | Frost 35 |
| March of the broken keep | 60 Physical + 20 Frost | 42 | 1 / 1.45 / 1.5 | 4 | Yes / Yes | Frost 28 |
| Glacial wake | 45 Physical + 37 Frost | 42 | 1.35 / 0.75 / 1.5 | 2 | No / No | Frost 32 |

**Tells and counters:**

- **Runeblade cleave:** Runes travel from hilt to tip before the cut; a shield plant and outward floor frost precede the ring. Counter: Use the side path around the guard, leave the fixed frost ring, and commit a heavy only during the recovery or posture break. Repeat-start minimum: 0 s; selection: normal selection.
- **Bloodfrost ring:** Runes travel from hilt to tip before the cut; a shield plant and outward floor frost precede the ring. The common unblockable floor outline stays visible until the committed impact. Counter: Use the side path around the guard, leave the fixed frost ring, and commit a heavy only during the recovery or posture break. Repeat-start minimum: 6 s; selection: normal selection.
- **Runeblade return:** Runes travel from hilt to tip before the cut; a shield plant and outward floor frost precede the ring. Counter: Use the side path around the guard, leave the fixed frost ring, and commit a heavy only during the recovery or posture break. Repeat-start minimum: 0 s; selection: normal selection.
- **Shield march:** Runes travel from hilt to tip before the cut; a shield plant and outward floor frost precede the ring. Counter: Use the side path around the guard, leave the fixed frost ring, and commit a heavy only during the recovery or posture break. Repeat-start minimum: 7 s; selection: normal selection.
- **Runic riposte:** Runes travel from hilt to tip before the cut; a shield plant and outward floor frost precede the ring. Counter: Use the side path around the guard, leave the fixed frost ring, and commit a heavy only during the recovery or posture break. Repeat-start minimum: 5 s; selection: after a visible guard bait.
- **False cleave:** Runes travel from hilt to tip before the cut; a shield plant and outward floor frost precede the ring. The false preparation deals zero damage, retracts fully, and gives a fresh 0.65 s real-strike tell before contact. Counter: Use the side path around the guard, leave the fixed frost ring, and commit a heavy only during the recovery or posture break. Repeat-start minimum: 8 s; selection: normal selection.
- **Shattering frost:** Runes travel from hilt to tip before the cut; a shield plant and outward floor frost precede the ring. The common unblockable floor outline stays visible until the committed impact. Counter: Use the side path around the guard, leave the fixed frost ring, and commit a heavy only during the recovery or posture break. Repeat-start minimum: 999 s; selection: once below 25% HP.
- **March of the broken keep:** Runes travel from hilt to tip before the cut; a shield plant and outward floor frost precede the ring. Each contact is separated by a visible reset; the last contact is followed by a guaranteed recovery. Counter: Do not punish the first miss as the end of the chain; evade the last lane and take the full final recovery. Repeat-start minimum: 10 s; selection: phase two and later.
- **Glacial wake:** Runes travel from hilt to tip before the cut; a shield plant and outward floor frost precede the ring. Two distinct ground shapes identify the sequence; the second gains a new tell of at least 0.65 s. Counter: Cross into the first spent zone only after its contact, then punish the second zone's final recovery. Repeat-start minimum: 13 s; selection: phase two and later.

**Behavior:** Control a frontal lane, then expose a flank during the frost ring recovery; a shield march must stop turning once committed. Only one boss action owns damaging contacts at a time; phased transitions and postures are explicit states, not overlapping damage sources. Keep original optionality and shard prerequisites; no forced equipment loot, payment, or new mandatory revelation is introduced.

**Additional counters:** Use the side path around the guard, leave the fixed frost ring, and commit a heavy only during the recovery or posture break. Posture break is 1.4 s followed by three seconds of break immunity; never cancel a protected phase transition. Frost on a boss grants +8% incoming Impact for four seconds and does not slow the boss or its animation.

**Proposed phases:**

- **Read the ground (100–60% HP):** Teach ordinary attack, special, and a single rush with generous recoveries; suppress the extended pressure chain and signature.
- **Contested ground (60–25% HP):** After a 1.8 s protected transition with zero damage, enable the authored pressure chain and signature. Keep every listed damage budget unchanged.
- **Last commitment (25–0% HP):** Permit the named desperation once, then return to phase-two selection with a long final recovery. Do not add a hidden global speed or damage multiplier.

**Onyx:** Use only validated keep-yard space for Onyx; Dani can complete the guardian without a dragon passing through the undercroft. Preserve player-controller attribution for Onyx attacks and status ticks; current boss code rejects other instigators. Neither Onyx nor Dani dies in the intended hopeful ending; no encounter requires a sacrificial dragon move. TTK uses Dani alone. The +15% total DPS sensitivity example shows possible Onyx support without making it a mandatory part of the base HP calculation.

**Reward class:** `Bounty.ShardGuardian` — first eligible defeat, once per existing encounter progress ID. Retain the existing shard pickup/gate lifecycle; the bounty cannot duplicate native reward callbacks. Equipment theming is a reward-matrix proposal, not automatic boss loot.

**Analytical fight-time target:** 44 base Physical × 1.18 reinforcement × 1.16 attribute scale × 100/(100+42) × 1 actions/s × 0.85 hit rate × 0.57 opportunity = **20.55 DPS**; 2400 HP gives **116.8 s**. With illustrative 15% added Onyx DPS: 101.6 s. This is a calculation, not a playtest.

**Proposed guard:** {"physical_reduction_percent": 55, "elemental_reduction_percent": 20, "scope": "Only an authored, raised and facing guard state; never passive because the mesh looks armored.", "migration": "Replace or explicitly reconcile native .43 and Revenant .64 rules before enabling DEF. Do not stack old hidden mitigation with new ratings by accident."}

**Implementation hooks:** Define enemy stats and typed damage without changing live values until health-scale reconciliation is accepted. Replace native phase multipliers with the selected authored contract; never apply native and proposed multipliers together. Bind every proposed action to a compatible clip, damage notify, guard/parry rule, hit region, and tested recovery. Author the extended sequence rows for regional Paragon bosses before claiming the proposed three-phase moves exist. Preserve encounter victory IDs, campaign locks, and idempotent reward/restore behavior.

**Asset hooks:**

- **existing referenced mesh:** /Game/Scaleborn/Bosses/Revenant/SK_Revenant
- **existing recipe:** {"script": "Scripts/prepare_boss_animations.py", "kind": "generated original-seven boss preparation; source recipe is not proof of current cooked availability"}
- **reuse first:** Existing attacks, phase, hit and death clips; author additional contact choreography only after validating this recipe and cooked package.
- **needs validation or authoring:** phase transition and new sequence timing; readable tell VFX at ordinary and mounted camera heights; distinct attack/impact/roar audio; safe recovery, large-body hit regions, and final-hit camera framing
- **human asset request:** No blanket replacement-model request. Supply licensed missing original sources only after package inventory; approve or commission choreography/audio for gaps that the existing pack cannot cover.

**Source:** [Source/Scaleborn/ScalebornWorldBoss.cpp:90](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornWorldBoss.cpp#L90) · [Source/Scaleborn/ScalebornWorldBoss.cpp:357](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornWorldBoss.cpp#L357-L414) · [Source/Scaleborn/ScalebornWorldBoss.cpp:1181](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornWorldBoss.cpp#L1181-L1202) · [Source/Scaleborn/ScalebornSiegeSites.cpp:289](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornSiegeSites.cpp#L289)

### Demonic Spider

**ID:** `Oath.Cave` · **Classification:** shard guardian · **Name status:** existing source name.

The Demonic Spider protects its nest with pincer lanes, a distinct bite, and committed pounces. The bible proposes a lost cargo crate within an expanding brood's territory, with the cave shard recovered after this existing guardian falls.

**Description status:** combat proposal with world-bible motives explicitly remaining proposed.

**Current source:** `EScalebornBoss::Spider` at Dragon Cave arena and Citadel approach; raw HP 525.0; mesh `/Game/Scaleborn/Bosses/Spider/SK_Spider`.
**Native configured strikes:** Attack: Pincer strike = 103 raw, impact at 0.48 of loaded clip; Special: Venom pounce = 146 raw, impact at 0.6 of loaded clip; FollowUp: Claw rake = 84 raw, impact at 0.52 of loaded clip; Rush: Venom rush = 104 raw, impact at 0.63 of loaded clip; Counter: Pincer snap = 104 raw, impact at 0.49 of loaded clip; FeintStrike: False lunge = 132 raw, impact at 0.58 of loaded clip; Desperation: Broodquake = 198 raw, impact at 0.69 of loaded clip; Bite: Fang bite = 52 raw, impact at 0.57 of loaded clip.
**Native phase timing:** 46% HP enters phase two; supported super at 34%; desperation at 24%. Ordinary phase-two strike damage ×1.20, selected strike animation rate ×1.15. These native values are **not** multipliers on the proposal.

**Native extended data:** Broodmother's frenzy, raw step damage [78.28, 74.16, 107.12, 123.6]; Venom fork, raw zones [113.0, 136.0] ×1.20; Webquake 142; Venom bloom, raw steps [143.0, 194.0]. Actual seconds depend on loaded clips and were not measured.

**Proposed stats:** HP **1800**, DEF **15**, WARD **14**, posture **190**. Resistance ratings: Fire 0, Frost 0, Storm 0, Arcane 0, Venom 45, Corruption 10. Physical uses DEF alone.

| Proposed action | Raw typed damage / whole action | Impact | Windup / active / recovery (s) | Contacts | Block / parry | Buildup |
| --- | --- | ---: | --- | ---: | --- | --- |
| Pincer strike | 39 Physical + 13 Venom | 25 | 0.78 / 0.18 / 0.9 | 1 | Yes / Yes | Venom 18 |
| Venom pounce | 43 Physical + 29 Venom | 38 | 1.25 / 0.25 / 1.2 | 1 | No / No | Venom 28 |
| Claw rake | 34 Physical + 11 Venom | 20 | 0.65 / 0.18 / 0.85 | 1 | Yes / Yes | Venom 15 |
| Venom rush | 46 Physical + 15 Venom | 32 | 1.05 / 0.18 / 1.15 | 1 | Yes / Yes | Venom 20 |
| Pincer snap | 40 Physical + 13 Venom | 28 | 0.72 / 0.18 / 1 | 1 | Yes / Yes | Venom 18 |
| False lunge | 47 Physical + 16 Venom | 30 | 1.12 / 0.18 / 1.1 | 1 | Yes / Yes | Venom 22 |
| Broodquake | 52 Physical + 34 Venom | 48 | 1.65 / 0.25 / 1.65 | 1 | No / No | Venom 35 |
| Fang bite | 34 Physical + 14 Venom | 24 | 0.8 / 0.16 / 1 | 1 | Yes / No | Venom 25 |
| Broodmother's frenzy | 60 Physical + 20 Venom | 42 | 1 / 1.45 / 1.5 | 4 | Yes / Yes | Venom 28 |
| Venom fork | 45 Physical + 37 Venom | 42 | 1.35 / 0.75 / 1.5 | 2 | No / No | Venom 32 |

**Tells and counters:**

- **Pincer strike:** Front legs rise for a pincer attack, while the abdomen settles low before a pounce; clicking increases before a venom contact. Counter: Watch the raised front legs, leave the landing mark sideways, and strike the exposed flank before it resets. Repeat-start minimum: 0 s; selection: normal selection.
- **Venom pounce:** Front legs rise for a pincer attack, while the abdomen settles low before a pounce; clicking increases before a venom contact. The common unblockable floor outline stays visible until the committed impact. Counter: Watch the raised front legs, leave the landing mark sideways, and strike the exposed flank before it resets. Repeat-start minimum: 6 s; selection: normal selection.
- **Claw rake:** Front legs rise for a pincer attack, while the abdomen settles low before a pounce; clicking increases before a venom contact. Counter: Watch the raised front legs, leave the landing mark sideways, and strike the exposed flank before it resets. Repeat-start minimum: 0 s; selection: normal selection.
- **Venom rush:** Front legs rise for a pincer attack, while the abdomen settles low before a pounce; clicking increases before a venom contact. Counter: Watch the raised front legs, leave the landing mark sideways, and strike the exposed flank before it resets. Repeat-start minimum: 7 s; selection: normal selection.
- **Pincer snap:** Front legs rise for a pincer attack, while the abdomen settles low before a pounce; clicking increases before a venom contact. Counter: Watch the raised front legs, leave the landing mark sideways, and strike the exposed flank before it resets. Repeat-start minimum: 5 s; selection: after a visible guard bait.
- **False lunge:** Front legs rise for a pincer attack, while the abdomen settles low before a pounce; clicking increases before a venom contact. The false preparation deals zero damage, retracts fully, and gives a fresh 0.65 s real-strike tell before contact. Counter: Watch the raised front legs, leave the landing mark sideways, and strike the exposed flank before it resets. Repeat-start minimum: 8 s; selection: normal selection.
- **Broodquake:** Front legs rise for a pincer attack, while the abdomen settles low before a pounce; clicking increases before a venom contact. The common unblockable floor outline stays visible until the committed impact. Counter: Watch the raised front legs, leave the landing mark sideways, and strike the exposed flank before it resets. Repeat-start minimum: 999 s; selection: once below 25% HP.
- **Fang bite:** The head withdraws and both fangs separate before the bite. Counter: Evade sideways after the head commits; punish the withdrawn head recovery. Repeat-start minimum: 5 s; selection: normal selection.
- **Broodmother's frenzy:** Front legs rise for a pincer attack, while the abdomen settles low before a pounce; clicking increases before a venom contact. Each contact is separated by a visible reset; the last contact is followed by a guaranteed recovery. Counter: Do not punish the first miss as the end of the chain; evade the last lane and take the full final recovery. Repeat-start minimum: 10 s; selection: phase two and later.
- **Venom fork:** Front legs rise for a pincer attack, while the abdomen settles low before a pounce; clicking increases before a venom contact. Two distinct ground shapes identify the sequence; the second gains a new tell of at least 0.65 s. Counter: Cross into the first spent zone only after its contact, then punish the second zone's final recovery. Repeat-start minimum: 13 s; selection: phase two and later.

**Behavior:** Keep the player between readable pincer lanes, then pause after a pounce; web dressing is visual unless an explicitly authored collision or movement rule is added later. Only one boss action owns damaging contacts at a time; phased transitions and postures are explicit states, not overlapping damage sources. Keep original optionality and shard prerequisites; no forced equipment loot, payment, or new mandatory revelation is introduced.

**Additional counters:** Watch the raised front legs, leave the landing mark sideways, and strike the exposed flank before it resets. Posture break is 1.4 s followed by three seconds of break immunity; never cancel a protected phase transition. Frost on a boss grants +8% incoming Impact for four seconds and does not slow the boss or its animation.

**Proposed phases:**

- **Read the ground (100–60% HP):** Teach ordinary attack, special, and a single rush with generous recoveries; suppress the extended pressure chain and signature.
- **Contested ground (60–25% HP):** After a 1.8 s protected transition with zero damage, enable the authored pressure chain and signature. Keep every listed damage budget unchanged.
- **Last commitment (25–0% HP):** Permit the named desperation once, then return to phase-two selection with a long final recovery. Do not add a hidden global speed or damage multiplier.

**Onyx:** Dani-first encounter; permit only ground support where the actual cave capsule and camera fit. No forced aerial mode or dragon shrinking. Preserve player-controller attribution for Onyx attacks and status ticks; current boss code rejects other instigators. Neither Onyx nor Dani dies in the intended hopeful ending; no encounter requires a sacrificial dragon move. TTK uses Dani alone. The +15% total DPS sensitivity example shows possible Onyx support without making it a mandatory part of the base HP calculation.

**Reward class:** `Bounty.ShardGuardian` — first eligible defeat, once per existing encounter progress ID. Retain the existing shard pickup/gate lifecycle; the bounty cannot duplicate native reward callbacks. Equipment theming is a reward-matrix proposal, not automatic boss loot.

**Analytical fight-time target:** 36 base Physical × 1.06 reinforcement × 1.10 attribute scale × 100/(100+15) × 1 actions/s × 0.85 hit rate × 0.57 opportunity = **17.68 DPS**; 1800 HP gives **101.8 s**. With illustrative 15% added Onyx DPS: 88.5 s. This is a calculation, not a playtest.

**Proposed guard:** {"physical_reduction_percent": 40, "elemental_reduction_percent": 20, "scope": "Only an authored, raised and facing guard state; never passive because the mesh looks armored.", "migration": "Replace or explicitly reconcile native .43 and Revenant .64 rules before enabling DEF. Do not stack old hidden mitigation with new ratings by accident."}

**Implementation hooks:** Define enemy stats and typed damage without changing live values until health-scale reconciliation is accepted. Replace native phase multipliers with the selected authored contract; never apply native and proposed multipliers together. Bind every proposed action to a compatible clip, damage notify, guard/parry rule, hit region, and tested recovery. Author the extended sequence rows for regional Paragon bosses before claiming the proposed three-phase moves exist. Preserve encounter victory IDs, campaign locks, and idempotent reward/restore behavior.

**Asset hooks:**

- **existing referenced mesh:** /Game/Scaleborn/Bosses/Spider/SK_Spider
- **existing recipe:** {"script": "Scripts/prepare_boss_animations.py", "kind": "generated original-seven boss preparation; source recipe is not proof of current cooked availability"}
- **reuse first:** Existing attacks, phase, hit and death clips; author additional contact choreography only after validating this recipe and cooked package.
- **needs validation or authoring:** phase transition and new sequence timing; readable tell VFX at ordinary and mounted camera heights; distinct attack/impact/roar audio; safe recovery, large-body hit regions, and final-hit camera framing
- **human asset request:** No blanket replacement-model request. Supply licensed missing original sources only after package inventory; approve or commission choreography/audio for gaps that the existing pack cannot cover.

**Source:** [Source/Scaleborn/ScalebornWorldBoss.cpp:96](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornWorldBoss.cpp#L96) · [Source/Scaleborn/ScalebornWorldBoss.cpp:357](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornWorldBoss.cpp#L357-L414) · [Source/Scaleborn/ScalebornWorldBoss.cpp:1181](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornWorldBoss.cpp#L1181-L1202) · [Source/Scaleborn/ScalebornSiegeSites.cpp:289](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornSiegeSites.cpp#L289)

### Infernal Dragon Demon

**ID:** `Oath.Volcano` · **Classification:** shard guardian · **Name status:** existing source name.

The Infernal Dragon Demon combines close cleaves, wing charges, and committed aerial dives around volcanic ground. The proposed story connects its freedom to the harm suffered by working settlements, while its fifth shard restores Shattered Oath without another component or fee.

**Description status:** combat proposal with world-bible motives explicitly remaining proposed.

**Current source:** `EScalebornBoss::Infernal` at Volcanic guardian arena; raw HP 850.0; mesh `/Game/Scaleborn/Bosses/Infernal/SK_Infernal`.
**Native configured strikes:** Attack: Infernal cleave = 129 raw, impact at 0.48 of loaded clip; Special: Wingfire dive = 208 raw, impact at 0.6 of loaded clip; FollowUp: Ember backslash = 111 raw, impact at 0.52 of loaded clip; Rush: Wing charge = 121 raw, impact at 0.63 of loaded clip; Counter: Ashen reprisal = 131 raw, impact at 0.49 of loaded clip; FeintStrike: False wingbeat = 157 raw, impact at 0.58 of loaded clip; Desperation: Infernal cataclysm = 249 raw, impact at 0.69 of loaded clip.
**Native phase timing:** 46% HP enters phase two; supported super at 34%; desperation at 24%. Ordinary phase-two strike damage ×1.20, selected strike animation rate ×1.15. These native values are **not** multipliers on the proposal.

**Native extended data:** Cinderstorm chain, raw step damage [87.4, 82.8, 119.6, 138.0]; Wingfire crosswind, raw zones [147.0, 176.0] ×1.20; Furnace cleave 164; Heart of the caldera, raw steps [172.0, 231.0]. Actual seconds depend on loaded clips and were not measured.

**Proposed stats:** HP **3100**, DEF **38**, WARD **30**, posture **240**. Resistance ratings: Fire 55, Frost 0, Storm 0, Arcane 0, Venom 0, Corruption 20. Physical uses DEF alone.

| Proposed action | Raw typed damage / whole action | Impact | Windup / active / recovery (s) | Contacts | Block / parry | Buildup |
| --- | --- | ---: | --- | ---: | --- | --- |
| Infernal cleave | 51 Physical + 17 Fire | 25 | 0.78 / 0.18 / 0.9 | 1 | Yes / Yes | Burn 18 |
| Wingfire dive | 54 Physical + 36 Fire | 38 | 1.25 / 0.25 / 1.2 | 1 | No / No | Burn 28 |
| Ember backslash | 41 Physical + 14 Fire | 20 | 0.65 / 0.18 / 0.85 | 1 | Yes / Yes | Burn 15 |
| Wing charge | 56 Physical + 18 Fire | 32 | 1.05 / 0.18 / 1.15 | 1 | Yes / Yes | Burn 20 |
| Ashen reprisal | 50 Physical + 16 Fire | 28 | 0.72 / 0.18 / 1 | 1 | Yes / Yes | Burn 18 |
| False wingbeat | 58 Physical + 19 Fire | 30 | 1.12 / 0.18 / 1.1 | 1 | Yes / Yes | Burn 22 |
| Infernal cataclysm | 57 Physical + 38 Fire | 48 | 1.65 / 0.25 / 1.65 | 1 | No / No | Burn 35 |
| Cinderstorm chain | 68 Physical + 22 Fire | 42 | 1 / 1.45 / 1.5 | 4 | Yes / Yes | Burn 28 |
| Wingfire crosswind | 50 Physical + 40 Fire | 42 | 1.35 / 0.75 / 1.5 | 2 | No / No | Burn 32 |
| Hellfire plunge | 53 Physical + 35 Fire | 40 | 1.5 / 0.25 / 1.65 | 1 | No / No | Burn 28 |

**Tells and counters:**

- **Infernal cleave:** Wings flare and the chest brightens before takeoff; the ground landing outline fixes before the dive begins. Counter: Evade across the fixed wing-charge lane, use terrain that actually blocks the attack, and punish the long landing recovery. Repeat-start minimum: 0 s; selection: normal selection.
- **Wingfire dive:** Wings flare and the chest brightens before takeoff; the ground landing outline fixes before the dive begins. The common unblockable floor outline stays visible until the committed impact. Counter: Evade across the fixed wing-charge lane, use terrain that actually blocks the attack, and punish the long landing recovery. Repeat-start minimum: 6 s; selection: normal selection.
- **Ember backslash:** Wings flare and the chest brightens before takeoff; the ground landing outline fixes before the dive begins. Counter: Evade across the fixed wing-charge lane, use terrain that actually blocks the attack, and punish the long landing recovery. Repeat-start minimum: 0 s; selection: normal selection.
- **Wing charge:** Wings flare and the chest brightens before takeoff; the ground landing outline fixes before the dive begins. Counter: Evade across the fixed wing-charge lane, use terrain that actually blocks the attack, and punish the long landing recovery. Repeat-start minimum: 7 s; selection: normal selection.
- **Ashen reprisal:** Wings flare and the chest brightens before takeoff; the ground landing outline fixes before the dive begins. Counter: Evade across the fixed wing-charge lane, use terrain that actually blocks the attack, and punish the long landing recovery. Repeat-start minimum: 5 s; selection: after a visible guard bait.
- **False wingbeat:** Wings flare and the chest brightens before takeoff; the ground landing outline fixes before the dive begins. The false preparation deals zero damage, retracts fully, and gives a fresh 0.65 s real-strike tell before contact. Counter: Evade across the fixed wing-charge lane, use terrain that actually blocks the attack, and punish the long landing recovery. Repeat-start minimum: 8 s; selection: normal selection.
- **Infernal cataclysm:** Wings flare and the chest brightens before takeoff; the ground landing outline fixes before the dive begins. The common unblockable floor outline stays visible until the committed impact. Counter: Evade across the fixed wing-charge lane, use terrain that actually blocks the attack, and punish the long landing recovery. Repeat-start minimum: 999 s; selection: once below 25% HP.
- **Cinderstorm chain:** Wings flare and the chest brightens before takeoff; the ground landing outline fixes before the dive begins. Each contact is separated by a visible reset; the last contact is followed by a guaranteed recovery. Counter: Do not punish the first miss as the end of the chain; evade the last lane and take the full final recovery. Repeat-start minimum: 10 s; selection: phase two and later.
- **Wingfire crosswind:** Wings flare and the chest brightens before takeoff; the ground landing outline fixes before the dive begins. Two distinct ground shapes identify the sequence; the second gains a new tell of at least 0.65 s. Counter: Cross into the first spent zone only after its contact, then punish the second zone's final recovery. Repeat-start minimum: 13 s; selection: phase two and later.
- **Hellfire plunge:** Wings flare and the chest brightens before takeoff; the ground landing outline fixes before the dive begins. Landing direction locks before descent and the marked boundary remains visible from mounted height. Counter: Leave the fixed landing mark sideways; attack the grounded recovery instead of chasing the ascent. Repeat-start minimum: 15 s; selection: phase two and later; only after a validated takeoff clearance.

**Behavior:** Rotate between ground pressure and a bounded aerial commitment; keep a safe lane visible during every flame area attack. Only one boss action owns damaging contacts at a time; phased transitions and postures are explicit states, not overlapping damage sources. Keep original optionality and shard prerequisites; no forced equipment loot, payment, or new mandatory revelation is introduced.

**Additional counters:** Evade across the fixed wing-charge lane, use terrain that actually blocks the attack, and punish the long landing recovery. Posture break is 1.4 s followed by three seconds of break immunity; never cancel a protected phase transition. Frost on a boss grants +8% incoming Impact for four seconds and does not slow the boss or its animation.

**Proposed phases:**

- **Read the ground (100–60% HP):** Teach ordinary attack, special, and a single rush with generous recoveries; suppress the extended pressure chain and signature.
- **Contested ground (60–25% HP):** After a 1.8 s protected transition with zero damage, enable the authored pressure chain and signature. Keep every listed damage budget unchanged.
- **Last commitment (25–0% HP):** Permit the named desperation once, then return to phase-two selection with a long final recovery. Do not add a hidden global speed or damage multiplier.

**Onyx:** Explicit ground and aerial participation with player-owned damage attribution; fire resistance encourages physical attacks without making Onyx useless or disposable. Preserve player-controller attribution for Onyx attacks and status ticks; current boss code rejects other instigators. Neither Onyx nor Dani dies in the intended hopeful ending; no encounter requires a sacrificial dragon move. TTK uses Dani alone. The +15% total DPS sensitivity example shows possible Onyx support without making it a mandatory part of the base HP calculation.

**Reward class:** `Bounty.ShardGuardian` — first eligible defeat, once per existing encounter progress ID. Retain the existing shard pickup/gate lifecycle; the bounty cannot duplicate native reward callbacks. Equipment theming is a reward-matrix proposal, not automatic boss loot.

**Analytical fight-time target:** 52 base Physical × 1.24 reinforcement × 1.20 attribute scale × 100/(100+38) × 1 actions/s × 0.85 hit rate × 0.57 opportunity = **27.17 DPS**; 3100 HP gives **114.1 s**. With illustrative 15% added Onyx DPS: 99.2 s. This is a calculation, not a playtest.

**Proposed guard:** {"physical_reduction_percent": 40, "elemental_reduction_percent": 20, "scope": "Only an authored, raised and facing guard state; never passive because the mesh looks armored.", "migration": "Replace or explicitly reconcile native .43 and Revenant .64 rules before enabling DEF. Do not stack old hidden mitigation with new ratings by accident."}

**Implementation hooks:** Define enemy stats and typed damage without changing live values until health-scale reconciliation is accepted. Replace native phase multipliers with the selected authored contract; never apply native and proposed multipliers together. Bind every proposed action to a compatible clip, damage notify, guard/parry rule, hit region, and tested recovery. Author the extended sequence rows for regional Paragon bosses before claiming the proposed three-phase moves exist. Preserve encounter victory IDs, campaign locks, and idempotent reward/restore behavior.

**Asset hooks:**

- **existing referenced mesh:** /Game/Scaleborn/Bosses/Infernal/SK_Infernal
- **existing recipe:** {"script": "Scripts/prepare_boss_animations.py", "kind": "generated original-seven boss preparation; source recipe is not proof of current cooked availability"}
- **reuse first:** Existing attacks, phase, hit and death clips; author additional contact choreography only after validating this recipe and cooked package.
- **needs validation or authoring:** phase transition and new sequence timing; readable tell VFX at ordinary and mounted camera heights; distinct attack/impact/roar audio; safe recovery, large-body hit regions, and final-hit camera framing
- **human asset request:** No blanket replacement-model request. Supply licensed missing original sources only after package inventory; approve or commission choreography/audio for gaps that the existing pack cannot cover.

**Source:** [Source/Scaleborn/ScalebornWorldBoss.cpp:102](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornWorldBoss.cpp#L102) · [Source/Scaleborn/ScalebornWorldBoss.cpp:357](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornWorldBoss.cpp#L357-L414) · [Source/Scaleborn/ScalebornWorldBoss.cpp:1181](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornWorldBoss.cpp#L1181-L1202) · [Source/Scaleborn/ScalebornSiegeSites.cpp:289](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornSiegeSites.cpp#L289)

### Briarbreaker

**ID:** `Boss.Briarbreaker` · **Classification:** optional boss · **Name status:** existing source name.

Briarbreaker uses axe hooks and false retreats to control a narrow road. The proposed biography makes him a road contractor profiting from repeated obstruction, while his defeat stays optional and awards no sword fragment.

**Description status:** combat proposal with world-bible motives explicitly remaining proposed.

**Current source:** `EScalebornBoss::Briarbreaker` at Fortress-side inland route (landmark inferred from placement); raw HP 620.0; mesh `/Game/Scaleborn/Bosses/Briarbreaker/SK_Briarbreaker`.
**Native configured strikes:** Attack: Axe hook = 84 raw, impact at 0.44 of loaded clip; Special: Thorn rush = 140 raw, impact at 0.63 of loaded clip; FollowUp: Cross cut = 94 raw, impact at 0.48 of loaded clip; Rush: Briar charge = 103 raw, impact at 0.6 of loaded clip; Counter: Axe reversal = 89 raw, impact at 0.48 of loaded clip; FeintStrike: False retreat = 112 raw, impact at 0.48 of loaded clip; Desperation: Riven ground = 148 raw, impact at 0.48 of loaded clip.
**Native phase timing:** 46% HP enters phase two; supported super at 34%; desperation at 24%. Ordinary phase-two strike damage ×1.20, selected strike animation rate ×1.15. These native values are **not** multipliers on the proposal.

**Native extended-data gap:** the declared 12-slot signature/sequence arrays contain only seven explicit rows; this profile uses a zero-initialized trailing row. Proposed extended moves below require authoring and are not current runtime behavior.

**Proposed stats:** HP **2050**, DEF **28**, WARD **10**, posture **210**. Resistance ratings: Fire 0, Frost 0, Storm 0, Arcane 0, Venom 15, Corruption 0. Physical uses DEF alone.

| Proposed action | Raw typed damage / whole action | Impact | Windup / active / recovery (s) | Contacts | Block / parry | Buildup |
| --- | --- | ---: | --- | ---: | --- | --- |
| Axe hook | 55 Physical | 25 | 0.78 / 0.18 / 0.9 | 1 | Yes / Yes | Bleed 18 |
| Thorn rush | 74 Physical | 38 | 1.25 / 0.25 / 1.2 | 1 | No / No | Bleed 28 |
| Cross cut | 47 Physical | 20 | 0.65 / 0.18 / 0.85 | 1 | Yes / Yes | Bleed 15 |
| Briar charge | 63 Physical | 32 | 1.05 / 0.18 / 1.15 | 1 | Yes / Yes | Bleed 20 |
| Axe reversal | 55 Physical | 28 | 0.72 / 0.18 / 1 | 1 | Yes / Yes | Bleed 18 |
| False retreat | 68 Physical | 30 | 1.12 / 0.18 / 1.1 | 1 | Yes / Yes | Bleed 22 |
| Riven ground | 88 Physical | 48 | 1.65 / 0.25 / 1.65 | 1 | No / No | Bleed 35 |
| Roadblock sequence | 80 Physical | 42 | 1 / 1.45 / 1.5 | 3 | Yes / Yes | Bleed 28 |
| Twin roadcuts | 82 Physical | 42 | 1.35 / 0.75 / 1.5 | 2 | No / No | Bleed 32 |

**Tells and counters:**

- **Axe hook:** The axe remains cocked during the retreat; a lowered shoulder and scraping foot announce the actual charge. Counter: Follow at walking distance, wait for the return cut, and attack after the charge misses its fixed lane. Repeat-start minimum: 0 s; selection: normal selection.
- **Thorn rush:** The axe remains cocked during the retreat; a lowered shoulder and scraping foot announce the actual charge. The common unblockable floor outline stays visible until the committed impact. Counter: Follow at walking distance, wait for the return cut, and attack after the charge misses its fixed lane. Repeat-start minimum: 6 s; selection: normal selection.
- **Cross cut:** The axe remains cocked during the retreat; a lowered shoulder and scraping foot announce the actual charge. Counter: Follow at walking distance, wait for the return cut, and attack after the charge misses its fixed lane. Repeat-start minimum: 0 s; selection: normal selection.
- **Briar charge:** The axe remains cocked during the retreat; a lowered shoulder and scraping foot announce the actual charge. Counter: Follow at walking distance, wait for the return cut, and attack after the charge misses its fixed lane. Repeat-start minimum: 7 s; selection: normal selection.
- **Axe reversal:** The axe remains cocked during the retreat; a lowered shoulder and scraping foot announce the actual charge. Counter: Follow at walking distance, wait for the return cut, and attack after the charge misses its fixed lane. Repeat-start minimum: 5 s; selection: after a visible guard bait.
- **False retreat:** The axe remains cocked during the retreat; a lowered shoulder and scraping foot announce the actual charge. The false preparation deals zero damage, retracts fully, and gives a fresh 0.65 s real-strike tell before contact. Counter: Follow at walking distance, wait for the return cut, and attack after the charge misses its fixed lane. Repeat-start minimum: 8 s; selection: normal selection.
- **Riven ground:** The axe remains cocked during the retreat; a lowered shoulder and scraping foot announce the actual charge. The common unblockable floor outline stays visible until the committed impact. Counter: Follow at walking distance, wait for the return cut, and attack after the charge misses its fixed lane. Repeat-start minimum: 999 s; selection: once below 25% HP.
- **Roadblock sequence:** The axe remains cocked during the retreat; a lowered shoulder and scraping foot announce the actual charge. Each contact is separated by a visible reset; the last contact is followed by a guaranteed recovery. Counter: Do not punish the first miss as the end of the chain; evade the last lane and take the full final recovery. Repeat-start minimum: 10 s; selection: phase two and later.
- **Twin roadcuts:** The axe remains cocked during the retreat; a lowered shoulder and scraping foot announce the actual charge. Two distinct ground shapes identify the sequence; the second gains a new tell of at least 0.65 s. Counter: Cross into the first spent zone only after its contact, then punish the second zone's final recovery. Repeat-start minimum: 13 s; selection: phase two and later.

**Behavior:** Offer a retreat that becomes a declared return cut, then use a short charge to retake the road; never spawn an invisible thorn wall. Only one boss action owns damaging contacts at a time; phased transitions and postures are explicit states, not overlapping damage sources. Keep original optionality and shard prerequisites; no forced equipment loot, payment, or new mandatory revelation is introduced.

**Additional counters:** Follow at walking distance, wait for the return cut, and attack after the charge misses its fixed lane. Posture break is 1.4 s followed by three seconds of break immunity; never cancel a protected phase transition. Frost on a boss grants +8% incoming Impact for four seconds and does not slow the boss or its animation.

**Proposed phases:**

- **Read the ground (100–60% HP):** Teach ordinary attack, special, and a single rush with generous recoveries; suppress the extended pressure chain and signature.
- **Contested ground (60–25% HP):** After a 1.8 s protected transition with zero damage, enable the authored pressure chain and signature. Keep every listed damage budget unchanged.
- **Last commitment (25–0% HP):** Permit the named desperation once, then return to phase-two selection with a long final recovery. Do not add a hidden global speed or damage multiplier.

**Onyx:** Optional ground flank support; authored road width must provide a safe dismount and camera space. Preserve player-controller attribution for Onyx attacks and status ticks; current boss code rejects other instigators. Neither Onyx nor Dani dies in the intended hopeful ending; no encounter requires a sacrificial dragon move. TTK uses Dani alone. The +15% total DPS sensitivity example shows possible Onyx support without making it a mandatory part of the base HP calculation.

**Reward class:** `Bounty.OptionalBoss` — first eligible defeat, once per existing encounter progress ID. Retain the existing shard pickup/gate lifecycle; the bounty cannot duplicate native reward callbacks. Equipment theming is a reward-matrix proposal, not automatic boss loot.

**Analytical fight-time target:** 40 base Physical × 1.12 reinforcement × 1.12 attribute scale × 100/(100+28) × 1 actions/s × 0.85 hit rate × 0.57 opportunity = **18.99 DPS**; 2050 HP gives **107.9 s**. With illustrative 15% added Onyx DPS: 93.9 s. This is a calculation, not a playtest.

**Proposed guard:** {"physical_reduction_percent": 40, "elemental_reduction_percent": 20, "scope": "Only an authored, raised and facing guard state; never passive because the mesh looks armored.", "migration": "Replace or explicitly reconcile native .43 and Revenant .64 rules before enabling DEF. Do not stack old hidden mitigation with new ratings by accident."}

**Implementation hooks:** Define enemy stats and typed damage without changing live values until health-scale reconciliation is accepted. Replace native phase multipliers with the selected authored contract; never apply native and proposed multipliers together. Bind every proposed action to a compatible clip, damage notify, guard/parry rule, hit region, and tested recovery. Author the extended sequence rows for regional Paragon bosses before claiming the proposed three-phase moves exist. Preserve encounter victory IDs, campaign locks, and idempotent reward/restore behavior.

**Asset hooks:**

- **existing referenced mesh:** /Game/Scaleborn/Bosses/Briarbreaker/SK_Briarbreaker
- **existing recipe:** {"source_pack_hero": "Grux", "source_mesh": "/Game/ParagonGrux/Characters/Heroes/Grux/Meshes/Grux", "clip_recipe": {"Idle": "Idle", "Move": "Jog_Fwd", "Attack": "PrimaryAttack_RA", "Special": "PrimaryAttack_FourStrikes", "Hit": "HitReact_Front", "Phase": "Ultimate_Roar", "Death": "Death_A", "Challenge": "Emote_Master_BattleCry_T3", "FollowUp": "PrimaryAttack_LA", "Rush": "PrimaryAttack_RA_Fast", "Desperation": "PrimaryAttack_FourStrikes"}}
- **reuse first:** Existing attacks, phase, hit and death clips; author additional contact choreography only after validating this recipe and cooked package.
- **needs validation or authoring:** phase transition and new sequence timing; readable tell VFX at ordinary and mounted camera heights; distinct attack/impact/roar audio; safe recovery, large-body hit regions, and final-hit camera framing
- **human asset request:** No blanket replacement-model request. Supply licensed missing original sources only after package inventory; approve or commission choreography/audio for gaps that the existing pack cannot cover.

**Source:** [Source/Scaleborn/ScalebornWorldBoss.cpp:108](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornWorldBoss.cpp#L108) · [Source/Scaleborn/ScalebornWorldBoss.cpp:357](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornWorldBoss.cpp#L357-L414) · [Source/Scaleborn/ScalebornWorldBoss.cpp:1181](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornWorldBoss.cpp#L1181-L1202) · [Source/Scaleborn/ScalebornSiegeSites.cpp:289](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornSiegeSites.cpp#L289)

### The Hollow Tollkeeper

**ID:** `Boss.HollowTollkeeper` · **Classification:** optional boss · **Name status:** existing source name.

The Hollow Tollkeeper drives visitors toward marked listening places with funeral sweeps and grave seals. Its proposed need for forced witness gives the optional encounter a local motive without making it the keeper of indispensable campaign truth.

**Description status:** combat proposal with world-bible motives explicitly remaining proposed.

**Current source:** `EScalebornBoss::Tollkeeper` at Bone Temple vicinity (landmark inferred from placement); raw HP 710.0; mesh `/Game/Scaleborn/Bosses/Tollkeeper/SK_Tollkeeper`.
**Native configured strikes:** Attack: Funeral sweep = 94 raw, impact at 0.51 of loaded clip; Special: Grave seal = 141 raw, impact at 0.68 of loaded clip; FollowUp: Tolling return = 102 raw, impact at 0.53 of loaded clip; Rush: Graveward = 100 raw, impact at 0.62 of loaded clip; Counter: Iron toll = 103 raw, impact at 0.48 of loaded clip; FeintStrike: Hushed step = 108 raw, impact at 0.48 of loaded clip; Desperation: Last bell = 157 raw, impact at 0.48 of loaded clip.
**Native phase timing:** 46% HP enters phase two; supported super at 34%; desperation at 24%. Ordinary phase-two strike damage ×1.20, selected strike animation rate ×1.15. These native values are **not** multipliers on the proposal.

**Native extended-data gap:** the declared 12-slot signature/sequence arrays contain only seven explicit rows; this profile uses a zero-initialized trailing row. Proposed extended moves below require authoring and are not current runtime behavior.

**Proposed stats:** HP **2300**, DEF **25**, WARD **32**, posture **215**. Resistance ratings: Fire 0, Frost 0, Storm 0, Arcane 20, Venom 0, Corruption 45. Physical uses DEF alone.

| Proposed action | Raw typed damage / whole action | Impact | Windup / active / recovery (s) | Contacts | Block / parry | Buildup |
| --- | --- | ---: | --- | ---: | --- | --- |
| Funeral sweep | 43 Physical + 14 Corruption | 25 | 0.78 / 0.18 / 0.9 | 1 | Yes / Yes | None |
| Grave seal | 47 Physical + 31 Corruption | 38 | 1.25 / 0.25 / 1.2 | 1 | No / No | None |
| Tolling return | 36 Physical + 12 Corruption | 20 | 0.65 / 0.18 / 0.85 | 1 | Yes / Yes | None |
| Graveward | 48 Physical + 16 Corruption | 32 | 1.05 / 0.18 / 1.15 | 1 | Yes / Yes | None |
| Iron toll | 43 Physical + 14 Corruption | 28 | 0.72 / 0.18 / 1 | 1 | Yes / Yes | None |
| Hushed step | 51 Physical + 17 Corruption | 30 | 1.12 / 0.18 / 1.1 | 1 | Yes / Yes | None |
| Last bell | 54 Physical + 36 Corruption | 48 | 1.65 / 0.25 / 1.65 | 1 | No / No | None |
| Three tolls | 60 Physical + 20 Corruption | 42 | 1 / 1.45 / 1.5 | 3 | Yes / Yes | None |
| Twin grave seals | 45 Physical + 37 Corruption | 42 | 1.35 / 0.75 / 1.5 | 2 | No / No | None |

**Tells and counters:**

- **Funeral sweep:** A raised striking arm and a low bell tone precede the sweep; a sustained second tone announces the seal. Counter: Bait the seal away from the exit lane, move after it fixes, and punish the exhausted final sweep. Repeat-start minimum: 0 s; selection: normal selection.
- **Grave seal:** A raised striking arm and a low bell tone precede the sweep; a sustained second tone announces the seal. The common unblockable floor outline stays visible until the committed impact. Counter: Bait the seal away from the exit lane, move after it fixes, and punish the exhausted final sweep. Repeat-start minimum: 6 s; selection: normal selection.
- **Tolling return:** A raised striking arm and a low bell tone precede the sweep; a sustained second tone announces the seal. Counter: Bait the seal away from the exit lane, move after it fixes, and punish the exhausted final sweep. Repeat-start minimum: 0 s; selection: normal selection.
- **Graveward:** A raised striking arm and a low bell tone precede the sweep; a sustained second tone announces the seal. Counter: Bait the seal away from the exit lane, move after it fixes, and punish the exhausted final sweep. Repeat-start minimum: 7 s; selection: normal selection.
- **Iron toll:** A raised striking arm and a low bell tone precede the sweep; a sustained second tone announces the seal. Counter: Bait the seal away from the exit lane, move after it fixes, and punish the exhausted final sweep. Repeat-start minimum: 5 s; selection: after a visible guard bait.
- **Hushed step:** A raised striking arm and a low bell tone precede the sweep; a sustained second tone announces the seal. The false preparation deals zero damage, retracts fully, and gives a fresh 0.65 s real-strike tell before contact. Counter: Bait the seal away from the exit lane, move after it fixes, and punish the exhausted final sweep. Repeat-start minimum: 8 s; selection: normal selection.
- **Last bell:** A raised striking arm and a low bell tone precede the sweep; a sustained second tone announces the seal. The common unblockable floor outline stays visible until the committed impact. Counter: Bait the seal away from the exit lane, move after it fixes, and punish the exhausted final sweep. Repeat-start minimum: 999 s; selection: once below 25% HP.
- **Three tolls:** A raised striking arm and a low bell tone precede the sweep; a sustained second tone announces the seal. Each contact is separated by a visible reset; the last contact is followed by a guaranteed recovery. Counter: Do not punish the first miss as the end of the chain; evade the last lane and take the full final recovery. Repeat-start minimum: 10 s; selection: phase two and later.
- **Twin grave seals:** A raised striking arm and a low bell tone precede the sweep; a sustained second tone announces the seal. Two distinct ground shapes identify the sequence; the second gains a new tell of at least 0.65 s. Counter: Cross into the first spent zone only after its contact, then punish the second zone's final recovery. Repeat-start minimum: 13 s; selection: phase two and later.

**Behavior:** Alternate a broad sweep with a placed seal, leaving one exit lane at all times; audible tolls distinguish the final commitment. Only one boss action owns damaging contacts at a time; phased transitions and postures are explicit states, not overlapping damage sources. Keep original optionality and shard prerequisites; no forced equipment loot, payment, or new mandatory revelation is introduced.

**Additional counters:** Bait the seal away from the exit lane, move after it fixes, and punish the exhausted final sweep. Posture break is 1.4 s followed by three seconds of break immunity; never cancel a protected phase transition. Frost on a boss grants +8% incoming Impact for four seconds and does not slow the boss or its animation.

**Proposed phases:**

- **Read the ground (100–60% HP):** Teach ordinary attack, special, and a single rush with generous recoveries; suppress the extended pressure chain and signature.
- **Contested ground (60–25% HP):** After a 1.8 s protected transition with zero damage, enable the authored pressure chain and signature. Keep every listed damage budget unchanged.
- **Last commitment (25–0% HP):** Permit the named desperation once, then return to phase-two selection with a long final recovery. Do not add a hidden global speed or damage multiplier.

**Onyx:** Outdoor temple approaches may support Onyx after clearance checks; required information remains available elsewhere. Preserve player-controller attribution for Onyx attacks and status ticks; current boss code rejects other instigators. Neither Onyx nor Dani dies in the intended hopeful ending; no encounter requires a sacrificial dragon move. TTK uses Dani alone. The +15% total DPS sensitivity example shows possible Onyx support without making it a mandatory part of the base HP calculation.

**Reward class:** `Bounty.OptionalBoss` — first eligible defeat, once per existing encounter progress ID. Retain the existing shard pickup/gate lifecycle; the bounty cannot duplicate native reward callbacks. Equipment theming is a reward-matrix proposal, not automatic boss loot.

**Analytical fight-time target:** 43 base Physical × 1.18 reinforcement × 1.14 attribute scale × 100/(100+25) × 1 actions/s × 0.85 hit rate × 0.56 opportunity = **22.03 DPS**; 2300 HP gives **104.4 s**. With illustrative 15% added Onyx DPS: 90.8 s. This is a calculation, not a playtest.

**Proposed guard:** {"physical_reduction_percent": 40, "elemental_reduction_percent": 20, "scope": "Only an authored, raised and facing guard state; never passive because the mesh looks armored.", "migration": "Replace or explicitly reconcile native .43 and Revenant .64 rules before enabling DEF. Do not stack old hidden mitigation with new ratings by accident."}

**Implementation hooks:** Define enemy stats and typed damage without changing live values until health-scale reconciliation is accepted. Replace native phase multipliers with the selected authored contract; never apply native and proposed multipliers together. Bind every proposed action to a compatible clip, damage notify, guard/parry rule, hit region, and tested recovery. Author the extended sequence rows for regional Paragon bosses before claiming the proposed three-phase moves exist. Preserve encounter victory IDs, campaign locks, and idempotent reward/restore behavior.

**Asset hooks:**

- **existing referenced mesh:** /Game/Scaleborn/Bosses/Tollkeeper/SK_Tollkeeper
- **existing recipe:** {"source_pack_hero": "Sevarog", "source_mesh": "/Game/ParagonSevarog/Characters/Heroes/Sevarog/Meshes/Sevarog", "clip_recipe": {"Idle": "Idle", "Move": "Jog_Fwd", "Attack": "Swing1_Medium", "Special": "Soul_Siphon", "Hit": "Hitreact_Front", "Phase": "Emote_Pull_MC_T1", "Death": "Death_front", "Challenge": "Emote_Pointing_MC_T3", "FollowUp": "Swing2_Medium", "Desperation": "Swing3_Slow"}}
- **reuse first:** Existing attacks, phase, hit and death clips; author additional contact choreography only after validating this recipe and cooked package.
- **needs validation or authoring:** phase transition and new sequence timing; readable tell VFX at ordinary and mounted camera heights; distinct attack/impact/roar audio; safe recovery, large-body hit regions, and final-hit camera framing
- **human asset request:** No blanket replacement-model request. Supply licensed missing original sources only after package inventory; approve or commission choreography/audio for gaps that the existing pack cannot cover.

**Source:** [Source/Scaleborn/ScalebornWorldBoss.cpp:113](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornWorldBoss.cpp#L113) · [Source/Scaleborn/ScalebornWorldBoss.cpp:357](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornWorldBoss.cpp#L357-L414) · [Source/Scaleborn/ScalebornWorldBoss.cpp:1181](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornWorldBoss.cpp#L1181-L1202) · [Source/Scaleborn/ScalebornSiegeSites.cpp:289](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornSiegeSites.cpp#L289)

### The Ashbound Marksman

**ID:** `Boss.AshboundMarksman` · **Classification:** optional boss · **Name status:** existing source name.

The Ashbound Marksman controls a ridge through aimed shots, short relocations, and a false reload. The bible proposes a willing contractor protecting a contraband corridor, with no automatic pre-midpoint knowledge of Dani's survival.

**Description status:** combat proposal with world-bible motives explicitly remaining proposed.

**Current source:** `EScalebornBoss::Marksman` at Ridge between shrine and cursed-village approach (inferred landmark); raw HP 460.0; mesh `/Game/Scaleborn/Bosses/Marksman/SK_Marksman`.
**Native configured strikes:** Attack: Ash shot = 70 raw, impact at 0.55 of loaded clip; Special: Cinder volley = 139 raw, impact at 0.59 of loaded clip; FollowUp: Second chamber = 76 raw, impact at 0.47 of loaded clip; Rush: Running shot = 86 raw, impact at 0.48 of loaded clip; Counter: Snap shot = 79 raw, impact at 0.48 of loaded clip; FeintStrike: False reload = 99 raw, impact at 0.48 of loaded clip; Desperation: Final round = 161 raw, impact at 0.69 of loaded clip.
**Native phase timing:** 46% HP enters phase two; supported super at 34%; desperation at 24%. Ordinary phase-two strike damage ×1.20, selected strike animation rate ×1.15. These native values are **not** multipliers on the proposal.

**Native extended-data gap:** the declared 12-slot signature/sequence arrays contain only seven explicit rows; this profile uses a zero-initialized trailing row. Proposed extended moves below require authoring and are not current runtime behavior.

**Proposed stats:** HP **1800**, DEF **18**, WARD **12**, posture **185**. Resistance ratings: Fire 25, Frost 0, Storm 0, Arcane 0, Venom 0, Corruption 0. Physical uses DEF alone.

| Proposed action | Raw typed damage / whole action | Impact | Windup / active / recovery (s) | Contacts | Block / parry | Buildup |
| --- | --- | ---: | --- | ---: | --- | --- |
| Ash shot | 36 Physical + 12 Fire | 25 | 0.78 / 0.18 / 0.9 | 1 | Yes / No | Burn 18 |
| Cinder volley | 43 Physical + 29 Fire | 38 | 1.25 / 0.25 / 1.2 | 1 | No / No | Burn 28 |
| Second chamber | 34 Physical + 11 Fire | 20 | 0.65 / 0.18 / 0.85 | 1 | Yes / No | Burn 15 |
| Running shot | 41 Physical + 14 Fire | 32 | 1.05 / 0.18 / 1.15 | 1 | Yes / No | Burn 20 |
| Snap shot | 38 Physical + 12 Fire | 28 | 0.72 / 0.18 / 1 | 1 | Yes / No | Burn 18 |
| False reload | 49 Physical + 16 Fire | 30 | 1.12 / 0.18 / 1.1 | 1 | Yes / No | Burn 22 |
| Final round | 53 Physical + 35 Fire | 48 | 1.65 / 0.25 / 1.65 | 1 | No / No | Burn 35 |
| Ridge relocation volley | 60 Physical + 20 Fire | 42 | 1 / 1.45 / 1.5 | 3 | Yes / No | Burn 28 |
| Twin firing lanes | 45 Physical + 37 Fire | 42 | 1.35 / 0.75 / 1.5 | 2 | No / No | Burn 32 |

**Tells and counters:**

- **Ash shot:** A sight glint and lifted barrel precede the shot; the false reload keeps the muzzle aligned, while the real reload lowers it. Counter: Break the real shot with solid cover, close during the verified reload, and distinguish the false reload before committing. Repeat-start minimum: 0 s; selection: normal selection.
- **Cinder volley:** A sight glint and lifted barrel precede the shot; the false reload keeps the muzzle aligned, while the real reload lowers it. The common unblockable floor outline stays visible until the committed impact. Counter: Break the real shot with solid cover, close during the verified reload, and distinguish the false reload before committing. Repeat-start minimum: 6 s; selection: normal selection.
- **Second chamber:** A sight glint and lifted barrel precede the shot; the false reload keeps the muzzle aligned, while the real reload lowers it. Counter: Break the real shot with solid cover, close during the verified reload, and distinguish the false reload before committing. Repeat-start minimum: 0 s; selection: normal selection.
- **Running shot:** A sight glint and lifted barrel precede the shot; the false reload keeps the muzzle aligned, while the real reload lowers it. Counter: Break the real shot with solid cover, close during the verified reload, and distinguish the false reload before committing. Repeat-start minimum: 7 s; selection: normal selection.
- **Snap shot:** A sight glint and lifted barrel precede the shot; the false reload keeps the muzzle aligned, while the real reload lowers it. Counter: Break the real shot with solid cover, close during the verified reload, and distinguish the false reload before committing. Repeat-start minimum: 5 s; selection: after a visible guard bait.
- **False reload:** A sight glint and lifted barrel precede the shot; the false reload keeps the muzzle aligned, while the real reload lowers it. The false preparation deals zero damage, retracts fully, and gives a fresh 0.65 s real-strike tell before contact. Counter: Break the real shot with solid cover, close during the verified reload, and distinguish the false reload before committing. Repeat-start minimum: 8 s; selection: normal selection.
- **Final round:** A sight glint and lifted barrel precede the shot; the false reload keeps the muzzle aligned, while the real reload lowers it. The common unblockable floor outline stays visible until the committed impact. Counter: Break the real shot with solid cover, close during the verified reload, and distinguish the false reload before committing. Repeat-start minimum: 999 s; selection: once below 25% HP.
- **Ridge relocation volley:** A sight glint and lifted barrel precede the shot; the false reload keeps the muzzle aligned, while the real reload lowers it. Each contact is separated by a visible reset; the last contact is followed by a guaranteed recovery. Counter: Do not punish the first miss as the end of the chain; evade the last lane and take the full final recovery. Repeat-start minimum: 10 s; selection: phase two and later.
- **Twin firing lanes:** A sight glint and lifted barrel precede the shot; the false reload keeps the muzzle aligned, while the real reload lowers it. Two distinct ground shapes identify the sequence; the second gains a new tell of at least 0.65 s. Counter: Cross into the first spent zone only after its contact, then punish the second zone's final recovery. Repeat-start minimum: 13 s; selection: phase two and later.

**Behavior:** Fire from reachable cover and relocate only after a visible recovery; the false reload retains a high weapon silhouette. Only one boss action owns damaging contacts at a time; phased transitions and postures are explicit states, not overlapping damage sources. Keep original optionality and shard prerequisites; no forced equipment loot, payment, or new mandatory revelation is introduced.

**Additional counters:** Break the real shot with solid cover, close during the verified reload, and distinguish the false reload before committing. Posture break is 1.4 s followed by three seconds of break immunity; never cancel a protected phase transition. Frost on a boss grants +8% incoming Impact for four seconds and does not slow the boss or its animation.

**Proposed phases:**

- **Read the ground (100–60% HP):** Teach ordinary attack, special, and a single rush with generous recoveries; suppress the extended pressure chain and signature.
- **Contested ground (60–25% HP):** After a 1.8 s protected transition with zero damage, enable the authored pressure chain and signature. Keep every listed damage budget unchanged.
- **Last commitment (25–0% HP):** Permit the named desperation once, then return to phase-two selection with a long final recovery. Do not add a hidden global speed or damage multiplier.

**Onyx:** Onyx can use terrain to approach; never permit hitscan damage through terrain or an unlimited tracking anti-air shot. Preserve player-controller attribution for Onyx attacks and status ticks; current boss code rejects other instigators. Neither Onyx nor Dani dies in the intended hopeful ending; no encounter requires a sacrificial dragon move. TTK uses Dani alone. The +15% total DPS sensitivity example shows possible Onyx support without making it a mandatory part of the base HP calculation.

**Reward class:** `Bounty.OptionalBoss` — first eligible defeat, once per existing encounter progress ID. Retain the existing shard pickup/gate lifecycle; the bounty cannot duplicate native reward callbacks. Equipment theming is a reward-matrix proposal, not automatic boss loot.

**Analytical fight-time target:** 40 base Physical × 1.12 reinforcement × 1.12 attribute scale × 100/(100+18) × 1 actions/s × 0.85 hit rate × 0.51 opportunity = **18.43 DPS**; 1800 HP gives **97.6 s**. With illustrative 15% added Onyx DPS: 84.9 s. This is a calculation, not a playtest.

**Proposed guard:** {"physical_reduction_percent": 40, "elemental_reduction_percent": 20, "scope": "Only an authored, raised and facing guard state; never passive because the mesh looks armored.", "migration": "Replace or explicitly reconcile native .43 and Revenant .64 rules before enabling DEF. Do not stack old hidden mitigation with new ratings by accident."}

**Implementation hooks:** Define enemy stats and typed damage without changing live values until health-scale reconciliation is accepted. Replace native phase multipliers with the selected authored contract; never apply native and proposed multipliers together. Bind every proposed action to a compatible clip, damage notify, guard/parry rule, hit region, and tested recovery. Author the extended sequence rows for regional Paragon bosses before claiming the proposed three-phase moves exist. Preserve encounter victory IDs, campaign locks, and idempotent reward/restore behavior.

**Asset hooks:**

- **existing referenced mesh:** /Game/Scaleborn/Bosses/Marksman/SK_Marksman
- **existing recipe:** {"source_pack_hero": "Revenant", "source_mesh": "/Game/ParagonRevenant/Characters/Heroes/Revenant/Meshes/Revenant", "clip_recipe": {"Idle": "Idle", "Move": "Jog_Fwd", "Attack": "Primary_Fire_Med", "Special": "Q_Ability", "Hit": "HitReact_Front", "Phase": "Emote_Reload", "Death": "Death_Backward", "Challenge": "Emote_I_See_You", "FollowUp": "Fire_Fast_Var_A", "Desperation": "R_Ability", "Recover": "Reload_Recovery"}}
- **reuse first:** Existing attacks, phase, hit and death clips; author additional contact choreography only after validating this recipe and cooked package.
- **needs validation or authoring:** phase transition and new sequence timing; readable tell VFX at ordinary and mounted camera heights; distinct attack/impact/roar audio; safe recovery, large-body hit regions, and final-hit camera framing
- **human asset request:** No blanket replacement-model request. Supply licensed missing original sources only after package inventory; approve or commission choreography/audio for gaps that the existing pack cannot cover.

**Source:** [Source/Scaleborn/ScalebornWorldBoss.cpp:118](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornWorldBoss.cpp#L118) · [Source/Scaleborn/ScalebornWorldBoss.cpp:357](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornWorldBoss.cpp#L357-L414) · [Source/Scaleborn/ScalebornWorldBoss.cpp:1181](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornWorldBoss.cpp#L1181-L1202) · [Source/Scaleborn/ScalebornSiegeSites.cpp:289](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornSiegeSites.cpp#L289)

### Ironhide of the Mist

**ID:** `Boss.Ironhide` · **Classification:** optional boss · **Name status:** existing source name.

Ironhide of the Mist is a territorial armored predator with short charges and punishing forepaw returns. The bible proposes an old injury and shrinking range, so its late convulsion is a bodily escalation and remains nonverbal.

**Description status:** combat proposal with world-bible motives explicitly remaining proposed.

**Current source:** `EScalebornBoss::Ironhide` at Castle of Eternal Mist vicinity (inferred landmark); raw HP 760.0; mesh `/Game/Scaleborn/Bosses/Ironhide/SK_Ironhide`.
**Native configured strikes:** Attack: Iron claw = 107 raw, impact at 0.45 of loaded clip; Special: Ridgebreaker = 157 raw, impact at 0.67 of loaded clip; FollowUp: Forepaw return = 102 raw, impact at 0.48 of loaded clip; Rush: Predator charge = 119 raw, impact at 0.61 of loaded clip; Counter: Claw reprisal = 106 raw, impact at 0.48 of loaded clip; FeintStrike: False roar = 122 raw, impact at 0.48 of loaded clip; Desperation: Iron convulsion = 182 raw, impact at 0.48 of loaded clip.
**Native phase timing:** 46% HP enters phase two; supported super at 34%; desperation at 24%. Ordinary phase-two strike damage ×1.20, selected strike animation rate ×1.15. These native values are **not** multipliers on the proposal.

**Native extended-data gap:** the declared 12-slot signature/sequence arrays contain only seven explicit rows; this profile uses a zero-initialized trailing row. Proposed extended moves below require authoring and are not current runtime behavior.

**Proposed stats:** HP **2500**, DEF **42**, WARD **15**, posture **230**. Resistance ratings: Fire 0, Frost 20, Storm 10, Arcane 0, Venom 0, Corruption 0. Physical uses DEF alone.

| Proposed action | Raw typed damage / whole action | Impact | Windup / active / recovery (s) | Contacts | Block / parry | Buildup |
| --- | --- | ---: | --- | ---: | --- | --- |
| Iron claw | 62 Physical | 25 | 0.78 / 0.18 / 0.9 | 1 | Yes / Yes | None |
| Ridgebreaker | 82 Physical | 38 | 1.25 / 0.25 / 1.2 | 1 | No / No | None |
| Forepaw return | 50 Physical | 20 | 0.65 / 0.18 / 0.85 | 1 | Yes / Yes | None |
| Predator charge | 70 Physical | 32 | 1.05 / 0.18 / 1.15 | 1 | Yes / Yes | None |
| Claw reprisal | 61 Physical | 28 | 0.72 / 0.18 / 1 | 1 | Yes / Yes | None |
| False roar | 70 Physical | 30 | 1.12 / 0.18 / 1.1 | 1 | Yes / Yes | None |
| Iron convulsion | 93 Physical | 48 | 1.65 / 0.25 / 1.65 | 1 | No / No | None |
| Territory press | 80 Physical | 42 | 1 / 1.45 / 1.5 | 3 | Yes / Yes | None |
| Twin ground shocks | 82 Physical | 42 | 1.35 / 0.75 / 1.5 | 2 | No / No | None |

**Tells and counters:**

- **Iron claw:** The forequarters compress before the charge; the armored back lifts and rattles before a ground shock. Counter: Evade across the charge, keep out of the forepaw return, and attack the side during the measured breathing recovery. Repeat-start minimum: 0 s; selection: normal selection.
- **Ridgebreaker:** The forequarters compress before the charge; the armored back lifts and rattles before a ground shock. The common unblockable floor outline stays visible until the committed impact. Counter: Evade across the charge, keep out of the forepaw return, and attack the side during the measured breathing recovery. Repeat-start minimum: 6 s; selection: normal selection.
- **Forepaw return:** The forequarters compress before the charge; the armored back lifts and rattles before a ground shock. Counter: Evade across the charge, keep out of the forepaw return, and attack the side during the measured breathing recovery. Repeat-start minimum: 0 s; selection: normal selection.
- **Predator charge:** The forequarters compress before the charge; the armored back lifts and rattles before a ground shock. Counter: Evade across the charge, keep out of the forepaw return, and attack the side during the measured breathing recovery. Repeat-start minimum: 7 s; selection: normal selection.
- **Claw reprisal:** The forequarters compress before the charge; the armored back lifts and rattles before a ground shock. Counter: Evade across the charge, keep out of the forepaw return, and attack the side during the measured breathing recovery. Repeat-start minimum: 5 s; selection: after a visible guard bait.
- **False roar:** The forequarters compress before the charge; the armored back lifts and rattles before a ground shock. The false preparation deals zero damage, retracts fully, and gives a fresh 0.65 s real-strike tell before contact. Counter: Evade across the charge, keep out of the forepaw return, and attack the side during the measured breathing recovery. Repeat-start minimum: 8 s; selection: normal selection.
- **Iron convulsion:** The forequarters compress before the charge; the armored back lifts and rattles before a ground shock. The common unblockable floor outline stays visible until the committed impact. Counter: Evade across the charge, keep out of the forepaw return, and attack the side during the measured breathing recovery. Repeat-start minimum: 999 s; selection: once below 25% HP.
- **Territory press:** The forequarters compress before the charge; the armored back lifts and rattles before a ground shock. Each contact is separated by a visible reset; the last contact is followed by a guaranteed recovery. Counter: Do not punish the first miss as the end of the chain; evade the last lane and take the full final recovery. Repeat-start minimum: 10 s; selection: phase two and later.
- **Twin ground shocks:** The forequarters compress before the charge; the armored back lifts and rattles before a ground shock. Two distinct ground shapes identify the sequence; the second gains a new tell of at least 0.65 s. Counter: Cross into the first spent zone only after its contact, then punish the second zone's final recovery. Repeat-start minimum: 13 s; selection: phase two and later.

**Behavior:** Hold a short territorial radius, charge once, and pause visibly before recovering ground; do not translate its roars into human testimony. Only one boss action owns damaging contacts at a time; phased transitions and postures are explicit states, not overlapping damage sources. Keep original optionality and shard prerequisites; no forced equipment loot, payment, or new mandatory revelation is introduced.

**Additional counters:** Evade across the charge, keep out of the forepaw return, and attack the side during the measured breathing recovery. Posture break is 1.4 s followed by three seconds of break immunity; never cancel a protected phase transition. Frost on a boss grants +8% incoming Impact for four seconds and does not slow the boss or its animation.

**Proposed phases:**

- **Read the ground (100–60% HP):** Teach ordinary attack, special, and a single rush with generous recoveries; suppress the extended pressure chain and signature.
- **Contested ground (60–25% HP):** After a 1.8 s protected transition with zero damage, enable the authored pressure chain and signature. Keep every listed damage budget unchanged.
- **Last commitment (25–0% HP):** Permit the named desperation once, then return to phase-two selection with a long final recovery. Do not add a hidden global speed or damage multiplier.

**Onyx:** Grounded face-off and flank attacks in the outer ruins; validate both large-body hit regions and an escape lane. Preserve player-controller attribution for Onyx attacks and status ticks; current boss code rejects other instigators. Neither Onyx nor Dani dies in the intended hopeful ending; no encounter requires a sacrificial dragon move. TTK uses Dani alone. The +15% total DPS sensitivity example shows possible Onyx support without making it a mandatory part of the base HP calculation.

**Reward class:** `Bounty.OptionalBoss` — first eligible defeat, once per existing encounter progress ID. Retain the existing shard pickup/gate lifecycle; the bounty cannot duplicate native reward callbacks. Equipment theming is a reward-matrix proposal, not automatic boss loot.

**Analytical fight-time target:** 45 base Physical × 1.18 reinforcement × 1.16 attribute scale × 100/(100+42) × 1 actions/s × 0.85 hit rate × 0.58 opportunity = **21.39 DPS**; 2500 HP gives **116.9 s**. With illustrative 15% added Onyx DPS: 101.7 s. This is a calculation, not a playtest.

**Proposed guard:** {"physical_reduction_percent": 40, "elemental_reduction_percent": 20, "scope": "Only an authored, raised and facing guard state; never passive because the mesh looks armored.", "migration": "Replace or explicitly reconcile native .43 and Revenant .64 rules before enabling DEF. Do not stack old hidden mitigation with new ratings by accident."}

**Implementation hooks:** Define enemy stats and typed damage without changing live values until health-scale reconciliation is accepted. Replace native phase multipliers with the selected authored contract; never apply native and proposed multipliers together. Bind every proposed action to a compatible clip, damage notify, guard/parry rule, hit region, and tested recovery. Author the extended sequence rows for regional Paragon bosses before claiming the proposed three-phase moves exist. Preserve encounter victory IDs, campaign locks, and idempotent reward/restore behavior.

**Asset hooks:**

- **existing referenced mesh:** /Game/Scaleborn/Bosses/Ironhide/SK_Ironhide
- **existing recipe:** {"source_pack_hero": "Boris", "source_mesh": "/Game/ParagonBoris/Characters/Heroes/Boris/Meshes/Boris", "clip_recipe": {"Idle": "Idle", "Move": "Jog_Fwd", "Attack": "Primary_A", "Special": "Ultimate", "Hit": "HitReact_Front", "Phase": "E_Inject_Ability", "Death": "Death", "Challenge": "Emote_Roar", "FollowUp": "Primary_B", "Rush": "Q_Tracker_Ability_Success", "Desperation": "Primary_D"}}
- **reuse first:** Existing attacks, phase, hit and death clips; author additional contact choreography only after validating this recipe and cooked package.
- **needs validation or authoring:** phase transition and new sequence timing; readable tell VFX at ordinary and mounted camera heights; distinct attack/impact/roar audio; safe recovery, large-body hit regions, and final-hit camera framing
- **human asset request:** No blanket replacement-model request. Supply licensed missing original sources only after package inventory; approve or commission choreography/audio for gaps that the existing pack cannot cover.

**Source:** [Source/Scaleborn/ScalebornWorldBoss.cpp:123](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornWorldBoss.cpp#L123) · [Source/Scaleborn/ScalebornWorldBoss.cpp:357](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornWorldBoss.cpp#L357-L414) · [Source/Scaleborn/ScalebornWorldBoss.cpp:1181](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornWorldBoss.cpp#L1181-L1202) · [Source/Scaleborn/ScalebornSiegeSites.cpp:289](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornSiegeSites.cpp#L289)

### The Tideback

**ID:** `Boss.Tideback` · **Classification:** optional boss · **Name status:** existing source name.

The Tideback clears a feeding corridor with breakwater fists and broad ground shocks. The proposed conflict involves new moorings across an established route, and its nonverbal behavior never becomes a speech about the antagonist.

**Description status:** combat proposal with world-bible motives explicitly remaining proposed.

**Current source:** `EScalebornBoss::Tideback` at Fjord approach (inferred landmark); raw HP 810.0; mesh `/Game/Scaleborn/Bosses/Tideback/SK_Tideback`.
**Native configured strikes:** Attack: Breakwater fist = 113 raw, impact at 0.5 of loaded clip; Special: Undertow smash = 171 raw, impact at 0.64 of loaded clip; FollowUp: Returning surge = 105 raw, impact at 0.48 of loaded clip; Rush: Breakwater charge = 111 raw, impact at 0.48 of loaded clip; Counter: Rising tide = 115 raw, impact at 0.48 of loaded clip; FeintStrike: False surge = 120 raw, impact at 0.48 of loaded clip; Desperation: Fjordquake = 195 raw, impact at 0.48 of loaded clip.
**Native phase timing:** 46% HP enters phase two; supported super at 34%; desperation at 24%. Ordinary phase-two strike damage ×1.20, selected strike animation rate ×1.15. These native values are **not** multipliers on the proposal.

**Native extended-data gap:** the declared 12-slot signature/sequence arrays contain only seven explicit rows; this profile uses a zero-initialized trailing row. Proposed extended moves below require authoring and are not current runtime behavior.

**Proposed stats:** HP **2550**, DEF **35**, WARD **20**, posture **235**. Resistance ratings: Fire 0, Frost 25, Storm 10, Arcane 0, Venom 0, Corruption 0. Physical uses DEF alone.

| Proposed action | Raw typed damage / whole action | Impact | Windup / active / recovery (s) | Contacts | Block / parry | Buildup |
| --- | --- | ---: | --- | ---: | --- | --- |
| Breakwater fist | 47 Physical + 16 Frost | 25 | 0.78 / 0.18 / 0.9 | 1 | Yes / Yes | Frost 18 |
| Undertow smash | 50 Physical + 33 Frost | 38 | 1.25 / 0.25 / 1.2 | 1 | No / No | Frost 28 |
| Returning surge | 38 Physical + 13 Frost | 20 | 0.65 / 0.18 / 0.85 | 1 | Yes / Yes | Frost 15 |
| Breakwater charge | 52 Physical + 17 Frost | 32 | 1.05 / 0.18 / 1.15 | 1 | Yes / Yes | Frost 20 |
| Rising tide | 46 Physical + 16 Frost | 28 | 0.72 / 0.18 / 1 | 1 | Yes / Yes | Frost 18 |
| False surge | 53 Physical + 18 Frost | 30 | 1.12 / 0.18 / 1.1 | 1 | Yes / Yes | Frost 22 |
| Fjordquake | 56 Physical + 38 Frost | 48 | 1.65 / 0.25 / 1.65 | 1 | No / No | Frost 35 |
| Breakwater return | 60 Physical + 20 Frost | 42 | 1 / 1.45 / 1.5 | 3 | Yes / Yes | Frost 28 |
| Twin surges | 45 Physical + 37 Frost | 42 | 1.35 / 0.75 / 1.5 | 2 | No / No | Frost 32 |

**Tells and counters:**

- **Breakwater fist:** Water and spray shake from both forearms before the ground shock; a pulled-back elbow marks the ordinary fist. Counter: Bait the returning fist, cross the spent lane, and punish the long two-hand ground recovery. Repeat-start minimum: 0 s; selection: normal selection.
- **Undertow smash:** Water and spray shake from both forearms before the ground shock; a pulled-back elbow marks the ordinary fist. The common unblockable floor outline stays visible until the committed impact. Counter: Bait the returning fist, cross the spent lane, and punish the long two-hand ground recovery. Repeat-start minimum: 6 s; selection: normal selection.
- **Returning surge:** Water and spray shake from both forearms before the ground shock; a pulled-back elbow marks the ordinary fist. Counter: Bait the returning fist, cross the spent lane, and punish the long two-hand ground recovery. Repeat-start minimum: 0 s; selection: normal selection.
- **Breakwater charge:** Water and spray shake from both forearms before the ground shock; a pulled-back elbow marks the ordinary fist. Counter: Bait the returning fist, cross the spent lane, and punish the long two-hand ground recovery. Repeat-start minimum: 7 s; selection: normal selection.
- **Rising tide:** Water and spray shake from both forearms before the ground shock; a pulled-back elbow marks the ordinary fist. Counter: Bait the returning fist, cross the spent lane, and punish the long two-hand ground recovery. Repeat-start minimum: 5 s; selection: after a visible guard bait.
- **False surge:** Water and spray shake from both forearms before the ground shock; a pulled-back elbow marks the ordinary fist. The false preparation deals zero damage, retracts fully, and gives a fresh 0.65 s real-strike tell before contact. Counter: Bait the returning fist, cross the spent lane, and punish the long two-hand ground recovery. Repeat-start minimum: 8 s; selection: normal selection.
- **Fjordquake:** Water and spray shake from both forearms before the ground shock; a pulled-back elbow marks the ordinary fist. The common unblockable floor outline stays visible until the committed impact. Counter: Bait the returning fist, cross the spent lane, and punish the long two-hand ground recovery. Repeat-start minimum: 999 s; selection: once below 25% HP.
- **Breakwater return:** Water and spray shake from both forearms before the ground shock; a pulled-back elbow marks the ordinary fist. Each contact is separated by a visible reset; the last contact is followed by a guaranteed recovery. Counter: Do not punish the first miss as the end of the chain; evade the last lane and take the full final recovery. Repeat-start minimum: 10 s; selection: phase two and later.
- **Twin surges:** Water and spray shake from both forearms before the ground shock; a pulled-back elbow marks the ordinary fist. Two distinct ground shapes identify the sequence; the second gains a new tell of at least 0.65 s. Counter: Cross into the first spent zone only after its contact, then punish the second zone's final recovery. Repeat-start minimum: 13 s; selection: phase two and later.

**Behavior:** Defend space with short approaches and fixed ground shocks, always leaving a land escape lane away from deep water. Only one boss action owns damaging contacts at a time; phased transitions and postures are explicit states, not overlapping damage sources. Keep original optionality and shard prerequisites; no forced equipment loot, payment, or new mandatory revelation is introduced.

**Additional counters:** Bait the returning fist, cross the spent lane, and punish the long two-hand ground recovery. Posture break is 1.4 s followed by three seconds of break immunity; never cancel a protected phase transition. Frost on a boss grants +8% incoming Impact for four seconds and does not slow the boss or its animation.

**Proposed phases:**

- **Read the ground (100–60% HP):** Teach ordinary attack, special, and a single rush with generous recoveries; suppress the extended pressure chain and signature.
- **Contested ground (60–25% HP):** After a 1.8 s protected transition with zero damage, enable the authored pressure chain and signature. Keep every listed damage budget unchanged.
- **Last commitment (25–0% HP):** Permit the named desperation once, then return to phase-two selection with a long final recovery. Do not add a hidden global speed or damage multiplier.

**Onyx:** Grounded or low-pass support on the fjord approach; deep-water transitions require their own current acceptance pass. Preserve player-controller attribution for Onyx attacks and status ticks; current boss code rejects other instigators. Neither Onyx nor Dani dies in the intended hopeful ending; no encounter requires a sacrificial dragon move. TTK uses Dani alone. The +15% total DPS sensitivity example shows possible Onyx support without making it a mandatory part of the base HP calculation.

**Reward class:** `Bounty.OptionalBoss` — first eligible defeat, once per existing encounter progress ID. Retain the existing shard pickup/gate lifecycle; the bounty cannot duplicate native reward callbacks. Equipment theming is a reward-matrix proposal, not automatic boss loot.

**Analytical fight-time target:** 45 base Physical × 1.18 reinforcement × 1.16 attribute scale × 100/(100+35) × 1 actions/s × 0.85 hit rate × 0.56 opportunity = **21.72 DPS**; 2550 HP gives **117.4 s**. With illustrative 15% added Onyx DPS: 102.1 s. This is a calculation, not a playtest.

**Proposed guard:** {"physical_reduction_percent": 40, "elemental_reduction_percent": 20, "scope": "Only an authored, raised and facing guard state; never passive because the mesh looks armored.", "migration": "Replace or explicitly reconcile native .43 and Revenant .64 rules before enabling DEF. Do not stack old hidden mitigation with new ratings by accident."}

**Implementation hooks:** Define enemy stats and typed damage without changing live values until health-scale reconciliation is accepted. Replace native phase multipliers with the selected authored contract; never apply native and proposed multipliers together. Bind every proposed action to a compatible clip, damage notify, guard/parry rule, hit region, and tested recovery. Author the extended sequence rows for regional Paragon bosses before claiming the proposed three-phase moves exist. Preserve encounter victory IDs, campaign locks, and idempotent reward/restore behavior.

**Asset hooks:**

- **existing referenced mesh:** /Game/Scaleborn/Bosses/Tideback/SK_Tideback
- **existing recipe:** {"source_pack_hero": "Rampage", "source_mesh": "/Game/ParagonRampage/Characters/Heroes/Rampage/Meshes/Rampage", "clip_recipe": {"Idle": "Idle", "Move": "Run_Fwd", "Attack": "Attack_Melee_A", "Special": "Ability_RMB_Smash", "Hit": "HitReact_Front", "Phase": "Ability_Enrage_Start", "Death": "Death_A", "Challenge": "Emote_Master_Roar_T3", "FollowUp": "Attack_Melee_B", "Desperation": "Ability_GroundSmash_End"}}
- **reuse first:** Existing attacks, phase, hit and death clips; author additional contact choreography only after validating this recipe and cooked package.
- **needs validation or authoring:** phase transition and new sequence timing; readable tell VFX at ordinary and mounted camera heights; distinct attack/impact/roar audio; safe recovery, large-body hit regions, and final-hit camera framing
- **human asset request:** No blanket replacement-model request. Supply licensed missing original sources only after package inventory; approve or commission choreography/audio for gaps that the existing pack cannot cover.

**Source:** [Source/Scaleborn/ScalebornWorldBoss.cpp:128](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornWorldBoss.cpp#L128) · [Source/Scaleborn/ScalebornWorldBoss.cpp:357](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornWorldBoss.cpp#L357-L414) · [Source/Scaleborn/ScalebornWorldBoss.cpp:1181](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornWorldBoss.cpp#L1181-L1202) · [Source/Scaleborn/ScalebornSiegeSites.cpp:289](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornSiegeSites.cpp#L289)

### Rime Warden

**ID:** `Boss.RimeWarden` · **Classification:** required cave prerequisite · **Name status:** existing source name.

The Rime Warden is a nonverbal undercroft sentinel that repeats an old interception pattern around the seal. It currently reuses Ironhide's profile, but its proposed instructions, neutral attack captions, and place before the Revenant distinguish it from a territorial animal.

**Description status:** combat proposal with world-bible motives explicitly remaining proposed.

**Current source:** `EScalebornBoss::Ironhide` at Frostbound Undercroft; raw HP 760.0; mesh `/Game/Scaleborn/Bosses/Ironhide/SK_Ironhide`.
**Native configured strikes:** Attack: Iron claw = 107 raw, impact at 0.45 of loaded clip; Special: Ridgebreaker = 157 raw, impact at 0.67 of loaded clip; FollowUp: Forepaw return = 102 raw, impact at 0.48 of loaded clip; Rush: Predator charge = 119 raw, impact at 0.61 of loaded clip; Counter: Claw reprisal = 106 raw, impact at 0.48 of loaded clip; FeintStrike: False roar = 122 raw, impact at 0.48 of loaded clip; Desperation: Iron convulsion = 182 raw, impact at 0.48 of loaded clip.
**Native phase timing:** 46% HP enters phase two; supported super at 34%; desperation at 24%. Ordinary phase-two strike damage ×1.20, selected strike animation rate ×1.15. These native values are **not** multipliers on the proposal.

**Native extended-data gap:** the declared 12-slot signature/sequence arrays contain only seven explicit rows; this profile uses a zero-initialized trailing row. Proposed extended moves below require authoring and are not current runtime behavior.

**Proposed stats:** HP **2000**, DEF **32**, WARD **25**, posture **210**. Resistance ratings: Fire 0, Frost 35, Storm 0, Arcane 15, Venom 0, Corruption 0. Physical uses DEF alone.

| Proposed action | Raw typed damage / whole action | Impact | Windup / active / recovery (s) | Contacts | Block / parry | Buildup |
| --- | --- | ---: | --- | ---: | --- | --- |
| Sealward claw | 46 Physical + 16 Frost | 25 | 0.78 / 0.18 / 0.9 | 1 | Yes / Yes | Frost 20 |
| Chamber shock | 62 Physical + 20 Frost | 38 | 1.25 / 0.25 / 1.2 | 1 | No / No | Frost 20 |
| Intercepting return | 38 Physical + 12 Frost | 20 | 0.65 / 0.18 / 0.85 | 1 | Yes / Yes | Frost 20 |
| Sentinel charge | 52 Physical + 18 Frost | 32 | 1.05 / 0.18 / 1.15 | 1 | Yes / Yes | Frost 20 |
| Guarding reprisal | 46 Physical + 15 Frost | 28 | 0.72 / 0.18 / 1 | 1 | Yes / Yes | Frost 20 |
| Withheld strike | 52 Physical + 18 Frost | 30 | 1.12 / 0.18 / 1.1 | 1 | Yes / Yes | Frost 20 |
| Sealbreaker pulse | 70 Physical + 23 Frost | 48 | 1.65 / 0.25 / 1.65 | 1 | No / No | Frost 20 |
| Boundary interception | 60 Physical + 20 Frost | 42 | 1 / 1.45 / 1.5 | 3 | Yes / Yes | Frost 20 |
| Paired chamber shocks | 62 Physical + 20 Frost | 42 | 1.35 / 0.75 / 1.5 | 2 | No / No | Frost 20 |

**Tells and counters:**

- **Sealward claw:** A fixed line of cold light travels across the forelimb before motion; the feet return to the same marked interception arc. Counter: Wait outside the worn interception arc, evade the committed lane, and strike during the deliberate return to its starting stance. Repeat-start minimum: 0 s; selection: normal selection.
- **Chamber shock:** A fixed line of cold light travels across the forelimb before motion; the feet return to the same marked interception arc. The common unblockable ground outline appears before commitment. Counter: Wait outside the worn interception arc, evade the committed lane, and strike during the deliberate return to its starting stance. Repeat-start minimum: 6 s; selection: normal selection.
- **Intercepting return:** A fixed line of cold light travels across the forelimb before motion; the feet return to the same marked interception arc. Counter: Wait outside the worn interception arc, evade the committed lane, and strike during the deliberate return to its starting stance. Repeat-start minimum: 0 s; selection: normal selection.
- **Sentinel charge:** A fixed line of cold light travels across the forelimb before motion; the feet return to the same marked interception arc. Counter: Wait outside the worn interception arc, evade the committed lane, and strike during the deliberate return to its starting stance. Repeat-start minimum: 7 s; selection: normal selection.
- **Guarding reprisal:** A fixed line of cold light travels across the forelimb before motion; the feet return to the same marked interception arc. Counter: Wait outside the worn interception arc, evade the committed lane, and strike during the deliberate return to its starting stance. Repeat-start minimum: 5 s; selection: after a visible guard bait.
- **Withheld strike:** A fixed line of cold light travels across the forelimb before motion; the feet return to the same marked interception arc. Counter: Wait outside the worn interception arc, evade the committed lane, and strike during the deliberate return to its starting stance. Repeat-start minimum: 8 s; selection: normal selection.
- **Sealbreaker pulse:** A fixed line of cold light travels across the forelimb before motion; the feet return to the same marked interception arc. The common unblockable ground outline appears before commitment. Counter: Wait outside the worn interception arc, evade the committed lane, and strike during the deliberate return to its starting stance. Repeat-start minimum: 999 s; selection: once below 25% HP.
- **Boundary interception:** A fixed line of cold light travels across the forelimb before motion; the feet return to the same marked interception arc. Counter: Wait outside the worn interception arc, evade the committed lane, and strike during the deliberate return to its starting stance. Repeat-start minimum: 10 s; selection: phase two and later.
- **Paired chamber shocks:** A fixed line of cold light travels across the forelimb before motion; the feet return to the same marked interception arc. The common unblockable ground outline appears before commitment. Counter: Wait outside the worn interception arc, evade the committed lane, and strike during the deliberate return to its starting stance. Repeat-start minimum: 13 s; selection: phase two and later.

**Behavior:** Repeat visible interception patterns around the seal; do not hunt, feed, speak, or acquire Ironhide's proposed injury. Ordinary undercroft guard, Rime Warden, chamber seal, and Revenant remain separate encounter/objective states.

**Additional counters:** Read the worn patrol arc and punish the fixed return stance. Frost applies +8% incoming Impact to this boss, not movement slowdown. No human confession or translated animal speech is needed.

**Proposed phases:**

- **Read the ground (100–60% HP):** Teach ordinary attack, special, and a single rush with generous recoveries; suppress the extended pressure chain and signature.
- **Contested ground (60–25% HP):** After a 1.8 s protected transition with zero damage, enable the authored pressure chain and signature. Keep every listed damage budget unchanged.
- **Last commitment (25–0% HP):** Permit the named desperation once, then return to phase-two selection with a long final recovery. Do not add a hidden global speed or damage multiplier.

**Onyx:** Dani handles the undercroft's constrained interior; Onyx stays at a validated outside position. Do not add an Onyx-only attack or shrink the dragon to bypass the gate. Preserve player-controller attribution for Onyx attacks and status ticks; current boss code rejects other instigators. Neither Onyx nor Dani dies in the intended hopeful ending; no encounter requires a sacrificial dragon move. TTK uses Dani alone. The +15% total DPS sensitivity example shows possible Onyx support without making it a mandatory part of the base HP calculation.

**Reward class:** `Bounty.CaveClear` — single Frostbound chamber-seal completion transaction after Warden and ordinary guard requirements; Warden death itself pays Bounty.None. Do not add Bounty.OptionalBoss on top of the cave reward. Preserve Boss.RimeWarden's existing optional-boss persistence flag while keeping its actual campaign prerequisite role.

**Analytical fight-time target:** 41 base Physical × 1.12 reinforcement × 1.14 attribute scale × 100/(100+32) × 1 actions/s × 0.85 hit rate × 0.57 opportunity = **19.21 DPS**; 2000 HP gives **104.1 s**. With illustrative 15% added Onyx DPS: 90.5 s. This is a calculation, not a playtest.

**Proposed guard:** {"physical_reduction_percent": 40, "elemental_reduction_percent": 20, "scope": "Only an authored, raised and facing guard state; never passive because the mesh looks armored.", "migration": "Replace or explicitly reconcile native .43 and Revenant .64 rules before enabling DEF. Do not stack old hidden mitigation with new ratings by accident."}

**Implementation hooks:** Define enemy stats and typed damage without changing live values until health-scale reconciliation is accepted. Replace native phase multipliers with the selected authored contract; never apply native and proposed multipliers together. Bind every proposed action to a compatible clip, damage notify, guard/parry rule, hit region, and tested recovery. Author the extended sequence rows for regional Paragon bosses before claiming the proposed three-phase moves exist. Preserve encounter victory IDs, campaign locks, and idempotent reward/restore behavior.

**Asset hooks:**

- **existing referenced mesh:** /Game/Scaleborn/Bosses/Ironhide/SK_Ironhide
- **existing recipe:** {"source_pack_hero": "Boris", "source_mesh": "/Game/ParagonBoris/Characters/Heroes/Boris/Meshes/Boris", "clip_recipe": {"Idle": "Idle", "Move": "Jog_Fwd", "Attack": "Primary_A", "Special": "Ultimate", "Hit": "HitReact_Front", "Phase": "E_Inject_Ability", "Death": "Death", "Challenge": "Emote_Roar", "FollowUp": "Primary_B", "Rush": "Q_Tracker_Ability_Success", "Desperation": "Primary_D"}}
- **reuse first:** Existing attacks, phase, hit and death clips; author additional contact choreography only after validating this recipe and cooked package.
- **needs validation or authoring:** phase transition and new sequence timing; readable tell VFX at ordinary and mounted camera heights; distinct attack/impact/roar audio; safe recovery, large-body hit regions, and final-hit camera framing
- **human asset request:** No blanket replacement-model request. Supply licensed missing original sources only after package inventory; approve or commission choreography/audio for gaps that the existing pack cannot cover.

**Source:** [Source/Scaleborn/ScalebornExpedition.cpp:1573](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornExpedition.cpp#L1573-L1593) · [Docs/Scaleborn_World_and_Cast_Bible_v1.md:795](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Docs/Scaleborn_World_and_Cast_Bible_v1.md#L795-L814)

## 6. Camp formations and leader variants

Camp leaders keep the existing source titles. The world bible's personal names remain proposed. Leaders use the same declared damage budgets as their base profile with +3 Impact per complete action and the explicit stats below; do not multiply their proposed damage by the native 1.12 Power bonus.

### Wreckers' salvage yard

Wreckmaster leads the three-member formation at Wreckers' salvage yard. The existing Scatter response governs the survivors when the leader falls, preserving the camp's distinct local behavior.

**ID:** `Camp.PirateBeach` · **Approach:** `Tidemark` · **Region:** `PirateBeach`. Day: hauling salvage from the tide road; night: guarding the salvage piles. Leader loss: **Scatter**.

| Member/source ID | Shared model/profile | Current HP | Proposed HP / DEF / WARD / posture | Reward |
| --- | --- | ---: | --- | --- |
| Wreckmaster / `Camp.PirateBeach.0` | `Black_Orc` | 311.75 | 405 / 38 / 8 / 125 | `Bounty.CampLeader` |
| Orc Raider / `Camp.PirateBeach.1` | `Orc_Raider` | 88 | 135 / 15 / 3 / 65 | `Bounty.Ordinary` |
| Crouching Goblin / `Camp.PirateBeach.2` | `Crouching_Goblin` | 88 | 100 / 8 / 0 / 60 | `Bounty.Ordinary` |

All six elemental resistances, attack timings, typed damage, buildup, tells, and counters inherit the member's complete model profile above. Only the listed leader HP/posture and +3 Impact differ. This explicit variant shares the same asset and does not add another named WorldBoss.

**Behavior/counters:** Maintain source aftermath movement orders and the shared attack-token policy; death of a leader does not create an untelegraphed universal damage buff. Read the base members' tells, separate the flanker from the heavy, and expect the specifically listed loss response.

**Onyx:** Outdoor camps may admit Onyx after spacing and target attribution validation; Ossuary watch requires real cave clearance.

**Reward:** Leader first-clear transaction uses Bounty.CampLeader instead of the base defeat bounty. Followers retain their own single defeat class. Existing rack/recovery equipment remains under its native acquisition rules, without forced new boss loot.

**Asset hooks:** Reuse the three existing population models and work prop; distinct leader silhouette accessory if the current model is hard to read; loss-response animation and callout appropriate to species; no speech for hounds.

**Source:** [Source/Scaleborn/ScalebornWarCamp.cpp:41](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornWarCamp.cpp#L41) · [Source/Scaleborn/ScalebornWarCamp.cpp:308](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornWarCamp.cpp#L308-L331)

### Splitstone hunting lodge

Splitstone huntmaster leads the three-member formation at Splitstone hunting lodge. The existing Charge response governs the survivors when the leader falls, preserving the camp's distinct local behavior.

**ID:** `Camp.NativeAmericanVillage` · **Approach:** `PlainsVillage` · **Region:** `NativeAmericanVillage`. Day: tracking game along the sanctuary trail; night: keeping watch at the stone circle. Leader loss: **Charge**.

| Member/source ID | Shared model/profile | Current HP | Proposed HP / DEF / WARD / posture | Reward |
| --- | --- | ---: | --- | --- |
| Splitstone huntmaster / `Camp.NativeAmericanVillage.0` | `Axe_Giant_Rigged` | 311.75 | 435 / 25 / 5 / 125 | `Bounty.CampLeader` |
| Leather Giant / `Camp.NativeAmericanVillage.1` | `Leather_Giant_Rigged` | 215 | 270 / 18 / 5 / 90 | `Bounty.Elite` |
| Orc Wieh / `Camp.NativeAmericanVillage.2` | `Orc_Wieh` | 88 | 135 / 12 / 6 / 65 | `Bounty.Ordinary` |

All six elemental resistances, attack timings, typed damage, buildup, tells, and counters inherit the member's complete model profile above. Only the listed leader HP/posture and +3 Impact differ. This explicit variant shares the same asset and does not add another named WorldBoss.

**Behavior/counters:** Maintain source aftermath movement orders and the shared attack-token policy; death of a leader does not create an untelegraphed universal damage buff. Read the base members' tells, separate the flanker from the heavy, and expect the specifically listed loss response.

**Onyx:** Outdoor camps may admit Onyx after spacing and target attribution validation; Ossuary watch requires real cave clearance.

**Reward:** Leader first-clear transaction uses Bounty.CampLeader instead of the base defeat bounty. Followers retain their own single defeat class. Existing rack/recovery equipment remains under its native acquisition rules, without forced new boss loot.

**Asset hooks:** Reuse the three existing population models and work prop; distinct leader silhouette accessory if the current model is hard to read; loss-response animation and callout appropriate to species; no speech for hounds.

**Source:** [Source/Scaleborn/ScalebornWarCamp.cpp:43](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornWarCamp.cpp#L43) · [Source/Scaleborn/ScalebornWarCamp.cpp:308](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornWarCamp.cpp#L308-L331)

### Broken Banner watchtower

Banner captain leads the three-member formation at Broken Banner watchtower. The existing Succession response governs the survivors when the leader falls, preserving the camp's distinct local behavior.

**ID:** `Camp.MedievalKingdom` · **Approach:** `KeepMarket` · **Region:** `MedievalKingdom`. Day: inspecting the market road; night: changing the tower watch. Leader loss: **Succession**.

| Member/source ID | Shared model/profile | Current HP | Proposed HP / DEF / WARD / posture | Reward |
| --- | --- | ---: | --- | --- |
| Banner captain / `Camp.MedievalKingdom.0` | `Azure_Deathlord` | 210.25 | 270 / 16 / 28 / 105 | `Bounty.CampLeader` |
| Azure Iceblade Guardian / `Camp.MedievalKingdom.1` | `Azure_Iceblade_Guardian` | 215 | 270 / 38 / 22 / 110 | `Bounty.Elite` |
| Crimson Dark Knight / `Camp.MedievalKingdom.2` | `Crimson_Dark_Knight` | 88 | 145 / 28 / 12 / 75 | `Bounty.Ordinary` |

All six elemental resistances, attack timings, typed damage, buildup, tells, and counters inherit the member's complete model profile above. Only the listed leader HP/posture and +3 Impact differ. This explicit variant shares the same asset and does not add another named WorldBoss.

**Behavior/counters:** Maintain source aftermath movement orders and the shared attack-token policy; death of a leader does not create an untelegraphed universal damage buff. Read the base members' tells, separate the flanker from the heavy, and expect the specifically listed loss response.

**Onyx:** Outdoor camps may admit Onyx after spacing and target attribution validation; Ossuary watch requires real cave clearance.

**Reward:** Leader first-clear transaction uses Bounty.CampLeader instead of the base defeat bounty. Followers retain their own single defeat class. Existing rack/recovery equipment remains under its native acquisition rules, without forced new boss loot.

**Asset hooks:** Reuse the three existing population models and work prop; distinct leader silhouette accessory if the current model is hard to read; loss-response animation and callout appropriate to species; no speech for hounds.

**Source:** [Source/Scaleborn/ScalebornWarCamp.cpp:45](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornWarCamp.cpp#L45) · [Source/Scaleborn/ScalebornWarCamp.cpp:308](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornWarCamp.cpp#L308-L331)

### Copper Jackal toll fort

Jackal tollmaster leads the three-member formation at Copper Jackal toll fort. The existing FallBack response governs the survivors when the leader falls, preserving the camp's distinct local behavior.

**ID:** `Camp.PostApocalypticDesert` · **Approach:** `ThreeWells` · **Region:** `PostApocalypticDesert`. Day: sheltering beside the toll stores; night: intercepting cistern caravans. Leader loss: **FallBack**.

| Member/source ID | Shared model/profile | Current HP | Proposed HP / DEF / WARD / posture | Reward |
| --- | --- | ---: | --- | --- |
| Jackal tollmaster / `Camp.PostApocalypticDesert.0` | `Orc_Monster` | 311.75 | 420 / 30 / 12 / 125 | `Bounty.CampLeader` |
| Desert Devil / `Camp.PostApocalypticDesert.1` | `Desert_Devil_Rigged` | 88 | 130 / 10 / 12 / 65 | `Bounty.Ordinary` |
| Desert Ghoul / `Camp.PostApocalypticDesert.2` | `Desert_Ghoul_Rigged` | 88 | 125 / 6 / 12 / 60 | `Bounty.Ordinary` |

All six elemental resistances, attack timings, typed damage, buildup, tells, and counters inherit the member's complete model profile above. Only the listed leader HP/posture and +3 Impact differ. This explicit variant shares the same asset and does not add another named WorldBoss.

**Behavior/counters:** Maintain source aftermath movement orders and the shared attack-token policy; death of a leader does not create an untelegraphed universal damage buff. Read the base members' tells, separate the flanker from the heavy, and expect the specifically listed loss response.

**Onyx:** Outdoor camps may admit Onyx after spacing and target attribution validation; Ossuary watch requires real cave clearance.

**Reward:** Leader first-clear transaction uses Bounty.CampLeader instead of the base defeat bounty. Followers retain their own single defeat class. Existing rack/recovery equipment remains under its native acquisition rules, without forced new boss loot.

**Asset hooks:** Reuse the three existing population models and work prop; distinct leader silhouette accessory if the current model is hard to read; loss-response animation and callout appropriate to species; no speech for hounds.

**Source:** [Source/Scaleborn/ScalebornWarCamp.cpp:47](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornWarCamp.cpp#L47) · [Source/Scaleborn/ScalebornWarCamp.cpp:308](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornWarCamp.cpp#L308-L331)

### Ossuary watch

Ossuary cantor leads the three-member formation at Ossuary watch. The existing GuardBody response governs the survivors when the leader falls, preserving the camp's distinct local behavior.

**ID:** `Camp.DragonCave` · **Approach:** `DragonCave` · **Region:** `DragonCave`. Day: holding vigil at the ossuary; night: walking the burial passage. Leader loss: **GuardBody**.

| Member/source ID | Shared model/profile | Current HP | Proposed HP / DEF / WARD / posture | Reward |
| --- | --- | ---: | --- | --- |
| Ossuary cantor / `Camp.DragonCave.0` | `Skull_Lich_Villain` | 210.25 | 275 / 12 / 35 / 110 | `Bounty.CampLeader` |
| Hollow Bone Horror / `Camp.DragonCave.1` | `Hollow_Bone_Horror` | 215 | 265 / 24 / 20 / 100 | `Bounty.Elite` |
| Shardbound Wraith / `Camp.DragonCave.2` | `Shardbound_Wraith` | 145 | 175 / 8 / 38 / 80 | `Bounty.Ordinary` |

All six elemental resistances, attack timings, typed damage, buildup, tells, and counters inherit the member's complete model profile above. Only the listed leader HP/posture and +3 Impact differ. This explicit variant shares the same asset and does not add another named WorldBoss.

**Behavior/counters:** Maintain source aftermath movement orders and the shared attack-token policy; death of a leader does not create an untelegraphed universal damage buff. Read the base members' tells, separate the flanker from the heavy, and expect the specifically listed loss response.

**Onyx:** Outdoor camps may admit Onyx after spacing and target attribution validation; Ossuary watch requires real cave clearance.

**Reward:** Leader first-clear transaction uses Bounty.CampLeader instead of the base defeat bounty. Followers retain their own single defeat class. Existing rack/recovery equipment remains under its native acquisition rules, without forced new boss loot.

**Asset hooks:** Reuse the three existing population models and work prop; distinct leader silhouette accessory if the current model is hard to read; loss-response animation and callout appropriate to species; no speech for hounds.

**Source:** [Source/Scaleborn/ScalebornWarCamp.cpp:49](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornWarCamp.cpp#L49) · [Source/Scaleborn/ScalebornWarCamp.cpp:308](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornWarCamp.cpp#L308-L331)

### Cinderjaw den

Cinderjaw alpha leads the three-member formation at Cinderjaw den. The existing EnragePack response governs the survivors when the leader falls, preserving the camp's distinct local behavior.

**ID:** `Camp.VolcanoLand` · **Approach:** `Emberforge` · **Region:** `VolcanoLand`. Day: bedding down at the vent; night: hunting the vent trail together. Leader loss: **EnragePack**.

| Member/source ID | Shared model/profile | Current HP | Proposed HP / DEF / WARD / posture | Reward |
| --- | --- | ---: | --- | --- |
| Cinderjaw alpha / `Camp.VolcanoLand.0` | `Crimson_Eyed_Hellhound` | 127.6 | 220 / 12 / 20 / 100 | `Bounty.CampLeader` |
| Cinder Hellhound / `Camp.VolcanoLand.1` | `Cinder_Hellhound` | 88 | 135 / 8 / 18 / 65 | `Bounty.Ordinary` |
| Crimson Eyed Hellhound / `Camp.VolcanoLand.2` | `Crimson_Eyed_Hellhound` | 88 | 150 / 12 / 20 / 70 | `Bounty.Ordinary` |

All six elemental resistances, attack timings, typed damage, buildup, tells, and counters inherit the member's complete model profile above. Only the listed leader HP/posture and +3 Impact differ. This explicit variant shares the same asset and does not add another named WorldBoss.

**Behavior/counters:** Maintain source aftermath movement orders and the shared attack-token policy; death of a leader does not create an untelegraphed universal damage buff. Read the base members' tells, separate the flanker from the heavy, and expect the specifically listed loss response.

**Onyx:** Outdoor camps may admit Onyx after spacing and target attribution validation; Ossuary watch requires real cave clearance.

**Reward:** Leader first-clear transaction uses Bounty.CampLeader instead of the base defeat bounty. Followers retain their own single defeat class. Existing rack/recovery equipment remains under its native acquisition rules, without forced new boss loot.

**Asset hooks:** Reuse the three existing population models and work prop; distinct leader silhouette accessory if the current model is hard to read; loss-response animation and callout appropriate to species; no speech for hounds.

**Source:** [Source/Scaleborn/ScalebornWarCamp.cpp:51](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornWarCamp.cpp#L51) · [Source/Scaleborn/ScalebornWarCamp.cpp:308](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornWarCamp.cpp#L308-L331)

### Mistbound tollhouse

Mistbound road warden leads the three-member formation at Mistbound tollhouse. The existing HoldRoad response governs the survivors when the leader falls, preserving the camp's distinct local behavior.

**ID:** `Camp.NortheastReach` · **Approach:** `Fjordstead` · **Region:** `NortheastReach`. Day: collecting tolls on the fjord road; night: guarding the longhouse doors. Leader loss: **HoldRoad**.

| Member/source ID | Shared model/profile | Current HP | Proposed HP / DEF / WARD / posture | Reward |
| --- | --- | ---: | --- | --- |
| Mistbound road warden / `Camp.NortheastReach.0` | `Orc_Warden` | 311.75 | 415 / 35 / 15 / 130 | `Bounty.CampLeader` |
| Orc Raider / `Camp.NortheastReach.1` | `Orc_Raider` | 88 | 135 / 15 / 3 / 65 | `Bounty.Ordinary` |
| Black Orc / `Camp.NortheastReach.2` | `Black_Orc` | 215 | 280 / 38 / 8 / 105 | `Bounty.Elite` |

All six elemental resistances, attack timings, typed damage, buildup, tells, and counters inherit the member's complete model profile above. Only the listed leader HP/posture and +3 Impact differ. This explicit variant shares the same asset and does not add another named WorldBoss.

**Behavior/counters:** Maintain source aftermath movement orders and the shared attack-token policy; death of a leader does not create an untelegraphed universal damage buff. Read the base members' tells, separate the flanker from the heavy, and expect the specifically listed loss response.

**Onyx:** Outdoor camps may admit Onyx after spacing and target attribution validation; Ossuary watch requires real cave clearance.

**Reward:** Leader first-clear transaction uses Bounty.CampLeader instead of the base defeat bounty. Followers retain their own single defeat class. Existing rack/recovery equipment remains under its native acquisition rules, without forced new boss loot.

**Asset hooks:** Reuse the three existing population models and work prop; distinct leader silhouette accessory if the current model is hard to read; loss-response animation and callout appropriate to species; no speech for hounds.

**Source:** [Source/Scaleborn/ScalebornWarCamp.cpp:53](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornWarCamp.cpp#L53) · [Source/Scaleborn/ScalebornWarCamp.cpp:308](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornWarCamp.cpp#L308-L331)

### Blackwake customs post

Blackwake smuggler chief leads the three-member formation at Blackwake customs post. The existing Ambush response governs the survivors when the leader falls, preserving the camp's distinct local behavior.

**ID:** `Camp.SoutheastCoast` · **Approach:** `Saltglass` · **Region:** `SoutheastCoast`. Day: posting a lookout above the harbor; night: moving contraband inland. Leader loss: **Ambush**.

| Member/source ID | Shared model/profile | Current HP | Proposed HP / DEF / WARD / posture | Reward |
| --- | --- | ---: | --- | --- |
| Blackwake smuggler chief / `Camp.SoutheastCoast.0` | `Orc_Raider` | 127.6 | 195 / 15 / 3 / 100 | `Bounty.CampLeader` |
| Crouching Goblin / `Camp.SoutheastCoast.1` | `Crouching_Goblin` | 88 | 100 / 8 / 0 / 60 | `Bounty.Ordinary` |
| Orc Jil / `Camp.SoutheastCoast.2` | `Orc_Jil` | 215 | 260 / 28 / 8 / 100 | `Bounty.Elite` |

All six elemental resistances, attack timings, typed damage, buildup, tells, and counters inherit the member's complete model profile above. Only the listed leader HP/posture and +3 Impact differ. This explicit variant shares the same asset and does not add another named WorldBoss.

**Behavior/counters:** Maintain source aftermath movement orders and the shared attack-token policy; death of a leader does not create an untelegraphed universal damage buff. Read the base members' tells, separate the flanker from the heavy, and expect the specifically listed loss response.

**Onyx:** Outdoor camps may admit Onyx after spacing and target attribution validation; Ossuary watch requires real cave clearance.

**Reward:** Leader first-clear transaction uses Bounty.CampLeader instead of the base defeat bounty. Followers retain their own single defeat class. Existing rack/recovery equipment remains under its native acquisition rules, without forced new boss loot.

**Asset hooks:** Reuse the three existing population models and work prop; distinct leader silhouette accessory if the current model is hard to read; loss-response animation and callout appropriate to species; no speech for hounds.

**Source:** [Source/Scaleborn/ScalebornWarCamp.cpp:55](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornWarCamp.cpp#L55) · [Source/Scaleborn/ScalebornWarCamp.cpp:308](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornWarCamp.cpp#L308-L331)

### Stormglass signal post

Stormglass shield captain leads the three-member formation at Stormglass signal post. The existing ShieldWall response governs the survivors when the leader falls, preserving the camp's distinct local behavior.

**ID:** `Camp.NorthwestIsland` · **Approach:** `Keelwick` · **Region:** `NorthwestIsland`. Day: escorting the signal watch; night: watching the grotto approach. Leader loss: **ShieldWall**.

| Member/source ID | Shared model/profile | Current HP | Proposed HP / DEF / WARD / posture | Reward |
| --- | --- | ---: | --- | --- |
| Stormglass shield captain / `Camp.NorthwestIsland.0` | `Azure_Iceblade_Guardian` | 311.75 | 390 / 38 / 22 / 130 | `Bounty.CampLeader` |
| Crimson Dark Knight / `Camp.NorthwestIsland.1` | `Crimson_Dark_Knight` | 88 | 145 / 28 / 12 / 75 | `Bounty.Ordinary` |
| Skeleton Knight / `Camp.NorthwestIsland.2` | `Skeleton_Knight` | 215 | 225 / 32 / 8 / 100 | `Bounty.Elite` |

All six elemental resistances, attack timings, typed damage, buildup, tells, and counters inherit the member's complete model profile above. Only the listed leader HP/posture and +3 Impact differ. This explicit variant shares the same asset and does not add another named WorldBoss.

**Behavior/counters:** Maintain source aftermath movement orders and the shared attack-token policy; death of a leader does not create an untelegraphed universal damage buff. Read the base members' tells, separate the flanker from the heavy, and expect the specifically listed loss response.

**Onyx:** Outdoor camps may admit Onyx after spacing and target attribution validation; Ossuary watch requires real cave clearance.

**Reward:** Leader first-clear transaction uses Bounty.CampLeader instead of the base defeat bounty. Followers retain their own single defeat class. Existing rack/recovery equipment remains under its native acquisition rules, without forced new boss loot.

**Asset hooks:** Reuse the three existing population models and work prop; distinct leader silhouette accessory if the current model is hard to read; loss-response animation and callout appropriate to species; no speech for hounds.

**Source:** [Source/Scaleborn/ScalebornWarCamp.cpp:57](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornWarCamp.cpp#L57) · [Source/Scaleborn/ScalebornWarCamp.cpp:308](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornWarCamp.cpp#L308-L331)

### Rimefang claim camp

Rimefang claim boss leads the three-member formation at Rimefang claim camp. The existing FanOut response governs the survivors when the leader falls, preserving the camp's distinct local behavior.

**ID:** `Camp.SouthwestIsland` · **Approach:** `Whitevein` · **Region:** `SouthwestIsland`. Day: escorting ore down the claim road; night: guarding the mine stores. Leader loss: **FanOut**.

| Member/source ID | Shared model/profile | Current HP | Proposed HP / DEF / WARD / posture | Reward |
| --- | --- | ---: | --- | --- |
| Rimefang claim boss / `Camp.SouthwestIsland.0` | `Frost_Giant_Rigged` | 311.75 | 480 / 32 / 24 / 135 | `Bounty.CampLeader` |
| Bearded Giant / `Camp.SouthwestIsland.1` | `Bearded_Giant_Rigged` | 215 | 290 / 22 / 8 / 100 | `Bounty.Elite` |
| Neon Ironfang Tiger / `Camp.SouthwestIsland.2` | `Neon_Ironfang_Tiger` | 88 | 150 / 15 / 12 / 70 | `Bounty.Ordinary` |

All six elemental resistances, attack timings, typed damage, buildup, tells, and counters inherit the member's complete model profile above. Only the listed leader HP/posture and +3 Impact differ. This explicit variant shares the same asset and does not add another named WorldBoss.

**Behavior/counters:** Maintain source aftermath movement orders and the shared attack-token policy; death of a leader does not create an untelegraphed universal damage buff. Read the base members' tells, separate the flanker from the heavy, and expect the specifically listed loss response.

**Onyx:** Outdoor camps may admit Onyx after spacing and target attribution validation; Ossuary watch requires real cave clearance.

**Reward:** Leader first-clear transaction uses Bounty.CampLeader instead of the base defeat bounty. Followers retain their own single defeat class. Existing rack/recovery equipment remains under its native acquisition rules, without forced new boss loot.

**Asset hooks:** Reuse the three existing population models and work prop; distinct leader silhouette accessory if the current model is hard to read; loss-response animation and callout appropriate to species; no speech for hounds.

**Source:** [Source/Scaleborn/ScalebornWarCamp.cpp:59](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornWarCamp.cpp#L59) · [Source/Scaleborn/ScalebornWarCamp.cpp:308](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornWarCamp.cpp#L308-L331)

## 7. Proposed finale encounter

### The Antagonist — Finale Encounter

**ID:** `Proposal.FinaleAntagonist` · **Classification:** proposed campaign finale; separate from existing WorldBoss count · **Name status:** role label only; Lord Severin Veyl remains the world bible's proposed name, not confirmed canon.

The final opponent tries to complete a rite that requires the last Dragonborn while Dani and Onyx fight to stop it in her homeland. The encounter ends with Dani delivering the killing blow through Shattered Oath, and both partners survive with their bond intact.

**Description status:** proposed encounter staging constrained by the established ending and the bible's explicitly proposed details.

**Current source:** `None`; raw HP None; raw damage `null`.

**Proposed stats:** HP **3300**, DEF **38**, WARD **30**, posture **230**. Resistance ratings: Fire 0, Frost 0, Storm 0, Arcane 20, Venom 0, Corruption 30. Physical uses DEF alone.

| Proposed action | Raw typed damage / whole action | Impact | Windup / active / recovery (s) | Contacts | Block / parry | Buildup |
| --- | --- | ---: | --- | ---: | --- | --- |
| Measured cut | 62 Physical | 26 | 0.82 / 0.18 / 0.95 | 1 | Yes / Yes | None |
| Binding cross | 48 Physical + 32 Arcane | 38 | 1.3 / 0.65 / 1.35 | 2 | No / No | None |
| Claimant's return | 66 Physical | 30 | 0.85 / 0.18 / 1.1 | 1 | Yes / Yes | None |
| Interrupted rite pulse | 45 Physical + 45 Corruption | 44 | 1.65 / 0.25 / 1.6 | 1 | No / No | None |
| Last claim | 95 Physical | 46 | 1.1 / 1.4 / 1.7 | 3 | Yes / Yes | None |

**Tells and counters:**

- **Measured cut:** The antagonist squares the sword shoulder and sets the lead foot. Counter: Parry the visible contact or evade to the open side and punish recovery. Repeat-start minimum: 0 s; selection: normal selection.
- **Binding cross:** Two ritual lines illuminate separately, each leaving an open lane. Counter: Cross the first spent line and avoid the second; no forced grab or health-percentage tick occurs. Repeat-start minimum: 9 s; selection: normal selection.
- **Claimant's return:** A raised blade catches light, then withdraws before the counter. Counter: Stop pressing the visible guard and bait the counter into empty ground. Repeat-start minimum: 5 s; selection: normal selection.
- **Interrupted rite pulse:** The ritual focus brightens from base to crown while one escape corridor remains dark. Counter: Use the unlit lane or validated cover, then punish the spent casting stance. Repeat-start minimum: 14 s; selection: normal selection.
- **Last claim:** Three separated shoulder resets declare three contacts, followed by a visible loss of balance. Counter: Defend through the declared last contact and take the full recovery. Repeat-start minimum: 12 s; selection: normal selection.

**Behavior:** The antagonist's pre-midpoint ignorance of Dani's survival remains intact; this late encounter cannot retroactively make every earlier enemy an informed agent. Any paired capture/escape staging uses an authored reversible failure/retry flow, never an unavoidable completion of the sacrifice. No late mandatory loot, separate sixth shard, or optional-boss completion requirement is added.

**Additional counters:** A consistent sword guard/counter rhythm readable ritual lanes and real cover Onyx's support creates space but does not replace Dani's required final attack

**Proposed phases:**

- **Contest the rite (100–60% HP):** Teach the cut, counter, and two-lane ritual attack; Onyx keeps a separate approach open through authored, nonlethal support.
- **Break the control (60–20% HP):** A protected zero-damage transition introduces the rite pulse and shared attack sequence; either partner can contribute damage with correct ownership.
- **The final claim (20–0% HP):** Use the last sequence with readable recovery, then gate lethal resolution to Dani's equipped Shattered Oath action. Other attacks and status ticks may bring health to the protected minimum but cannot deliver the final killing blow.

**Onyx:** Ground and short aerial support from verified arena positions; let Onyx disrupt a secondary pressure lane without becoming a mandatory damage sponge. Prevent dragon damage and status ticks from delivering the antagonist's final blow; protect both partners during authored concluding staging.

**Reward class:** `Bounty.None` — campaign completion state and existing agreed narrative rewards; economic award is unresolved, not invented here.

**Analytical fight-time target:** 52 base Physical × 1.30 reinforcement × 1.20 attribute scale × 100/(100+38) × 1 actions/s × 0.85 hit rate × 0.58 opportunity = **28.98 DPS**; 3300 HP gives **113.9 s**. With illustrative 15% added Onyx DPS: 99.0 s. This is a calculation, not a playtest.

**Required final-kill contract:** ShatteredOath Dani 1 At the lethal boundary show a clear authored prompt or equip affordance for the already-restored sword; no surprise ownership loss, extra shard, forge fee, or new required component. Use actual stable equipment and attacker identity, not a display-name match. Snapshots and damage-over-time may not bypass the final state. Both Dani and Onyx survive. The final strike need not make Shattered Oath the highest-DPS weapon.

**Implementation hooks:** New encounter definition and persistent finale-state transaction authoritative ShatteredOath lethal gate including projectile/tick ownership player-readable sword equip affordance authored transition and final camera with failure recovery

**Asset hooks:**

- **required decision:** Confirm final antagonist visual identity and exact arena staging; proposed proper name is not automatically approved.
- **user provide or approve:** Licensed final antagonist model with skeletal rig, textures/material sources, and compatible weapon; finale sword/ritual attack and reaction motion sources or authorization to author them; matched final strike staging for Dani and antagonist, plus Onyx's surviving reaction; ritual focus/arena dressing assets or an approved reuse plan; voice performance plan for authored finale lines, or an intentional text-only presentation
- **team can author:** timing and damage notifies; ritual lane VFX and readable telegraphs; arena blockout, collision and cameras; placeholder audio using licensed existing sources; final state machine and acceptance tests

**Source:** [Docs/Scaleborn_World_and_Cast_Bible_v1.md:814](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Docs/Scaleborn_World_and_Cast_Bible_v1.md#L814-L820)

## 8. Full source coverage mapping

The following 130 mapping rows distinguish model definitions, camp members, guard placements, siege sites, and boss encounter identities. They are not a claim that 130 actors are simultaneously loaded.

| Source system | Source ID or authored placement | Design profile | Region/location | Evidence |
| --- | --- | --- | --- | --- |
| Population | `Crouching_Goblin` | `Population.Crouching_Goblin` | PirateBeach / WreckEnemies | [Source/Scaleborn/ScalebornPopulation.cpp:41](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulation.cpp#L41) |
| Population | `Skeleton_Knight` | `Population.Skeleton_Knight` | PirateBeach / WreckEnemies | [Source/Scaleborn/ScalebornPopulation.cpp:42](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulation.cpp#L42) |
| Population | `Headless_Horseman` | `Population.Headless_Horseman` | PirateBeach / WreckEnemies | [Source/Scaleborn/ScalebornPopulation.cpp:43](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulation.cpp#L43) |
| Population | `Bloodbound_Skeleton_Berserker` | `Population.Bloodbound_Skeleton_Berserker` | PirateBeach / CoveEnemies | [Source/Scaleborn/ScalebornPopulation.cpp:46](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulation.cpp#L46) |
| Population | `Axe_Giant_Rigged` | `Population.Axe_Giant_Rigged` | NativeAmericanVillage / VillageEnemies | [Source/Scaleborn/ScalebornPopulation.cpp:59](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulation.cpp#L59) |
| Population | `Bearded_Giant_Rigged` | `Population.Bearded_Giant_Rigged` | NativeAmericanVillage / VillageEnemies | [Source/Scaleborn/ScalebornPopulation.cpp:60](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulation.cpp#L60) |
| Population | `Leather_Giant_Rigged` | `Population.Leather_Giant_Rigged` | NativeAmericanVillage / VillageEnemies | [Source/Scaleborn/ScalebornPopulation.cpp:61](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulation.cpp#L61) |
| Population | `Ogre_Giant_Rigged` | `Population.Ogre_Giant_Rigged` | NativeAmericanVillage / VillageEnemies | [Source/Scaleborn/ScalebornPopulation.cpp:62](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulation.cpp#L62) |
| Population | `Troll_Giant_Rigged` | `Population.Troll_Giant_Rigged` | NativeAmericanVillage / VillageEnemies | [Source/Scaleborn/ScalebornPopulation.cpp:63](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulation.cpp#L63) |
| Population | `Crimson_Dark_Knight` | `Population.Crimson_Dark_Knight` | MedievalKingdom / KeepEnemies | [Source/Scaleborn/ScalebornPopulation.cpp:72](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulation.cpp#L72) |
| Population | `Azure_Deathlord` | `Population.Azure_Deathlord` | MedievalKingdom / KeepEnemies | [Source/Scaleborn/ScalebornPopulation.cpp:73](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulation.cpp#L73) |
| Population | `Azure_Iceblade_Guardian` | `Population.Azure_Iceblade_Guardian` | MedievalKingdom / KeepEnemies | [Source/Scaleborn/ScalebornPopulation.cpp:74](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulation.cpp#L74) |
| Population | `Frost_Giant_Rigged` | `Population.Frost_Giant_Rigged` | MedievalKingdom / KeepEnemies | [Source/Scaleborn/ScalebornPopulation.cpp:75](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulation.cpp#L75) |
| Population | `Halloween_Butcher` | `Population.Halloween_Butcher` | MedievalKingdom / KeepEnemies | [Source/Scaleborn/ScalebornPopulation.cpp:76](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulation.cpp#L76) |
| Population | `Desert_Devil_Rigged` | `Population.Desert_Devil_Rigged` | PostApocalypticDesert / DesertEnemies | [Source/Scaleborn/ScalebornPopulation.cpp:79](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulation.cpp#L79) |
| Population | `Desert_Ghoul_Rigged` | `Population.Desert_Ghoul_Rigged` | PostApocalypticDesert / DesertEnemies | [Source/Scaleborn/ScalebornPopulation.cpp:80](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulation.cpp#L80) |
| Population | `Mutated_Humanoid` | `Population.Mutated_Humanoid` | PostApocalypticDesert / DesertEnemies | [Source/Scaleborn/ScalebornPopulation.cpp:81](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulation.cpp#L81) |
| Population | `Neon_Ironfang_Tiger` | `Population.Neon_Ironfang_Tiger` | PostApocalypticDesert / DesertEnemies | [Source/Scaleborn/ScalebornPopulation.cpp:82](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulation.cpp#L82) |
| Population | `Two_Headed_Giant_Rigged` | `Population.Two_Headed_Giant_Rigged` | PostApocalypticDesert / DesertEnemies | [Source/Scaleborn/ScalebornPopulation.cpp:83](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulation.cpp#L83) |
| Population | `Cyclops_Giant_Rigged` | `Population.Cyclops_Giant_Rigged` | PostApocalypticDesert / DesertEnemies | [Source/Scaleborn/ScalebornPopulation.cpp:84](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulation.cpp#L84) |
| Population | `Hollow_Bone_Horror` | `Population.Hollow_Bone_Horror` | DragonCave / CaveEnemies | [Source/Scaleborn/ScalebornPopulation.cpp:91](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulation.cpp#L91) |
| Population | `The_Wailing_Horror` | `Population.The_Wailing_Horror` | DragonCave / CaveEnemies | [Source/Scaleborn/ScalebornPopulation.cpp:92](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulation.cpp#L92) |
| Population | `Skull_Lich_Villain` | `Population.Skull_Lich_Villain` | DragonCave / CaveEnemies | [Source/Scaleborn/ScalebornPopulation.cpp:93](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulation.cpp#L93) |
| Population | `Shardbound_Wraith` | `Population.Shardbound_Wraith` | DragonCave / CaveEnemies | [Source/Scaleborn/ScalebornPopulation.cpp:94](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulation.cpp#L94) |
| Population | `Minotaur_Rigged` | `Population.Minotaur_Rigged` | DragonCave / CaveEnemies | [Source/Scaleborn/ScalebornPopulation.cpp:95](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulation.cpp#L95) |
| Population | `Abyss_Lord_Demon` | `Population.Abyss_Lord_Demon` | VolcanoLand / VolcanoEnemies | [Source/Scaleborn/ScalebornPopulation.cpp:103](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulation.cpp#L103) |
| Population | `Goraktul_Four_Armed_Warlord` | `Population.Goraktul_Four_Armed_Warlord` | VolcanoLand / VolcanoEnemies | [Source/Scaleborn/ScalebornPopulation.cpp:104](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulation.cpp#L104) |
| Population | `Molten_Forge_Guardian` | `Population.Molten_Forge_Guardian` | VolcanoLand / VolcanoEnemies | [Source/Scaleborn/ScalebornPopulation.cpp:105](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulation.cpp#L105) |
| Population | `Shadowbane_Archon` | `Population.Shadowbane_Archon` | VolcanoLand / VolcanoEnemies | [Source/Scaleborn/ScalebornPopulation.cpp:106](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulation.cpp#L106) |
| Population | `Orc_Raider` | `Population.Orc_Raider` | PirateBeach / WreckArchive | [Source/Scaleborn/ScalebornPopulation.cpp:112](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulation.cpp#L112) |
| Population | `Black_Orc` | `Population.Black_Orc` | PirateBeach / WreckArchive | [Source/Scaleborn/ScalebornPopulation.cpp:113](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulation.cpp#L113) |
| Population | `Orc_Brute` | `Population.Orc_Brute` | MedievalKingdom / KingdomArchive | [Source/Scaleborn/ScalebornPopulation.cpp:117](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulation.cpp#L117) |
| Population | `Orc_Wieh` | `Population.Orc_Wieh` | NativeAmericanVillage / VillageArchive | [Source/Scaleborn/ScalebornPopulation.cpp:120](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulation.cpp#L120) |
| Population | `Orc_Jil` | `Population.Orc_Jil` | NativeAmericanVillage / VillageArchive | [Source/Scaleborn/ScalebornPopulation.cpp:121](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulation.cpp#L121) |
| Population | `Desert_Titan` | `Population.Desert_Titan` | PostApocalypticDesert / DuneArchive | [Source/Scaleborn/ScalebornPopulation.cpp:124](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulation.cpp#L124) |
| Population | `Orc_Monster` | `Population.Orc_Monster` | PostApocalypticDesert / DuneArchive | [Source/Scaleborn/ScalebornPopulation.cpp:125](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulation.cpp#L125) |
| Population | `Crimson_Eyed_Hellhound` | `Population.Crimson_Eyed_Hellhound` | VolcanoLand / VolcanoArchive | [Source/Scaleborn/ScalebornPopulation.cpp:128](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulation.cpp#L128) |
| Population | `Fire_Demon_Hellhound` | `Population.Fire_Demon_Hellhound` | VolcanoLand / VolcanoRidgeArchive | [Source/Scaleborn/ScalebornPopulation.cpp:131](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulation.cpp#L131) |
| Population | `Cinder_Hellhound` | `Population.Cinder_Hellhound` | VolcanoLand / VolcanoFoothillsArchive | [Source/Scaleborn/ScalebornPopulation.cpp:134](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulation.cpp#L134) |
| Population | `Orc_Warden` | `Population.Orc_Warden` | NortheastReach / ReachArchive | [Source/Scaleborn/ScalebornPopulation.cpp:137](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulation.cpp#L137) |
| Population | `Monkey_King` | `Population.Monkey_King` | NortheastReach / TombTrailArchive | [Source/Scaleborn/ScalebornPopulation.cpp:140](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulation.cpp#L140) |
| WarCamp | `Camp.PirateBeach.0` | `Population.Black_Orc` | PirateBeach / Wreckers' salvage yard | [Source/Scaleborn/ScalebornWarCamp.cpp:41](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornWarCamp.cpp#L41) |
| WarCamp | `Camp.PirateBeach.1` | `Population.Orc_Raider` | PirateBeach / Wreckers' salvage yard | [Source/Scaleborn/ScalebornWarCamp.cpp:41](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornWarCamp.cpp#L41) |
| WarCamp | `Camp.PirateBeach.2` | `Population.Crouching_Goblin` | PirateBeach / Wreckers' salvage yard | [Source/Scaleborn/ScalebornWarCamp.cpp:41](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornWarCamp.cpp#L41) |
| WarCamp | `Camp.NativeAmericanVillage.0` | `Population.Axe_Giant_Rigged` | NativeAmericanVillage / Splitstone hunting lodge | [Source/Scaleborn/ScalebornWarCamp.cpp:43](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornWarCamp.cpp#L43) |
| WarCamp | `Camp.NativeAmericanVillage.1` | `Population.Leather_Giant_Rigged` | NativeAmericanVillage / Splitstone hunting lodge | [Source/Scaleborn/ScalebornWarCamp.cpp:43](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornWarCamp.cpp#L43) |
| WarCamp | `Camp.NativeAmericanVillage.2` | `Population.Orc_Wieh` | NativeAmericanVillage / Splitstone hunting lodge | [Source/Scaleborn/ScalebornWarCamp.cpp:43](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornWarCamp.cpp#L43) |
| WarCamp | `Camp.MedievalKingdom.0` | `Population.Azure_Deathlord` | MedievalKingdom / Broken Banner watchtower | [Source/Scaleborn/ScalebornWarCamp.cpp:45](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornWarCamp.cpp#L45) |
| WarCamp | `Camp.MedievalKingdom.1` | `Population.Azure_Iceblade_Guardian` | MedievalKingdom / Broken Banner watchtower | [Source/Scaleborn/ScalebornWarCamp.cpp:45](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornWarCamp.cpp#L45) |
| WarCamp | `Camp.MedievalKingdom.2` | `Population.Crimson_Dark_Knight` | MedievalKingdom / Broken Banner watchtower | [Source/Scaleborn/ScalebornWarCamp.cpp:45](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornWarCamp.cpp#L45) |
| WarCamp | `Camp.PostApocalypticDesert.0` | `Population.Orc_Monster` | PostApocalypticDesert / Copper Jackal toll fort | [Source/Scaleborn/ScalebornWarCamp.cpp:47](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornWarCamp.cpp#L47) |
| WarCamp | `Camp.PostApocalypticDesert.1` | `Population.Desert_Devil_Rigged` | PostApocalypticDesert / Copper Jackal toll fort | [Source/Scaleborn/ScalebornWarCamp.cpp:47](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornWarCamp.cpp#L47) |
| WarCamp | `Camp.PostApocalypticDesert.2` | `Population.Desert_Ghoul_Rigged` | PostApocalypticDesert / Copper Jackal toll fort | [Source/Scaleborn/ScalebornWarCamp.cpp:47](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornWarCamp.cpp#L47) |
| WarCamp | `Camp.DragonCave.0` | `Population.Skull_Lich_Villain` | DragonCave / Ossuary watch | [Source/Scaleborn/ScalebornWarCamp.cpp:49](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornWarCamp.cpp#L49) |
| WarCamp | `Camp.DragonCave.1` | `Population.Hollow_Bone_Horror` | DragonCave / Ossuary watch | [Source/Scaleborn/ScalebornWarCamp.cpp:49](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornWarCamp.cpp#L49) |
| WarCamp | `Camp.DragonCave.2` | `Population.Shardbound_Wraith` | DragonCave / Ossuary watch | [Source/Scaleborn/ScalebornWarCamp.cpp:49](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornWarCamp.cpp#L49) |
| WarCamp | `Camp.VolcanoLand.0` | `Population.Crimson_Eyed_Hellhound` | VolcanoLand / Cinderjaw den | [Source/Scaleborn/ScalebornWarCamp.cpp:51](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornWarCamp.cpp#L51) |
| WarCamp | `Camp.VolcanoLand.1` | `Population.Cinder_Hellhound` | VolcanoLand / Cinderjaw den | [Source/Scaleborn/ScalebornWarCamp.cpp:51](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornWarCamp.cpp#L51) |
| WarCamp | `Camp.VolcanoLand.2` | `Population.Crimson_Eyed_Hellhound` | VolcanoLand / Cinderjaw den | [Source/Scaleborn/ScalebornWarCamp.cpp:51](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornWarCamp.cpp#L51) |
| WarCamp | `Camp.NortheastReach.0` | `Population.Orc_Warden` | NortheastReach / Mistbound tollhouse | [Source/Scaleborn/ScalebornWarCamp.cpp:53](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornWarCamp.cpp#L53) |
| WarCamp | `Camp.NortheastReach.1` | `Population.Orc_Raider` | NortheastReach / Mistbound tollhouse | [Source/Scaleborn/ScalebornWarCamp.cpp:53](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornWarCamp.cpp#L53) |
| WarCamp | `Camp.NortheastReach.2` | `Population.Black_Orc` | NortheastReach / Mistbound tollhouse | [Source/Scaleborn/ScalebornWarCamp.cpp:53](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornWarCamp.cpp#L53) |
| WarCamp | `Camp.SoutheastCoast.0` | `Population.Orc_Raider` | SoutheastCoast / Blackwake customs post | [Source/Scaleborn/ScalebornWarCamp.cpp:55](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornWarCamp.cpp#L55) |
| WarCamp | `Camp.SoutheastCoast.1` | `Population.Crouching_Goblin` | SoutheastCoast / Blackwake customs post | [Source/Scaleborn/ScalebornWarCamp.cpp:55](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornWarCamp.cpp#L55) |
| WarCamp | `Camp.SoutheastCoast.2` | `Population.Orc_Jil` | SoutheastCoast / Blackwake customs post | [Source/Scaleborn/ScalebornWarCamp.cpp:55](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornWarCamp.cpp#L55) |
| WarCamp | `Camp.NorthwestIsland.0` | `Population.Azure_Iceblade_Guardian` | NorthwestIsland / Stormglass signal post | [Source/Scaleborn/ScalebornWarCamp.cpp:57](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornWarCamp.cpp#L57) |
| WarCamp | `Camp.NorthwestIsland.1` | `Population.Crimson_Dark_Knight` | NorthwestIsland / Stormglass signal post | [Source/Scaleborn/ScalebornWarCamp.cpp:57](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornWarCamp.cpp#L57) |
| WarCamp | `Camp.NorthwestIsland.2` | `Population.Skeleton_Knight` | NorthwestIsland / Stormglass signal post | [Source/Scaleborn/ScalebornWarCamp.cpp:57](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornWarCamp.cpp#L57) |
| WarCamp | `Camp.SouthwestIsland.0` | `Population.Frost_Giant_Rigged` | SouthwestIsland / Rimefang claim camp | [Source/Scaleborn/ScalebornWarCamp.cpp:59](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornWarCamp.cpp#L59) |
| WarCamp | `Camp.SouthwestIsland.1` | `Population.Bearded_Giant_Rigged` | SouthwestIsland / Rimefang claim camp | [Source/Scaleborn/ScalebornWarCamp.cpp:59](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornWarCamp.cpp#L59) |
| WarCamp | `Camp.SouthwestIsland.2` | `Population.Neon_Ironfang_Tiger` | SouthwestIsland / Rimefang claim camp | [Source/Scaleborn/ScalebornWarCamp.cpp:59](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornWarCamp.cpp#L59) |
| GameMode | `Pirate Beach starting watch` | `Sentry.Sentry` | PirateBeach /  | [Source/Scaleborn/ScalebornGameMode.cpp:243](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornGameMode.cpp#L243) |
| GameMode | `Pirate Beach starting shield watch` | `Sentry.Shield` | PirateBeach /  | [Source/Scaleborn/ScalebornGameMode.cpp:251](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornGameMode.cpp#L251) |
| GameMode | `Wreck deck archer` | `Sentry.Archer` | PirateBeach /  | [Source/Scaleborn/ScalebornGameMode.cpp:271](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornGameMode.cpp#L271) |
| GameMode | `Beach approach charger` | `Sentry.Charger` | PirateBeach /  | [Source/Scaleborn/ScalebornGameMode.cpp:272](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornGameMode.cpp#L272) |
| FabRegions | `Temple shield guard` | `Sentry.Shield` | VolcanoLand/FabTemple /  | [Scripts/setup_fab_locations.py:268](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Scripts/setup_fab_locations.py#L268) |
| FabRegions | `Temple gallery archer` | `Sentry.Archer` | VolcanoLand/FabTemple /  | [Scripts/setup_fab_locations.py:269](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Scripts/setup_fab_locations.py#L269) |
| FabRegions | `Gatehouse shield guard` | `Sentry.Shield` | DragonCave/DwarvenCitadel /  | [Scripts/setup_fab_outposts.py:130](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Scripts/setup_fab_outposts.py#L130) |
| FabRegions | `Bridgehead archer` | `Sentry.Archer` | DragonCave/DwarvenCitadel /  | [Scripts/setup_fab_outposts.py:131](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Scripts/setup_fab_outposts.py#L131) |
| FabRegions | `Treasury charger` | `Sentry.Charger` | DragonCave/DwarvenCitadel /  | [Scripts/setup_fab_outposts.py:132](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Scripts/setup_fab_outposts.py#L132) |
| FabRegions | `Courtyard archer` | `Sentry.Archer` | MedievalKingdom/ElvenWinterWatchtower /  | [Scripts/setup_fab_outposts.py:253](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Scripts/setup_fab_outposts.py#L253) |
| FabRegions | `Watchtower landing shield guard` | `Sentry.Shield` | MedievalKingdom/ElvenWinterWatchtower /  | [Scripts/setup_fab_outposts.py:254](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Scripts/setup_fab_outposts.py#L254) |
| FabRegions | `Watchtower outlook guard` | `Sentry.Sentry` | MedievalKingdom/ElvenWinterWatchtower /  | [Scripts/setup_fab_outposts.py:255](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Scripts/setup_fab_outposts.py#L255) |
| FabRegions | `Cemetery sentry` | `Sentry.Shield` | NortheastReach/Churchyard /  | [Scripts/setup_northeast_reach.py:181](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Scripts/setup_northeast_reach.py#L181) |
| FabRegions | `Temple charger` | `Sentry.Charger` | NortheastReach/BoneTemple /  | [Scripts/setup_northeast_reach.py:220](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Scripts/setup_northeast_reach.py#L220) |
| FabRegions | `Temple archer` | `Sentry.Archer` | NortheastReach/BoneTemple /  | [Scripts/setup_northeast_reach.py:221](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Scripts/setup_northeast_reach.py#L221) |
| FabRegions | `Keep shield guard` | `Sentry.Shield` | NortheastReach/CastleOfEternalMist /  | [Scripts/setup_northeast_reach.py:240](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Scripts/setup_northeast_reach.py#L240) |
| FabRegions | `Keep archer` | `Sentry.Archer` | NortheastReach/CastleOfEternalMist /  | [Scripts/setup_northeast_reach.py:241](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Scripts/setup_northeast_reach.py#L241) |
| FabRegions | `Keep charger` | `Sentry.Charger` | NortheastReach/CastleOfEternalMist /  | [Scripts/setup_northeast_reach.py:242](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Scripts/setup_northeast_reach.py#L242) |
| FabRegions | `Fortress shield guard` | `Sentry.Shield` | SoutheastCoast/SeaCliffFortress /  | [Scripts/setup_southeast_coast.py:352](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Scripts/setup_southeast_coast.py#L352) |
| FabRegions | `Fortress archer` | `Sentry.Archer` | SoutheastCoast/SeaCliffFortress /  | [Scripts/setup_southeast_coast.py:353](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Scripts/setup_southeast_coast.py#L353) |
| FabRegions | `Cursed village charger` | `Sentry.Charger` | SoutheastCoast/CursedVillage /  | [Scripts/setup_southeast_coast.py:389](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Scripts/setup_southeast_coast.py#L389) |
| FabRegions | `Cursed village archer` | `Sentry.Archer` | SoutheastCoast/CursedVillage /  | [Scripts/setup_southeast_coast.py:390](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Scripts/setup_southeast_coast.py#L390) |
| FabRegions | `Cemetery guardian` | `Sentry.Shield` | SoutheastCoast/Cemetery /  | [Scripts/setup_southeast_coast.py:391](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Scripts/setup_southeast_coast.py#L391) |
| Arena | `Arena opening shield guard` | `Sentry.Shield` | SoutheastCoast/Arena /  | [Scripts/setup_southeast_coast.py:322](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Scripts/setup_southeast_coast.py#L322) |
| Arena | `Arena opening charger` | `Sentry.Charger` | SoutheastCoast/Arena /  | [Scripts/setup_southeast_coast.py:323](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Scripts/setup_southeast_coast.py#L323) |
| Arena | `Arena opening archer` | `Sentry.Archer` | SoutheastCoast/Arena /  | [Scripts/setup_southeast_coast.py:324](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Scripts/setup_southeast_coast.py#L324) |
| Arena | `Arena second-round shield` | `Sentry.Shield` | SoutheastCoast/Arena /  | [Source/Scaleborn/ScalebornArenaTrial.cpp:44](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornArenaTrial.cpp#L44) |
| Arena | `Arena second-round charger` | `Sentry.Charger` | SoutheastCoast/Arena /  | [Source/Scaleborn/ScalebornArenaTrial.cpp:44](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornArenaTrial.cpp#L44) |
| Expedition | `Last Ash cache lurker` | `Sentry.Charger` | VolcanoLand/LastAsh /  | [Source/Scaleborn/ScalebornExpedition.cpp:600](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornExpedition.cpp#L600) |
| FabRegions | `Hidden Tomb Shield` | `Sentry.Shield` | NortheastReach/Hidden Tomb /  | [Scripts/setup_northeast_reach.py:433](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Scripts/setup_northeast_reach.py#L433) |
| FabRegions | `Hidden Tomb Charger` | `Sentry.Charger` | NortheastReach/Hidden Tomb /  | [Scripts/setup_northeast_reach.py:434](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Scripts/setup_northeast_reach.py#L434) |
| FabRegions | `Hidden Tomb Archer` | `Sentry.Archer` | NortheastReach/Hidden Tomb /  | [Scripts/setup_northeast_reach.py:435](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Scripts/setup_northeast_reach.py#L435) |
| FabRegions | `CryptForge Shield` | `Sentry.Shield` | NortheastReach/CryptForge /  | [Scripts/setup_northeast_reach.py:433](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Scripts/setup_northeast_reach.py#L433) |
| FabRegions | `CryptForge Charger` | `Sentry.Charger` | NortheastReach/CryptForge /  | [Scripts/setup_northeast_reach.py:434](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Scripts/setup_northeast_reach.py#L434) |
| FabRegions | `CryptForge Archer` | `Sentry.Archer` | NortheastReach/CryptForge /  | [Scripts/setup_northeast_reach.py:435](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Scripts/setup_northeast_reach.py#L435) |
| Expedition | `IceCaves Sentry` | `Sentry.Sentry` | SouthwestIsland/IceCaves /  | [Source/Scaleborn/ScalebornExpedition.cpp:1566](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornExpedition.cpp#L1566) |
| Expedition | `IceCaves Shield` | `Sentry.Shield` | SouthwestIsland/IceCaves /  | [Source/Scaleborn/ScalebornExpedition.cpp:1566](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornExpedition.cpp#L1566) |
| Expedition | `SmugglerTunnels Sentry` | `Sentry.Sentry` | NortheastReach/SmugglerTunnels /  | [Source/Scaleborn/ScalebornExpedition.cpp:1566](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornExpedition.cpp#L1566) |
| Expedition | `SmugglerTunnels Shield` | `Sentry.Shield` | NortheastReach/SmugglerTunnels /  | [Source/Scaleborn/ScalebornExpedition.cpp:1566](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornExpedition.cpp#L1566) |
| Expedition | `SealedCistern Sentry` | `Sentry.Sentry` | PostApocalypticDesert/SealedCistern /  | [Source/Scaleborn/ScalebornExpedition.cpp:1566](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornExpedition.cpp#L1566) |
| Expedition | `SealedCistern Shield` | `Sentry.Shield` | PostApocalypticDesert/SealedCistern /  | [Source/Scaleborn/ScalebornExpedition.cpp:1566](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornExpedition.cpp#L1566) |
| Expedition | `Frostbound ordinary guard` | `Sentry.Sentry` | MedievalKingdom/Frostbound /  | [Source/Scaleborn/ScalebornExpedition.cpp:1566](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornExpedition.cpp#L1566) |
| Ballista | `Ballista.WreckApproach` | `Siege.Ballista` | PirateBeach /  | [Source/Scaleborn/ScalebornSiegeSites.cpp:295](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornSiegeSites.cpp#L295) |
| Ballista | `Ballista.CoveBluff` | `Siege.Ballista` | PirateBeach /  | [Source/Scaleborn/ScalebornSiegeSites.cpp:298](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornSiegeSites.cpp#L298) |
| Ballista | `Ballista.KeepRoad` | `Siege.Ballista` | MedievalKingdom /  | [Source/Scaleborn/ScalebornSiegeSites.cpp:313](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornSiegeSites.cpp#L313) |
| Ballista | `Ballista.DesertPass` | `Siege.Ballista` | PostApocalypticDesert /  | [Source/Scaleborn/ScalebornSiegeSites.cpp:320](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornSiegeSites.cpp#L320) |
| WorldBoss/SiegeSites | `Boss.Empress` | `Boss.Empress` | PirateBeach /  | [Source/Scaleborn/ScalebornWorldBoss.cpp:66](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornWorldBoss.cpp#L66) |
| WorldBoss/SiegeSites | `Oath.Wreck` | `Oath.Wreck` | PirateBeach /  | [Source/Scaleborn/ScalebornWorldBoss.cpp:72](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornWorldBoss.cpp#L72) |
| WorldBoss/SiegeSites | `Oath.Desert` | `Oath.Desert` | PostApocalypticDesert /  | [Source/Scaleborn/ScalebornWorldBoss.cpp:78](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornWorldBoss.cpp#L78) |
| WorldBoss/SiegeSites | `Boss.Vaelith` | `Boss.Vaelith` | NativeAmericanVillage /  | [Source/Scaleborn/ScalebornWorldBoss.cpp:84](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornWorldBoss.cpp#L84) |
| WorldBoss/SiegeSites | `Oath.Keep` | `Oath.Keep` | MedievalKingdom /  | [Source/Scaleborn/ScalebornWorldBoss.cpp:90](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornWorldBoss.cpp#L90) |
| WorldBoss/SiegeSites | `Oath.Cave` | `Oath.Cave` | DragonCave /  | [Source/Scaleborn/ScalebornWorldBoss.cpp:96](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornWorldBoss.cpp#L96) |
| WorldBoss/SiegeSites | `Oath.Volcano` | `Oath.Volcano` | VolcanoLand /  | [Source/Scaleborn/ScalebornWorldBoss.cpp:102](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornWorldBoss.cpp#L102) |
| WorldBoss/SiegeSites | `Boss.Briarbreaker` | `Boss.Briarbreaker` | SoutheastCoast /  | [Source/Scaleborn/ScalebornWorldBoss.cpp:108](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornWorldBoss.cpp#L108) |
| WorldBoss/SiegeSites | `Boss.HollowTollkeeper` | `Boss.HollowTollkeeper` | NortheastReach /  | [Source/Scaleborn/ScalebornWorldBoss.cpp:113](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornWorldBoss.cpp#L113) |
| WorldBoss/SiegeSites | `Boss.AshboundMarksman` | `Boss.AshboundMarksman` | SoutheastCoast /  | [Source/Scaleborn/ScalebornWorldBoss.cpp:118](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornWorldBoss.cpp#L118) |
| WorldBoss/SiegeSites | `Boss.Ironhide` | `Boss.Ironhide` | NortheastReach /  | [Source/Scaleborn/ScalebornWorldBoss.cpp:123](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornWorldBoss.cpp#L123) |
| WorldBoss/SiegeSites | `Boss.Tideback` | `Boss.Tideback` | NortheastReach /  | [Source/Scaleborn/ScalebornWorldBoss.cpp:128](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornWorldBoss.cpp#L128) |
| Expedition | `Boss.RimeWarden` | `Boss.RimeWarden` | MedievalKingdom /  | [Source/Scaleborn/ScalebornExpedition.cpp:1573](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornExpedition.cpp#L1573-L1593) |

### Scope exclusions and reuse

- **EScalebornBeachRole::Lookout and Drummer:** Explicit friendly crew: IsCrew sets CanBeDamaged false and removes ScalebornDamageable. They are not two additional hostile classes. [Source/Scaleborn/ScalebornBeachSentry.cpp:78](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornBeachSentry.cpp#L78-L112)
- **Population Resident and Animal roles:** Friendly roles, even where an armored or intimidating model is used; no hostile design is inferred from appearance. [Source/Scaleborn/ScalebornPopulation.cpp:35](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornPopulation.cpp#L35-L40)
- **Four expedition cave styles without authored guards: Lava, Sanctuary, Grotto, Tide:** Environmental/objective routes do not create additional hostile character profiles; the guarded Ice, Tunnel, Cistern and Undercroft styles are mapped. [Source/Scaleborn/ScalebornExpedition.cpp:1396](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornExpedition.cpp#L1396-L1446)
- **Rime Warden mesh:** A separate encounter and identity, but an Ironhide model/profile reuse rather than a thirteenth unique boss model. [Source/Scaleborn/ScalebornExpedition.cpp:1573](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornExpedition.cpp#L1573-L1593)
- **Testing-only spawned enemies, projectile actors, VFX, work props and player equipment:** Covered as dependencies or validation fixtures, not additional hostile population assets.
- **Blueprint-only or external content not referenced in inspected source/setup recipes:** No claim of binary-content exhaustiveness. A cooked asset registry audit is required before asserting every asset in the project ships or is reachable.

## 9. Implementation and asset handoff

These are the concrete integration risks to close before the catalogue can be described as live combat:

- The 250-HP calibration differs from historically observed 2100 plugin-loaded health; no values were changed and no automatic conversion is valid.
- Enemy types, DEF/WARD/resistances, posture and status definitions do not exist as a complete shared runtime contract yet.
- The five regional Paragon profiles have seven basic attack definitions but only a subset of import-mapped clips, and zero-filled extended signature/sequence rows. The proposed full moves require code and motion audit.
- Native boss guard/heavy thresholds and phase multipliers would distort the proposed balance if silently retained on top of new stats.
- Population's ordinary AI requires a rider component, whereas boss targeting accepts rider or dragon. Mounted-target coverage is not uniform.
- Boss incoming damage requires current player-controller attribution. Autonomous support or status-tick ownership must preserve this path deliberately.
- The current sentry base is a Manny placeholder shared across authored locations. Final faction art and role silhouettes need an explicit reuse/replace decision.
- Existing paired execution support covers sentries and 15 compatible upright population rigs; it is not universal. Six katana paired executions still require matched choreography.
- Rime Warden shares Ironhide captions/profile and optional-boss persistence but is a mandatory cave prerequisite; avoid a sixth shard or duplicate cave/boss bounty.
- The Ashbound Marksman's native attacks are area/strike logic despite shot names. A proposed real-projectile firing lane requires collision and cover integration rather than renaming a native radius test.
- Local source/setup mapping does not prove all referenced packages exist in the latest installed cook; final asset-registry and encounter-route verification remains required.

### Assets the user may need to provide or approve

1. **Final antagonist identity and source character package.** No existing finale actor/mesh is established here. Supply or approve a licensed rigged model, material sources, weapon, and a reusable motion set; keep the proposed proper name unresolved until explicitly chosen.
2. **Matched sword execution choreography.** The repository explicitly reports six katana executions still needing matched attacker/victim sword motions. Existing solo attacks cannot stand in for paired choreography. Provide a compatible licensed pair pack or authorize bespoke animation; no purchase is implied.
3. **Final faction appearance for the shared sentry base.** Sentry, Shield, Archer, and Charger currently share Manny. Reusable faction bodies/outfits and shield/bow grips are the useful art decision; a unique paid model per placement is unnecessary.
4. **Finale staging and voice assets.** Approve or supply the paired final strike, surviving Onyx reaction, ritual focus dressing, and authored voice delivery or an intentional text-only treatment. The team can first block these out with existing assets.
5. **Missing originals only after inventory.** The 41 population packages, seven original boss preparations, five Paragon source characters, ballista parts, and many attack clips are already referenced by source. Ask for licensed originals only when the inventory proves a package or texture is actually absent; the source mapping alone cannot prove a missing download.

The team can author damage definitions, VFX tells, impact/audio integration, phase logic, contact notifies, hit-region tuning, camera blockouts, and reward idempotency. The five regional boss extended-sequence gaps are code/design work first, not a blanket request for new assets.

### Validation performed for this document

Static extraction and schema checks confirm exact 41-model coverage, 59 existing profile identities, twelve native bosses plus Rime Warden, five and only five shard mappings, all thirty camp member IDs, valid typed budgets, the four permitted statuses, positive timings, valid source-map references, and analytical boss fight times within the declared band. No Unreal build, playtest, binary-package inspection, balance simulation, or live data modification was performed.
