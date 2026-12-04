# SCALEBORN — Weapons and Armor Catalog v1

**Design date:** December 3, 2026  
**Characters:** Dani, age 21, and Onyx  
**Source project:** DocDamage/newdragongame  
**Inspected branch:** feat/grounded-locomotion  
**Pinned source revision:** c5210c771c2315a116d92bbef221a04a4bc351e2  
**Status:** Complete first design pass over the current player equipment roster. New display names, descriptions, numerical balance, item perks, and additional acquisition routes are authored proposals. They have not been implemented or playtested.

## 1. What this catalog covers

This catalog names, describes, and assigns numerical targets to **142 equipment entries**: **97 offensive weapons and weapon tools, four shields, and 41 wearable selections**. It covers every one of the 134 camp equipment records, plus the starter katana equipment, Shattered Oath, the torch, the Warrior and Ranger outfits, and the three existing cape choices.

The three ordinary capes have identical mechanics and remain visual alternatives. Single and twin katana styles, twin pistols, and twin daggers are combat configurations of the listed equipment, not additional unique models. Quest fragments, duplicated fitted meshes, ammunition props, generic fallback meshes, and NPC-only weapons are accounted for in the appendix.

This is a roster of the equipment defined by the inspected project. It is not a claim to catalog every unimported asset in a Fab account or to promise that every registered mesh loads correctly in Unreal. No native Onyx armor inventory was found; the saddle is an attachment rather than an armor item. Adding dragon barding would be a separate content expansion.

### Existing implementation and authored design

The current source registers many individually named models, but much of combat damage belongs to a move or weapon class. The normal sword-and-shield and greatsword route uses 26 base damage and 38 for its standard heavy action; Shattered Oath has a separate 38-damage strike. Bows use 32/55 normal/charged damage, pistols 28, and rifles 45. Native loadout items are assigned a weight of 1. Armor selections currently change appearance without contributing defense to the inspected incoming-damage route. [S1–S7]

The numbers below replace that lack of item differentiation as a **design specification**. They do not describe the current executable. Elemental damage, posture, defense ratings, status buildup, reinforcement, conditional item perks, and equipment burden need integration. The source has no native stamina or mana consumption to extend, so this catalog does not invent resource costs or present those resources as existing systems.

### Story boundaries

Shattered Oath belongs to Dani's people, was taken and used against her clan, and must deliver the antagonist's final killing blow. It is a strong weapon with stronger alternatives available. The hilt remains Dani's starting possession; exactly five guardian fragments restore the sword automatically. No additional forge material, payment, optional boss, or sixth component is required. [S8, S9]

Dani retains her ancestral knowledge. Item descriptions can reveal an object's recent ownership or repair history, but cannot make her rediscover a civilization she already remembers. Atlantis was shared by humans, Dragonborn, and dragons. Early descriptions cannot assume that the antagonist already knows Dani survived; that revelation occurs at the midpoint. The world bible's additional local histories and craft roles remain proposals. [S8]

## 2. Reading weapon statistics

Every weapon entry has a stable source ID, a proposed player-facing name, a family, a tier, a description, base physical damage, an optional elemental component, tempo, Impact, weight, and a specific perk. Staffs also have Focus.

| Field | Exact meaning |
| --- | --- |
| Physical | Unscaled physical damage for the weapon's reference ordinary attack action. |
| Elemental | Additional listed damage of one named type. Physical plus elemental is the displayed base total; the elemental number is not a percentage or a second full damage roll. |
| Tempo | Multiplier relative to that family's reference action timing. 1.04 means a target cycle of reference duration divided by 1.04; it does not mean 1.04 attacks per second. Preserve contact windows and validate animation timing. |
| Impact | Proposed posture damage for one complete reference action. It is not bonus health damage. |
| Weight | Equipment burden units, used consistently across weapons and wearables. These are gameplay values, not measured mesh mass or kilograms. |
| Focus | Bonus to Dani's direct Magic-channel spell damage while that staff is the active casting equipment. It does not multiply the staff's melee hit, Onyx's breath, or damage-over-time ticks. |
| Tier | I: ordinary/early-use; II: established regional gear; III: specialist/high-quality gear; IV: exceptional gear. This is a balance and distribution band, not a player-level requirement or proof of current placement gates. |
| Rarity | Common, Uncommon, Rare, and Relic respectively for this first pass. Rarity adds no hidden damage multiplier. |

**Damage types:** Physical, Fire, Frost, Storm, Arcane, Venom, and Corruption. The last six are proposed damage tags, not a claim that six new spell schools already exist. Corruption damage does not automatically corrupt Dani, advance a story meter, or change the ending.

### Damage calculation

Preserve the existing attribute-channel curve:

    AttributeScale(A) = 1 + clamp((A - 10) × 0.02, 0, 0.50)

An attribute value of 10 gives ×1.00, 20 gives ×1.20, and 35 or more gives ×1.50. Use the existing Melee, Ranged, and Magic channel mapping; do not guess vendor enum labels such as Strength or Dexterity. [S5]

For each typed component of a weapon hit:

    RawComponent = BaseComponent
                 × MoveCoefficient
                 × AttributeScale
                 × ReinforcementMultiplier
                 × (1 + ConditionalDamageBonus)

The reference ordinary action has MoveCoefficient 1.00. Preserve the existing move-to-reference relationship when authoring heavy, aerial, mounted, and combo actions, rather than multiplying the old flat damage and the new base damage together. A different model must not accidentally change hit-window ownership, guard-break authority, or attack reach. Kicks, punches, and grapples keep their own action damage; a more expensive sword must not increase a boot kick merely because it is equipped.

Melee weapons use Melee scaling for both their physical and elemental components. Bow, firearm, and shuriken projectiles use Ranged scaling. Staff strikes use Melee; spells cast through a staff use Magic. Count the owner and channel once, including mounted spells.

The catalog numbers are targets for a **whole attack action**, not for every collision overlap. If a single melee action contains two damaging contacts, divide its authored damage, Impact, and buildup budget between them; do not award the full budget twice. A cleaving action can deal its direct damage budget to each eligible target once, with action/contact deduplication. Item-granted status buildup applies only to the first eligible target of an action unless a future item explicitly says otherwise.

Firearm damage is per bullet because each bullet consumes a round. A twin-pistol volley that fires both guns consumes two rounds and can deal two bullet hits. A reference ordinary bow shot is one projectile; any multi-arrow technique must declare a total budget instead of cloning a full charged shot without a limit.

### Conditional perks and Focus

Conditional direct-damage bonuses from all equipment add into one pool, capped at **+25%**. Contributions from wearable perks within that pool are capped at **+10%**. Identical named effects do not stack; apply the strongest one. A weapon's ongoing condition and another item's different condition may coexist within the cap.

Focus is a separate, always-on staff multiplier capped at **+25%** across the equipped staff and any future explicitly named Focus modifiers. Conditional spell-damage perks enter the normal +25% conditional pool; they are not a second Focus pool. Maximum Focus and conditional output can therefore coexist deliberately; balance spells against that combined case. A staff must remain active at cast commitment, and the resulting projectile snapshots that choice. Swapping staffs in flight does not add a second Focus bonus.

Conditional Impact bonuses use a separate additive pool capped at **+25%**, including at most **+10%** from wearables. Flat defense penetration uses the highest active item value, never the sum; reduce the relevant defense rating no lower than zero. Spell-Impact perks require a nonzero authored Impact budget on that spell; start the ordinary single-projectile combat spell pilot at 12 Impact per complete cast and budget any additional contacts explicitly. Focus never increases that budget. All named target tags, state queries, and perk events must be authored before their tooltips claim the effect works.

Rear hits mean that, in the horizontal plane, the target's forward direction dotted with the direction from target to attacker is at most -0.5. Successful blocks require an actual guardable hit reduced by a raised, correctly facing guard. Successful parries use the existing parry event; merely raising a weapon is insufficient. A trigger that says completed evade does not require evading a hit. Conditions that refer to PostureBroken require that explicit state, not a cosmetic flinch animation.

Consume a one-action buff at the start of its next eligible action, including on a miss. Trigger cooldowns belong to the item effect and persist across swapping, dropping, and re-equipping; they are not reset by selecting another model. Status ticks cannot trigger attack, parry, Focus, critical, or lifesteal chains. No random critical-chance system is assumed.

### Status specification

All four buildup meters below use a **100-point threshold**. Buildup is assigned per complete action and divided across contacts. After three seconds without new buildup of that type, it decays at 20 points per second. On a proc, reset that meter to zero; that type cannot accumulate or proc again until its effect ends plus three seconds. Different types may coexist. Repeated hits do not refresh an active duration.

| Status | Proc result | Restrictions |
| --- | --- | --- |
| Bleed | 18 Physical damage over 3 seconds, as three 6-damage ticks | Fixed damage, not a percentage of boss health. |
| Burn | 20 Fire damage over 4 seconds, as four 5-damage ticks | Cannot ignite scenery or other targets through this item rule. |
| Frost | Ordinary target movement speed -15% for 4 seconds | Does not freeze, alter animation play rate, slow boss movement, or extend stun. Bosses instead receive +8% incoming Impact during the same 4-second effect. |
| Venom | 24 Venom damage over 8 seconds, as eight 3-damage ticks | No contagious spread or max-health scaling. |

Damage ticks use matching armor/resistance once, bypass a raised shield's frontal block check, and receive no attribute, reinforcement, Focus, or conditional item damage multiplier. Damage types do not automatically apply a status: an item needs an explicit buildup perk. Fire damage alone is not 100% Burn chance.

An incoming-buildup reduction on equipment applies once, after the attack's normalized buildup budget. All such wearable reductions add to a maximum **25% per status**; matching elemental resistance ratings reduce health damage, not buildup. Arcane, Storm, and Corruption have no automatic extra status in this pass. Story-locked targets remain protected from fatal ticks during scripted transitions.

### Reference handling and ammunition

| Family or mode | Handling contract |
| --- | --- |
| One-handed sword + shield | Sword owns the attack; shield owns frontal block values. Holding a shield does not add its bash damage to sword swings. |
| Greatsword | Uses the greatsword move family and heavier action commitment. A higher base number is not evidence of higher sustained DPS. |
| Katana | One equipment design with single and twin styles. The twin style splits the action budget between its contacts; a second blade does not double the listed number for free. |
| Spear / staff | Spear thrusts and staff strikes retain their separate existing move selections even though both use the Polearm loadout. |
| Dagger / twin daggers | CurvedDagger and ButcherKnife have the current normal twin-dagger model support. The other four recovered dagger models are single-dagger entries until their dual support is implemented and verified. Twin mode doubles single-dagger weight and splits the action damage budget. |
| Chain knives | The entry represents the pair, including its listed pair weight. A link or a second collision trace is not another weapon-stat source. |
| Bow | Listed base is a normal shot. Preserve the current charged-shot ratio 55/32 = 1.71875 for the initial item-data integration. This is a target ratio, not a license to bypass the draw action. |
| Pistol | Six loaded rounds per gun. Existing resupply gives 30 shared pistol reserve rounds. |
| Rifle | Five loaded rounds and 25 reserve rounds after existing resupply. |
| Twin pistols | Two six-round magazines, one shared 30-round reserve; 3.2 total hand-cannon weight. Per-gun ammo and reload completion remain independent. |
| Shuriken | Damage is per launched star; no multiplication for mesh blades. Existing throwable availability is preserved until a separate ammunition design is approved. |
| Torch | Utility light and its own modest melee damage. It adds nothing to an unequipped sword or firearm. |

Firearm capacities and reserve figures above are from current source; any reload-time target in an item note is proposed and must follow its animation's actual completion event. [S4, S10] The item Tempo column does not rescale locomotion or magically shorten a reload.

## 3. Armor, shields, and equipment burden

### Defensive statistics

| Field | Use |
| --- | --- |
| Physical Defense | Add across active, non-overlapping armor slots. Physical damage reduction is D / (100 + D). |
| Ward | General elemental defense rating. |
| Named resistance | Add the matching rating to Ward for that elemental type; it is not a flat percent immunity. |
| Poise | Contribution to Dani's proposed posture capacity, not flat HP damage reduction. |
| Shield guard | Percent reduction of a guardable frontal hit while the shield is raised. Physical and elemental percentages are separate. Shields add zero passive Defense, Ward, or Poise. |

For a typed incoming hit:

    PhysicalRating = clamp(sum(active Physical Defense), 0, 150)
    ElementRating(type) = clamp(sum(active Ward) + sum(matching resistance), 0, 150)
    DamageAfterArmor = RawTypedDamage × 100 / (100 + matching rating)
    GuardedDamage = DamageAfterArmor × (1 - applicable shield guard / 100)

Apply each layer once. For example, 50 Physical Defense reduces a 100-damage physical hit to 66.67. An 80% physical shield block then reduces that correctly guarded hit to 13.33. A rating of 50 does not mean 50% reduction, and an 80% shield does not add 80 points of armor.

Physical penetration affects only the physical rating for that hit; it does not remove Ward or make Corruption damage ignore resistance. Environmental, unblockable, back, and ongoing status damage do not acquire shield mitigation merely because a shield is equipped. Fire protection never grants permission to stand in lethal lava.

Flat Defense/Ward/resistance bonuses from a conditional armor perk join the matching rating sum while active; their combined temporary addition is capped at +15 per rating. A taking-damage trigger affects subsequent hits only. Additional percentage reductions of incoming health damage add to a maximum 10% and apply once after armor and any eligible guard. Incoming-Impact reduction from wearable or shield perks adds to a maximum 15% after the shield's posture-pressure multiplier. Identical named effects still use the strongest version once.

### Slots and visual ownership

The source's current wearable choices are **Outfit, Headwear, and Cape**. Many imported gauntlets, boots, legplates, and cloaks are incorrectly represented as complete Outfit choices from an equipment-design perspective. Their current implementation is preserved in the source mapping. [S6, S7]

This catalog gives those pieces their appropriate proposed **Hands, Legs, Feet, or Back** slot and modest piece-level numbers. These slots are not yet working equipment slots. A full outfit reserves the body regions listed in its coverage metadata; a modular piece cannot supply stats on top of an integrated outfit that already owns the same region. Visual transmog may change appearance without granting a second set of stats.

The separate ordinary Crimson, Midnight, and Pine capes have identical ratings and perks. Dyeing an outfit or switching a cape's color must never change its combat power, create a second active effect, or reset a cooldown.

There are no mandatory set bonuses in this pass. Players can choose a coherent look without being forced to wear four matching pieces to make one item function. Fit armor to Dani's horns, tail, silhouette, and mounted posture; names such as Viking Set or Spartan Helmet are source labels, not declarations of real-world cultures inside Scaleborn.

### Posture targets

The proposed starting posture capacity is **50 + active armor Poise** for Dani. Initial enemy authoring targets are 60 for an ordinary opponent, 100 for an elite, and 200 for a boss, with explicit per-encounter overrides. They are balance targets, not measurements from the current boss code.

An eligible hit removes its action's Impact budget. A raised shield still receives posture pressure: multiply incoming Impact by **1 - (shield physical guard / 200)**, so an 80% shield takes 60% of the incoming Impact. A shield therefore protects health without allowing indefinite pressure-free blocking.

Posture begins recovering at 20 points per second after two seconds without a qualifying hit. A break requests one authored vulnerability window: target 0.6 seconds for Dani, 0.9 for an ordinary enemy, 1.2 for an elite, and 1.4 for a boss that supports it. Reset posture afterward; grant three seconds of break immunity while still allowing health damage. Do not interrupt protected boss transitions, paired executions, or required narrative actions. Existing guard-break moves keep their explicit behavior; adding Impact must not accidentally trigger the same break twice.

Conditional Poise additions cap at +10. Raising a guard or changing equipment may change maximum posture, but never restores current posture: clamp current posture downward if necessary and let ordinary recovery fill any newly available capacity. No change to Poise modifies HP.

### Burden

Count active hand equipment and active, non-overlapping armor, rather than every item in the inventory. A paired weapon's weight is specified above. Shield weight counts even though its passive defense is zero.

| Total equipment burden | Proposed handling |
| --- | --- |
| Up to and including 12 | Standard dodge recovery ×1.00 |
| Above 12 through 24 | Dodge recovery ×1.05 |
| Above 24 | Dodge recovery ×1.12 |

Only the recovery after the evade changes. Do not alter the contact animation's authored movement, locomotion playback, invulnerability duration, sprint speed, or dragon flight speed. Snapshot burden at action start so a mid-action equipment change cannot shorten that action's recovery. These burden effects require implementation; they do not describe the current appearance menu.

## 4. Reinforcement, ownership, and distribution

Weapons have five proposed reinforcement steps, +1 through +5:

    WeaponMultiplier = 1 + 0.06 × rank

At +5, a weapon has 130% of its base physical and elemental damage. Upgrade each component in floating point and round only for display. Reinforcement does not increase Tempo, Impact, Focus, status buildup, perk percentages, shield guard, or weight.

Armor has the same five steps:

    ArmorRatingMultiplier = 1 + 0.04 × rank

At +5, Physical Defense, Ward, and named resistance ratings are 120% of base. Poise, burden, and perks stay unchanged. Shields use the weapon rule for their own bash damage only; their guard percentages never improve toward total immunity.

No new currency, vendor price, crafting ingredient, or grind is claimed here. Edda Deepcut and Branka Cinders are existing smith anchors; cloth or specialist repair services described in the dossiers are proposed extensions. A future cost pass must use the actual economy and avoid confusing equipment purchase money with the current attribute-upgrade currency.

Existing camp/rack recovery stays in the source mapping for every item. A dossier's acquisition proposal is an optional additional source or narrative explanation, not evidence that the new quest or vendor exists. Tier is not a retroactive ownership lock: never delete, downgrade, or confiscate gear already recovered in a save. Any future redistribution must preserve owned IDs and offer an alternate recovery route.

All combat descriptions use stable item IDs; changing a display name must not rename an asset package, invalidate a save, or grant a new copy of the same item. Equipment and cosmetic selection should have separate persistence. Equipping an item never restores HP, ammo, status meters, or a once-per-combat trigger.

## 5. Shattered Oath's exact place in the arsenal

Its base target is **34 Physical + 14 Arcane = 48**, Tempo **1.00**, Impact **24**, weight **3.2**. At +5 that becomes **62.4 total** before attributes. With the capped ×1.50 attribute scale, it reaches **93.6** before action coefficients, conditional perks, and enemy defenses.

For comparison, the same-family **Astral Verdict** has **54 base total**, reaching **70.2 at +5** and **105.3** with the same capped attribute scale. The heavy **Void Seer's Reckoning** has **64 base total**, with slower Tempo and greater weight. These figures establish stronger damage alternatives while preserving Shattered Oath's narrative role. They do not claim a playtested DPS ranking.

Any build can bring the antagonist to the final defeat transition. At that transition, enter a controlled finishing state: prevent Onyx, damage-over-time, explosives, unrelated executions, or another weapon from completing the death event. Provide an explicit Shattered Oath finish action. If the completed sword is owned, that action may temporarily draw it without forcing an inventory-menu interruption or permanent build change.

The final strike must be attributed to Dani and the completed Shattered Oath item, once. Keep the hilt, fragments, and completed sword protected from sale, discard, consumption, or accidental replacement. A +0 sword qualifies. The proposed Oathbound damage tag and the metaphysical explanation for the killing requirement remain new design, not additional approved story canon.

The following sections provide the full tables and individual descriptions for every covered equipment entry.


## 6. Complete weapon and shield catalog

All numbers are +0 base targets. The detailed entry below each table supplies its complete perk and description. Tempo compares weapons within a family; it is not cross-family DPS.

### 6.1. Katana equipment — 1 entries

| Name | Tier | Base damage | Total | Tempo | Impact | Weight |
| --- | --- | --- | --- | --- | --- | --- |
| Dani's Wayfarer Blades | I | 24 Physical | 24 | 1.03 | 14 | 2.4 |

#### Dani's Wayfarer Blades

**ID:** Katana · **Tier I / Common**

Two plain, carefully maintained blades whose grips have been wrapped more often than their owner cares to count. Dani carries them because she knows their balance, not because anyone has declared them sacred.

**Perk:** Sure Return: the first blade action begun within 2 seconds after an evade gains +8% direct damage; 8-second cooldown. Single and twin styles share this cooldown.

**Current source:** Existing starting Katana armory identity; SingleKatana selects the single style.

