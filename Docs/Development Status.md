# Scaleborn Development Status

The [README](../README.md) is the player guide and setup reference. This page records what is in the game, what has been exercised in Unreal Engine 5.9, and what remains. The latest pushed gameplay commit reviewed here is `e775fb0`. The project’s maps, vendor content, and generated assets depend on the local content snapshot.

## Implemented gameplay

| Area | Work in the game |
| --- | --- |
| Scarlett’s movement | Ground locomotion and sprinting, sneak and crawl, jumps and landings, directional evades, ledge traversal and climb-down, rope swings, stairs, swimming, mounted transfers, aerial dismounts, freefall moves, and dragon catch. |
| Scarlett’s combat | Weapon and unarmed attacks, direction-sensitive chains, guard and parry, charge and heavy moves, airborne attacks, cover, target lock, Boxing, Capoeira, and sentry interactions for takedowns, throws, subdues, assassinations, and firearm restraints. |
| Scarlett’s equipment | Swords and paired blades, greatswords, shields, axes, spear grips, staffs, hammers, daggers, torch, bow on foot and in the saddle, single pistol, rifle, and chain knives. Chain grapples can pull, hold, slam, throw forward or sideways, or release supported humanoids. Sentries and compatible regional enemies have synced reactions. |
| Scarlett’s field actions | Casting, hover magic, psychokinesis, thrown and planted sword techniques, dragon ward and recall, scouting and camp gestures, fishing, milking, wheelbarrow use, crate handling, villager conversation, and defeat and respawn. |
| Playable dragon | The current Pirate Beach setup places `/Game/Dragon/Blueprints/BP_DragonCharacter`. It supports ground movement and attacks, takeoff and cliff launch, boost, hover, glide, steep dives, aerobatics, aerial combat, talon grabs, land and water transitions, underwater swimming and fish catching, and rider-aware and recovery animations. |
| World and progression | Seven boss fights, phase changes, telegraphed combo chains, taunts and dialogue motions, low-health supers, and aerial moves on three compatible bosses. Five boss gates award Shattered Oath shards for the starting hilt. Enemy ballista crews defend fixed positions. |
| Playable Fab locations | Scarlett’s Fantasy Alchemist House uses Hyper Farming and Hyper Building. The Roman Volcanic Temple has an authored guard encounter and Hyper Lockpicking. The Dwarven Citadel and Elven Winter Watchtower have their own entrances, enemy groups, encounter gates, resupply hearths, and exit routes. |
| World population | Villager and enemy models from the two GLB archives, generated rigs for models that needed them, resident greetings and ambient actions, and role-based attack, dodge, hit, and fall variations. Suitable residents use retargeted Bitpart fidgets, weeding, and dancing. |
| Build and assets | Fixed rider C++ helper collisions in Unreal’s unity build. The README retains the UE 5.9 CMC Plus patch, vendor and source dependencies, and import and regeneration steps. |

## Local work

Twin handguns, twin daggers, both shuriken models, the Royal Guard’s Golden Axe, and the related import and test scripts are present in the working checkout. The twin handguns include independent rounds, alternating shots, reloads, and a simultaneous volley. The twin daggers have their own light and heavy chains and double stab. The weapon suite and dual-wield tests passed in the local checkout. This work was outside the last scoped push.

## Existing verification

These are results from saved local runs. `Saved/` is generated on each machine. The linked scripts can recreate the relevant scenarios.

| Area | Evidence and coverage |
| --- | --- |
| Rider, new dragon, and mounted movement | `Saved/paragon_expansion_playtest.json` passed its replacement-dragon, rider technique, sentry, traversal, and aerial-dismount checks. `Saved/Review/dismount/dismount_log.json` records mount, both ground dismount sides, and an aerial dismount. Earlier swims in `Saved/Review/dragonswim/` reached the surface on rise. The v6 deep-dive recording captured upward movement and ended before the dragon reached the surface. [Dragon swim recorder](../Scripts/record_dragon_swim_v6.py) |
| Mixamo in the field | `Saved/mixamo_field_playtest.json` passed catalog, combat, evasion, cover, paired-action, field-work, new-motion, and reaction checks. The catalog includes clips that remain previews, including the two `Being_Carried` variants. [Mixamo field test](../Scripts/test_mixamo_field_actions.py) |
| Chain knives and local weapons | `Saved/thrown_weapon_playtest.json` passed chain attacks and grapple checks, including release, cancellation, cover, and a regional victim. It also passed local shuriken and inventory checks. The local `Scripts/test_dual_wield.py` passed both twin loadouts. [Thrown weapons test](../Scripts/test_thrown_weapons.py) |
| Bosses and Shattered Oath | Saved world-boss runs contain passing results for all seven bosses across separate scenarios, with failures in some earlier grouped runs. The Shattered Oath report passed the shard-to-restored-sword path. [Boss encounter test](../Scripts/test_world_bosses.py) · [Siege and Shattered Oath test](../Scripts/test_siege_and_oath.py) |
| Home, temple, Citadel, and Watchtower | The home and temple reports passed. Citadel passed its route in the combined outpost run. Watchtower passed its separate route, including both stair flights and the gate, hearth, and exit, after the combined run timed out while streaming it. [Home and temple test](../Scripts/test_fab_locations.py) · [Outpost test](../Scripts/test_fab_outposts.py) |
| World population | Passing region-group runs cover Pirate Beach, the Native American Village, the desert, VolcanoLand, and Dragon Cave. An older broad run reported a Pirate Beach spawn-count failure. The separate Pirate Beach run and a subsequent grouped run passed. [Population test](../Scripts/test_world_population.py) |

## Remaining work

| Item | Status and remaining work |
| --- | --- |
| Southeast region | The five packs and proposed route are recorded. Implementation is on hold. Once it starts, verify local pack dependencies, connect the region far southeast of Pirate Bay, and build and test its routes, landmarks, and encounters. [Southeast Region Plan](Southeast%20Region%20Plan.md) |
| Fatal executions | The design covers automatic lethal and prompted finishers, synchronized victim motions, and a close-up impact camera. Build the shared system, source or make the katana pairs, extend coverage to population enemies, and test the boss final-hit camera. [Fatal Executions Plan](Fatal%20Executions%20Plan.md) |
| Remaining Hyper packs | Health, Cave Building Toolkit, Character Previewer, Combat Framework, Footstep System, and Object Pooler have standalone smoke-test coverage. Identify which pieces improve or extend existing gameplay, then integrate and test those uses in Scaleborn. |
| Local weapons | Finish a combined regression pass against the latest local weapon and chain-grapple changes. The twin handguns, twin daggers, shuriken, and Royal Guard axe still await their own commit and push. |
| Animation coverage | Audit the selector against playable entry points after each new import, with particular attention to preview-only or paired clips that need another character or mechanic. |
| Dragon verification and text | Run a current end-to-end mounted dive, full resurfacing, water takeoff, and shore exit on the replacement dragon. The retired dragon name still appears in Elyndra’s greeting in the population source. Update it once the current dragon’s name is confirmed. |
| Integrated world regression | Recheck the Watchtower’s cold streaming time and run all seven current boss routes and the five shard gates together. |
