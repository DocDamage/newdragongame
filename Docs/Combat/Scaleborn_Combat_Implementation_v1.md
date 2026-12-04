# Scaleborn — Combat and progression implementation handoff v1

**Baseline:** 03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca on feat/grounded-locomotion. **Date:** December 3, 2026.

The enemy, ability, economy and quest packages are authored design targets. The offline reference code executes selected numerical and state contracts. No new equipment statistics, enemy values, local quests or economy changes have been activated in the Unreal game by this handoff.

## Work completed here

- A complete source-mapped enemy/boss design catalog with current values separate from proposed values.
- A source-mapped ability, progression, reinforcement, reward and consumable specification.
- Three settlement branches with authored dialogue, persistent outcomes and explicit transitions.
- A ten-step early-game route and acceptance contract.
- An evidence-backed asset requirement manifest, including the supplied voxel archive.
- An executable offline combat reference, graph/content validator and targeted contract tests.

The implementation and rendered acceptance stages need the project workstation. This checkout does not include UnrealEditor or UnrealBuildTool and retains only the small set of Content packages tracked by the repository. The complete licensed content, generated packages, local plugins and cooked builds remain part of the established local-content workflow. The asset manifest identifies the minimum handoff before those stages can run.

## Reconciliation with the newer runtime checkpoint

During publication, the branch advanced to 46a11dd5c41de05f87e73f11357287190958bc52. This package was placed on top of that commit, preserving all 25 incoming paths. Detailed native snapshots and audit citations remain pinned to 03cd44b; the source coverage checks and 15 offline contract tests also pass against the newer checkout.