**Proposed acquisition or lore connection:** Starting armory. One inventory item supports the existing single-katana and twin-katana styles; the single style uses one blade and 1.2 weight.

### 6.2. One-handed swords — 32 entries

| Name | Tier | Base damage | Total | Tempo | Impact | Weight |
| --- | --- | --- | --- | --- | --- | --- |
| Marrow Tide | II | 30 Physical | 30 | 1.00 | 17 | 2 |
| Dusk Current | II | 27 Physical + 5 Arcane | 32 | 1.06 | 14 | 1.7 |
| Lanternharvest | I | 26 Physical | 26 | 1.00 | 16 | 2.1 |
| Iron Briar | II | 31 Physical | 31 | 0.97 | 21 | 2.6 |
| Thorn Choir | III | 28 Physical + 10 Venom | 38 | 1.00 | 16 | 2 |
| Crownward | III | 39 Physical + 5 Arcane | 44 | 1.00 | 22 | 2.7 |
| Crownspite | III | 34 Physical + 6 Corruption | 40 | 1.02 | 20 | 2.4 |
| Oathbreaker | III | 33 Physical + 6 Arcane | 39 | 0.96 | 26 | 3 |
| Dawnwarden | III | 30 Physical + 12 Arcane | 42 | 0.99 | 20 | 2.5 |
| Hollow Sun | III | 30 Physical + 10 Fire | 40 | 0.99 | 20 | 2.5 |
| Red Quarry | II | 38 Physical | 38 | 0.92 | 28 | 3.5 |
| Grave Bell | III | 28 Physical + 10 Corruption | 38 | 0.96 | 26 | 3 |
| Violet Specter | III | 24 Physical + 16 Arcane | 40 | 1.03 | 15 | 1.9 |
| Obsidian Fang | III | 34 Physical + 8 Fire | 42 | 0.99 | 22 | 2.8 |
| Emberglass | III | 24 Physical + 18 Fire | 42 | 1.04 | 16 | 2.1 |
| Cinder Saint | IV | 34 Physical + 14 Fire | 48 | 0.98 | 24 | 2.9 |
| Violet Ruin | IV | 32 Physical + 18 Corruption | 50 | 0.96 | 23 | 3.1 |
| Mire Fang | III | 28 Physical + 9 Venom | 37 | 1.05 | 15 | 1.9 |
| Gloam Reaver | III | 30 Physical + 12 Corruption | 42 | 1.00 | 19 | 2.4 |
| Violet Tempest | IV | 31 Physical + 17 Storm | 48 | 1.02 | 20 | 2.6 |
| Rosethorn | II | 29 Physical | 29 | 1.06 | 14 | 1.7 |
| Sapphire Wake | III | 28 Physical + 12 Frost | 40 | 1.04 | 16 | 2 |
| Shadowwake | III | 37 Physical | 37 | 1.07 | 15 | 1.8 |
| Crescent Oath | III | 31 Physical + 10 Arcane | 41 | 1.02 | 18 | 2.2 |
| Sable Needle | III | 34 Physical | 34 | 1.08 | 12 | 1.5 |
| Winged Victory | IV | 38 Physical + 14 Arcane | 52 | 1.00 | 21 | 2.6 |
| Astral Verdict | IV | 34 Physical + 20 Arcane | 54 | 0.98 | 24 | 3 |
| Storm Choir | IV | 30 Physical + 20 Storm | 50 | 1.01 | 22 | 2.8 |
| Pale Vesper | III | 26 Physical + 18 Arcane | 44 | 1.04 | 16 | 2 |
| Beacon's Answer | IV | 32 Physical + 18 Arcane | 50 | 1.00 | 23 | 2.8 |
| Frost Line | III | 32 Physical + 10 Frost | 42 | 0.99 | 20 | 2.5 |
| Void Reaper | IV | 32 Physical + 20 Corruption | 52 | 0.99 | 22 | 3 |

#### Marrow Tide

**ID:** marrow_tide · **Tier II / Uncommon**

A boarding blade with a pale grip and narrow tally marks below the guard. Each mark once counted a safe return; later owners found less merciful things to count.

**Perk:** Salt in the Cut: 16 Bleed buildup per complete attack action.

**Current source:** Pirate Beach camp, rack index 1 (existing recovery)

**Original label:** Marrow Tide.

**Proposed acquisition or lore connection:** Retain the Pirate Beach camp recovery. A proposed Tidemark conversation identifies the tally marks without declaring the blade a family heirloom.

#### Dusk Current

**ID:** dusk_current · **Tier II / Uncommon**

A slim coastal sword finished to reflect almost no lantern light. Landing guards valued it on crowded piers, where one careless flash could warn a smuggler or frighten a horse.

**Perk:** Low Light: +10% direct damage on a hit from behind; use the rear-hit rule and do not require actual darkness.

**Current source:** Pirate Beach camp, rack index 2 (existing recovery)

**Original label:** Dusk Current.

**Proposed acquisition or lore connection:** Retain the Pirate Beach camp recovery; proposed provenance through coastal watch cargo.

#### Lanternharvest

**ID:** Pumpkin_Blade · **Tier I / Common**

An orange-hilted harvest-watch sword whose cheerful face has outlasted its paint. It guarded grain wagons before passing into coastal salvage, carrying the memory of a village festival into uglier work.

**Perk:** Watchman's Answer: +10% Impact against an enemy currently guarding.

**Current source:** Pirate Beach camp, rack index 0 (existing recovery)

**Original label:** Pumpkin Blade.

**Proposed acquisition or lore connection:** Retain the Pirate Beach camp recovery. A proposed trade note traces it to grain traffic from the Plains.

#### Iron Briar

**ID:** iron_briar · **Tier II / Uncommon**

Short iron spurs protect the hand without turning the blade into a saw. Road guards ordered the pattern because a caught weapon could be pushed aside while travelers escaped behind them.

**Perk:** Hooked Edge: +15% Impact against an enemy currently guarding.

**Current source:** Plains camp, rack index 1 (existing recovery)

**Original label:** Iron Briar.

**Proposed acquisition or lore connection:** Retain the Plains camp recovery; proposed inspection or repair through Whitevein.

#### Thorn Choir

**ID:** thorn_choir · **Tier III / Rare**

Fine channels run from a sealed resin socket to the sword's edges. The whistle those channels make is an accident of the forging, though its owners have supplied several less practical explanations.

**Perk:** Briar Kiss: 14 Venom buildup per complete attack action.

**Current source:** Plains camp, rack index 2 (existing recovery)

**Original label:** Thorn Choir.

**Proposed acquisition or lore connection:** Retain the Plains camp recovery. Proposed Shelterpine craft notes explain the resin socket.

#### Crownward

**ID:** Excalibur · **Tier III / Rare**

A formal guard sword, polished where a thumb rested against its lion-shaped guard. The blade was commissioned to protect a household; its latest orders never specified which household mattered.

**Perk:** Held Line: the first sword action begun within 2 seconds after a successful frontal block gains +10% direct damage; 6-second cooldown.

**Current source:** Medieval Kingdom camp, rack index 0 (existing recovery)

**Original label:** Excalibur.

**Proposed acquisition or lore connection:** Retain the Medieval Kingdom camp recovery; proposed Broken Banner provenance. Preserve Excalibur as the internal asset identifier.

#### Crownspite

**ID:** crownspite · **Tier III / Rare**

Someone has filed the royal crest from this service blade without troubling to polish the scar. Its sour violet edge remembers an oath rejected, but says nothing about whether the rejection was just.

**Perk:** Refusal: +10% direct damage while Dani is at or below 35% of maximum health.

**Current source:** Medieval Kingdom camp, rack index 0 (existing recovery)

**Original label:** Crownspite.

**Proposed acquisition or lore connection:** Retain the Medieval Kingdom camp recovery; proposed recovered deserter's inventory entry.

#### Oathbreaker

**ID:** oathbreaker · **Tier III / Rare**

A broad sword favored for wrenching open an enemy's guard. The name is a soldier's insult adopted as a boast; it is a separate weapon with no fragment of Shattered Oath inside it.

**Perk:** Broken Rank: +15% Impact on heavy attack actions.

**Current source:** Medieval Kingdom camp, rack index 1 (existing recovery)

**Original label:** Oathbreaker.

**Proposed acquisition or lore connection:** Retain the Medieval Kingdom camp recovery; proposed optional military-history dialogue at Keep Market.

#### Dawnwarden

**ID:** Radiance_Sword · **Tier III / Rare**

Gold wire follows repairs along this bright service sword rather than hiding them. Lamp keepers once hung similar blades above their doors as a promise that someone would answer a night alarm.

**Perk:** Clean Edge: +10% direct damage against explicitly tagged Undead targets.

**Current source:** Medieval Kingdom camp, rack index 2 (existing recovery)

**Original label:** Radiance Sword.

**Proposed acquisition or lore connection:** Retain the Medieval Kingdom camp recovery; proposed Odel Frost lore acknowledgement.

#### Hollow Sun

**ID:** hollow_sun · **Tier III / Rare**

Its pierced guard frames a circle of empty sky. Caravan escorts carried the pattern across the Ashen Wastes, where a useful shade mattered more than an emperor's sunburst.

**Perk:** Noon Brand: 14 Burn buildup per complete attack action.

**Current source:** Ashen Wastes camp, rack index 1 (existing recovery)

**Original label:** Hollow Sun.

**Proposed acquisition or lore connection:** Retain the Ashen Wastes camp recovery; proposed Copper Wall inspection.

#### Red Quarry

**ID:** red_quarry · **Tier II / Uncommon**

A thick sword reforged from a stoneworker's rejected blank. Red dust remains beneath the grip, although the working crews who shaped its steel never intended it for a toll fort.

**Perk:** Stonewedge: ignore 12 points of the target's Physical Defense on direct hits; never reduce defense below zero.

**Current source:** Ashen Wastes camp, rack index 2 (existing recovery)

**Original label:** Red Quarry.

**Proposed acquisition or lore connection:** Retain the Ashen Wastes camp recovery; proposed lawful salvage record at Copper Wall.

#### Grave Bell

**ID:** grave_bell · **Tier III / Rare**

A dark blade suspended from a guard shaped like a small bell yoke. Its maker borrowed a funeral motif without melting down a village's memorial bell.

**Perk:** Last Toll: +12% Impact against explicitly tagged Undead targets.

**Current source:** Dragon Cave camp, rack index 0 (existing recovery)

**Original label:** Grave Bell.

**Proposed acquisition or lore connection:** Retain the Dragon Cave camp recovery; proposed optional inscription study, with no main-story clue gated behind it.

#### Violet Specter

**ID:** Violet_Specter_Sword · **Tier III / Rare**

Pale violet light moves through the fuller only when the blade turns. Porters called it a ghost sword after seeing its reflection travel across a cavern wall ahead of its owner.

**Perk:** Passing Cut: the first sword action begun within 2 seconds after an evade gains +10% direct damage; 8-second cooldown.

**Current source:** Dragon Cave camp, rack index 2 (existing recovery)

**Original label:** Violet Specter Sword.

**Proposed acquisition or lore connection:** Retain the Dragon Cave camp recovery; proposed porter-cargo provenance.

#### Obsidian Fang

**ID:** ObsidianFang · **Tier III / Rare**

Dark plates protect a steel core, allowing the blackglass edge to be replaced when it chips. Emberforge's repair marks are practical measurements, though outsiders mistake them for a dragon's script.

**Perk:** Hot Seam: 16 Burn buildup per complete attack action.

**Current source:** Volcano Land camp, rack index 2 (existing recovery)

**Original label:** Obsidian Fang.

**Proposed acquisition or lore connection:** Retain the Volcano Land camp recovery; proposed optional Branka Cinders restoration dialogue.

#### Emberglass

**ID:** emberglass · **Tier III / Rare**

A thin line of heated glass sits inside a protective iron channel. It needs a careful hand, and its makers reserve their admiration for the craftsperson who can replace the channel without shattering the blade.

**Perk:** Kindled Edge: +10% direct damage against a target currently Burning.

**Current source:** Volcano Land camp, rack index 1 (existing recovery)

**Original label:** Emberglass.

**Proposed acquisition or lore connection:** Retain the Volcano Land camp recovery; proposed Emberforge commission history.

#### Cinder Saint

**ID:** cinder_saint · **Tier IV / Relic**

A smoke-dark sword carried by a volunteer who stayed beside an evacuation road. The name was given by the people who reached safety, not by a priest or a king.

**Perk:** Firebreak: the first sword action begun within 2 seconds after a successful frontal block adds 20 Burn buildup; 8-second cooldown.

**Current source:** Volcano Land camp, rack index 2 (existing recovery)

**Original label:** Cinder Saint.

**Proposed acquisition or lore connection:** Retain the Volcano Land camp recovery; proposed memorial account delivered by a visitor from Basalt Watch, not a permanent Last Ash shop.

#### Violet Ruin

**ID:** Violet_Ruin_Blade · **Tier IV / Relic**

The violet seam was added during a repair that the next smith refused to sign. Its edge is excellent; the missing maker's mark is a better reason for caution than the rumors attached to it.

**Perk:** Unmaking Edge: ignore 15 points of Physical Defense on direct hits. The Corruption portion still uses the target's normal matching resistance.

**Current source:** Volcano Land camp, rack index 2 (existing recovery)

**Original label:** Violet Ruin Blade.

**Proposed acquisition or lore connection:** Retain the Volcano Land camp recovery; proposed optional identification at Emberforge.

#### Mire Fang

**ID:** mire_fang · **Tier III / Rare**

A narrow blade with a grip wrapped above the reach of filthy water. It belonged to road wardens who could name every safe stepping stone and still charged strangers to learn them.

**Perk:** Fenbite: 18 Venom buildup per complete attack action.

**Current source:** Northeast Reach camp, rack index 1 (existing recovery)

**Original label:** Mire Fang.

**Proposed acquisition or lore connection:** Retain the Northeast Reach camp recovery; proposed Mistbound tollhouse records.

#### Gloam Reaver

**ID:** gloam_reaver · **Tier III / Rare**

The blade's black finish conceals a dozen bright nicks. A fashionable name links it to spreading darkness, but the weapon itself proves only that somebody used it often.

**Perk:** Closing Dark: +10% direct damage against a target below 30% of its maximum health.

**Current source:** Northeast Reach camp, rack index 2 (existing recovery)

**Original label:** Gloam Reaver.

**Proposed acquisition or lore connection:** Retain the Northeast Reach camp recovery. Do not turn the name into proof that its owner served the antagonist.

#### Violet Tempest

**ID:** Violet_Tempestblade · **Tier IV / Relic**

Copper lines carry charge away from the hand and into a bright violet edge. A fjord pilot once described its crackle as a storm that had learned to obey a wrist.

**Perk:** Storm Counter: the first sword action begun within 2 seconds after a successful parry gains +12% direct damage; 8-second cooldown.

**Current source:** Northeast Reach camp, rack index 2 (existing recovery)

**Original label:** Violet Tempestblade.

**Proposed acquisition or lore connection:** Retain the Northeast Reach camp recovery; proposed legitimate cargo record in Fjordstead.

#### Rosethorn

**ID:** Rosethorn · **Tier II / Uncommon**

A rose-shaped guard conceals sharp working angles beneath its ornament. Coastal duelists favored the sword because its polite appearance encouraged opponents to misjudge the reach.

**Perk:** Fine Point: 18 Bleed buildup per complete attack action.

**Current source:** Southeast Coast camp, rack index 0 (existing recovery)

**Original label:** Rosethorn.

**Proposed acquisition or lore connection:** Retain the Southeast Coast camp recovery; proposed Saltglass Harbor dueling anecdote.

#### Sapphire Wake

**ID:** SapphireKatana · **Tier III / Rare**

Blue lacquer has worn smooth where a thumb rests before the draw. Its cooling channel was designed for a long crossing in a sealed hold, then refined for a less peaceful profession.

**Perk:** Cold Draw: 16 Frost buildup per complete attack action.

**Current source:** Southeast Coast camp, rack index 1 (existing recovery)

**Original label:** Sapphire Katana.

**Proposed acquisition or lore connection:** Retain the Southeast Coast camp recovery. The katana silhouette does not authorize an unverified change from its existing SwordShield loadout.

#### Shadowwake

**ID:** KageRyu · **Tier III / Rare**

The dark edge is deliberately plain, with no crest to remember after a brief encounter. The name spread through dockside stories faster than anyone could establish who first carried it.

**Perk:** Unseen Measure: +12% direct damage on a rear hit.

**Current source:** Southeast Coast camp, rack index 0 (existing recovery)

**Original label:** Kage Ryu.

**Proposed acquisition or lore connection:** Retain the Southeast Coast camp recovery; preserve KageRyu as the internal asset identifier.

#### Crescent Oath

**ID:** crescent_oath · **Tier III / Rare**

A crescent guard encloses a simple pledge to return borrowed strength. It belongs to a coastal fencing tradition and is neither a sibling nor a missing piece of Shattered Oath.

**Perk:** Measured Reply: the first sword action begun within 2 seconds after a successful parry gains +10% direct damage; 6-second cooldown.

**Current source:** Southeast Coast camp, rack index 1 (existing recovery)

**Original label:** Crescent Oath.

**Proposed acquisition or lore connection:** Retain the Southeast Coast camp recovery; proposed local fencing record.

#### Sable Needle

**ID:** sable_needle · **Tier III / Rare**

A narrow, dark sword made to pass through openings that wider blades cannot find. Its scabbard has been repaired with sail thread, the sort of repair a harbor worker would recognize at once.

**Perk:** Between Plates: ignore 10 points of Physical Defense on direct hits.

**Current source:** Southeast Coast camp, rack index 2 (existing recovery)

**Original label:** Sable Needle.

**Proposed acquisition or lore connection:** Retain the Southeast Coast camp recovery; proposed shipboard repair provenance.

#### Winged Victory

**ID:** Winged_Victory_Blade · **Tier IV / Relic**

The wings on its guard are folded, not spread in triumph. The artisan who cut them believed victory meant returning home with the people one had promised to protect.

**Perk:** Earned Opening: +10% direct damage while the target is in an explicit PostureBroken state.

**Current source:** Southeast Coast camp, rack index 0 (existing recovery)

**Original label:** Winged Victory Blade.

**Proposed acquisition or lore connection:** Retain the Southeast Coast camp recovery; proposed high-tier local commission history, not a forced main-story reward.

#### Astral Verdict

**ID:** CosmicSword · **Tier IV / Relic**

A blade patterned after an instrument for reading the sky over open water. Its makers understood that an accurate bearing could save a ship and that certainty in the wrong hands could destroy one.

**Perk:** True Bearing: +10% direct damage while Dani is above 90% of maximum health.

**Current source:** Northwest Island camp, rack index 0 (existing recovery)

**Original label:** Cosmic Sword.

**Proposed acquisition or lore connection:** Retain the Northwest Island camp recovery. Proposed optional astronomical notes identify its purpose; it remains a stronger same-family damage alternative to Shattered Oath.

#### Storm Choir

**ID:** storm_choir · **Tier IV / Relic**

Tensioned metal ribs in the guard sing when the air is charged. Gale Watch crews could hear the difference between ordinary vibration and a warning worth getting off the roof for.

**Perk:** Conducted Reply: the first sword action begun within 2 seconds after a successful frontal block gains +12% Impact; 6-second cooldown.

**Current source:** Northwest Island camp, rack index 1 (existing recovery)

**Original label:** Storm Choir.

**Proposed acquisition or lore connection:** Retain the Northwest Island camp recovery; proposed signal-worker provenance.

#### Pale Vesper

**ID:** pale_vesper · **Tier III / Rare**

A pale sword whose decoration follows the last visible stars before sunrise. The wear on its scabbard suggests years of patient watch, not years displayed above a throne.

**Perk:** Evening Measure: +10% direct damage on a rear hit.

**Current source:** Northwest Island camp, rack index 2 (existing recovery)

**Original label:** Pale Vesper.

**Proposed acquisition or lore connection:** Retain the Northwest Island camp recovery; proposed Gale Watch archival note.

#### Beacon's Answer

**ID:** Radiant_Blade · **Tier IV / Relic**

A bright blade made for the guard assigned to a working signal station. Its maker placed the station's repair dates on the tang, honoring maintenance rather than conquest.

**Perk:** Signal Answered: +12% direct damage against explicitly tagged Constructs.

