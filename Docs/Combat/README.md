# Scaleborn combat, progression and asset handoff

**Completed December 4, 2026. Source baseline: 03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca.**

This package extends the [equipment catalog](../Equipment/README.md) and [World and Cast Bible](../Scaleborn_World_and_Cast_Bible_v1.md) into source-mapped combat, progression, economy and scene specifications. New numbers and behavior remain authored proposals. No live Unreal balance or quest implementation is claimed.

## Deliverables

| File | Contents |
| --- | --- |
| [Enemies and Bosses](Scaleborn_Enemies_and_Bosses_v1.md) | 59 existing hostile profiles: 41 population models, four sentry roles, one ballista and 13 boss encounters; ten camp formations, one operator variant and a separate proposed finale. Names, descriptions, current/proposed values, complete attacks, counters, phases, Onyx participation, rewards and asset hooks. |
| [Enemy JSON](Scaleborn_Enemies_and_Bosses_v1.json) · [Enemy CSV](Scaleborn_Enemy_Stats_v1.csv) | Full structured source with 130 placement/role mappings; CSV has 71 review rows including leader/operator variants and the proposed finale. |
| [Abilities, Progression and Economy](Scaleborn_Abilities_Progression_and_Economy_v1.md) · [JSON](Scaleborn_Abilities_Progression_and_Economy_v1.json) | 107 ability entries, 139 native move records, 142 equipment price/profile rows, nine reward classes, 16 goods, finite ammunition and five reinforcement ranks using three material types. |
| [Quest Scenes and Playable Route](Scaleborn_Quest_and_Playable_Route_v1.md) · [JSON](Scaleborn_Quest_and_Playable_Route_v1.json) | Tidemark, Rimeharbor and Emberforge: three branches, 25 scenes, 168 lines, six persistent outcomes and a ten-step early-game acceptance route. |
| [Asset Requirements](Scaleborn_Asset_Requirements_v1.md) · [CSV](Scaleborn_Asset_Requirements_v1.csv) · [JSON](Scaleborn_Asset_Requirements_v1.json) | 42 prioritized work batches, evidence, confidence, source/path examples, delivery specifications and the supplied voxel dragon archive audit. |
| [Implementation Handoff](Scaleborn_Combat_Implementation_v1.md) | Native integration order, ownership/identity, damage, armor, status, economy, quest saves, finale and packaged acceptance. |
| [Validation Report](Validation_Report.json) | Reproducible static checks and hashes for the four structured source packages. |

## What is ready and what remains

The design/data package, authored scenes, asset inventory and offline validation tools are complete. The Unreal definition registry, authoritative combat routing, economy transactions, scene integration and packaged first-route acceptance remain work for the complete project workstation.

The repository intentionally relies on local vendor content and generated Unreal packages. This source workspace does not have the complete content, required external plugins, UnrealEditor or UnrealBuildTool. The first asset handoff is an asset registry, dependency manifest and plugin inventory, followed by the editable dependencies for the existing first-route scene. This is a request to recover the existing project content before commissioning replacements.

The native 250-health fallback is not proof of live player health: loaded stats have historically produced 2,100. The proposed enemy budgets use 250 only as a paper calibration reference. Record and reconcile the actual profile before activating those values. Boss duration estimates are arithmetic under explicit loadout/exposure assumptions, not gameplay measurements.

## Reconciliation with the newer runtime checkpoint

During publication, the branch advanced to 46a11dd5c41de05f87e73f11357287190958bc52. This package was placed on top of that commit, preserving all 25 incoming paths. Detailed native snapshots and audit citations remain pinned to 03cd44b; the source coverage checks and 15 offline contract tests also pass against the newer checkout.

The [newer checkpoint](https://github.com/DocDamage/newdragongame/blob/46a11dd5c41de05f87e73f11357287190958bc52/Docs/Implementation%20Checkpoint.md) reports the c7ea17d0 integrated Win64 stage, packaged shore and aimed-strafe acceptance, ten gameplay checks, save/write-denial/shutdown/recall checks, and scoped greatsword 26 / mounted bow 32 / saddle pistol 28 damage. New Onyx recovery evidence covers the tested hot/cold load and disappearing-support cases. These observations supersede older open-check statements for their demonstrated scope. They do not validate this new equipment, enemy, economy or local-quest proposal. The underlying workstation captures were not available here for independent visual review.

The source delta changes no catalogued raw attack budgets, cooldown constants, reward currencies or rider/trick enum coverage. It adds an optional preferred pair of existing lateral clips at /Game/Scaleborn/Dragon/Actions/AS_SB_Dragon_Strafe_L_Lateral and AS_SB_Dragon_Strafe_R_Lateral, with original fallback retained. The recorded cape collider improves the scoped cleave case; residual garment acceptance remains. The six katana pairs and four Royal Dress maps are still documented gaps. No new Content packages were added by this runtime checkpoint.

Use the accepted current package as the baseline for the new integration; repeat checks affected by the new damage, equipment, quest or save paths. Do not reopen already accepted historical defects merely because the pinned design audit predates their repair.

## First asset handoff

1. Existing project inventory: asset_registry.csv, asset_dependencies.json and plugin_inventory.json, plus the exact local engine version.
2. Editable current Dani and Onyx bundles, Pirate Beach/Tidemark and their dependencies, shared residents, Wreckers/cave actors and Abyssal Reaper.
3. Representative existing equipment: Katana, CurvedDagger, AnimalSkinBow, Staff_Goblin_Tinker_Staff, KnightShield, Warrior and PlateArmor. These are isolated test representatives; off-region fixture items are not new Tidemark loot.
4. Current animation libraries, required vendor plugin code/content and the existing feedback/audio dependencies.

Six paired katana executions (12 source animation halves) and four Royal Dress maps are confirmed documentary gaps, but do not block basic combat or the first quest loop. The detailed asset guide names them and separates later finale work from optional UI, voice and art polish. The ten supplied voxel variants are animated rigid-node sources requiring conversion; canonical Onyx remains the existing Dragon character bundle.

## Reproduce the offline checks

From the repository root with Python 3:

```sh
python3 Scripts/validate_combat_design.py --export
python3 Scripts/test_combat_reference.py
```

The first command checks source coverage, current enum mappings, damage sums, timing/contact fields, status vocabulary, reward references, five-fragment ownership, equipment identities, reinforcement ladders, quest reachability and asset-manifest consistency. It regenerates the CSV and static validation report.

The second runs 15 contract tests against [the offline reference](../../Scripts/scaleborn_combat_reference.py). Cases include split action budgets, independent Focus and conditional caps, exactly one shield layer, armor overlap, fixed status budgets, zero-buildup decay, durable reward overflow, cold JSON round trips and the ownership/claim requirements for the final Oath strike. These model tests do not establish Unreal behavior, rendering, animation correctness or engine save reliability.

## Preserved story and save contracts

Dani is 21 and retains her ancestral knowledge. Onyx's telepathic comments remain private unless Dani relays them. Existing player techniques and owned equipment remain available. Exactly five guardian fragments restore Shattered Oath from the starting hilt; Rime Warden is a separate keep prerequisite. Shattered Oath is strong without being the strongest weapon and delivers the required final strike. The antagonist's knowledge changes at the authored midpoint. Dani and Onyx both survive the hopeful ending.

The proposed economy keeps the existing TradeCredits and UpgradeCurrency authorities; Mastery is a proposed display label for the latter. No new mana/stamina meter is required. Current saves, native quest flags, appearances, ammo and attributes must survive the eventual versioned migration.