The [newer checkpoint](https://github.com/DocDamage/newdragongame/blob/46a11dd5c41de05f87e73f11357287190958bc52/Docs/Implementation%20Checkpoint.md) reports the c7ea17d0 integrated Win64 stage, packaged shore and aimed-strafe acceptance, ten gameplay checks, save/write-denial/shutdown/recall checks, and scoped greatsword 26 / mounted bow 32 / saddle pistol 28 damage. New Onyx recovery evidence covers the tested hot/cold load and disappearing-support cases. These observations supersede older open-check statements for their demonstrated scope. They do not validate this new equipment, enemy, economy or local-quest proposal. The underlying workstation captures were not available here for independent visual review.

The source delta changes no catalogued raw attack budgets, cooldown constants, reward currencies or rider/trick enum coverage. It adds an optional preferred pair of existing lateral clips at /Game/Scaleborn/Dragon/Actions/AS_SB_Dragon_Strafe_L_Lateral and AS_SB_Dragon_Strafe_R_Lateral, with original fallback retained. The recorded cape collider improves the scoped cleave case; residual garment acceptance remains. The six katana pairs and four Royal Dress maps are still documented gaps. No new Content packages were added by this runtime checkpoint.

Use the accepted current package as the baseline for the new integration; repeat checks affected by the new damage, equipment, quest or save paths. Do not reopen already accepted historical defects merely because the pinned design audit predates their repair.

## 1. Resolve the health calibration before activating balance

The native rider health fallback is 250. The loaded stats component can replace it, and recorded fixtures have used 2,100 maximum health. The new combat catalog uses 250 health as a paper reference for the proposed incoming damage budget. Treat these as distinct facts.

A 30-point hit removes 12% of 250 health, but only about 1.43% of 2,100 health before armor. Installing the proposed damage values into an unexamined live profile would materially change difficulty. Do not infer the live value from a C++ default, rescale health on every equip, or use the player's current maximum health to secretly scale enemies during a fight.

Before the first Unreal combat pass:

1. Capture the actual starting attributes, derived maximum health, current health, leveling costs, damage channels and vendor defaults from a fresh isolated campaign.
2. Record a named calibration profile with those values and the exact loaded plugin/content versions.
3. Select the desired starting health and growth in that profile. Either deliberately adopt the 250 reference or revise all incoming damage/healing budgets together to the chosen fixed campaign baseline.
4. Preserve old-save health and attribute ownership until a separately versioned migration is specified and validated. A design table must not reset a player's progression.
5. Measure real hit cadence, exposure, movement, input delay and fight length. The catalog's analytical estimates are tuning starting points, not measured DPS.

**Touchpoints:** ScalebornFabGameplay.cpp InitializeBaseAttributes / RefreshStats and attribute damage routing; ScalebornPlayerSnapshot.h; the loaded BPC_stats and BPC_Leveling components. Inspect the exact live function names during implementation rather than creating a second health authority.

## 2. One equipment definition registry

Add one native definition type and lookup for stable equipment identity, display name, description, family, mesh/appearance reference, slots covered, damage components, Impact, ratings, weight, Focus, reinforcement rules and perk specification.

The current catalog contains 142 visual/selection records representing 140 gameplay identities. The three ordinary cape colors share one identity. Single and twin katana styles share Katana ownership, reinforcement and effect cooldowns. Preserve all original IDs and explicit alias mappings.

A definition does not grant ownership. Recovering camp equipment must grant the same stable item identity used by normal equipment selection. Fixture-only grants must never leak into a production campaign. Keep display names, mesh paths and ordinal appearance indexes out of persisted ownership keys.

**Touchpoints:** ScalebornInventory.cpp/.h, ScalebornCampGear.cpp/.inl, ScalebornRiderWeapons.cpp, ScalebornRiderFirearms.cpp, ScalebornRiderAppearance.cpp and ScalebornRiderQuickSwap.cpp.

**Acceptance:** Every catalog record resolves exactly once; valid old aliases resolve to the intended identity; an unknown ID produces a visible diagnostic and safe fallback without granting another item. Existing owned techniques and recovered gear remain accessible.

## 3. Damage and action budgets

At action commitment, snapshot the actual definition, reinforcement, attribute channel, conditional modifier state and allowed contact budget. Projectiles keep that snapshot across weapon swaps. Apply item and attribute scaling at one authoritative impact path.

A full dual-blade or chain action receives one damage and Impact budget partitioned across contacts. A sweep contacting the same actor twice cannot spend the budget twice. An attack's visual duration and Tempo do not redefine its budget. Focus affects the player's eligible direct Magic-channel spell, not staff melee, status ticks, scenery fire or Onyx.

Use the equipment caps already authored: conditional outgoing damage +25%, including at most +10% from wearables; Focus a separate +25% cap; conditional Impact +25%, including at most +10% from wearables. Spell bases come from explicit ability definitions. Staff reinforcement increases its listed melee damage components and does not invent an increase to a fixed-base spell.

**Touchpoints:** ScalebornRiderActionComponent.cpp, ScalebornRiderGameplayRoutes.cpp, ScalebornRiderFirearms.cpp, ScalebornRiderThrownWeapons.cpp, ScalebornRiderDualWield.cpp, ScalebornRiderAdvanced.cpp, ScalebornArrow.cpp and mounted spell routes.

**Acceptance:** Single-hit, paired, chain, projectile and spell event logs report source identity, channel, action ID, target, base, each multiplier and final components. Each intended contact spends once. A staff swap during projectile flight does not restack Focus.

## 4. Armor, shields and appearance

Apply Physical against Defense. Apply an elemental component against Ward plus its matching resistance; clamp the effective rating to 150. Apply an eligible active shield layer after armor. The old hardcoded guard multiplier must not remain as a second layer beneath the new percentage.

Shield eligibility requires the equipped shield, active guard, a frontal attack and a guardable hit. An inactive, stowed or rear-facing shield grants no protection. Status ticks use their matching mitigation and bypass directional shield block.

Introduce actual Body, Head and Back equipment ownership before adding independent Hands, Legs and Feet slots. An integrated outfit reserves its authored coverage. A separate limb piece cannot add protection on top of the same covered body area. Appearance, dyes and cape colors do not mint equipment or reset an effect.

**Touchpoints:** ScalebornFabGameplay.cpp incoming damage, ScalebornRiderGameplayRoutes.cpp guard, ScalebornOutfitComponent.cpp, ScalebornRiderAppearance.cpp, ScalebornAppearanceMenu.cpp.

**Acceptance:** A 100 Physical hit against Defense 100 and an eligible 80% shield block resolves to 10 damage. It resolves to 50 with the same armor and a back hit or inactive shield. A complete plate outfit plus a separate covered glove is rejected or replaces the covered piece through an explicit modular refit; their ratings never silently stack.

## 5. Status, posture and effect lifetime

Implement only the accepted buildup meters: Bleed, Burn, Frost and Venom. Fire, Storm, Arcane and Corruption damage tags do not automatically imply new meters. Threshold is 100, decay begins after three seconds without buildup at 20 points/second, and an active status plus its three-second recovery window rejects new buildup. Status application budgets belong to the first eligible target of a complete action.

Bleed deals 18 Physical over three seconds; Burn deals 20 Fire over four seconds; Venom deals 24 Venom over eight seconds. Frost lasts four seconds: ordinary targets have the authored movement reduction, while bosses use the authored incoming Impact response. No boss percentage-of-health damage or permanent freeze loop is introduced.

The existing burning implementation has a different refreshing/spreading behavior. Route actor combat Burn through the new finite status authority. Retain scenery flames as presentation or a separately bounded environmental damage source; a particle overlap cannot repeatedly mint a combat proc.

Maintain posture, current buildup, effect cooldowns and one-action buffs in owner/target state, independent of the equipped visual or animation name. Item switching, dropping, re-equipping, dye changes and loading cannot create resource or cooldown resets. Cosmetic hit reactions are not evidence of PostureBroken. Boss protected phase windows override interruptions.

**Touchpoints:** ScalebornBurningComponent.cpp, rider/dragon attack routes, enemy receivers, boss state machine and proposed combat-state component.

**Acceptance:** Fixed tick budgets, one proc, correct immunity and first-target ownership; a new equipment choice changes maximum posture without restoring spent posture. Audit both frame-rate and pause behavior.

## 6. Enemy and boss definition integration

Resolve each actor to its source model/role and, where appropriate, encounter override. The catalog distinguishes ordinary populations, named camp-leader variants, sentries, siege equipment and boss encounters. Rime Warden reuses an existing boss visual/profile but has its own identity and keep prerequisite; it is not another sword guardian.

Five newer world-boss profiles currently lack fully authored extended signature/sequence rows. Complete their supported attack definitions or explicitly gate unsupported actions before enabling the new patterns. This is a code/data gap. It does not establish that five replacement monster meshes must be purchased.

Add readable tells, recoveries, attack eligibility and target-selection rules from the catalog. Verify rider and dragon target acquisition separately. Preserve source scale, collision and locomotion calibration while retargeting timings. Do not increase mesh scale to manufacture reach.

**Touchpoints:** ScalebornPopulation.cpp / PopulationCharacter.cpp, ScalebornWarCamp.cpp, ScalebornBeachSentry.cpp, ScalebornBallista.cpp, ScalebornWorldBoss.cpp, ScalebornExpedition.cpp, ScalebornFabRegions.cpp and ScalebornArenaTrial.cpp.

**Acceptance:** All current source IDs have a mapping; new behavior does not attack friendly residents; active move names resolve; each guardian opens its own gate exactly once; camp leadership changes reuse the intended model and update behavior without duplicating a reward.

## 7. Onyx, mounted combat and protected actors

Keep the existing Onyx rig and controller for the initial route. The supplied voxel pack is a separate possible art direction with conversion work; its presence does not replace the current dragon skeleton or animation blueprint.

The ability package specifies current and proposed behavior separately. Use the newer accepted on-foot melee, mounted bow and saddle firearm comparisons as baselines, then repeat those changed paths after connecting the proposed item definitions, alongside the mounted Magic-channel path. Audit breath, the existing short-window Fireball action and burning overlap ownership before adding any detached projectile presentation.

Talon carry needs explicit eligibility and denial for friendly residents, story actors and bosses. Compatible ordinary enemies can opt in after collision and release testing. An animation named roar or rage does not confer a gameplay fear or damage buff unless that mechanic is explicitly implemented.

**Acceptance:** Mounted actions use the intended owner/channel once; Onyx cannot carry a quest resident or bypass a boss gate by grabbing it; boarding, dismount, downing and streaming restore control safely. Keep unaccepted shoreline and foot-lock pilots disabled until their rendered gates pass.

## 8. Economy and atomic transactions

Retain the two existing account authorities: UpgradeCurrency in the player snapshot and TradeCredits in world progress. The proposed word Mastery is a display label for UpgradeCurrency. It does not add another currency. Preserve existing supply IDs and quantities; add only the explicitly proposed reinforcement material when its acquire/spend route exists.

A purchase or reinforcement stages eligibility, owned identity, rank, stock, currency and material checks, then commits all deductions and the result together. Failed checks change nothing. A reinforcement preview cannot mutate the live item. Rank is bounded at +5. Existing owned gear starts at +0 on migration unless an explicit saved rank exists.

The current camp restore service also refills ammunition. Expose or separate that bundle deliberately when implementing the proposed service table. Do not quietly charge for healing and then grant an undocumented second paid service.

Reward class amounts replace or reconcile the corresponding native event. Do not run the old payout and the new payout together. Native cave completion, Rime Warden, camp clearing and first boss victory need explicit receipt ownership. Local quest outcomes share one receipt across their two endings. Old completion flags seed the appropriate receipt without paying the historical event again.

**Touchpoints:** ScalebornFabGameplay.cpp leveling, ScalebornHomestead.cpp supplies/services, ScalebornProgress.cpp TradeCredits, encounter reward callbacks, inventory capture/restore and the proposed reinforcement service.

**Acceptance:** One purchase, full-bag rejection, insufficient resources, already-owned reward, +5 rejection, rapid repeated interaction and save/reload all preserve the exact intended balance.

## 9. Quest, dialogue and interface integration

Add the proposed LocalQuestStates, LocalQuestOutcomes and RewardReceipts to a versioned campaign snapshot, separate from native ExpeditionSteps bitfields. At this baseline the snapshot version is 2; the implementation must increment from the actual branch version when integrated and retain migrations for supported older versions.

Observe existing world completion to unlock the authored local scenes. Five new foreground residents can initially reuse compatible resident rigs. Preserve Tidemark.Eren's existing conditional return and speaker identity. New quest scenes use fixed line IDs and explicit choices. Ordinary generated dialogue receives verified facts and never writes quest or economy state.

Provide an equipment card with name, type, direct damage or protection, weight, primary perk, description and a clearly identified reinforcement preview. Detailed elemental splits belong on inspection. Quest journal text explains the next observable action and preserves spoiler gates. Use Dani and Onyx in player-facing text; existing technical asset names may remain for compatibility.

**Touchpoints:** ScalebornResidentDialogue.cpp, ScalebornResidentGrounding.cpp, ScalebornResidentMemory.cpp, ScalebornExpedition.cpp, ScalebornHUD.cpp, ScalebornFabWeaponWheel.cpp, ScalebornPauseMenu.cpp and save capture/restore.

**Acceptance:** All six local endings are reachable; deferring leaves native services available; unsupported recollections cannot invent a completed task; stream removal and recreation preserve the correct resident and branch state.

## 10. Finale transaction

Use a dedicated finishing state and authored action. Other legitimate combat builds may reduce the antagonist to that state. Only the validated Dani action with ShatteredOath ownership, the five actual fragments and the required encounter state may commit final death.

During the transition, ongoing damage, Onyx, generic executions, target invalidation and duplicate callbacks cannot complete final death or duplicate the ending reward. If presentation is interrupted, recover to a valid finishing checkpoint. The required strike cannot depend on a paid upgrade, optional boss, randomly acquired animation variant or sixth component. Shattered Oath +0 remains sufficient for the story action.

The final antagonist's unique visual and paired sword choreography need explicit content selection. The asset manifest marks this separately from existing boss camera-only final hits and the six ordinary katana execution pairs.

## 11. Verification sequence and evidence

Run the offline validator and contract tests first. They cover source ID completeness, content consistency, selected calculations and state transactions. They do not establish Unreal import compatibility, real hit timing, visual fit, frame-rate behavior or fun.

On the complete project workstation, proceed in this order:

1. Record source/content manifests and calibrate actual starting stats in an isolated campaign.
2. Build the definition lookup and representative player damage/armor/status routes; build both Editor and game targets.
3. Exercise a single basic enemy, an elite and the Reaper using real input and event logs.
4. Validate the first quest and reinforcement transaction with save/load and a failed write.
5. Run the ten-step Pirate Beach/Tidemark route with normal gameplay cameras, on-foot and mounted sections, region streaming and a cold restart.
6. Run the separate six-outcome scene checks and finale gate fixture.
7. Rebuild and recook source and accepted content together. Measure cold/warm traversal, combat, inference and memory on the target hardware, with the package identity attached.

Stop broadening tests once the scoped acceptance is satisfied. Resolve concrete failures before rolling the content into further regions. Existing successful Arena, waterfront, cove, resident-restore and save-denial results remain useful historical evidence; they do not substitute for this new integrated package.

## 12. Assets and remaining work

See Scaleborn_Asset_Requirements_v1.md and its CSV/JSON manifest for exact handoff items. The first requirement is access to the existing local-content project and engine environment. Confirmed missing katana choreography and Royal Dress maps are separately prioritized. New unique residents, bespoke journal/mould props, final voice acting, additional icons and music can follow the functional route unless a specific final-art milestone requires them.

The next executable milestone is complete only after the real Unreal package proves the route. This source/design handoff deliberately records that remaining work instead of marking offline checks as gameplay acceptance.

## Source references

- [Current checkpoint](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Docs/Implementation%20Checkpoint.md)
- [Equipment contract](../Equipment/Scaleborn_Weapons_and_Armor_Catalog_v1.md#10-implementation-contract-for-the-next-ide-pass)
- [Native stats and damage](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornFabGameplay.cpp)
- [Versioned campaign state](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornOathShard.h)
- [World boss profiles](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornWorldBoss.cpp)
- [Existing asset workflow](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/README.md#whats-in-this-repository)