**Current source:** Northwest Island camp, rack index 0 (existing recovery)

**Original label:** Radiant Blade.

**Proposed acquisition or lore connection:** Retain the Northwest Island camp recovery; proposed restored signal-service inscription.

#### Frost Line

**ID:** frost_line · **Tier III / Rare**

A surveyor's straight reference line is etched along the blade. Mine escorts adopted the pattern because a trustworthy edge, like a trustworthy boundary, could settle an argument before it spread.

**Perk:** Rime Cut: 18 Frost buildup per complete attack action.

**Current source:** Southwest Island camp, rack index 2 (existing recovery)

**Original label:** Frost Line.

**Proposed acquisition or lore connection:** Retain the Southwest Island camp recovery; proposed Whitevein boundary-work provenance.

#### Void Reaper

**ID:** Void_Reaper_Blade · **Tier IV / Relic**

Dark metal curls around a violet channel that never quite reflects a face. It was made as a weapon, and later owners supplied the supernatural debt that its maker never wrote into it.

**Perk:** Hard Bargain: +12% direct damage while Dani is at or below 35% of maximum health; the weapon does not drain health.

**Current source:** Southwest Island camp, rack index 1 (existing recovery)

**Original label:** Void Reaper Blade.

**Proposed acquisition or lore connection:** Retain the Southwest Island camp recovery; proposed optional inspection by Edda Deepcut.

### 6.3. Greatswords — 7 entries

| Name | Tier | Base damage | Total | Tempo | Impact | Weight |
| --- | --- | --- | --- | --- | --- | --- |
| Ashen Oath | IV | 44 Physical + 12 Fire | 56 | 0.94 | 43 | 6.8 |
| Blackthorn | III | 43 Physical | 43 | 0.97 | 36 | 5.5 |
| Debt of the Unburied | III | 35 Physical + 14 Corruption | 49 | 0.93 | 40 | 6.2 |
| Violet Shadow | IV | 38 Physical + 18 Arcane | 56 | 0.96 | 38 | 5.8 |
| Ruin Psalm | III | 40 Physical + 10 Arcane | 50 | 0.92 | 44 | 6.6 |
| Atlas Breaker | IV | 62 Physical | 62 | 0.88 | 50 | 8.4 |
| Void Seer's Reckoning | IV | 42 Physical + 22 Corruption | 64 | 0.90 | 46 | 7.6 |

#### Ashen Oath

**ID:** AshenOath · **Tier IV / Relic**

A broad, scorched greatsword carried across an evacuation route until its guard fused out of shape. Its oath belongs to that roadside defense; it has no part in Shattered Oath's restoration.

**Perk:** Hold the Pass: +12% Impact on heavy attack actions.

**Current source:** Volcano Land camp, rack index 1 (existing recovery)

**Original label:** Ashen Oath.

**Proposed acquisition or lore connection:** Retain the Volcano Land camp recovery; proposed voluntary memorial account collected outside Last Ash.

#### Blackthorn

**ID:** Blackthorn · **Tier III / Rare**

A long black blade with hooked ornaments that stop short of the cutting edge. Toll guards liked its threatening profile almost as much as they liked the reach.

**Perk:** Caught in the Briar: 16 Bleed buildup per complete attack action.

**Current source:** Northeast Reach camp, rack index 0 (existing recovery)

**Original label:** Blackthorn.

**Proposed acquisition or lore connection:** Retain the Northeast Reach camp recovery; proposed Mistbound tollhouse history.

#### Debt of the Unburied

**ID:** CursedGreatsword · **Tier III / Rare**

Names have been scratched beneath the grip and then carefully preserved beneath new bindings. Calling it cursed is easier than asking why nobody carried those names home.

**Perk:** Unpaid Toll: +10% direct damage against explicitly tagged Undead targets; it consumes no health or currency.

**Current source:** Dragon Cave camp, rack index 1 (existing recovery)

**Original label:** Cursed Greatsword.

**Proposed acquisition or lore connection:** Retain the Dragon Cave camp recovery; proposed optional memorial-record quest that returns names without surrendering the blade.

#### Violet Shadow

**ID:** VioletShadow · **Tier IV / Relic**

The polished spine catches light that the broad sides seem to swallow. Its long grip has room for winter gloves, a practical detail more revealing than its dramatic title.

**Perk:** Sheltered Advance: the first greatsword action begun within 2 seconds after a successful frontal block gains +10% direct damage; 8-second cooldown.

**Current source:** Southwest Island camp, rack index 2 (existing recovery)

**Original label:** Violet Shadow.

**Proposed acquisition or lore connection:** Retain the Southwest Island camp recovery; proposed Rimeharbor escort provenance.

#### Ruin Psalm

**ID:** ruin_psalm · **Tier III / Rare**

A heavy greatsword inscribed with measured intervals, as if someone expected stone to answer a rhythm. The inscription describes a working technique, not a prayer that guarantees obedience.

**Perk:** Falling Masonry: +15% Impact against explicitly tagged Constructs.

**Current source:** Dragon Cave camp, rack index 1 (existing recovery)

**Original label:** Ruin Psalm.

**Proposed acquisition or lore connection:** Retain the Dragon Cave camp recovery; proposed Dwarven Citadel custody record.

#### Atlas Breaker

**ID:** atlas_breaker · **Tier IV / Relic**

The blade resembles a structural brace sharpened by someone unwilling to waste good steel. Whitevein's workers call it impressive and then ask who is meant to carry it uphill.

**Perk:** Load Test: ignore 15 points of Physical Defense on direct hits.

**Current source:** Southwest Island camp, rack index 0 (existing recovery)

**Original label:** Atlas Breaker.

**Proposed acquisition or lore connection:** Retain the Southwest Island camp recovery; proposed optional load-and-balance inspection at Whitevein.

#### Void Seer's Reckoning

**ID:** Void_Seer_Greatsword · **Tier IV / Relic**

A massive blade set around a dark channel that appears deeper than the metal holding it. Its old owner called the effect foresight; the surviving repairs suggest several failures to foresee a counterattack.

**Perk:** Final Account: +10% direct damage while the target is in an explicit PostureBroken state.

**Current source:** Southwest Island camp, rack index 2 (existing recovery)

**Original label:** Void Seer Greatsword.

**Proposed acquisition or lore connection:** Retain the Southwest Island camp recovery; proposed optional late-tier identification. This is the catalog's highest listed raw damage per ordinary action, with substantial weight and slower tempo.

### 6.4. Shattered Oath — 1 entries

| Name | Tier | Base damage | Total | Tempo | Impact | Weight |
| --- | --- | --- | --- | --- | --- | --- |
| Shattered Oath | IV | 34 Physical + 14 Arcane | 48 | 1.00 | 24 | 3.2 |

#### Shattered Oath

**ID:** ShatteredOath · **Tier IV / Relic**

The weapon of Dani's people, taken from them and turned against her clan. Its repaired seams remain visible: restoring its edge cannot undo what it was made to do.

**Perk:** Oathcut: +12% Impact against explicitly tagged Oathbound targets. The completed sword alone qualifies for the antagonist's scripted final killing strike; this grants no general instant-kill effect.

**Current source:** Existing completed sword identity; hilt plus five guardian rewards.

**Proposed acquisition or lore connection:** Dani begins with the hilt. Collect the five existing guardian fragments; the fifth restores the sword automatically, with no fee, extra material, optional boss, or sixth component.

### 6.5. Axes — 10 entries

| Name | Tier | Base damage | Total | Tempo | Impact | Weight |
| --- | --- | --- | --- | --- | --- | --- |
| Wreckers' Boarding Axe | II | 33 Physical | 33 | 1.02 | 31 | 4 |
| Splitstone War Axe | I | 30 Physical | 30 | 0.98 | 30 | 3.9 |
| Reedcross Cleaver | I | 28 Physical | 28 | 1.06 | 26 | 3 |
| Royal Guard Golden Axe | III | 39 Physical + 5 Arcane | 44 | 0.96 | 35 | 5.2 |
| Broken Banner Hatchet | II | 34 Physical | 34 | 1.04 | 28 | 3.5 |
| Copper Jackal Bite | II | 36 Physical | 36 | 0.98 | 33 | 4.4 |
| Ossuary Gate Axe | III | 36 Physical + 6 Corruption | 42 | 0.94 | 36 | 5.1 |
| Wedge of Woe Axe | IV | 40 Physical + 8 Fire | 48 | 0.90 | 40 | 6 |
| Basalt Warning Axe | III | 34 Physical + 6 Fire | 40 | 0.94 | 38 | 5.5 |
| Mistbound Toll Axe | III | 38 Physical + 4 Frost | 42 | 0.98 | 34 | 4.8 |

#### Wreckers' Boarding Axe

**ID:** axe3 · **Tier II / Uncommon**

A flattened poll lets the Wreckers hammer loose deck nails before the sharpened beard takes a door apart. Fresh lashings cover a clean break in the haft, suggesting its last boarding met an inconvenient defender.

**Perk:** Attack actions deal 10% extra direct damage to guarding targets.

**Current source:** Pirate Beach camp, rack index 1 (existing recovery)

**Original label:** War Axe 3.

**Proposed acquisition or lore connection:** Optional recovery from the Wreckers' salvage yard's owned fighting equipment, with recovered household tools returned to their claimants.

#### Splitstone War Axe

**ID:** Stone_War_Axe · **Tier I / Common**

Splitstone hunters seat a heavy stone edge in a forked haft and bind both sides independently. The spare binding beneath the grip lets an owner repair the weapon without cutting a neighbor's load straps.

**Perk:** Attack actions deal 12% extra posture damage to guarding targets.

**Current source:** Plains camp, rack index 0 (existing recovery)

**Original label:** Stone War Axe.

**Proposed acquisition or lore connection:** Optional purchase through a peaceful Splitstone exchange or recovery of an abandoned, unclaimed lodge weapon after the camp encounter.

#### Reedcross Cleaver

**ID:** axe2 · **Tier I / Common**

Reedcross loaders requested a short haft that would clear a snag without striking the cargo beside it. The maker widened the cutting face for defense but kept the shallow merchant's tally below the socket.

**Perk:** Attack actions deal 10% extra direct damage to targets at full health.

**Current source:** Plains camp, rack index 2 (existing recovery)

**Original label:** War Axe 2.

**Proposed acquisition or lore connection:** Optional Reedcross craft stock after an ordinary shipment arrives; available independently of the trade-weight quest outcome.

#### Royal Guard Golden Axe

**ID:** RoyalGuardGoldenAxe · **Tier III / Rare**

Gold-colored fittings make a keep guard's rank visible across the market lamps. The sharpened steel beneath them shows that ceremony was never expected to stop a blade on its own.

**Perk:** After a completed evade, the next attack action within 2 seconds deals 12% extra direct damage; 8-second trigger cooldown.

**Current source:** Medieval Kingdom camp, rack index 1 (existing recovery)

**Original label:** Royal Guard Golden Axe.

**Proposed acquisition or lore connection:** Optional Keep Market commission using a formally decommissioned guard pattern; ownership is recorded rather than taken from a serving guard.

#### Broken Banner Hatchet

**ID:** axe4 · **Tier II / Uncommon**

The watchtower captain kept this compact axe after the commission behind the Broken Banner had expired. A strip of faded standard cushions the haft, turning an official emblem into a private convenience.

**Perk:** Attack actions deal 10% extra direct damage to targets currently in the recovery phase of an attack.

**Current source:** Medieval Kingdom camp, rack index 0 (existing recovery)

**Original label:** War Axe 4.

**Proposed acquisition or lore connection:** Optional recovery of the Broken Banner captain's own weapon after the watchtower encounter, separate from confiscated civilian goods.

#### Copper Jackal Bite

**ID:** axe5 · **Tier II / Uncommon**

The Copper Jackal tollmaster ordered a deep heel on this axe to drag an opponent's guard aside. Beneath the polished bite sits a maker's stamp from a repair shop the fort still owes.

**Perk:** Attack actions add 16 Bleed buildup to the first target struck; additional targets receive no buildup.

**Current source:** Ashen Wastes camp, rack index 0 (existing recovery)

**Original label:** War Axe 5.

**Proposed acquisition or lore connection:** Optional recovery of the tollmaster's owned sidearm after the Copper Jackal encounter; the workshop debt is recorded separately.

#### Ossuary Gate Axe

**ID:** axe6 · **Tier III / Rare**

The heavy back of this Ossuary axe once struck a gate latch at each change of watch. Corruption now darkens the lower edge, but the honest wear of that repeated duty remains above it.

**Perk:** Attack actions deal 12% extra direct damage to targets at or below 30% maximum health.

**Current source:** Dragon Cave camp, rack index 0 (existing recovery)

**Original label:** War Axe 6.

**Proposed acquisition or lore connection:** Optional recovery from the Ossuary watch armory after the local encounter; recorded family possessions are excluded.

#### Wedge of Woe Axe

**ID:** Wedge_Of_Woe_Axe · **Tier IV / Relic**

A thick wedge behind the edge spreads the force of this Emberforge weapon through stubborn armor. The forgehands named it after the costly billets its first maker split while learning when to stop reheating.

**Perk:** Attack actions deal 10% extra direct damage to targets already suffering Burn.

**Current source:** Volcano Land camp, rack index 1 (existing recovery)

**Original label:** Wedge Of Woe Axe.

**Proposed acquisition or lore connection:** Optional Branka commission after the Infernal Dragon Demon encounter; available separately from the fifth fragment and automatic sword restoration.

#### Basalt Warning Axe

**ID:** axe7a · **Tier III / Rare**

A bright metal patch below the head echoes Basalt Watch's visible warning stakes. Its broad poll was designed to seat a marker in hard ground, then reforged as a guard's weapon with the change recorded.

**Perk:** Attack actions deal 12% extra posture damage to targets currently performing an attack action.

**Current source:** Volcano Land camp, rack index 0 (existing recovery)

**Original label:** War Axe 7A.

**Proposed acquisition or lore connection:** Optional Basalt Watch guard commission after the vent warning stake is restored; the working warning equipment stays with the watch.

#### Mistbound Toll Axe

**ID:** axe8 · **Tier III / Rare**

A tollhouse road warden ordered the icy channel in this axe to discourage anyone who questioned a closing barrier. Its reverse face still bears the simpler mark of the road crew whose maintenance fees paid for it.

**Perk:** Attack actions add 18 Frost buildup to the first target struck; additional targets receive no buildup.

**Current source:** Northeast Reach camp, rack index 0 (existing recovery)

**Original label:** War Axe 8.

**Proposed acquisition or lore connection:** Optional recovery of the Mistbound tollhouse warden's owned weapon after the camp encounter, with seized road tools returned to their crews.

### 6.6. Hammers and mauls — 3 entries

| Name | Tier | Base damage | Total | Tempo | Impact | Weight |
| --- | --- | --- | --- | --- | --- | --- |
| Molten Face Hammer | IV | 41 Physical + 14 Fire | 55 | 0.88 | 55 | 9 |
| Fjordstead Disc Maul | III | 43 Physical | 43 | 0.92 | 48 | 7 |
| Ruinbreaker Hammer | III | 44 Physical + 4 Arcane | 48 | 0.90 | 52 | 8 |

#### Molten Face Hammer

**ID:** MoltenFaceHammer · **Tier IV / Relic**

Emberforge set a refractory channel behind this hammer's face so heated metal would not ruin its haft. Branka's inspection marks remain bluntly visible where a wealthier owner once requested decoration.

**Perk:** Attack actions add 20 Burn buildup to the first target struck; additional targets receive no buildup.

**Current source:** Volcano Land camp, rack index 0 (existing recovery)

**Original label:** Molten Face Hammer.

**Proposed acquisition or lore connection:** Optional advanced Emberforge commission after the Lava Vents work is safe; the commission adds no requirement to Shattered Oath restoration.

#### Fjordstead Disc Maul

**ID:** ForgedDiscMaul · **Tier III / Rare**

Several inspected steel discs form a head that can be repaired one damaged layer at a time. Fjordstead dock guards value the replaceable construction more than the grand names distant sellers give the pattern.

**Perk:** Attack actions deal 12% extra posture damage to guarding targets.

**Current source:** Northeast Reach camp, rack index 0 (existing recovery)

**Original label:** Forged Disc Maul.

**Proposed acquisition or lore connection:** Optional Fjordstead guard commission from paid metal stock, with the local landing steward recording the purchase.

#### Ruinbreaker Hammer

**ID:** RuinbreakerHammer · **Tier III / Rare**

Whitevein smiths marked the sound faces of this hammer so a user could spot a spreading fracture before a heavy strike. The escort who commissioned it chose the grand name; the finisher signed a small, precise weight beneath the head.

**Perk:** Attack actions deal 12% extra direct damage to targets in the PostureBroken state; this bonus does not extend that state.

**Current source:** Southwest Island camp, rack index 0 (existing recovery)

**Original label:** Ruinbreaker Hammer.

**Proposed acquisition or lore connection:** Optional Whitevein commission from inspected ore after a payment schedule is agreed in either ledger branch.

### 6.7. Daggers and knives — 6 entries

| Name | Tier | Base damage | Total | Tempo | Impact | Weight |
| --- | --- | --- | --- | --- | --- | --- |
| Tidemark Sailknife | I | 18 Physical | 18 | 1.08 | 8 | 0.6 |
| Thief of Time Dagger | III | 24 Physical + 4 Arcane | 28 | 1.08 | 10 | 1 |
| Stoneblade Shard | II | 22 Physical | 22 | 1.02 | 11 | 0.9 |
| Ritual Tentacle Dagger | III | 19 Physical + 7 Venom | 26 | 1.02 | 11 | 1.1 |
| Skullbound Knife | IV | 23 Physical + 7 Corruption | 30 | 0.98 | 14 | 1.8 |
| Whitevein Butcher Knife | II | 24 Physical | 24 | 0.98 | 13 | 1.5 |

#### Tidemark Sailknife

**ID:** CurvedDagger · **Tier I / Common**

The inward curve cuts a wet line without forcing its holder to lean over the rail. A replacement grip of tightly bound sailcloth shows how many working seasons this Tidemark knife has outlasted.

**Perk:** Attack actions deal 10% extra direct damage to targets currently performing an attack action.

**Current source:** Pirate Beach camp, rack index 0 (existing recovery)

**Original label:** Curved Dagger.

**Proposed acquisition or lore connection:** Optional low-cost Tidemark craft stock or payment for a net-and-rigging repair commission.

#### Thief of Time Dagger

**ID:** Thief_Of_Time_Dagger · **Tier III / Rare**

Wreckers gave this narrow blade its name because its former owner always struck during someone else's recovery. Close ticks on the guard record the patient timing exercises that made the boast convincing.

**Perk:** After a completed evade, the next attack action within 2 seconds deals 12% extra direct damage; 6-second trigger cooldown.

**Current source:** Pirate Beach camp, rack index 1 (existing recovery)

**Original label:** Thief Of Time Dagger.

**Proposed acquisition or lore connection:** Optional recovery from the Wreckers' salvage yard leader's own weapon chest, separate from the household salvage claim pool.

#### Stoneblade Shard

**ID:** Stoneblade_Shard · **Tier II / Uncommon**

A broken Splitstone axe supplied the dark flake now seated in this short handle. Its quarry mark matches the lodge's replacement grindstones, preserving the useful stone's history through a second kind of work.

**Perk:** Attack actions add 18 Bleed buildup to the first target struck; additional targets receive no buildup.

**Current source:** Plains camp, rack index 1 (existing recovery)

**Original label:** Stoneblade Shard.

**Proposed acquisition or lore connection:** Optional Splitstone toolmaker commission from openly traded broken stone stock, distinct from the five campaign fragments.

#### Ritual Tentacle Dagger

**ID:** Ritual_Tentacle_Dagger · **Tier III / Rare**

The curling guard encloses a sealed poison groove and protects its thin filling seam. Its ritual title comes from an Ossuary watch initiation, and a small trade stamp records which officer paid for the finished blade.

**Perk:** Attack actions add 18 Venom buildup to the first target struck; additional targets receive no buildup.

**Current source:** Dragon Cave camp, rack index 2 (existing recovery)

**Original label:** Ritual Tentacle Dagger.

**Proposed acquisition or lore connection:** Optional recovery of a watch officer's personal weapon in Dragon Cave, outside the Demonic Spider's mandatory fragment reward.

