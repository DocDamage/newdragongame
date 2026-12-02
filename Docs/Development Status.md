# Scaleborn Development Status

The [README](../README.md) is the player guide and setup reference. This page records what is in the game, what has been exercised in Unreal Engine 5.9, and what remains. The project’s maps, vendor content, and generated assets depend on the local content snapshot.

The [implementation checkpoint](Implementation%20Checkpoint.md) records completed work and the remaining acceptance gates across all four plans. The [master fix issue register](Master%20Fix%20Status.md) tracks individual repairs. See the [progress snapshot policy](Progress%20Snapshot.md) for save ownership and migration, and [ground locomotion dependencies](Locomotion/Dependencies.md) for the flagged animation pilot.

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
| Southeast Coast | Five Fab packs form a harbor with a walkable pier and inn, a two-round Gladiator Arena, a roadside fortress, the Messenger Shrine and overlook, and a cursed village and cemetery. [Southeast Coast](Southeast%20Region%20Plan.md) |
| Northeast Reach | Six Fab packs form the Viking harbor, churchyard, Bone Temple, Castle of Eternal Mist, Hidden Tomb, and CryptForge. Both dungeons have their own guard encounters, inner gates, and return routes. [Northeast Reach](Northeast%20Region.md) |
| World population | Villager and enemy models from the two GLB archives, generated rigs for models that needed them, resident greetings and ambient actions, and role-based attack, dodge, hit, and fall variations. Suitable residents use retargeted Bitpart fidgets, weeding, and dancing. |
| Build and assets | Fixed rider C++ helper collisions in Unreal’s unity build. The README retains the UE 5.9 CMC Plus patch, vendor and source dependencies, and import and regeneration steps. |

Scarlett’s twin handguns include independent rounds, alternating shots, reloads, and a simultaneous volley. The twin daggers have their own light and heavy chains and double stab. Both shuriken models use the same throw and projectile system, and the Royal Guard’s Golden Axe uses the axe moveset.

## Existing verification

These historical local runs used earlier project states. `Saved/` is generated on each machine. The linked scripts can recreate the relevant scenarios.

| Area | Evidence and coverage |
| --- | --- |
| Rider, new dragon, and mounted movement | `Saved/paragon_expansion_playtest.json` passed its replacement-dragon, rider technique, sentry, traversal, and aerial-dismount checks. `Saved/Review/dismount/dismount_log.json` records mount, both ground dismount sides, and an aerial dismount. Earlier swims in `Saved/Review/dragonswim/` reached the surface on rise. The v6 deep-dive recording captured upward movement and ended before the dragon reached the surface. [Dragon swim recorder](../Scripts/record_dragon_swim_v6.py) |
| Mixamo in the field | `Saved/mixamo_field_playtest.json` passed catalog, combat, evasion, cover, paired-action, field-work, new-motion, and reaction checks. The catalog includes clips that remain previews, including the two `Being_Carried` variants. [Mixamo field test](../Scripts/test_mixamo_field_actions.py) |
| Twin weapons, shuriken, and axes | `Saved/dual_wield_playtest.json` passed alternating handgun shots, the advancing volley, the two-stage reload, and the daggers’ six-move combo, parry, and riposte. `Saved/thrown_weapon_playtest.json` confirmed that both shuriken hit and that the equipped Royal Guard axe performed its strike and dealt damage. The same run passed the chain attack and grapple regression checks. [Dual-wield test](../Scripts/test_dual_wield.py) · [Thrown weapons test](../Scripts/test_thrown_weapons.py) |
| Bosses and Shattered Oath | Saved world-boss runs contain passing results for all seven bosses across separate scenarios, with failures in some earlier grouped runs. The Shattered Oath report passed the shard-to-restored-sword path. [Boss encounter test](../Scripts/test_world_bosses.py) · [Siege and Shattered Oath test](../Scripts/test_siege_and_oath.py) |
| Home, temple, Citadel, and Watchtower | The home and temple reports passed. Citadel passed its route in the combined outpost run. Watchtower passed its separate route, including both stair flights and the gate, hearth, and exit, after the combined run timed out while streaming it. [Home and temple test](../Scripts/test_fab_locations.py) · [Outpost test](../Scripts/test_fab_outposts.py) |
| World population | Passing region-group runs cover Pirate Beach, the Native American Village, the desert, VolcanoLand, and Dragon Cave. An older broad run reported a Pirate Beach spawn-count failure. The separate Pirate Beach run and a subsequent grouped run passed. [Population test](../Scripts/test_world_population.py) |
| Southeast Coast | The rendered dragon round trip reached both beaches with landings and dismounts. Combat playtests covered both arena rounds, the reward hearth, and the fortress, village, and cemetery fights, with foot routes through the port and mountain pass. [Flight test](../Scripts/test_southeast_flight.py) · [Coast combat test](../Scripts/test_southeast_coast.py) |
| Northeast Reach | UE 5.9 playtests passed the mounted crossing, touchdown and dismount, six landmark and 128 road collision checks, pier and village walking, all three hearths restoring health, both dungeon entrances, encounter gates and exits, and island unloading. [Northeast Reach test](../Scripts/test_northeast_reach.py) |

## Remaining work

| Item | Status and remaining work |
| --- | --- |
| Fatal executions | The design covers automatic lethal and prompted finishers, synchronized victim motions, and a close-up impact camera. Build the shared system, source or make the katana pairs, extend coverage to population enemies, and test the boss final-hit camera. [Fatal Executions Plan](Fatal%20Executions%20Plan.md) |
| Remaining Hyper packs | Health, Cave Building Toolkit, Character Previewer, Combat Framework, Footstep System, and Object Pooler have standalone smoke-test coverage. Identify which pieces improve or extend existing gameplay, then integrate and test those uses in Scaleborn. |
| Animation coverage | Audit the selector against playable entry points after each new import, with particular attention to preview-only or paired clips that need another character or mechanic. |
| Dragon verification and text | Run a current end-to-end mounted dive, full resurfacing, water takeoff, and shore exit on the replacement dragon. The retired dragon name still appears in Elyndra’s greeting in the population source. Update it once the current dragon’s name is confirmed. |
| Integrated world regression | Recheck the Watchtower’s cold streaming time and run all seven current boss routes and the five shard gates together. |
