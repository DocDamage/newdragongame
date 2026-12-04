# Scaleborn equipment design

The version 1 catalog names, describes, and assigns proposed statistics and perks to every equipment entry in the inspected player roster: **97 offensive weapons and weapon tools, 4 shields, and 41 wearable selections**.

| File | Purpose |
| --- | --- |
| [Weapons and Armor Catalog v1](Scaleborn_Weapons_and_Armor_Catalog_v1.md) | Complete descriptions, statistics, balance rules, source mappings, regional connections, and implementation handoff. |
| [Equipment Stats v1 — CSV](Scaleborn_Equipment_Stats_v1.csv) | Sortable review and tuning table for all 142 selection records. |
| [Equipment Data v1 — JSON](Scaleborn_Equipment_Data_v1.json) | Structured editorial source, including original equipment IDs and the complete rules. |

These are authored design targets, not an implemented rebalance or a tested Unreal DataTable import. The three ordinary cape colors share one gameplay identity, so the 142 selection records represent 140 proposed equipment identities. Combat configurations such as twin pistols reuse their underlying equipment entries.

The catalog covers all 134 camp records and eight additional baseline choices at source revision `c5210c771c2315a116d92bbef221a04a4bc351e2`. It preserves existing asset identifiers and distinguishes current recovery locations from proposed additional rewards. Refer to the catalog's implementation contract before connecting the statistics to combat, armor, inventory, appearance, or saves.

Shattered Oath remains strong without being the strongest weapon. Its hilt and five guardian fragments restore it without an extra mandatory component or fee, and the completed sword must deliver the antagonist's final killing strike.

Story authority and proposal boundaries are documented in the [World and Cast Bible](../Scaleborn_World_and_Cast_Bible_v1.md).