#### Skullbound Knife

**ID:** Skullbound_Armory · **Tier IV / Relic**

A cast iron skull closes the pommel of this unusually heavy Ossuary knife. Numbered links bind the grip like a custody chain, a reminder of a keeper who confused safeguarding a thing with owning it.

**Perk:** Attack actions deal 12% extra posture damage to targets at or below 40% maximum health.

**Current source:** Dragon Cave camp, rack index 1 (existing recovery)

**Original label:** Skullbound Armory.

**Proposed acquisition or lore connection:** Optional Ossuary watch leader weapon reward after the custody dispute is resolved; no grave contents are transferred to Dani.

#### Whitevein Butcher Knife

**ID:** ButcherKnife · **Tier II / Uncommon**

A Whitevein finisher widened an old kitchen pattern into a short, weighty defense blade. The forged belly concentrates its cut close to the grip, and an oversized tang gives its maker room to stamp the inspection date.

**Perk:** Attack actions add 20 Bleed buildup to the first target struck; additional targets receive no buildup.

**Current source:** Southwest Island camp, rack index 1 (existing recovery)

**Original label:** Butcher Knife.

**Proposed acquisition or lore connection:** Optional Whitevein commission using a newly forged blade; no household loses a working kitchen knife.

### 6.8. Chain knives — 1 entries

| Name | Tier | Base damage | Total | Tempo | Impact | Weight |
| --- | --- | --- | --- | --- | --- | --- |
| Blackwake Chain Knives | III | 22 Physical + 6 Venom | 28 | 1.02 | 14 | 2.8 |

#### Blackwake Chain Knives

**ID:** ChainKnife · **Tier III / Rare**

Two short blades hang from a checked length of Blackwake cargo chain, with bright replacement links marking the grip limits. Sealed grooves in the blades explain the green residue more honestly than the customs post's invented inspection seal.

**Perk:** Attack actions add 16 Venom buildup to the first target struck; additional targets receive no buildup.

**Current source:** Southeast Coast camp, rack index 2 (existing recovery)

**Original label:** Chain Knife.

**Proposed acquisition or lore connection:** Optional recovery of a Blackwake officer's owned paired weapon after the customs-post encounter; weight and damage describe the complete pair.

### 6.9. Spears and tridents — 4 entries

| Name | Tier | Base damage | Total | Tempo | Impact | Weight |
| --- | --- | --- | --- | --- | --- | --- |
| Sharkhook Spear | II | 29 Physical | 29 | 1.02 | 20 | 3 |
| Three Wells Watchspear | I | 25 Physical | 25 | 1.04 | 16 | 2.5 |
| Cisternkeeper's Trident | III | 34 Physical + 6 Storm | 40 | 0.94 | 23 | 4.4 |
| Wreath of Triumph Spear | IV | 36 Physical + 6 Arcane | 42 | 1.00 | 24 | 4 |

#### Sharkhook Spear

**ID:** SharkhookSpear · **Tier II / Uncommon**

Tidemark crews lash a backward hook beneath this spearhead to pull wreckage clear of a hull. The landing marks cut into its shaft let the next owner measure a familiar shoal by touch.

**Perk:** Attack actions add 16 Bleed buildup to the first target struck; additional targets receive no buildup.

**Current source:** Pirate Beach camp, rack index 0 (existing recovery)

**Original label:** Sharkhook Spear.

**Proposed acquisition or lore connection:** Optional Tidemark commission after the beacon is relit; Mara pays the maker from an agreed salvage share.

#### Three Wells Watchspear

**ID:** OrnamentalSpear · **Tier I / Common**

Three narrow rings on the socket refer to the wells this caravan spear was commissioned to guard. Its ornament gives a tired watch a recognizable rallying point above the supply carts and waiting water vessels.

**Perk:** Attack actions deal 10% extra direct damage to targets at full health.

**Current source:** Ashen Wastes camp, rack index 0 (existing recovery)

**Original label:** Ornamental Spear.

**Proposed acquisition or lore connection:** Optional Three Wells civic commission through Samira; water access and the Cistern route do not require buying it.

#### Cisternkeeper's Trident

**ID:** Trident_Of_Power · **Tier III / Rare**

The three tines repeat the form of an old Cistern valve key, though this forged head was made for fighting. A copper storm channel runs toward the socket, where a water carrier's small ownership mark survives beside a repair date.

**Perk:** Attack actions deal 12% extra posture damage to targets currently performing an attack action.

**Current source:** Ashen Wastes camp, rack index 0 (existing recovery)

**Original label:** Trident Of Power.

**Proposed acquisition or lore connection:** Optional Three Wells commission after spring restoration; collected through Samira without adding work to the Cistern prerequisite.

#### Wreath of Triumph Spear

**ID:** Wreath_Of_Triumph_Spear · **Tier IV / Relic**

Saltglass escorts fastened a small metal wreath to this spear after a voyage returned with every passenger accounted for. Repeated polishing has softened the leaves, but the repaired socket beneath them speaks of work after the celebration.

**Perk:** After a successful parry, the next attack action within 4 seconds deals 10% extra direct damage; 8-second trigger cooldown.

**Current source:** Southeast Coast camp, rack index 1 (existing recovery)

**Original label:** Wreath Of Triumph Spear.

**Proposed acquisition or lore connection:** Optional Saltglass escort commission after an agreed safe-arrival task; Nessa's sextant remains hers and is not used as crafting material.

### 6.10. Staffs — 24 entries

| Name | Tier | Base damage | Total | Tempo | Impact | Weight | Focus |
| --- | --- | --- | --- | --- | --- | --- | --- |
| Tidewheel Tinker Staff | II | 18 Physical + 3 Storm | 21 | 1.02 | 14 | 1.9 | +10% |
| Plains Pathkeeper Staff | I | 18 Physical | 18 | 1.04 | 12 | 1.5 | +5% |
| Reedcross Channeling Staff | II | 16 Physical + 4 Arcane | 20 | 1.02 | 13 | 1.8 | +10% |
| Thornbound Root Staff | III | 18 Physical + 5 Venom | 23 | 1.00 | 16 | 2.4 | +16% |
| Winged Golden Staff | III | 20 Physical + 4 Arcane | 24 | 0.98 | 17 | 2.5 | +18% |
| Three Wells Walking Staff | I | 19 Physical | 19 | 1.04 | 13 | 1.7 | +5% |
| Copper Wall Brace Staff | II | 22 Physical | 22 | 0.98 | 19 | 3.2 | +8% |
| Ossuary Wake Staff | III | 17 Physical + 8 Corruption | 25 | 0.98 | 16 | 2.6 | +18% |
| Bone Relic Staff | III | 19 Physical + 5 Arcane | 24 | 0.96 | 20 | 2.8 | +16% |
| Huskwarden Staff | III | 18 Physical + 6 Corruption | 24 | 0.96 | 18 | 2.8 | +18% |
| Emberforge Battle Staff | II | 24 Physical | 24 | 0.96 | 22 | 3.7 | +8% |
| Twisted Ironwood Staff | III | 20 Physical + 5 Fire | 25 | 0.98 | 20 | 3.3 | +16% |
| Hushfall | IV | 21 Physical + 6 Frost | 27 | 1.00 | 18 | 2.2 | +22% |
| Fjordroot Staff | II | 20 Physical + 2 Venom | 22 | 1.00 | 16 | 2.2 | +12% |
| Saltglass Spiral Staff | III | 18 Physical + 6 Storm | 24 | 1.02 | 16 | 2.1 | +18% |
| Arcanexus | IV | 20 Physical + 8 Arcane | 28 | 0.98 | 20 | 3 | +24% |
| Stormglass Conduit | III | 18 Physical + 6 Storm | 24 | 1.02 | 15 | 2.3 | +20% |
| Gale Watch Moonstaff | III | 19 Physical + 5 Frost | 24 | 1.00 | 16 | 2.4 | +18% |
| Accord Survey Staff | IV | 21 Physical + 6 Arcane | 27 | 1.00 | 18 | 2.6 | +22% |
| Keelwick Prism Staff | II | 17 Physical + 4 Arcane | 21 | 1.04 | 14 | 1.8 | +12% |
| Stillwinter | IV | 20 Physical + 8 Frost | 28 | 0.98 | 19 | 2.7 | +24% |
| Whitevein Arcane Spine | III | 21 Physical + 5 Arcane | 26 | 0.94 | 22 | 3.8 | +16% |
| Gravehold | IV | 20 Physical + 7 Corruption | 27 | 0.96 | 21 | 3.4 | +22% |
| Whitevein Battlemage Staff | III | 24 Physical + 2 Arcane | 26 | 0.96 | 22 | 3.6 | +16% |

#### Tidewheel Tinker Staff

**ID:** Staff_Goblin_Tinker_Staff · **Tier II / Uncommon**

Discarded beacon fittings spin around a small storm crystal in this Tidemark staff. Its maker left each repair date on the copper sleeves so the next owner could distinguish a useful patch from a dangerous one.

**Perk:** Magic-channel Storm spells deal 8% extra direct damage to targets at least 12 meters from Dani.

**Current source:** Pirate Beach camp, rack index 2 (existing recovery)

**Original label:** Goblin Tinker Staff.

**Proposed acquisition or lore connection:** Optional Tidemark reward commission after beacon repairs; made from surplus fittings after the beacon retains its working spares.

#### Plains Pathkeeper Staff

**ID:** WoodenStaff · **Tier I / Common**

Teren's pathkeeping pattern marks this staff with the depth of three troublesome drainage cuts. Its polished handhold records repeated work on the Sanctuary approach and the habit of testing uncertain ground before inviting others across.

**Perk:** Melee attack actions deal 10% extra posture damage to targets currently performing an attack action.

**Current source:** Plains camp, rack index 1 (existing recovery)

**Original label:** Wooden Staff.

**Proposed acquisition or lore connection:** Optional new staff made for Dani after helping maintain the village-end path; the path remains accessible in either local story branch.

#### Reedcross Channeling Staff

**ID:** Staff_Nature_Channeling_Staff · **Tier II / Uncommon**

The living grain of this straight staff is preserved beneath clear resin traded through Reedcross. Small alignment marks beside its channel rings show where the maker adjusted each fitting to follow the wood's natural bend.

**Perk:** Magic-channel spells deal 8% extra direct damage while Dani is at or above 80% maximum health.

**Current source:** Plains camp, rack index 2 (existing recovery)

**Original label:** Nature Channeling Staff.

**Proposed acquisition or lore connection:** Optional Reedcross commission paid from the agreed reward for resolving the trade-weight dispute, whichever fair settlement Dani supports.

#### Thornbound Root Staff

**ID:** Staff_Thornbound_Root_Staff · **Tier III / Rare**

Rootwood twists around sealed green glass above the grip of this Plains staff. The thorn cage protects the reservoir during travel and gives its owner a clear warning when a binding begins to split.

**Perk:** Melee attack actions add 18 Venom buildup to the first target struck; additional targets receive no buildup.

**Current source:** Plains camp, rack index 0 (existing recovery)

**Original label:** Thornbound Root Staff.

**Proposed acquisition or lore connection:** Optional Plains Village commission using purchased resin and a sealed reagent vessel; no Sanctuary revelation depends on obtaining it.

#### Winged Golden Staff

**ID:** Staff_Winged_Golden_Staff · **Tier III / Rare**

The wings around this keep staff shield a lamp-bright crystal from a sideways strike. An old repair label survives beneath the gilding, naming the market workshop instead of the officer who later claimed the credit.

**Perk:** Magic-channel Arcane spells deal 10% extra direct damage to guarding targets.

**Current source:** Medieval Kingdom camp, rack index 0 (existing recovery)

**Original label:** Winged Golden Staff.

**Proposed acquisition or lore connection:** Optional Keep Market restoration commission after the workshop's ownership record is checked; unrelated to the Revenant's sword fragment.

#### Three Wells Walking Staff

**ID:** Staff_Basic_Wooden_Staff · **Tier I / Common**

A pale strip below the grip records the maker's accepted load height for Three Wells carriers. Replaceable end caps keep the staff useful after hard ground has worn through the first pair.

**Perk:** Melee attack actions deal 10% extra direct damage to targets at or above 80% maximum health.

**Current source:** Ashen Wastes camp, rack index 0 (existing recovery)

**Original label:** Basic Wooden Staff.

**Proposed acquisition or lore connection:** Optional Three Wells craft stock; any reward involving Hadi occurs only after his existing return condition.

#### Copper Wall Brace Staff

**ID:** Staff_Iron_Reinforced_Staff · **Tier II / Uncommon**

Iron braces cover the places where a Copper Wall walking pole would usually split under a heavy load. The reinforcement was weighed and paid for, and its tally remains visible beside the owner's grip.

**Perk:** Melee attack actions deal 12% extra posture damage to guarding targets.

**Current source:** Ashen Wastes camp, rack index 1 (existing recovery)

**Original label:** Iron Reinforced Staff.

**Proposed acquisition or lore connection:** Optional Copper Wall repair-workshop commission after a fair labor-and-material tally is agreed.

#### Ossuary Wake Staff

**ID:** NecromancerStaff · **Tier III / Rare**

Ossuary watchkeepers used the open cage of this staff to carry a guarded wake light. Later owners scored a harsher channel through the metal, leaving the old custody number visible beneath the corruption.

**Perk:** Magic-channel spells deal 8% extra direct damage to targets at or below 30% maximum health.

**Current source:** Dragon Cave camp, rack index 0 (existing recovery)

**Original label:** Necromancer Staff.

**Proposed acquisition or lore connection:** Optional recovery from the Ossuary watch's fighting equipment after burial goods and family records are set aside for return.

#### Bone Relic Staff

**ID:** Staff_Bone_Relic_Staff · **Tier III / Rare**

Animal-bone collars preserve the balance of an old Dragon Cave staff without hiding its repaired shaft. Each collar carries a custodian's mark, so its chain of care can be read without inventing an ancient owner.

**Perk:** Magic-channel spells deal 12% extra posture damage to guarding targets.

**Current source:** Dragon Cave camp, rack index 0 (existing recovery)

**Original label:** Bone Relic Staff.

**Proposed acquisition or lore connection:** Optional restoration commission using a staff released by its recorded living custodian; burial offerings remain in place.

#### Huskwarden Staff

**ID:** Staff_Undead_Husk_Staff · **Tier III / Rare**

A hollow metal crown gives this Dragon Cave staff the silhouette that earned it a frightening name. Inside, a damaged ward housing rests against a careful repair seam whose maker stamped the metal before closing it.

**Perk:** Magic-channel spells deal 10% extra direct damage while Dani is at or below 40% maximum health.

**Current source:** Dragon Cave camp, rack index 1 (existing recovery)

**Original label:** Undead Husk Staff.

**Proposed acquisition or lore connection:** Optional Dragon Cave salvage commission after a recorded owner releases the empty ward housing; it grants no summoning ability.

#### Emberforge Battle Staff

**ID:** Staff_Reinforced_Battle_Staff · **Tier II / Uncommon**

Replaceable iron shoes protect both ends of a staff built for Emberforge's crowded service routes. The refractory grip bears a forgehand's neat rows of replacement dates, with the busiest season compressed into the smallest remaining space.

**Perk:** Melee attack actions deal 12% extra posture damage to guarding targets.

**Current source:** Volcano Land camp, rack index 0 (existing recovery)

**Original label:** Reinforced Battle Staff.

**Proposed acquisition or lore connection:** Optional Emberforge workshop stock after an ordinary inspection; no late campaign boss or sword repair is required.

#### Twisted Ironwood Staff

**ID:** Staff_Twisted_Ironwood_Staff · **Tier III / Rare**

Shelterpine timber took a controlled twist while Emberforge set the heated channel into this staff. The joint carries both workshops' marks because neither could safely claim the other's part of the work.

**Perk:** Melee attack actions add 18 Burn buildup to the first target struck; additional targets receive no buildup.

**Current source:** Volcano Land camp, rack index 1 (existing recovery)

**Original label:** Twisted Ironwood Staff.

**Proposed acquisition or lore connection:** Optional joint Shelterpine–Emberforge commission after the timber order is honestly settled in either local branch.

#### Hushfall

**ID:** Staff_Hushfall · **Tier IV / Relic**

Padded collars keep this Northeast staff from ringing against its own fittings on a night landing. A pale frost channel lights the inside edge of the head, enough for its bearer to check a binding without turning a lamp toward the water.

**Perk:** Magic-channel Arcane spells deal 12% extra posture damage to targets at least 12 meters from Dani.

**Current source:** Northeast Reach camp, rack index 0 (existing recovery)

**Original label:** Hushfall.

**Proposed acquisition or lore connection:** Optional Fjordstead commission after a quiet cargo route is made safe, without requiring the optional bosses or changing the ledger handoffs.

#### Fjordroot Staff

**ID:** Staff_Twisted_Root_Staff · **Tier II / Uncommon**

Fjordstead salvage graders selected a storm-felled root for the sweeping head of this staff. A sealed insert supplies the venom channel, keeping its hazard separate from the rope workers who maintain the bindings.

**Perk:** Melee attack actions add 16 Venom buildup to the first target struck; additional targets receive no buildup.

**Current source:** Northeast Reach camp, rack index 1 (existing recovery)

**Original label:** Twisted Root Staff.

**Proposed acquisition or lore connection:** Optional Fjordstead craft stock using released driftwood and a purchased sealed insert, independent of the ledger quest.

#### Saltglass Spiral Staff

**ID:** Staff_Wing_Spiral_Staff · **Tier III / Rare**

A spiral of shaped metal protects the storm crystal from the swinging loads of Saltglass Harbor. Its winglike ends were rounded after a net mender demonstrated how easily the first version caught good cord.

**Perk:** Magic-channel Storm spells deal 10% extra posture damage to targets currently performing an attack action.

**Current source:** Southeast Coast camp, rack index 2 (existing recovery)

**Original label:** Wing Spiral Staff.

**Proposed acquisition or lore connection:** Optional Saltglass craft commission after an ordinary pier repair, with the maker paying for any reused netting and fittings.

#### Arcanexus

**ID:** Arcanexus · **Tier IV / Relic**

Three different workshop marks share the channel housing of this Atlantean staff, a record of cooperation Dani can already recognize. Its surviving calibration plate records the tool's limits with more confidence than the collector who called it limitless.

**Perk:** Melee attack actions deal 12% extra posture damage to guarding targets.

**Current source:** Northwest Island camp, rack index 1 (existing recovery)

**Original label:** Arcanexus.

**Proposed acquisition or lore connection:** Optional restoration of a lawfully released staff from an Atlantis workshop record; no required campaign evidence is exclusive to this reward.

#### Stormglass Conduit

**ID:** Staff_Crystalline_Conduit_Staff · **Tier III / Rare**

Stormglass signal guards requested a broad crystal seat that could survive a fall against wet stone. A spare lamp collar braces the conduit, and its inspection cuts use the same working marks as Gale Watch's warning lamps.

**Perk:** Magic-channel Storm spells deal 10% extra posture damage to targets already suffering Frost.

**Current source:** Northwest Island camp, rack index 0 (existing recovery)

**Original label:** Crystalline Conduit Staff.

**Proposed acquisition or lore connection:** Optional Gale Watch commission after the signal plate is secured; the working plate and necessary lamp spares stay with the lookout.

#### Gale Watch Moonstaff

**ID:** Staff_Lunar_Wizard_Staff · **Tier III / Rare**

The crescent head provides a familiar silhouette for staff bearers on Gale Watch's night approaches. Its cold crystal gathers a thin silver rim between watch changes, which the keeper wipes clear before checking the socket.

**Perk:** Melee attack actions add 18 Frost buildup to the first target struck; additional targets receive no buildup.

**Current source:** Northwest Island camp, rack index 1 (existing recovery)

**Original label:** Lunar Wizard Staff.

**Proposed acquisition or lore connection:** Optional Gale Watch night-watch commission after a safe signal handover, available without joining the Stormglass camp.

#### Accord Survey Staff

**ID:** Staff_Forgotten_Relic_Staff · **Tier IV / Relic**

The fine divisions on this Atlantean survey staff record measurements used in shared construction work. Dani recognizes the method, while the surviving modern custody slip records the people who protected this particular tool after the city fell.

**Perk:** Magic-channel spells deal 10% extra posture damage to targets at full health.

**Current source:** Northwest Island camp, rack index 2 (existing recovery)

**Original label:** Forgotten Relic Staff.

**Proposed acquisition or lore connection:** Optional restoration from a publicly documented Atlantean pattern after lawful release of the tool; required Accord evidence is available independently.

#### Keelwick Prism Staff

**ID:** Staff_Small_Crystal_Tip_Staff · **Tier II / Uncommon**

A modest crystal rests in a socket sized to fit Keelwick's common repair clamps. The maker preferred a replaceable fitting and sound ship timber to a larger stone that nobody at the landing could service.

**Perk:** Magic-channel spells deal 10% extra posture damage to targets at least 12 meters from Dani.

**Current source:** Northwest Island camp, rack index 0 (existing recovery)

**Original label:** Small Crystal Tip Staff.

**Proposed acquisition or lore connection:** Optional Keelwick craft stock supplied from paid timber offcuts; Anwen's necessary boat repairs retain their place in the work queue.

#### Stillwinter

**ID:** Staff_Stillwinter · **Tier IV / Relic**

Rimeharbor guides fitted thick insulation beneath the grip of this staff after its first owner ignored a frost warning. Clouded ice inside the head clears around each repaired channel, leaving the record of careful work visible through the cold.

**Perk:** Melee attack actions add 22 Frost buildup to the first target struck; additional targets receive no buildup.

**Current source:** Southwest Island camp, rack index 1 (existing recovery)

**Original label:** Stillwinter.

**Proposed acquisition or lore connection:** Optional Rimeharbor–Whitevein restoration commission after the Ice Caves route is made safe; neither Orven's reconciliation nor a new sword fragment is required.

#### Whitevein Arcane Spine

**ID:** Staff_Reinforced_Arcane_Spine_Staff · **Tier III / Rare**

A continuous metal spine carries force past the crystal joints of this Whitevein staff. Inspection notches show where its finisher tested the repair, with a second set beside the socket recording the owner's return for promised maintenance.

**Perk:** Melee attack actions deal 12% extra posture damage to targets at or above 75% maximum health.

**Current source:** Southwest Island camp, rack index 2 (existing recovery)

**Original label:** Reinforced Arcane Spine Staff.

**Proposed acquisition or lore connection:** Optional Whitevein advanced staff commission using paid ore and inspected Shelterpine timber.

#### Gravehold

**ID:** Staff_Gravehold · **Tier IV / Relic**

Whitevein metalworkers rebuilt this retired mortuary ward around a new staff instead of disturbing the grave it once guarded. The family's release mark remains beside the repair date, preserving the distinction between remembrance and possession.

**Perk:** Magic-channel spells deal 10% extra posture damage to targets at or below 40% maximum health.

**Current source:** Southwest Island camp, rack index 0 (existing recovery)

**Original label:** Gravehold.

**Proposed acquisition or lore connection:** Optional Whitevein restoration after the living claimants expressly release a retired ward housing; no grave is opened and no remains are crafting material.

#### Whitevein Battlemage Staff

**ID:** Staff_Battlemage_Alloy_Staff · **Tier III / Rare**

Alternating alloy rings keep the channel of this Whitevein fighting staff clear when its shaft takes a blow. A maker's note asks the owner to report damage honestly, advice that matters more than the martial title.

**Perk:** After a Magic-channel cast finishes, the next melee attack action within 4 seconds deals 12% extra direct damage; 6-second trigger cooldown.

**Current source:** Southwest Island camp, rack index 1 (existing recovery)

**Original label:** Battlemage Alloy Staff.

**Proposed acquisition or lore connection:** Optional Whitevein–Shelterpine commission after a sound metal-and-timber delivery; no additional campaign or ancestry gate.

### 6.11. Bows — 3 entries

| Name | Tier | Base damage | Total | Tempo | Impact | Weight |
| --- | --- | --- | --- | --- | --- | --- |
| Plains Hidebound Bow | I | 30 Physical | 30 | 1.04 | 10 | 1.2 |
| Dark Bow | III | 32 Physical + 8 Corruption | 40 | 0.98 | 16 | 2 |
| Ethereal Bow | IV | 34 Physical + 10 Arcane | 44 | 0.96 | 18 | 2.2 |

#### Plains Hidebound Bow

**ID:** AnimalSkinBow · **Tier I / Common**

Thin hide bindings protect the joins of a bow carried along the Plains Village grain paths. Its maker left the limbs undecorated so a spreading crack would be seen before a traveler trusted the next draw.

**Perk:** Shots deal 10% extra direct damage to targets at least 15 meters from Dani.

**Current source:** Plains camp, rack index 0 (existing recovery)

**Original label:** Animal Skin Bow.

**Proposed acquisition or lore connection:** Optional Plains Village craft stock supplied through Reedcross; available without completing the family memorial branch.

#### Dark Bow

**ID:** DarkBow · **Tier III / Rare**

Fjordstead rope workers cover this bow's dark limbs in binding that can be checked without unstringing it. The corruption sits in a replaceable channel plate, while the maker's plain cargo mark identifies a contemporary shipment.

**Perk:** Shots deal 12% extra posture damage to targets currently performing an attack action.

**Current source:** Northeast Reach camp, rack index 1 (existing recovery)

**Original label:** Dark Bow.

**Proposed acquisition or lore connection:** Optional Fjordstead recovery of legally released combat cargo after its owners and crew wages are recorded; the Smugglers' Ledger keeps its existing recipients.

#### Ethereal Bow

**ID:** EtherealBow · **Tier IV / Relic**

Light catches the pale channel running inside this bow's limbs and makes the wood seem briefly absent. Keelwick repairers left a solid, ordinary brace beneath the grip so nobody would mistake the appearance for immunity to breakage.

**Perk:** Shots deal 10% extra direct damage to guarding targets.

**Current source:** Northwest Island camp, rack index 2 (existing recovery)

**Original label:** Ethereal Bow.

**Proposed acquisition or lore connection:** Optional Keelwick restoration commission after ownership of the recovered bow is released; the sea-grotto route remains usable without it.

### 6.12. Pistols — 1 entries

| Name | Tier | Base damage | Total | Tempo | Impact | Weight |
| --- | --- | --- | --- | --- | --- | --- |
| Tidemark Hand Cannon | II | 28 Physical | 28 | 1.00 | 18 | 1.6 |

#### Tidemark Hand Cannon

**ID:** HandCannon · **Tier II / Uncommon**

Keelwick fittings reinforce the grip of this six-round coastal sidearm. Its broad front sight was filed for a deck that refuses to hold still, and the brass bears the tide keeper's inspection stamp.

**Perk:** The first shot after a completed reload deals 10% extra posture damage.

**Current source:** Pirate Beach camp, rack index 1 (existing recovery)

**Original label:** Hand Cannon.

**Proposed acquisition or lore connection:** Optional purchase from a licensed Tidemark cargo seller after household claims on the recovered shipment are settled.

### 6.13. Rifles — 1 entries

| Name | Tier | Base damage | Total | Tempo | Impact | Weight |
| --- | --- | --- | --- | --- | --- | --- |
| Copper Wall Lever Rifle | III | 45 Physical | 45 | 1.00 | 20 | 4.2 |

#### Copper Wall Lever Rifle

**ID:** LeverRifle · **Tier III / Rare**

Copper Wall repairers fitted this five-round rifle with a dust cover made from a measured salvage sheet. Its stock carries the marks of paid repairs, each smaller than the boast its former escort owner told about them.

**Perk:** Shots deal 10% extra direct damage to targets at least 18 meters from Dani.

**Current source:** Ashen Wastes camp, rack index 2 (existing recovery)

**Original label:** Lever Rifle.

**Proposed acquisition or lore connection:** Optional Copper Wall purchase of a seller-owned inspected rifle after a public salvage tally; no household repair stock is diverted without payment.

### 6.14. Throwing stars — 2 entries

| Name | Tier | Base damage | Total | Tempo | Impact | Weight |
| --- | --- | --- | --- | --- | --- | --- |
| Leaf Shuriken | I | 12 Physical | 12 | 1.06 | 4 | 0.2 |
| Serrated Shuriken | II | 18 Physical | 18 | 1.00 | 7 | 0.2 |

#### Leaf Shuriken

**ID:** LeafShuriken · **Tier I / Common**

A leaf-shaped iron blank gives this Plains throwing blade a broad, easily inspected center. Reedcross carriers wrap the edges before packing it, a habit learned from one costly shipment of sliced seed sacks.

**Perk:** Throw actions deal 10% extra direct damage to targets at or above 80% maximum health.

**Current source:** Plains camp, rack index 2 (existing recovery)

**Original label:** Leaf Shuriken.

**Proposed acquisition or lore connection:** Optional Reedcross trade stock brought to Plains Village with other inspected metal goods.

#### Serrated Shuriken

**ID:** SerratedShuriken · **Tier II / Uncommon**

Copper Wall finishers cut this throwing disc from a plate too small for another sound hinge. The teeth are deliberately shallow so a damaged point can be filed away without pretending the entire disc is new.

**Perk:** Throw actions deal 12% extra direct damage to targets already suffering Bleed.

**Current source:** Ashen Wastes camp, rack index 0 (existing recovery)

**Original label:** Serrated Shuriken.

**Proposed acquisition or lore connection:** Optional Copper Wall tool-finisher stock made from paid scrap after usable civic fittings have been sorted.

### 6.15. Weapon tools — 1 entries

| Name | Tier | Base damage | Total | Tempo | Impact | Weight |
| --- | --- | --- | --- | --- | --- | --- |
| Tidemark Watchtorch | I | 6 Physical + 10 Fire | 16 | 1.00 | 5 | 0.8 |

#### Tidemark Watchtorch

**ID:** Torch · **Tier I / Common**

A tarred wick bound above a simple iron cup, made to keep a shore watch through wind and spray. The blackened handguard records the occasions when a warning light had to become a weapon.

**Perk:** Pitchbrand: 20 Burn buildup per complete melee action. Its light is a utility effect; carrying it does not add Fire damage to another weapon.

**Current source:** Existing Torch armory loadout.

**Proposed acquisition or lore connection:** Existing Torch loadout; proposed ordinary replacement supply at Tidemark.

### 6.16. Shields — 4 entries

These guard percentages are active block values. Every shield has zero passive Defense, Ward, Poise, and resistance ratings.

| Name | Tier | Physical guard | Elemental guard | Bash damage | Impact | Weight |
| --- | --- | --- | --- | --- | --- | --- |
| Kraken Shield | II | 75% | 35% | 12 | 22 | 4.2 |
| Keepwarden Shield | I | 80% | 25% | 10 | 20 | 4.5 |
| Royal Shield | III | 90% | 45% | 18 | 30 | 6.8 |
| Eclipse Shield | IV | 78% | 65% | 14 | 24 | 5.3 |

#### Kraken Shield

**ID:** KrakenShield · **Tier II / Uncommon**

A many-armed crest grips the face of a shield patched with salt-dark fittings. Tidemark salvagers favor its broad handhold because a useful shield must still be manageable on a wet deck.

**Perk:** After blocking a melee hit, the next shield bash within 3 seconds gains 10% impact; trigger cooldown 6 seconds, starting at the block.

**Current source:** Pirate Beach camp, rack index 2 (existing recovery)

**Original label:** Kraken Shield.

**Proposed acquisition or lore connection:** Wreckers' salvage yard armory; proposed alternative is a newly commissioned shield through Tidemark and Keelwick after recovered cargo ownership is settled.

**Stat coverage:** OffHand.

**Integration note:** Distinct guard and bash values require item-stat integration; do not add these percentages to passive armor reduction.

#### Keepwarden Shield

**ID:** KnightShield · **Tier I / Common**

The painted face has been scraped and repainted often enough to soften its old heraldry. Keep Market armorers issue this practical shield with a plain inspection mark where a fashionable crest might have gone.

**Perk:** While actively guarding and at or above 50% maximum health, incoming stagger impact from blocked physical hits is reduced by 10%.

**Current source:** Medieval Kingdom camp, rack index 2 (existing recovery)

**Original label:** Knight Shield.

**Proposed acquisition or lore connection:** Broken Banner watchtower armory; proposed common purchase from Keep Market guard suppliers.

**Stat coverage:** OffHand.

**Integration note:** Distinct guard and bash values require item-stat integration; do not add these percentages to passive armor reduction.

#### Royal Shield

**ID:** RoyalShield · **Tier III / Rare**

Bright borders frame a shield broad enough to cover the wearer without a theatrical flourish. In the Keep, its immaculate face is a public promise of responsibility, even when the official carrying it would prefer nobody test that promise.

**Perk:** After blocking a physical projectile, the next shield bash within 3 seconds deals 10% more physical damage; trigger cooldown 8 seconds, starting at the block.

**Current source:** Medieval Kingdom camp, rack index 0 (existing recovery)

**Original label:** Royal Shield.

**Proposed acquisition or lore connection:** Broken Banner watchtower armory; proposed rare secured cache or voluntary late commission through Keep Market.

**Stat coverage:** OffHand.

**Integration note:** Distinct guard and bash values require item-stat integration; do not add these percentages to passive armor reduction.

#### Eclipse Shield

**ID:** EclipseShield · **Tier IV / Relic**

A dark center holds a narrow bright rim, like light caught around a closed door. Custody marks from the Dwarven Citadel approach record inspections along its handle, offering a chain of workmanship without pretending to settle every claim on its past.

**Perk:** While actively guarding, Burn, Frost, and Venom buildup delivered by blocked hits is reduced by 20%.

**Current source:** Dragon Cave camp, rack index 2 (existing recovery)

**Original label:** Eclipse Shield.

**Proposed acquisition or lore connection:** Ossuary watch armory; proposed optional secured relic cache after checking surviving ownership records, with no added main-campaign gate.

**Stat coverage:** OffHand.

**Integration note:** Distinct guard and bash values require item-stat integration; do not add these percentages to passive armor reduction.

## 7. Complete armor catalog

The tables use proposed functional slots. Current source selections remain recorded in the mapping. All defenses are ratings, all weights are burden units, and all values are +0 targets.

### 7.1. Body — 24 entries

| Name | Tier | Defense | Ward | Poise | Weight | Extra resistance |
| --- | --- | --- | --- | --- | --- | --- |
| Ironbound Duster | II | 30 | 14 | 10 | 6.5 | Frost +10 |
| Explorer's Outfit | I | 18 | 12 | 4 | 4.4 | Venom +10 |
| Keepwarden Plate | II | 48 | 12 | 23 | 12.5 | None |
| Royal Audience Dress | II | 12 | 24 | 2 | 3.4 | Corruption +10 |
| Sanctified Plate Armor | IV | 64 | 32 | 30 | 16 | Corruption +25 |
| Knight's Valor | II | 42 | 14 | 18 | 10.5 | None |
| Lioncrest Battle Armor | III | 60 | 20 | 28 | 14.4 | None |
| Guardian's Armor | IV | 72 | 18 | 35 | 17.6 | None |
| Three Wells Road Poncho | I | 14 | 12 | 3 | 3.2 | Fire +10 |
| Crimson Nomad Regalia | II | 24 | 24 | 5 | 4.8 | Fire +15 |
| Dark Crusader Vestments | III | 38 | 30 | 12 | 8.3 | Corruption +15 |
| Shadowed Lava Armor | III | 58 | 28 | 25 | 14.2 | Fire +25 |
| Fjordstead Oathmail | II | 36 | 18 | 14 | 8.4 | Frost +15 |
| Raven Leather Vest | II | 20 | 14 | 4 | 3.2 | Corruption +10 |
| Raven Feather Pauldron Armor | III | 30 | 26 | 8 | 5.5 | Corruption +15 |
| Regal Warrior Attire | III | 38 | 28 | 12 | 7.4 | Storm +10 |
| Saltglass Wayfarer Garb | I | 16 | 16 | 3 | 3.6 | Venom +10 |
| Crusader's Crest Armor | III | 52 | 20 | 25 | 12.6 | Storm +10 |
| Radiant Aegis Armor | IV | 56 | 40 | 25 | 13.2 | Storm +20 |
| Gilded Filigree Cuirass | III | 28 | 24 | 8 | 5.2 | Storm +10 |
| Whitevein Frostplate | II | 44 | 18 | 19 | 11 | Frost +20 |
| Winter Warrior Armor | III | 52 | 26 | 22 | 12.8 | Frost +25 |
| Rider's Warrior Harness | I | 18 | 6 | 5 | 4.4 | None |
| Rider's Ranger Kit | I | 12 | 10 | 2 | 3 | Venom +10 |

#### Ironbound Duster

**ID:** Ironbound_Duster · **Tier II / Uncommon**

Iron tabs weigh down the hem of this long coat, keeping the cloth close in a hard coastal wind. Tidemark crews mend its lining with the same blunt stitches used on working sails, leaving every repair visible.

**Perk:** After taking physical projectile damage, gain +10 physical defense against subsequent hits for 3 seconds; trigger cooldown 8 seconds.

**Current source:** Pirate Beach camp, rack index 0 (existing recovery)

**Original label:** Ironbound Duster.

**Proposed acquisition or lore connection:** Wreckers' salvage yard armory; proposed repaired version commissioned from Keelwick after the Tide Cave journal and beacon resolution.

**Stat coverage:** Body, Hands, Legs, Feet.

**Integration note:** Integrated outfit budget covers Body, Hands, Legs, and Feet. Separate pieces in those slots cannot add stats until this outfit is split and its budget is redistributed.

#### Explorer's Outfit

**ID:** Explorer_s_Outfit · **Tier I / Common**

Close-woven cloth and soft leather leave the knees free for broken paths and low branches. Plains Village path workers reinforce the seams that actually fail, a habit that gives this modest outfit its dependable shape.

**Perk:** Incoming Venom status buildup is reduced by 15%.

**Current source:** Plains camp, rack index 1 (existing recovery)

**Original label:** Explorer's Outfit.

**Proposed acquisition or lore connection:** Splitstone hunting lodge armory; proposed commission for helping maintain the existing Plains Village path.

**Stat coverage:** Body, Hands, Legs, Feet.

**Integration note:** Integrated outfit budget covers Body, Hands, Legs, and Feet. Separate pieces in those slots cannot add stats until this outfit is split and its budget is redistributed.

#### Keepwarden Plate

**ID:** PlateArmor · **Tier II / Uncommon**

Overlapping plates carry a deliberately plain finish, with the buckles placed where another pair of hands can inspect them. Keep Market guard suppliers sell reliability by the rivet, and this harness makes no attempt to hide the work.

**Perk:** While at or above 50% maximum health, shield bashes gain 10% impact.

**Current source:** Medieval Kingdom camp, rack index 1 (existing recovery)

**Original label:** Plate Armor.

**Proposed acquisition or lore connection:** Broken Banner watchtower armory; proposed mid-tier commission through Keep Market.

**Stat coverage:** Body, Hands, Legs, Feet.

**Integration note:** Integrated outfit budget covers Body, Hands, Legs, and Feet. Separate pieces in those slots cannot add stats until this outfit is split and its budget is redistributed.

#### Royal Audience Dress

**ID:** RoyalDress · **Tier II / Uncommon**

Fine cloth falls over a closely stitched protective lining, its strongest work hidden beneath the formal silhouette. Keep Market menders know that an audience garment must survive a crowd and a long day as well as a ruler's glance.

**Perk:** While at or above 80% maximum health, gain +8 ward.

**Current source:** Medieval Kingdom camp, rack index 2 (existing recovery)

**Original label:** Royal Dress.

**Proposed acquisition or lore connection:** Broken Banner watchtower armory; proposed tailoring commission at Keep Market, with no court rank or bloodline requirement.

**Stat coverage:** Body, Hands, Legs, Feet.

**Integration note:** Integrated outfit budget covers Body, Hands, Legs, and Feet. Separate pieces in those slots cannot add stats until this outfit is split and its budget is redistributed.

#### Sanctified Plate Armor

**ID:** Sanctified_Plate_Armor · **Tier IV / Relic**

Pale lines cross the plate in a pattern that remains legible beneath soot and old polishing marks. Keep Market repairers preserve those lines as carefully as the joints, treating the armor's solemn appearance as a duty to maintain rather than an excuse to neglect it.

**Perk:** After taking Corruption damage, gain +10 ward against subsequent elemental hits for 6 seconds; trigger cooldown 12 seconds.

**Current source:** Medieval Kingdom camp, rack index 0 (existing recovery)

**Original label:** Sanctified Plate Armor.

**Proposed acquisition or lore connection:** Broken Banner watchtower armory; proposed optional late commission after securing the keep route, separate from all Shattered Oath fragment requirements.

**Stat coverage:** Body, Hands, Legs, Feet.

**Integration note:** Integrated outfit budget covers Body, Hands, Legs, and Feet. Separate pieces in those slots cannot add stats until this outfit is split and its budget is redistributed.

#### Knight's Valor

**ID:** Knight_s_Valor · **Tier II / Uncommon**

A sturdy harness carries repaired straps beneath a carefully kept outer finish. The Keep's working guards prize the quiet confidence of equipment that has been checked before a watch begins.

**Perk:** After blocking a melee hit, the next light melee attack within 3 seconds deals 10% more physical damage; trigger cooldown 8 seconds, starting at the block.

**Current source:** Medieval Kingdom camp, rack index 1 (existing recovery)

**Original label:** Knight's Valor.

**Proposed acquisition or lore connection:** Broken Banner watchtower armory; proposed mid-tier reward for resolving an optional local guard dispute.

**Stat coverage:** Body, Hands, Legs, Feet.

**Integration note:** Integrated outfit budget covers Body, Hands, Legs, and Feet. Separate pieces in those slots cannot add stats until this outfit is split and its budget is redistributed.

#### Lioncrest Battle Armor

**ID:** Lioncrest_Battle_Armo · **Tier III / Rare**

The raised lion catches light above deep practical plates and a heavily reinforced waist. Its crest belongs to the Keep's language of visible authority, while the dents beneath it record the less elegant business of remaining on one's feet.

**Perk:** While below 35% maximum health, incoming stagger impact is reduced by 10%.

**Current source:** Medieval Kingdom camp, rack index 2 (existing recovery)

**Original label:** Lioncrest Battle Armor.

**Proposed acquisition or lore connection:** Broken Banner watchtower armory; proposed rare officer cache available through an optional camp challenge.

**Stat coverage:** Body, Hands, Legs, Feet.

**Integration note:** Integrated outfit budget covers Body, Hands, Legs, and Feet. Separate pieces in those slots cannot add stats until this outfit is split and its budget is redistributed.

#### Guardian's Armor

**ID:** Guardian_s_Armor · **Tier IV / Relic**

Thick plates settle into a broad, uncompromising harness, with wear concentrated around the forward shoulder. Keep Market smiths leave room to replace a damaged section because dependable protection must survive its first hard season.

**Perk:** While actively guarding with an equipped shield, gain +8 poise; the bonus ends immediately when guard ends.

**Current source:** Medieval Kingdom camp, rack index 2 (existing recovery)

**Original label:** Guardian's Armor.

**Proposed acquisition or lore connection:** Broken Banner watchtower armory; proposed optional late commission using legitimately purchased metal and inspected replacement plates.

**Stat coverage:** Body, Hands, Legs, Feet.

**Integration note:** Integrated outfit budget covers Body, Hands, Legs, and Feet. Separate pieces in those slots cannot add stats until this outfit is split and its budget is redistributed.

#### Three Wells Road Poncho

**ID:** Poncho · **Tier I / Common**

The loose outer cloth shades a tougher inner layer without gathering heat around the neck. Three Wells carriers favor its simple cut because a torn panel can be replaced before the next water run.

**Perk:** Incoming Burn buildup is reduced by 15%.

**Current source:** Ashen Wastes camp, rack index 1 (existing recovery)

**Original label:** Poncho.

**Proposed acquisition or lore connection:** Copper Jackal toll fort armory; proposed common purchase from Three Wells travel stock.

**Stat coverage:** Body, Hands, Legs, Feet.

**Integration note:** Integrated outfit budget covers Body, Hands, Legs, and Feet. Separate pieces in those slots cannot add stats until this outfit is split and its budget is redistributed.

#### Crimson Nomad Regalia

**ID:** Crimson_Nomad_Regalia · **Tier II / Uncommon**

Crimson cloth wraps a travel harness with enough give for climbing a cart or crouching beside a low cistern mouth. Three Wells menders keep its bright panels even after repeated repairs, a useful flash of color among drifting dust.

**Perk:** After completing a dodge, gain +10 ward for 3 seconds; trigger cooldown 8 seconds.

**Current source:** Ashen Wastes camp, rack index 2 (existing recovery)

**Original label:** Crimson Nomad Regalia.

**Proposed acquisition or lore connection:** Copper Jackal toll fort armory; proposed optional tailoring commission after the existing spring restoration.

**Stat coverage:** Body, Hands, Legs, Feet.

**Integration note:** Integrated outfit budget covers Body, Hands, Legs, and Feet. Separate pieces in those slots cannot add stats until this outfit is split and its budget is redistributed.

#### Dark Crusader Vestments

**ID:** Dark_Crusader_Vestmen · **Tier III / Rare**

Dark cloth hangs between guarded joints, muting the hard outline of the plates beneath. Custodians on the Dwarven Citadel approach preserve its repair marks as carefully as its severe silhouette, so the next wearer can see what was replaced.

**Perk:** After taking Corruption damage, gain +8 physical defense against subsequent hits for 3 seconds; trigger cooldown 8 seconds.

**Current source:** Dragon Cave camp, rack index 2 (existing recovery)

**Original label:** Dark Crusader Vestments.

**Proposed acquisition or lore connection:** Ossuary watch armory; proposed rare cache with an inspectable custody record rather than automatically looting memorial belongings.

**Stat coverage:** Body, Hands, Legs, Feet.

**Integration note:** Integrated outfit budget covers Body, Hands, Legs, and Feet. Separate pieces in those slots cannot add stats until this outfit is split and its budget is redistributed.

#### Shadowed Lava Armor

**ID:** Shadowed_Lava_Armor · **Tier III / Rare**

Dark plates shelter a pale refractory lining, with heat scars concentrated around the seams. Emberforge workers inspect those scars before each repair, reading the armor as evidence of conditions the wearer actually survived.

**Perk:** Incoming Burn buildup is reduced by 20%.

**Current source:** Volcano Land camp, rack index 0 (existing recovery)

**Original label:** Shadowed Lava Armor.

**Proposed acquisition or lore connection:** Cinderjaw den armory; proposed optional Emberforge commission after resolving the quiet pipe and Lava Vents work, unrelated to completing Shattered Oath.

**Stat coverage:** Body, Hands, Legs, Feet.

**Integration note:** Integrated outfit budget covers Body, Hands, Legs, and Feet. Separate pieces in those slots cannot add stats until this outfit is split and its budget is redistributed.

#### Fjordstead Oathmail

**ID:** VikingSet · **Tier II / Uncommon**

Layered metal rests over weathered cloth, its fastenings broad enough for cold fingers. Fjordstead crews favor armor that can be checked by a companion before departure, making the last tug on a strap an ordinary promise to bring someone home.

**Perk:** After blocking a physical melee hit, gain +5 poise for 3 seconds; trigger cooldown 6 seconds.

**Current source:** Northeast Reach camp, rack index 2 (existing recovery)

**Original label:** Viking Set.

**Proposed acquisition or lore connection:** Mistbound tollhouse armory; proposed fitting commission through Fjordstead after recovered cargo claims are settled.

**Stat coverage:** Body, Hands, Legs, Feet.

**Integration note:** Integrated outfit budget covers Body, Hands, Legs, and Feet. Separate pieces in those slots cannot add stats until this outfit is split and its budget is redistributed.

#### Raven Leather Vest

**ID:** Raven_Leather_Vest · **Tier II / Uncommon**

Dark leather folds close to the ribs, with the shoulder seams polished by rope and repeated reach. Fjordstead handlers favor the unrestrictive cut for work along narrow landings, where an elegant turn is less useful than an untrapped elbow.

**Perk:** While no shield is equipped, bow attacks deal 5% more physical damage.

**Current source:** Northeast Reach camp, rack index 0 (existing recovery)

**Original label:** Raven Leather Vest.

**Proposed acquisition or lore connection:** Mistbound tollhouse armory; proposed torso fitting through Fjordstead once modular coverage is supported.

**Stat coverage:** Body.

**Integration note:** Proposed torso-only budget. Modular pairing requires slot and mesh support; do not apply integrated-outfit ratings to this torso piece.

#### Raven Feather Pauldron Armor

**ID:** Raven_Feather_Pauldron_Armor · **Tier III / Rare**

Layered shoulders echo a raven's folded wing above close dark protection. Northeast road crews keep its edges clean during burial duties, giving an otherwise practical harness a solemn place among the clothes worn to accompany the dead.

**Perk:** While below 50% maximum health, gain +8 ward.

**Current source:** Northeast Reach camp, rack index 1 (existing recovery)

**Original label:** Raven Feather Pauldron Armor.

**Proposed acquisition or lore connection:** Mistbound tollhouse armory; proposed optional reward for returning burial records to their rightful custodians.

**Stat coverage:** Body, Hands, Legs, Feet.

**Integration note:** Integrated outfit budget covers Body, Hands, Legs, and Feet. Separate pieces in those slots cannot add stats until this outfit is split and its budget is redistributed.

#### Regal Warrior Attire

**ID:** Regal_Warrior_Attire · **Tier III / Rare**

Ordered plates and richly finished cloth carry the bearing of a formal guard without sealing every joint in metal. Saltglass outfitters favor its adaptable cut for travelers who may leave the pier for the inland road before the day is done.

**Perk:** After landing a shield bash, gain +10 physical defense for 4 seconds; trigger cooldown 8 seconds.

**Current source:** Southeast Coast camp, rack index 2 (existing recovery)

**Original label:** Regal Warrior Attire.

**Proposed acquisition or lore connection:** Blackwake customs post armory; proposed rare commission through Saltglass Harbor.

**Stat coverage:** Body, Hands, Legs, Feet.

**Integration note:** Integrated outfit budget covers Body, Hands, Legs, and Feet. Separate pieces in those slots cannot add stats until this outfit is split and its budget is redistributed.

#### Saltglass Wayfarer Garb

**ID:** Medieval_Ensemble_Tes · **Tier I / Common**

A practical travel ensemble keeps its closures clear of the neck and its pockets close to the body. Saltglass menders copy the tidy stitches of repaired nets, making small tears easy to find before an inland journey turns them into large ones.

**Perk:** While below 50% maximum health, gain +5 ward.

**Current source:** Southeast Coast camp, rack index 0 (existing recovery)

**Original label:** Medieval Ensemble.

**Proposed acquisition or lore connection:** Blackwake customs post armory; proposed common travel purchase at Saltglass Harbor.

**Stat coverage:** Body, Hands, Legs, Feet.

**Integration note:** Integrated outfit budget covers Body, Hands, Legs, and Feet. Separate pieces in those slots cannot add stats until this outfit is split and its budget is redistributed.

#### Crusader's Crest Armor

**ID:** Crusader_s_Crest_Armo · **Tier III / Rare**

A raised crest sits above substantial plates whose edges have been dressed smooth for travel. Saltglass inland escorts judge the wearer by whether they return for a delayed companion, giving the grand emblem a practical standard to live up to.

**Perk:** While Dani is on foot and within 4 meters of Onyx, gain +10 physical defense.

**Current source:** Southeast Coast camp, rack index 0 (existing recovery)

**Original label:** Crusader's Crest Armor.

**Proposed acquisition or lore connection:** Blackwake customs post armory; proposed rare escort commission available after an optional inland-route resolution.

**Stat coverage:** Body, Hands, Legs, Feet.

**Integration note:** Integrated outfit budget covers Body, Hands, Legs, and Feet. Separate pieces in those slots cannot add stats until this outfit is split and its budget is redistributed.

#### Radiant Aegis Armor

**ID:** Radiant_Aegis_Armor · **Tier IV / Relic**

Bright plates hold a steady sheen across a harness built to distribute weight close to the body. Keelwick repairers preserve its fine pattern with the same patience they give a sound hull, knowing that beauty earns trust only when the work underneath holds.

**Perk:** While Dani is within 4 meters of Onyx, gain +10 ward.

**Current source:** Northwest Island camp, rack index 1 (existing recovery)

**Original label:** Radiant Aegis Armor.

**Proposed acquisition or lore connection:** Stormglass signal post armory; proposed optional late commission jointly inspected at Keelwick and Gale Watch.

**Stat coverage:** Body, Hands, Legs, Feet.

**Integration note:** Integrated outfit budget covers Body, Hands, Legs, and Feet. Separate pieces in those slots cannot add stats until this outfit is split and its budget is redistributed.

#### Gilded Filigree Cuirass

**ID:** Gilded_Filigree_Cuira · **Tier III / Rare**

Fine gilded tracery follows the curve of a close-fitting cuirass instead of hiding its seams. Northwest Island repairers leave the underside plainly marked, allowing a future owner to inspect the structure beneath the ornament.

**Perk:** After taking elemental damage, gain +5 physical defense against subsequent hits for 5 seconds; trigger cooldown 10 seconds.

**Current source:** Northwest Island camp, rack index 2 (existing recovery)

**Original label:** Gilded Filigree Cuirass.

**Proposed acquisition or lore connection:** Stormglass signal post armory; proposed torso fitting at Keelwick once modular coverage is supported.

**Stat coverage:** Body.

**Integration note:** Proposed torso-only budget. Modular pairing requires slot and mesh support; do not apply integrated-outfit ratings to this torso piece.

#### Whitevein Frostplate

**ID:** BlueArmor · **Tier II / Uncommon**

Blue-finished plates sit over a close lining with no loose fold for a cold gust to seize. Whitevein smiths leave the fastening points easy to inspect, a courtesy appreciated by Rimeharbor guides who check equipment before trusting it to a crossing.

**Perk:** Incoming Frost status buildup is reduced by 20%.

**Current source:** Southwest Island camp, rack index 0 (existing recovery)

**Original label:** Blue Armor.

**Proposed acquisition or lore connection:** Rimefang claim camp armory; proposed commission through Edda Deepcut's existing Whitevein smith service.

**Stat coverage:** Body, Hands, Legs, Feet.

**Integration note:** Integrated outfit budget covers Body, Hands, Legs, and Feet. Separate pieces in those slots cannot add stats until this outfit is split and its budget is redistributed.

#### Winter Warrior Armor

**ID:** Winter_Warrior_Armor · **Tier III / Rare**

Heavy protection closes over a carefully layered winter lining, with the straps kept broad and accessible. Rimeharbor outfitters build for the return journey as well as the departure, leaving room to repair a buckle before the next cold route.

**Perk:** While at or above 50% maximum health, gain +5 poise.

**Current source:** Southwest Island camp, rack index 0 (existing recovery)

**Original label:** Winter Warrior Armor.

**Proposed acquisition or lore connection:** Rimefang claim camp armory; proposed optional advanced commission through Whitevein and Rimeharbor after the local route is made safer.

**Stat coverage:** Body, Hands, Legs, Feet.

**Integration note:** Integrated outfit budget covers Body, Hands, Legs, and Feet. Separate pieces in those slots cannot add stats until this outfit is split and its budget is redistributed.

#### Rider's Warrior Harness

**ID:** Warrior · **Tier I / Common**

Plain straps and close protection leave no ornamental edge to catch a rein. Its repairable construction belongs to the same practical road craft carried between Tidemark, the Plains, and the island landings.

**Perk:** While below 35% maximum health, gain +5 poise.

**Current source:** Existing Warrior outfit appearance choice; not currently stat-bearing armor.

**Proposed acquisition or lore connection:** Proposed starting armor option associated with the existing Warrior appearance choice; available without a new quest.

**Stat coverage:** Body, Hands, Legs, Feet.

**Integration note:** Integrated outfit budget covers Body, Hands, Legs, and Feet. Separate pieces in those slots cannot add stats until this outfit is split and its budget is redistributed.

#### Rider's Ranger Kit

**ID:** Ranger · **Tier I / Common**

Soft layers keep the shoulders clear and the outer silhouette close when moving beneath branches. The Plains' path-maintaining tradition favors such unshowy kit, with strong seams where a traveler actually reaches and bends.

**Perk:** While no shield is equipped, bow attacks deal 5% more physical damage.

**Current source:** Existing Ranger outfit appearance choice; not currently stat-bearing armor.

**Proposed acquisition or lore connection:** Proposed starting armor alternative associated with the existing Ranger appearance choice; obtainable without surrendering the Warrior option.

**Stat coverage:** Body, Hands, Legs, Feet.

**Integration note:** Integrated outfit budget covers Body, Hands, Legs, and Feet. Separate pieces in those slots cannot add stats until this outfit is split and its budget is redistributed.

### 7.2. Head — 8 entries

| Name | Tier | Defense | Ward | Poise | Weight | Extra resistance |
| --- | --- | --- | --- | --- | --- | --- |
| Reedbrim Wayfarer Hat | I | 4 | 6 | 0 | 0.7 | Venom +10 |
| Winged Golden Helm | III | 16 | 12 | 6 | 3.3 | Storm +10 |
| Copper Wall Bronze Helm | II | 12 | 5 | 4 | 2.6 | Fire +10 |
| Skull Gladiator Helm | II | 14 | 4 | 6 | 3 | None |
| Cinderwatch Mask | II | 8 | 10 | 2 | 1.2 | Fire +15 |
| Gravewatch Wolf Mask | III | 9 | 14 | 2 | 1.4 | Corruption +15 |
| Gale Watch Crown | III | 3 | 20 | 0 | 0.9 | Storm +20 |
| Rimeharbor Wayguard Helm | II | 14 | 8 | 5 | 2.8 | Frost +10 |

#### Reedbrim Wayfarer Hat

**ID:** Jingasa · **Tier I / Common**

A wide, reinforced brim sheds rain beyond the collar instead of down the neck. Reedcross carriers judge a hat by the cargo it keeps dry, and its neatly bound edge carries more pride than its plain finish suggests.

**Perk:** Incoming Venom status buildup is reduced by 15%.

**Current source:** Plains camp, rack index 0 (existing recovery)

**Original label:** Jingasa.

**Proposed acquisition or lore connection:** Splitstone hunting lodge armory; proposed common purchase from Reedcross travel stock.

**Stat coverage:** Head.

#### Winged Golden Helm

**ID:** Winged_Golden_Helm · **Tier III / Rare**

Small golden wings rise from a helm whose inner rim is dark with repeated handling. Keep Market finishers balance its public splendor against an ordinary guard's need to see and hear the street.

**Perk:** While at or above 80% maximum health, incoming stagger impact is reduced by 10%.

**Current source:** Medieval Kingdom camp, rack index 1 (existing recovery)

**Original label:** Winged Golden Helm.

**Proposed acquisition or lore connection:** Broken Banner watchtower armory; proposed rare finishing commission at Keep Market.

**Stat coverage:** Head.

#### Copper Wall Bronze Helm

**ID:** Spartan_Bronze_Helmet · **Tier II / Uncommon**

A firm bronze brow and close cheek guards turn scraps of reflected sun into a single severe face. Copper Wall repairers stamp the hidden rim after checking every join, valuing a sound repair above an untouched surface.

**Perk:** While actively guarding, gain +3 poise.

**Current source:** Ashen Wastes camp, rack index 1 (existing recovery)

**Original label:** Spartan Bronze Helmet.

**Proposed acquisition or lore connection:** Copper Jackal toll fort armory; proposed repaired-armor purchase from Copper Wall.

**Stat coverage:** Head.

#### Skull Gladiator Helm

**ID:** Skull_Gladiator_Helmet · **Tier II / Uncommon**

A skull-shaped faceplate turns the eyes into dark slits beneath a thick brow. Armor handlers along the Dwarven Citadel approach check the fastening before admiring the intimidation, a sensible habit around a helm this heavy.

**Perk:** While below 35% maximum health, melee attacks gain 5% impact.

**Current source:** Dragon Cave camp, rack index 0 (existing recovery)

**Original label:** Skull Gladiator Helmet.

**Proposed acquisition or lore connection:** Ossuary watch armory; proposed inspected purchase from a lawful Citadel-side equipment trader.

**Stat coverage:** Head.

#### Cinderwatch Mask

**ID:** ShogunMask · **Tier II / Uncommon**

The metal face fixes a fierce expression above a replaceable inner lining. Basalt Watch crews value its visibility through ash, and Emberforge repairers keep the fastening plain enough to open with dirty hands.

**Perk:** Incoming Burn buildup is reduced by 20%.

**Current source:** Volcano Land camp, rack index 0 (existing recovery)

**Original label:** Oni Mask.

**Proposed acquisition or lore connection:** Cinderjaw den armory; proposed fresh commission through Basalt Watch and Emberforge after the vent warning stake is checked.

**Stat coverage:** Head.

#### Gravewatch Wolf Mask

**ID:** Wolf_Demon_Mask · **Tier III / Rare**

A wolf's sharp face emerges from dark plates above a narrow breathing gap. Northeast Reach burial escorts use the severe shape to mark their duty, while the mended straps speak of ordinary hands rather than a creature trapped within.

**Perk:** After taking Corruption damage, the next melee attack within 3 seconds deals 10% more physical damage; trigger cooldown 10 seconds, starting at the damage event.

**Current source:** Northeast Reach camp, rack index 2 (existing recovery)

**Original label:** Wolf Demon Mask.

**Proposed acquisition or lore connection:** Mistbound tollhouse armory; proposed optional burial-escort commission after checking memorial ownership.

**Stat coverage:** Head.

#### Gale Watch Crown

**ID:** BlueCrown · **Tier III / Rare**

Blue surfaces hold a cold gleam above a narrow, carefully balanced band. Gale Watch crews prize its visible finish as a signal of responsibility, while the adjustment marks inside remember the hands that kept it serviceable.

**Perk:** After taking Storm damage, gain +5 ward against subsequent elemental hits for 4 seconds; trigger cooldown 10 seconds.

**Current source:** Northwest Island camp, rack index 0 (existing recovery)

**Original label:** Blue Crown.

**Proposed acquisition or lore connection:** Stormglass signal post armory; proposed optional signal-service reward at Gale Watch, with no claim to royal or Atlantean ancestry.

**Stat coverage:** Head.

#### Rimeharbor Wayguard Helm

**ID:** FantasyHelmet · **Tier II / Uncommon**

A close metal shell shelters the brow above a lining that can be removed to dry beside the fire. Rimeharbor guides check its fit before departure, where a misunderstood instruction can still be corrected in warmth.

**Perk:** While grounded, gain +2 poise.

**Current source:** Southwest Island camp, rack index 1 (existing recovery)

**Original label:** Fantasy Helmet.

**Proposed acquisition or lore connection:** Rimefang claim camp armory; proposed inspected helm purchase supplied from Whitevein to Rimeharbor.

**Stat coverage:** Head.

### 7.3. Back — 5 entries

| Name | Tier | Defense | Ward | Poise | Weight | Extra resistance |
| --- | --- | --- | --- | --- | --- | --- |
| Gilded Ivory Cloak | III | 2 | 10 | 0 | 1.1 | Corruption +10 |
| Constellation Cape | III | 2 | 12 | 0 | 1.1 | Storm +10 |
| Rider's Cape — Crimson | I | 1 | 5 | 0 | 0.8 | None |
| Rider's Cape — Midnight | I | 1 | 5 | 0 | 0.8 | None |
| Rider's Cape — Pine | I | 1 | 5 | 0 | 0.8 | None |

#### Gilded Ivory Cloak

**ID:** Gilded_Ivory_Cloak · **Tier III / Rare**

Ivory cloth falls from a gilded fastening, with small repairs hidden inside the turned hem. Keelwick sail menders keep its pale panels because clean cloth shows damage early, making elegance serve the practical business of inspection.

**Perk:** Incoming Corruption health damage is reduced by 5% after passive armor mitigation.

**Current source:** Northwest Island camp, rack index 0 (existing recovery)

**Original label:** Gilded Ivory Cloak.

**Proposed acquisition or lore connection:** Stormglass signal post armory; proposed cloak refit through Keelwick after this source Outfit entry gains Back-slot support.

**Stat coverage:** Back.

**Integration note:** Currently stored in the whole-Outfit appearance array. Requires correct slot and mesh support; cannot stack with an integrated outfit covering the same slot.

#### Constellation Cape

**ID:** Constellation_Cape · **Tier III / Rare**

Small bright points cross dark cloth in a pattern visible when the cape opens to the wind. Gale Watch signal workers appreciate a garment that can be recognized at a distance, and its reinforced corners show how often beauty has been caught on practical hardware.

**Perk:** While Dani is within 4 meters of Onyx, gain +5 ward.

**Current source:** Northwest Island camp, rack index 2 (existing recovery)

**Original label:** Constellation Cape.

**Proposed acquisition or lore connection:** Stormglass signal post armory; proposed optional signal-service reward after this source Outfit entry gains Back-slot support.

**Stat coverage:** Back.

**Integration note:** Currently stored in the whole-Outfit appearance array. Requires correct slot and mesh support; cannot stack with an integrated outfit covering the same slot.

#### Rider's Cape — Crimson

**ID:** Crimson · **Tier I / Common**

Crimson cloth makes a clear shape against pale rock and open sky. Its reinforced hem follows the shared road craft of sail menders and travel tailors, with visible inner stitching ready for the next repair.

**Perk:** While Dani is riding Onyx, incoming physical projectile damage is reduced by 5% after passive armor mitigation.

**Current source:** Existing Cape/Crimson visual choice; proposed RiderCape cosmetic variant.

**Proposed acquisition or lore connection:** Existing Crimson cape appearance choice; proposed free color of the same starting Rider Cape item.

**Stat coverage:** Back.

**Integration note:** Cosmetic variant of one Rider Cape equipment identity. All three colors have identical stats and perk; changing color never grants, duplicates, refreshes, or stacks a gameplay effect.

#### Rider's Cape — Midnight

**ID:** Midnight · **Tier I / Common**

Deep blue cloth darkens where the folds gather behind the shoulders. Tailors along the coastal routes use the same reinforced hem for every color, so a personal preference never changes the quality of the work.

**Perk:** While Dani is riding Onyx, incoming physical projectile damage is reduced by 5% after passive armor mitigation.

**Current source:** Existing Cape/Midnight visual choice; proposed RiderCape cosmetic variant.

**Proposed acquisition or lore connection:** Existing Midnight cape appearance choice; proposed free color of the same starting Rider Cape item.

**Stat coverage:** Back.

**Integration note:** Cosmetic variant of one Rider Cape equipment identity. All three colors have identical stats and perk; changing color never grants, duplicates, refreshes, or stacks a gameplay effect.

#### Rider's Cape — Pine

**ID:** Pine · **Tier I / Common**

Green cloth catches a muted light across the back before settling into practical folds. Shelterpine's travelers would recognize the familiar reinforced hem, a useful piece of shared workmanship beneath an individual choice of color.

**Perk:** While Dani is riding Onyx, incoming physical projectile damage is reduced by 5% after passive armor mitigation.

**Current source:** Existing Cape/Pine visual choice; proposed RiderCape cosmetic variant.

**Proposed acquisition or lore connection:** Existing Pine cape appearance choice; proposed free color of the same starting Rider Cape item.

**Stat coverage:** Back.

**Integration note:** Cosmetic variant of one Rider Cape equipment identity. All three colors have identical stats and perk; changing color never grants, duplicates, refreshes, or stacks a gameplay effect.

### 7.4. Hands — 2 entries

| Name | Tier | Defense | Ward | Poise | Weight | Extra resistance |
| --- | --- | --- | --- | --- | --- | --- |
| Gilded Pearl Gauntlet | III | 6 | 8 | 2 | 1.6 | Storm +10 |
| Stormglass Pulse Gauntlets | III | 5 | 10 | 1 | 1.5 | Storm +15 |

#### Gilded Pearl Gauntlet

**ID:** Gilded_Pearl_Gauntlet · **Tier III / Rare**

Pale ornaments sit above carefully articulated fingers, catching the light like droplets on new line. Saltglass fitters insist the wearer close a hand around a working rope before declaring such an elegant piece finished.

**Perk:** While at or above 80% maximum health, shield bashes deal 10% more physical damage.

**Current source:** Southeast Coast camp, rack index 1 (existing recovery)

**Original label:** Gilded Pearl Gauntlet.

**Proposed acquisition or lore connection:** Blackwake customs post armory; proposed hand fitting through Saltglass Harbor once hand-slot support exists.

**Stat coverage:** Hands.

**Integration note:** Currently stored in the whole-Outfit appearance array. Requires correct slot and mesh support; cannot stack with an integrated outfit covering the same slot.

#### Stormglass Pulse Gauntlets

**ID:** Cyber_Pulse_Gauntlets · **Tier III / Rare**

Luminous grooves trace a compact pattern across the gauntlets, interrupted at every joint by honest working gaps. Gale Watch fitters pair the bright finish with replaceable straps, treating unusual craft as equipment that still needs daily care.

**Perk:** While at or above 80% maximum health, incoming Storm health damage is reduced by 5% after passive armor mitigation.

**Current source:** Northwest Island camp, rack index 1 (existing recovery)

**Original label:** Cyber Pulse Gauntlets.

**Proposed acquisition or lore connection:** Stormglass signal post armory; proposed hand fitting through Gale Watch once hand-slot support exists.

**Stat coverage:** Hands.

**Integration note:** Currently stored in the whole-Outfit appearance array. Requires correct slot and mesh support; cannot stack with an integrated outfit covering the same slot.

### 7.5. Legs — 1 entries

| Name | Tier | Defense | Ward | Poise | Weight | Extra resistance |
| --- | --- | --- | --- | --- | --- | --- |
| Gilded Arcane Legplates | III | 7 | 10 | 2 | 2.5 | Storm +10 |

#### Gilded Arcane Legplates

**ID:** Gilded_Arcane_Legplat · **Tier III / Rare**

Fine grooves interrupt the gilded plates without weakening the reinforced edges around the knees. Copper Wall fitters match their articulated joints to the wearer, turning an ornate salvage pattern into equipment fit for a long road.

**Perk:** While moving on foot and not guarding, gain +5 ward.

**Current source:** Ashen Wastes camp, rack index 2 (existing recovery)

**Original label:** Gilded Arcane Legplates.

**Proposed acquisition or lore connection:** Copper Jackal toll fort armory; proposed modular fitting commission at Copper Wall once leg-slot support exists.

**Stat coverage:** Legs.

**Integration note:** Currently stored in the whole-Outfit appearance array. Requires correct slot and mesh support; cannot stack with an integrated outfit covering the same slot.

### 7.6. Feet — 1 entries

| Name | Tier | Defense | Ward | Poise | Weight | Extra resistance |
| --- | --- | --- | --- | --- | --- | --- |
| Skullguard Sabaton | II | 6 | 4 | 2 | 1.8 | Fire +10 |

#### Skullguard Sabaton

**ID:** Skull_Armor_Boot · **Tier II / Uncommon**

A small skull guards the toe above a blunt, replaceable sole. Emberforge carriers tolerate the grim ornament because the fitted plates shed falling fragments without catching on a loaded cart.

**Perk:** While grounded, gain +3 poise.

**Current source:** Volcano Land camp, rack index 2 (existing recovery)

**Original label:** Skull Armor Boot.

**Proposed acquisition or lore connection:** Cinderjaw den armory; proposed single-piece foot fitting through Emberforge once foot-slot support exists.

**Stat coverage:** Feet.

**Integration note:** Currently stored in the whole-Outfit appearance array. Requires correct slot and mesh support; cannot stack with an integrated outfit covering the same slot.

## 8. Suggested reward connections

The camp recoveries already exist. The following are **additional reward proposals using the same catalog IDs and statistics**, so they do not require a second set of meshes or secretly stronger duplicates. A reward can be an alternate acquisition or a guaranteed reinforcement step for an already-owned item. Such an upgrade respects the +5 cap and never consumes quest components.

| Encounter | Proposed optional equipment connection | Why it belongs |
| --- | --- | --- |
| Abyssal Empress | Eclipse Shield | An abyssal defensive pattern can be inspected or commissioned after the tribute threat ends; the title does not establish Atlantean royalty. |
| Vaelith, Celestial Sentinel | Winged Victory | A disciplined counter-fighting weapon suits her guarded approach. The reward cannot gate essential sanctuary evidence. |
| The Tideback | Kraken Shield | A new shield commission after making the fjord approach safe; the animal does not conveniently drop a forged human shield. |
| The Hollow Tollkeeper | Grave Bell | Optional identification or reinforcement after memorial records are returned to their owners; nobody melts a community bell into loot. |
| Ironhide of the Mist | Guardian's Armor | A protective-armor commission recognizing the reopened road, without inventing a secret dragon ancestry for the predator. |
| Briarbreaker | Iron Briar | A fitted blade or reinforcement paid from the camp's own seized wealth; return identifiable workers' tools separately. |
| The Ashbound Marksman | Copper Wall Lever Rifle | An alternate firearm reward or calibration after securing the contraband corridor. The player's rifle model is not proof of the boss's exact held weapon. |

The separate Rime Warden remains a cave prerequisite with **no sword fragment**. An optional Frost Line reinforcement is compatible with that distinction, but its defeat must never be relabeled the third sword guardian. The actual guardian is the Bloodfrost Revenant.

### Crafting gives settlements a reason to matter

Whitevein's **Edda Deepcut** is a natural anchor for inspecting steel, reworking a dangerous balance, and reinforcing ordinary metal equipment. Emberforge's **Branka Cinders** is the anchor for advanced repairs, refractory armor linings, and the optional recognition of the sword's return. Those two services can have different dialogue, materials, and visual workmanship without making both compulsory stops.

Shelterpine's proposed handle and cord work can explain why a bow or axe improves without adding a glowing gemstone. Keelwick's ship repair and sail work give maritime shields and travel garments a local history. Keep Market's proposed cloth mender gives light armor a specialist. Copper Wall's repair culture supports useful reclaimed metal without treating every worker's tool as treasure.

The proposed Last Ash visitors have homes in Emberforge or Basalt Watch. Collect any commissioned reward there or during a scheduled visit; do not install a permanent merchant in the empty ruins. Acquiring a piece of equipment should not require the player to keep another person's ledger, sextant, communal saw, or memorial object.

## 9. Story components and exclusions

The following objects are accounted for without inflating the usable equipment count.

| Object / source identity | Proposed player-facing treatment | Stats and handling |
| --- | --- | --- |
| ShatteredOathHilt | **Shattered Oath — Hilt.** The surviving grip of the weapon Dani carries toward restoration. | Quest component; 0 combat damage, 0 equipment burden, unsellable, not a dagger. Existing inventory identity retained. |
| ShatteredShard1 / Oath.Wreck | **Shattered Oath — Wreck Fragment.** A recovered length of the blade whose custody passed through the wreck. | Quest progress, not an equippable weapon; 0 damage, 0 burden. Guardian: Abyssal Reaper. |
| ShatteredShard2 / Oath.Cave | **Shattered Oath — Cave Fragment.** A fragment recovered beyond the spider's territory. | Quest progress; 0 damage, 0 burden. Guardian: Demonic Spider. |
| ShatteredShard3 / Oath.Keep | **Shattered Oath — Keep Fragment.** A surviving edge recovered from the keep's guardian. | Quest progress; 0 damage, 0 burden. Guardian: Bloodfrost Revenant. |
| ShatteredShard4 / Oath.Desert | **Shattered Oath — Desert Fragment.** A sword fragment recovered at the Ashen Wastes pass. | Quest progress; 0 damage, 0 burden. Guardian: Ammit's Bloodline. |
| ShatteredShard5 / Oath.Volcano | **Shattered Oath — Volcano Fragment.** The volcanic-route fragment; whichever fragment is collected last completes the set. | Quest progress; 0 damage, 0 burden. Guardian: Infernal Dragon Demon. Preserve the actual prerequisite order instead of assuming collection indexes impose one. |

Fragment names above are neutral catalog labels, not new fragments or new internal inventory asset IDs. The ShatteredShard numbers are source mesh identifiers; quest state is keyed by the existing guardian progress association. Restoration occurs when all five distinct guardian rewards are collected, not simply when an item happens to have index five.

| Excluded as a separate equipment row | Reason |
| --- | --- |
| RestoredShatteredOath and its ShatteredOath mesh fallback | Two mesh resolutions for the one completed sword identity. |
| Generic SM_Sword_01 and SM_Shield_01 | Visual fallback meshes, not authored extra loot or a second price/stat tier. |
| Spear animation rig | Animation support asset, not another spear. |
| Leather quiver, wood arrow model, chain-link model | Supporting props. Their count or appearance does not multiply weapon damage. |
| Fitted SK_Fitted and SM_Equipped variants | Different presentations of the existing item, not new equipment identities. |
| NPC shields, boss scythes/scepters, ballista parts | Enemy or encounter presentation; no verified player-equippable item definition in this roster. |
| Onyx's saddle | Attachment, not an implemented barding/armor inventory. |
| Fishing rod, work tools, carried crates, wheelbarrow parts | Contextual interaction props unless a separate combat item definition is authored. |
| None headwear, hair, dyes, skin/eye controls | Appearance settings; None contributes no item stats and color choices do not grant gear. |

### Alias and migration map

| Current identifier or mode | Catalog treatment |
| --- | --- |
| FemaleArmor | Same item as PlateArmor; player-facing name **Keepwarden Plate**. |
| VikingArmor | Same item as VikingSet; player-facing name **Fjordstead Oathmail**. |
| SingleKatana and Katana | One Wayfarer Blades equipment identity; style selects one or two blades. |
| DualPistols | Two Tidemark Hand Cannons; separate magazines, shared reserve. |
| DualDaggers | Two supported dagger models in the current normal selector; other recovered dagger models need explicit support before use in this mode. |
| SwordShield | Combination loadout. Resolve the sword model and shield model to their own catalog entries. |
| Crimson, Midnight, Pine in the Cape field | Three visual records for one RiderCape gameplay identity. The unrelated Pine outfit dye remains cosmetic. |
| Source names such as Excalibur, CosmicSword, KageRyu | Retain package names and save mappings. New display names are Crownward, Astral Verdict, and Shadowwake respectively. |

## 10. Implementation contract for the next IDE pass

The companion JSON is an editorial data source, and the CSV is a flat review/export sheet. Neither is a tested Unreal DataTable import nor an executable perk system. Preserve their exact source IDs and explicit proposal flags while implementing the actual data assets.

1. **Introduce one equipment definition lookup.** Resolve ID, display text, family, mesh reference, slot/coverage, base values, perk ID/specification, and owned status in one place. Recovered camp models and normally cycled models must resolve to the same definition. Keep vendor, mesh, and numeric selection indexes out of save identity.
2. **Connect outgoing damage once.** Replace the per-class flat base at the authoritative hit/projectile point with item components and action coefficients. Keep the existing attribute curve. Preserve active-move ownership and hit deduplication. Record the equipped item and channel in damage events.
3. **Connect incoming armor and active shields once.** Apply typed resistance and eligible block layers at the authoritative receiver. A shield must be raised and facing the attack. Status ticks and environmental damage need explicit routing. Avoid accidentally preserving the old 0.20 block multiplier and applying a new 80% block a second time.
4. **Separate equipped stats from appearance.** Add actual Body/Head/Back and the proposed limb slots only when meshes, compatibility, inventory, and persistence support them. Reserve coverage for integrated outfits. Appearance changes and dyes cannot change ownership, reset effects, or create stat-bearing duplicates.
5. **Add finite status and posture state.** Implement the defined meters, decay, immunity windows, conditional event sources, and caps. Keep this state separate from animation names. Boss state-machine protection overrides interruption; ordinary cosmetic hit reactions are not PostureBroken.
6. **Preserve progression and save data.** Map old loadouts plus model/appearance IDs to stable definitions. Preserve recovery racks, shard gates, equipped styles, selected shields, firearm ammo, attribute values, and quest progress. Old saves without equipment-stat fields receive +0 definitions, never a full inventory reset.
7. **Implement the finale gate deliberately.** All ordinary damage paths can enter the final finishing state; only the Dani + Shattered Oath story action may complete the final death. Protect against Onyx damage, ongoing ticks, duplicate event delivery, generic executions, and save/reload during the transition.
8. **Author acquisition and interface text.** Use a clean item card: name, type, damage or defense, weight, primary perk, then description. Show detailed splits on inspection. Distinguish current values from previewed reinforcement. Narrative spoiler text stays in gated codex entries.

### Verification that matters

Content checks in this design pass establish complete ID coverage, unique names, finite statistics, valid damage types, legal rarity/tier values, identical cape-color effects, correct shield passive zeros, and the sword's damage relationship. They do **not** establish visual fit, DPS, animation correctness, playability, or runtime implementation.

The implementation pass should verify representative risks rather than rerunning unrelated project work:

- One single-hit weapon, one two-contact action, one chain-knife action, and one projectile deliver exactly their intended action budgets.
- Staff melee and staff-cast spell paths use the correct attributes; an in-flight projectile does not gain a second item modifier after a swap.
- A shield applies exactly one block layer, a back hit bypasses it, and guarding under sustained Impact can break.
- A complete outfit and a proposed limb piece never stack overlapping protection; the three cape colors have identical effects.
- A status trigger produces its fixed tick budget once; a boss never loses a percentage of max HP or becomes repeatedly frozen through an item perk.
- Re-equipping a triggered item does not refill resources or clear its cooldown; changing Poise does not restore current posture.
- Old saves preserve appearances, acquired gear, ammo, and the five fragment gates. Unsupported/missing item definitions fail visibly and safely instead of silently loading a different item.
- Shattered Oath +0 can complete the scripted finale after another build handles combat; an Onyx hit or final status tick cannot take the required killing blow.

Perform visual fit and animation checks in the actual project with its licensed content. Keep the current movement calibration intact: item weight and attack tempo must not cause foot sliding, hand-grip drift, arbitrary enemy scaling, or incompatible mounted poses.

## 11. Source register

All code references below are pinned to the inspected revision. Source facts and item mappings derive from these files; the prose lore, item statistics, perks, tiers, and proposed acquisitions in this catalog are new design.

- **S1 — Camp equipment manifest:** [ScalebornCampGear.inl](https://github.com/DocDamage/newdragongame/blob/c5210c771c2315a116d92bbef221a04a4bc351e2/Source/Scaleborn/ScalebornCampGear.inl). All 134 current camp records, IDs, source labels, mesh paths, regions, racks, and appearance indexes.
- **S2 — Armory item and loadout identities:** [ScalebornInventory.cpp](https://github.com/DocDamage/newdragongame/blob/c5210c771c2315a116d92bbef221a04a4bc351e2/Source/Scaleborn/ScalebornInventory.cpp). Generic loadout records, starter style mapping, hilt item, and native weight defaults.
- **S3 — Model selection and bow damage:** [ScalebornRiderWeapons.cpp](https://github.com/DocDamage/newdragongame/blob/c5210c771c2315a116d92bbef221a04a4bc351e2/Source/Scaleborn/ScalebornRiderWeapons.cpp).
- **S4 — Additional weapon model arrays and firearms:** [ScalebornRiderFirearms.cpp](https://github.com/DocDamage/newdragongame/blob/c5210c771c2315a116d92bbef221a04a4bc351e2/Source/Scaleborn/ScalebornRiderFirearms.cpp).
- **S5 — Attribute scaling and incoming health damage:** [ScalebornFabGameplay.cpp](https://github.com/DocDamage/newdragongame/blob/c5210c771c2315a116d92bbef221a04a4bc351e2/Source/Scaleborn/ScalebornFabGameplay.cpp).
- **S6 — Appearance options and aliases:** [ScalebornRiderAppearance.cpp](https://github.com/DocDamage/newdragongame/blob/c5210c771c2315a116d92bbef221a04a4bc351e2/Source/Scaleborn/ScalebornRiderAppearance.cpp).
- **S7 — Guard and shared action profiles:** [ScalebornRiderGameplayRoutes.cpp](https://github.com/DocDamage/newdragongame/blob/c5210c771c2315a116d92bbef221a04a4bc351e2/Source/Scaleborn/ScalebornRiderGameplayRoutes.cpp); [ScalebornRiderActionComponent.cpp](https://github.com/DocDamage/newdragongame/blob/c5210c771c2315a116d92bbef221a04a4bc351e2/Source/Scaleborn/ScalebornRiderActionComponent.cpp).
- **S8 — Story and local craft context:** [Scaleborn_World_and_Cast_Bible_v1.md](https://github.com/DocDamage/newdragongame/blob/c5210c771c2315a116d92bbef221a04a4bc351e2/Docs/Scaleborn_World_and_Cast_Bible_v1.md). Its opening distinguishes user-confirmed canon from proposed biographies and lore; its embedded historical code links refer to an earlier revision.
- **S9 — Hilt, shards, completion, and progress:** [ScalebornOathShard.cpp](https://github.com/DocDamage/newdragongame/blob/c5210c771c2315a116d92bbef221a04a4bc351e2/Source/Scaleborn/ScalebornOathShard.cpp); [ScalebornProgress.cpp](https://github.com/DocDamage/newdragongame/blob/c5210c771c2315a116d92bbef221a04a4bc351e2/Source/Scaleborn/ScalebornProgress.cpp).
- **S10 — Saved firearm ammunition and base health:** [ScalebornPlayerSnapshot.h](https://github.com/DocDamage/newdragongame/blob/c5210c771c2315a116d92bbef221a04a4bc351e2/Source/Scaleborn/ScalebornPlayerSnapshot.h).
- **S11 — Recovered equipment application:** [ScalebornCampGear.cpp](https://github.com/DocDamage/newdragongame/blob/c5210c771c2315a116d92bbef221a04a4bc351e2/Source/Scaleborn/ScalebornCampGear.cpp); [ScalebornOutfitComponent.cpp](https://github.com/DocDamage/newdragongame/blob/c5210c771c2315a116d92bbef221a04a4bc351e2/Source/Scaleborn/ScalebornOutfitComponent.cpp).
- **S12 — Dual-wield configurations:** [ScalebornRiderDualWield.cpp](https://github.com/DocDamage/newdragongame/blob/c5210c771c2315a116d92bbef221a04a4bc351e2/Source/Scaleborn/ScalebornRiderDualWield.cpp).


## 12. Complete source-ID index

Every input manifest row appears once. The extra rows map existing starter, quest-completion, or appearance choices. Exact source asset paths and the complete current manifest records are included in the companion JSON and CSV.

| Catalog ID | Player-facing name | Source category | Current region or selection | Proposed role/slot |
| --- | --- | --- | --- | --- |
| Katana | Dani's Wayfarer Blades | Katana | Existing baseline choice | Katana |
| ShatteredOath | Shattered Oath | ShatteredOath | Existing baseline choice | ShatteredOath |
| Torch | Tidemark Watchtorch | Torch | Existing baseline choice | Torch |
| marrow_tide | Marrow Tide | SwordShield | Pirate Beach | SwordShield |
| dusk_current | Dusk Current | SwordShield | Pirate Beach | SwordShield |
| Pumpkin_Blade | Lanternharvest | SwordShield | Pirate Beach | SwordShield |
| iron_briar | Iron Briar | SwordShield | Plains | SwordShield |
| thorn_choir | Thorn Choir | SwordShield | Plains | SwordShield |
| Excalibur | Crownward | SwordShield | Medieval Kingdom | SwordShield |
| crownspite | Crownspite | SwordShield | Medieval Kingdom | SwordShield |
| oathbreaker | Oathbreaker | SwordShield | Medieval Kingdom | SwordShield |
| Radiance_Sword | Dawnwarden | SwordShield | Medieval Kingdom | SwordShield |
| hollow_sun | Hollow Sun | SwordShield | Ashen Wastes | SwordShield |
| red_quarry | Red Quarry | SwordShield | Ashen Wastes | SwordShield |
| grave_bell | Grave Bell | SwordShield | Dragon Cave | SwordShield |
| Violet_Specter_Sword | Violet Specter | SwordShield | Dragon Cave | SwordShield |
| ObsidianFang | Obsidian Fang | SwordShield | Volcano Land | SwordShield |
| emberglass | Emberglass | SwordShield | Volcano Land | SwordShield |
| cinder_saint | Cinder Saint | SwordShield | Volcano Land | SwordShield |
| Violet_Ruin_Blade | Violet Ruin | SwordShield | Volcano Land | SwordShield |
| mire_fang | Mire Fang | SwordShield | Northeast Reach | SwordShield |
| gloam_reaver | Gloam Reaver | SwordShield | Northeast Reach | SwordShield |
| Violet_Tempestblade | Violet Tempest | SwordShield | Northeast Reach | SwordShield |
| Rosethorn | Rosethorn | SwordShield | Southeast Coast | SwordShield |
| SapphireKatana | Sapphire Wake | SwordShield | Southeast Coast | SwordShield |
| KageRyu | Shadowwake | SwordShield | Southeast Coast | SwordShield |
| crescent_oath | Crescent Oath | SwordShield | Southeast Coast | SwordShield |
| sable_needle | Sable Needle | SwordShield | Southeast Coast | SwordShield |
| Winged_Victory_Blade | Winged Victory | SwordShield | Southeast Coast | SwordShield |
| CosmicSword | Astral Verdict | SwordShield | Northwest Island | SwordShield |
| storm_choir | Storm Choir | SwordShield | Northwest Island | SwordShield |
| pale_vesper | Pale Vesper | SwordShield | Northwest Island | SwordShield |
| Radiant_Blade | Beacon's Answer | SwordShield | Northwest Island | SwordShield |
| frost_line | Frost Line | SwordShield | Southwest Island | SwordShield |
| Void_Reaper_Blade | Void Reaper | SwordShield | Southwest Island | SwordShield |
| AshenOath | Ashen Oath | GreatSword | Volcano Land | GreatSword |
| Blackthorn | Blackthorn | GreatSword | Northeast Reach | GreatSword |
| CursedGreatsword | Debt of the Unburied | GreatSword | Dragon Cave | GreatSword |
| VioletShadow | Violet Shadow | GreatSword | Southwest Island | GreatSword |
| ruin_psalm | Ruin Psalm | GreatSword | Dragon Cave | GreatSword |
| atlas_breaker | Atlas Breaker | GreatSword | Southwest Island | GreatSword |
| Void_Seer_Greatsword | Void Seer's Reckoning | GreatSword | Southwest Island | GreatSword |
| SharkhookSpear | Sharkhook Spear | Polearm | Pirate Beach | Polearm |
| HandCannon | Tidemark Hand Cannon | Pistol | Pirate Beach | Pistol |
| CurvedDagger | Tidemark Sailknife | Knife | Pirate Beach | Knife |
| Thief_Of_Time_Dagger | Thief of Time Dagger | Knife | Pirate Beach | Knife |
| Staff_Goblin_Tinker_Staff | Tidewheel Tinker Staff | Staff | Pirate Beach | Staff |
| axe3 | Wreckers' Boarding Axe | Axe | Pirate Beach | Axe |
| AnimalSkinBow | Plains Hidebound Bow | Bow | Plains | Bow |
| WoodenStaff | Plains Pathkeeper Staff | Staff | Plains | Staff |
| LeafShuriken | Leaf Shuriken | Shuriken | Plains | Shuriken |
| Stone_War_Axe | Splitstone War Axe | Axe | Plains | Axe |
| Staff_Nature_Channeling_Staff | Reedcross Channeling Staff | Staff | Plains | Staff |
| Staff_Thornbound_Root_Staff | Thornbound Root Staff | Staff | Plains | Staff |
| Stoneblade_Shard | Stoneblade Shard | Knife | Plains | Knife |
| axe2 | Reedcross Cleaver | Axe | Plains | Axe |
| RoyalGuardGoldenAxe | Royal Guard Golden Axe | Axe | Medieval Kingdom | Axe |
| Staff_Winged_Golden_Staff | Winged Golden Staff | Staff | Medieval Kingdom | Staff |
| axe4 | Broken Banner Hatchet | Axe | Medieval Kingdom | Axe |
| OrnamentalSpear | Three Wells Watchspear | Polearm | Ashen Wastes | Polearm |
| LeverRifle | Copper Wall Lever Rifle | Rifle | Ashen Wastes | Rifle |
| SerratedShuriken | Serrated Shuriken | Shuriken | Ashen Wastes | Shuriken |
| Trident_Of_Power | Cisternkeeper's Trident | Polearm | Ashen Wastes | Polearm |
| Staff_Basic_Wooden_Staff | Three Wells Walking Staff | Staff | Ashen Wastes | Staff |
| Staff_Iron_Reinforced_Staff | Copper Wall Brace Staff | Staff | Ashen Wastes | Staff |
| axe5 | Copper Jackal Bite | Axe | Ashen Wastes | Axe |
| NecromancerStaff | Ossuary Wake Staff | Staff | Dragon Cave | Staff |
| Ritual_Tentacle_Dagger | Ritual Tentacle Dagger | Knife | Dragon Cave | Knife |
| Skullbound_Armory | Skullbound Knife | Knife | Dragon Cave | Knife |
| Staff_Bone_Relic_Staff | Bone Relic Staff | Staff | Dragon Cave | Staff |
| Staff_Undead_Husk_Staff | Huskwarden Staff | Staff | Dragon Cave | Staff |
| axe6 | Ossuary Gate Axe | Axe | Dragon Cave | Axe |
| MoltenFaceHammer | Molten Face Hammer | Hammer | Volcano Land | Hammer |
| Wedge_Of_Woe_Axe | Wedge of Woe Axe | Axe | Volcano Land | Axe |
| Staff_Reinforced_Battle_Staff | Emberforge Battle Staff | Staff | Volcano Land | Staff |
| Staff_Twisted_Ironwood_Staff | Twisted Ironwood Staff | Staff | Volcano Land | Staff |
| axe7a | Basalt Warning Axe | Axe | Volcano Land | Axe |
| DarkBow | Dark Bow | Bow | Northeast Reach | Bow |
| ForgedDiscMaul | Fjordstead Disc Maul | Hammer | Northeast Reach | Hammer |
| Staff_Hushfall | Hushfall | Staff | Northeast Reach | Staff |
| Staff_Twisted_Root_Staff | Fjordroot Staff | Staff | Northeast Reach | Staff |
| axe8 | Mistbound Toll Axe | Axe | Northeast Reach | Axe |
| ChainKnife | Blackwake Chain Knives | ChainKnives | Southeast Coast | ChainKnives |
| Wreath_Of_Triumph_Spear | Wreath of Triumph Spear | Polearm | Southeast Coast | Polearm |
| Staff_Wing_Spiral_Staff | Saltglass Spiral Staff | Staff | Southeast Coast | Staff |
| Arcanexus | Arcanexus | Staff | Northwest Island | Staff |
| EtherealBow | Ethereal Bow | Bow | Northwest Island | Bow |
| Staff_Crystalline_Conduit_Staff | Stormglass Conduit | Staff | Northwest Island | Staff |
| Staff_Lunar_Wizard_Staff | Gale Watch Moonstaff | Staff | Northwest Island | Staff |
| Staff_Forgotten_Relic_Staff | Accord Survey Staff | Staff | Northwest Island | Staff |
| Staff_Small_Crystal_Tip_Staff | Keelwick Prism Staff | Staff | Northwest Island | Staff |
| RuinbreakerHammer | Ruinbreaker Hammer | Hammer | Southwest Island | Hammer |
| ButcherKnife | Whitevein Butcher Knife | Knife | Southwest Island | Knife |
| Staff_Stillwinter | Stillwinter | Staff | Southwest Island | Staff |
| Staff_Reinforced_Arcane_Spine_Staff | Whitevein Arcane Spine | Staff | Southwest Island | Staff |
| Staff_Gravehold | Gravehold | Staff | Southwest Island | Staff |
| Staff_Battlemage_Alloy_Staff | Whitevein Battlemage Staff | Staff | Southwest Island | Staff |
| KrakenShield | Kraken Shield | Shield | Pirate Beach | OffHand |
| KnightShield | Keepwarden Shield | Shield | Medieval Kingdom | OffHand |
| RoyalShield | Royal Shield | Shield | Medieval Kingdom | OffHand |
| EclipseShield | Eclipse Shield | Shield | Dragon Cave | OffHand |
| Ironbound_Duster | Ironbound Duster | Outfit | Pirate Beach | Body |
| Jingasa | Reedbrim Wayfarer Hat | Headwear | Plains | Head |
| Explorer_s_Outfit | Explorer's Outfit | Outfit | Plains | Body |
| PlateArmor | Keepwarden Plate | Outfit | Medieval Kingdom | Body |
| RoyalDress | Royal Audience Dress | Outfit | Medieval Kingdom | Body |
| Sanctified_Plate_Armor | Sanctified Plate Armor | Outfit | Medieval Kingdom | Body |
| Knight_s_Valor | Knight's Valor | Outfit | Medieval Kingdom | Body |
| Lioncrest_Battle_Armo | Lioncrest Battle Armor | Outfit | Medieval Kingdom | Body |
| Winged_Golden_Helm | Winged Golden Helm | Headwear | Medieval Kingdom | Head |
| Guardian_s_Armor | Guardian's Armor | Outfit | Medieval Kingdom | Body |
| Poncho | Three Wells Road Poncho | Outfit | Ashen Wastes | Body |
| Spartan_Bronze_Helmet | Copper Wall Bronze Helm | Headwear | Ashen Wastes | Head |
| Crimson_Nomad_Regalia | Crimson Nomad Regalia | Outfit | Ashen Wastes | Body |
| Gilded_Arcane_Legplat | Gilded Arcane Legplates | Outfit | Ashen Wastes | Legs |
| Skull_Gladiator_Helmet | Skull Gladiator Helm | Headwear | Dragon Cave | Head |
| Dark_Crusader_Vestmen | Dark Crusader Vestments | Outfit | Dragon Cave | Body |
| ShogunMask | Cinderwatch Mask | Headwear | Volcano Land | Head |
| Shadowed_Lava_Armor | Shadowed Lava Armor | Outfit | Volcano Land | Body |
| Skull_Armor_Boot | Skullguard Sabaton | Outfit | Volcano Land | Feet |
| VikingSet | Fjordstead Oathmail | Outfit | Northeast Reach | Body |
| Raven_Leather_Vest | Raven Leather Vest | Outfit | Northeast Reach | Body |
| Raven_Feather_Pauldron_Armor | Raven Feather Pauldron Armor | Outfit | Northeast Reach | Body |
| Wolf_Demon_Mask | Gravewatch Wolf Mask | Headwear | Northeast Reach | Head |
| Regal_Warrior_Attire | Regal Warrior Attire | Outfit | Southeast Coast | Body |
| Medieval_Ensemble_Tes | Saltglass Wayfarer Garb | Outfit | Southeast Coast | Body |
| Gilded_Pearl_Gauntlet | Gilded Pearl Gauntlet | Outfit | Southeast Coast | Hands |
| Crusader_s_Crest_Armo | Crusader's Crest Armor | Outfit | Southeast Coast | Body |
| BlueCrown | Gale Watch Crown | Headwear | Northwest Island | Head |
| Radiant_Aegis_Armor | Radiant Aegis Armor | Outfit | Northwest Island | Body |
| Gilded_Filigree_Cuira | Gilded Filigree Cuirass | Outfit | Northwest Island | Body |
| Gilded_Ivory_Cloak | Gilded Ivory Cloak | Outfit | Northwest Island | Back |
| Cyber_Pulse_Gauntlets | Stormglass Pulse Gauntlets | Outfit | Northwest Island | Hands |
| Constellation_Cape | Constellation Cape | Outfit | Northwest Island | Back |
| BlueArmor | Whitevein Frostplate | Outfit | Southwest Island | Body |
| FantasyHelmet | Rimeharbor Wayguard Helm | Headwear | Southwest Island | Head |
| Winter_Warrior_Armor | Winter Warrior Armor | Outfit | Southwest Island | Body |
| Warrior | Rider's Warrior Harness | Outfit | Existing baseline choice | Body |
| Ranger | Rider's Ranger Kit | Outfit | Existing baseline choice | Body |
| Crimson | Rider's Cape — Crimson | Cape | Cape appearance | Back |
| Midnight | Rider's Cape — Midnight | Cape | Cape appearance | Back |
| Pine | Rider's Cape — Pine | Cape | Cape appearance | Back |

## 13. Content verification record

Validated against the pinned source: 134 of 134 camp records covered exactly once; all eight additional baseline choices covered; 142 unique record IDs and display names; 97 offensive entries, four shields, and 41 wearable selections; all source appearance aliases retained; matching cape-color effects; zero passive shield defense; supported status vocabulary; finite, bounded numerical fields; Shattered Oath 48 base damage below Astral Verdict 54 and Void Seer's Reckoning 64. The three cape colors represent one gameplay identity, so 142 selection records map to 140 proposed equipment identities. No Unreal build, rendered asset check, or combat balance playtest was performed for this writing-only deliverable.
