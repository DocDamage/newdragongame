# Scaleborn

Scaleborn is a third-person fantasy action adventure about Scarlett and her dragon, Onyx. Explore on foot, climb cliffs, swing across gaps, take flight, and dive beneath the surface. Scarlett can fight with blades, bows, firearms, and magic, or spend time fishing, farming, and building at home.

## The world

Pirate Beach is the starting area. A wreck and a ridge each hold a boss, Atlantis ruins lie off Pirate Bay, and a timber doorway near the start leads to Scarlett’s alchemist house. The house has a hearth for resting and resupply, berry planters, and two construction bays.

Beyond the coast, the world opens into Dragon Cave, a medieval keep, a desert pass, a village approach, and the volcanic region of VolcanoLand. The Roman Volcanic Temple is an authored dungeon off VolcanoLand. Its guards defend the route to a locked inner sanctum. Dragon Cave leads to the Dwarven Citadel, and the Medieval Kingdom leads to the Elven Winter Watchtower.

Scarlett begins with the hilt of Shattered Oath. Five shards lie behind boss encounters across the world. Collect all five to restore the sword. The [boss table](#siege-equipment-and-shattered-oath) shows which encounters guard a shard.

## Run the project

A playable checkout needs Unreal Engine 5.9, the project’s local `Content/` snapshot, and the external plugins listed in [`Scaleborn.uproject`](Scaleborn.uproject). The snapshot contains the assembled maps, character rigs, and generated assets. The repository carries the source, configuration, and import scripts. Vendor packs, source art, installed vendor plugins, and build outputs are restored locally.

Build the `ScalebornEditor` target, open `Scaleborn.uproject`, and open `/Game/Maps/PirateBeach/LV_PirateBeach` in the editor to play the world.

The locally tested CMC Plus version needs integer casts for an Unreal 5.9 log-format check. After installing it in the project’s `Plugins/` directory, run `python Scripts/patch_cmc_plus.py` before building.

`Scripts/` contains the project's import, build, map setup, and playtest tools. The Mixamo and mocap import scripts read the `new animations` folder next to the project directory. Run the Unreal asset scripts from the editor's Python environment.

## Marketplace packs and downloads

Acquire the packs through your own Fab library. Use Epic Games Launcher to download content or install engine plugins as directed by the listing. The weapon and boss import scripts expect `VaultCache/FabLibrary` two directories above the project. The Hyper importer also accepts `--vault` to point to a different `VaultCache` folder. [Epic’s Fab download and export instructions](https://dev.epicgames.com/documentation/fab/exporting-assets-from-fab-in-launcher)

The catalog covers packs identified in the project, the local import pipeline, and the current integration queue. Some of the listed dependencies are free. Each storefront gives the current price and available formats.

### Environments and effects

| Pack | Use or status |
| --- | --- |
| [Pirate Island](https://www.fab.com/listings/3074f764-da0c-4b18-8687-1c246fe361f4) | Pirate Beach and Pirate Bay environment assets |
| [Atlantis Ruins](https://www.fab.com/listings/7daaf336-d19a-4510-8151-92818bb48cf6) | Ruins off Pirate Bay |
| [Dragon Cave](https://www.fab.com/listings/a7000a7c-c5fe-45f3-b8df-3e85c576b6c1) | Cave dungeon and Demonic Spider arena |
| [Medieval Kingdom](https://www.fab.com/listings/42d4a792-2b66-423d-9b20-84d6b2c578d8) | Castle town and keep |
| [Native American Village](https://www.fab.com/listings/1f2589eb-6279-4991-a3c3-b593b77598f8) | Village region and Vaelith approach |
| [Modular Post Apocalyptic Desert Environment](https://www.fab.com/listings/be5ed72e-f542-41f4-b747-bdb343eef609) | Desert region and pass |
| [Volcano Land](https://www.fab.com/listings/16d3e88d-6e0c-44e1-9d5d-b421d3ff1ca1) | Volcanic region, temple approach, and Infernal Dragon Demon arena |
| [Fantasy Alchemist House Environment](https://www.fab.com/listings/19260bce-0be4-4aec-b011-a2e842ccc9a0) | Scarlett’s playable home |
| [Roman Volcanic Temple](https://www.fab.com/listings/5607bf58-41c0-4363-9ba2-676a4f86727c) | Playable temple dungeon |
| [Dwarven Citadel Megapack](https://www.fab.com/listings/836bcc0d-025f-437c-bc0c-42c8b644b0eb) | Playable dungeon off Dragon Cave |
| [Elven Winter Watchtower Environment](https://www.fab.com/listings/e93a90d1-9e74-4ca1-b757-1c08afc9469f) | Playable outpost off the Medieval Kingdom |
| [Modular Medieval Town, Docks](https://www.fab.com/listings/9bec871e-2d9b-4261-aa26-868d4300f81a) | Local environment asset library |
| [Nanite Foliage Vol1](https://www.fab.com/listings/166f44e3-a98e-499d-8e2e-99ca905a9798) | Vegetation |
| [Heat Haze Post Process](https://www.fab.com/listings/f8892564-3a68-4030-aea9-03e7aaaf5c10) | Heat distortion |
| [Procedural Sea Waves](https://www.fab.com/listings/2b11f781-970a-4c37-9ab2-90d16137555f) | Ocean surface |
| [Good SKY](https://www.fab.com/listings/6eb8de95-710e-45cf-a029-e48e709aef03), [Smoke Pack](https://www.fab.com/listings/646a9bf6-ee9c-49f9-b997-540a81207eea), [Wind VFX](https://www.fab.com/listings/9a43e3f8-1375-4dbc-b8c6-bfe10fe8a7cd), [Free Blood VFX](https://www.fab.com/listings/e91427a9-d3dd-448e-96ce-357a7c233107) | Sky, smoke, wind, and combat effects |

### Games By Hyper

| Pack | UE 5.9 status |
| --- | --- |
| [Hyper Building System v4](https://www.fab.com/listings/711b4825-55da-4f9a-a8bb-70b2b2fbb8fe) | Playable in Scarlett’s yard |
| [Hyper Farming System v4](https://www.fab.com/listings/d6034204-f415-4130-8743-888897a4ee17) | Playable at Scarlett’s home |
| [Hyper Lock and Lockpicking System v4](https://www.fab.com/listings/ed7c7d68-85bf-4269-82f5-6ffa172ac162) | Playable at the temple sanctum |
| [Hyper Actor Health System v4](https://www.fab.com/listings/aad34d8d-6ad7-4c64-b48b-6cea2548842a) | Standalone smoke test |
| [Hyper Cave Building Toolkit v4](https://www.fab.com/listings/746db2af-35ce-4b2c-8f21-8b780cfa4cc0) | Standalone smoke test |
| [Hyper Character Previewer v4](https://www.fab.com/listings/586deaea-be5d-4954-8eca-71231260df06) | Standalone smoke test |
| [Hyper Combat Framework v4](https://www.fab.com/listings/36478bd2-e827-4381-9b82-c3e20a3c59b0) | Standalone smoke test |
| [Hyper Footstep System v4](https://www.fab.com/listings/006d979f-317d-4296-b12b-37c4b63e7c1a) | Standalone smoke test |
| [Hyper Object Pooler v4](https://www.fab.com/listings/190185e3-c014-4fca-b64e-f0f3af85a7f5) | Standalone smoke test |

### Characters and animation

| Use | Packs |
| --- | --- |
| Scarlett and mounted movement | [F3 Warrior Girl Scarlett](https://www.fab.com/listings/fb427ff5-aefd-431c-b4cb-7fede3313fe4), [Dragon Ride Animation](https://www.fab.com/listings/ba0f80b2-036d-458a-b2c9-c8403f55f5bb) |
| Swords and hand-to-hand | [Close Combat Animation Bundle](https://www.fab.com/listings/36a976db-34aa-4b1e-b31a-b276dbbbe06e), [Dual Sword Kit](https://www.fab.com/listings/8e231044-e5e5-4585-b4df-d21b83b8ed80), [Motifect Martial Arts Motion Pack](https://motifect.itch.io/motifect-martial-arts-motion-pack) |
| Bow, spear, hammer, and magic | [BOW Animation Pack](https://www.fab.com/listings/1c108318-e577-4a67-9ab2-cc2b4464773c), [Mega Spear](https://www.fab.com/listings/a6f8de4a-b0a3-4b9b-8afc-bd6f1bf20bfa), [Giant Hammer Animations](https://www.fab.com/listings/1be590f1-320f-4ed1-aae6-5a32d334ad5f), [Psychokinesis Force](https://www.fab.com/listings/6a5e0c10-ddfe-4aa5-8fa9-11a049aaaf53) |
| Firearms | [Pistol and Rifle Locomotion Animations 1700](https://www.fab.com/listings/509f8c0a-3eb8-46cb-bda9-3cf1a48d6aa0) |
| Fishing, swimming, crawling, and field actions | [Fishing Animation Pack](https://www.fab.com/listings/94175c6d-3791-4a83-aefd-cd1da9adedb1), [Free Animation Library](https://www.fab.com/listings/481ef75b-892b-424f-a213-f1cc058c9c19), [Free Crawl Animation](https://www.fab.com/listings/4a257c13-e58d-4078-b431-d41eea9516c7), [Adobe Mixamo](https://www.mixamo.com/) |
| Local clothing pack | [12+ Cape And Cloaks Vol 02 + Metahuman Guide](https://www.fab.com/listings/3c833f8d-9079-4728-bae1-ea413c0eb801) |

The seven boss models use PolyReady’s free editions. The import scripts add the expanded animation sets used by the encounters. [Abyssal Empress](https://www.fab.com/listings/279e302c-0aa1-4872-aa33-6b67808cfa5e) · [Abyssal Reaper](https://www.fab.com/listings/3bc87444-d244-47c6-96d0-1528b3321214) · [Ammit](https://www.fab.com/listings/6ba4e46b-645f-4896-918d-96d8be1b8b79) · [Bloodfrost Revenant](https://www.fab.com/listings/b92dff36-567a-4f09-9726-688ed23267ab) · [Demonic Spider](https://www.fab.com/listings/6cd4cfee-3247-49e6-af10-9fadb0c7f0e4) · [Infernal Dragon Demon](https://www.fab.com/listings/03ec6f2b-9512-4cb3-831a-530271759649) · [Vaelith](https://www.fab.com/listings/f0c29993-736c-4339-a58d-978f3c553753)

### Weapons and equipment

| Equipment | Fab listings |
| --- | --- |
| Firearms and siege | [45-70 Lever Action Rifle](https://www.fab.com/listings/af0cc18d-6601-4d22-a102-b2a848169816), [Free Revolver / Handcanon](https://www.fab.com/listings/89f1b307-8675-4eef-b706-6718105468c4), [Ballista Mounted Crossbow](https://www.fab.com/listings/3dfd95d1-6f6f-4c06-a659-b2bd374b713a) |
| Greatswords | [Ashen Oath](https://www.fab.com/listings/202054ca-4eda-45be-914a-8e2d66a699eb), [Blackthorn](https://www.fab.com/listings/75af1412-95b6-4755-a1ca-eb3b70baefc1), [Cursed Dark Fantasy Greatsword](https://www.fab.com/listings/024b1a4a-ce92-4615-9667-44e475e6a382), [Violet Shadow](https://www.fab.com/listings/f5b4c1d5-89a9-4d2b-8a22-bce864e111b7) |
| Swords and katanas | [Shattered Oath](https://www.fab.com/listings/9a341477-f9e2-44d6-95be-e8752e93ba6c), [Excalibur](https://www.fab.com/listings/7f46f5fa-fb1e-4242-b5d7-5c673db6030c), [Cosmic Galaxy](https://www.fab.com/listings/624ee5c1-cab4-4f0e-8bdb-2efe605d738e), [Rosethorn](https://www.fab.com/listings/962bd99c-59d1-4c34-98b1-6afb44289774), [Sapphire Katana](https://www.fab.com/listings/f9e0ab3f-ee06-45d2-b5d2-9f821a620ebf), [Obsidian Fang](https://www.fab.com/listings/fe845797-9ac3-4432-9e4c-452b00e5bbde), [Kage Ryu](https://www.fab.com/listings/d9fb4aad-76ca-4721-b4bf-cc4439bea6d0) |
| Shields | [Kraken Shield](https://www.fab.com/listings/109902aa-1bc5-4069-aff9-c0828d7fbead), [Medieval Knight Shield](https://www.fab.com/listings/5c421f6b-0cbe-43b0-9fd3-5b38e6d262eb), [Stylized Royal Fantasy Shield](https://www.fab.com/listings/1859968c-6485-42f3-87e2-2ca588de96d5), [Blooming Eclipse](https://www.fab.com/listings/20e3ca55-d703-4717-a9bb-c04024acdb1f) |
| Daggers and axes | [Dark Fantasy Curved Dagger](https://www.fab.com/listings/ee068a21-58b1-4815-a0b7-7dfe33472737), [Atris Axes](https://www.fab.com/listings/3905779c-7035-4a17-a28d-9d215336ea53) |
| Staffs and hammers | [RPG Magic Staff Pack](https://www.fab.com/listings/4ec48834-0b5e-4817-865e-0160950900b7), [Arcanexus Staff](https://www.fab.com/listings/364f1d9e-1d3a-49d4-8578-54847ae7c9fe), [Ruinbreaker Hammer](https://www.fab.com/listings/eab00515-e130-4e22-b23e-b7d709fca8bc), [Forged Disc Maul](https://www.fab.com/listings/4f4859b7-b1fa-48d2-80c8-63bb9554b5d1) |

### Other gameplay packs and plugins

| Use | Sources |
| --- | --- |
| Movement, rope physics, and interaction | [CMC Plus](https://www.fab.com/listings/4c57a41f-4446-4299-b22f-e24d5ad5c138), [Dynamic Rope](https://www.fab.com/listings/17f62a8f-387b-48b0-9198-af7273dc3733), [Advanced Interaction System](https://www.fab.com/listings/7ff75833-1c75-45c8-99d2-bf05646b81c4), [Velocity Reflect Launch System](https://www.fab.com/listings/621cba9c-2d6c-4158-915a-b11b6dc31d7a) |
| Combat support | [Advanced Lock-on System](https://www.fab.com/listings/64d7a427-0ef8-4024-9fb8-d883975fa2b1), [Handy Action Base via Handy Combat Framework](https://www.fab.com/listings/f7d85aaa-09c6-49dd-97d7-299e384ba101), [RPG/Soulslike Stats System](https://www.fab.com/listings/924bce12-5249-4e27-83b2-cb7369859758) |
| UI and feedback | [Easy Display Custom Notification Widget](https://www.fab.com/listings/9283989c-bd26-4f2b-913b-2570300f1b4f), [Solid Compass and Ping System](https://www.fab.com/listings/e1802b21-e2e2-4fd5-b0c6-3f95c1704b2a), [Radial Weapon Wheel](https://www.fab.com/listings/cd303657-74a6-48b8-9087-40969be0598d), [Screen Damage Indicator](https://www.fab.com/listings/eabd932e-a6e9-45aa-a93a-78a77f492709), [Footstep Kit Lite](https://www.fab.com/listings/a590fe62-bbb6-4ee6-9bde-971ca77589df) |
| Cloth and secondary motion | [Kawaii Physics](https://www.fab.com/listings/f870c07e-0a02-4a78-a888-e52a22794572), [Cloth Setup Kit](https://www.fab.com/listings/ba124e92-3dc5-4bcc-ac2f-8a2de165b248) (optional) |
| Fish movement | [Simple Fish Movement Template](https://www.fab.com/listings/f6ea4830-16b9-48ea-ae09-9510cb637d87) |

Restore the dragon animation rig under `Content/Dragon/` and the prepared fish meshes under `SourceArt/Fish/` from the local project backup. The exact storefront listings for those source assets are unconfirmed.

## Scarlett loadout dependencies

Restore the base project content before importing the new loadouts. Run Blender from the Unreal project directory with Scripts/prepare_rider_loadout.py, then run Scripts/import_rider_loadout.py and Scripts/import_firearm_locomotion.py in Unreal's editor Python environment. The scripts use the downloaded Fab packs under VaultCache/FabLibrary two directories above the project.

The checked-in weapon animation catalog stores references to the locally retargeted clips. The original dairy cow mesh and its materials ship with this checkout.

Run `Scripts/import_mixamo_animations.py` to import the supplied Mixamo packs and loose FBXs onto Scarlett. Run `Scripts/build_mixamo_traversal.py` afterward to fit the ledge and rope clips to the in-game grips.

Use **E** near a wall to take cover, **A/D** to slide along it, **W** to peek, and **E/Q** to leave. Hold **Ctrl** for low cover. **E** also offers context-specific paired actions against hostile sentries in reach. Use **Q** to disengage, or **E** to release a restrained sentry. With weapons stowed, **Shift+Q** from a standstill plays the short flip evade.

Press **M** with weapons stowed to cycle the default style, Boxing, and Capoeira. In Boxing, **A/D+Q** performs a medium sidestep. Hold **Left Ctrl** for a short step or **Left Shift** for a long step. In Capoeira, movement uses ginga footwork, left click chains directional kicks, **V** performs a finisher, **Q** evades, and **9** cycles celebration routines. Crouch in front of a sentry and press **E** to use the flying shoulder throw.

Face out from a ledge and press **Left Ctrl+Z** to climb down to a reachable lower surface. Hold a staff or **Left Ctrl** when pressing **G** to use the new casting startup for the ground spell.

### Chain knives

Press **Shift+Backslash** to equip chain knives. Left click starts an eight-move neutral combo or a directional combo with movement input. **Left Alt** performs a heavy attack or a spiral finisher late in a combo. Use **V** for a rising or low paired strike, **Q** to dodge, and right click to guard or parry. Sprint into an attack to cast both chains forward. Attack in the air for aerial swings or press **V** for a diving strike. The chains extend at each hand's contact point, stop at solid cover, and retract on recovery.

Aim at an eligible enemy within 4.8 meters and press **E** to catch and pull them in. During the pull or hold, left click to slam or press **V** to throw. Hold **A** or **D** with **V** for a side throw. Press **E** again to release, or **Q** to cancel. Sentries and supported regional humanoids have their own pull, hold, slam, throw, and release reactions.

Run `Scripts/prepare_throwing_weapons.py` and `Scripts/prepare_chain_knife.py` in Blender from the Unreal project directory. The blade script takes `obj_fbx.zip` and its `texturas_extracted` folder from the local chain-knife pack. Run `Scripts/import_rider_loadout.py` in Unreal Editor to import both the blade and the chain links. Run `Scripts/import_mixamo_animations.py` before `Scripts/build_chain_knives.py` to bake Scarlett's chain-knife animations and the matching reactions for installed regional enemy rigs.

## Siege equipment and Shattered Oath

Run Scripts/prepare_siege_equipment.py in Blender from the project directory, then rerun Scripts/import_rider_loadout.py and Scripts/import_firearm_locomotion.py in Unreal. Use the downloaded weapon, ballista, and firearm-motion packs from the local Fab cache.

Use Hyphen to equip the dagger, Slash for staffs, and Zero for hammers. Use 4 to cycle dagger or staff models. With a hammer equipped, Shift+4 cycles hammer models and 4 cycles attack animations.

Scarlett starts with the Shattered Oath hilt. Equip it with O. The fifth shard restores the sword, and the game saves quest progress in the local Shattered Oath save slot.

The gate stays sealed until its world boss is defeated. Each boss has at least 49 clips, with 52 each for the Abyssal Reaper, Vaelith, and the Infernal Dragon Demon. The bosses challenge Scarlett when she approaches, taunt after she evades their attacks, and gesture through new lines when they enrage. The Demonic Spider communicates through body language and captions.

Four-hit combos have a separate ground warning for each hit. After enrage, each boss adds a phase-only strike and can unleash a two-stage super at low health. Long recoveries give Scarlett a chance to punish the combo or super. The Abyssal Reaper, Vaelith, and the Infernal Dragon Demon can also take off, dive into a marked landing zone, and recover on the ground if the arena gives them a clear flight path.

| Boss | Encounter | Shattered Oath gate |
| --- | --- | --- |
| Abyssal Reaper | Pirate Beach wreck | Oath.Wreck |
| Demonic Spider | Dragon Cave | Oath.Cave |
| Bloodfrost Revenant | Medieval Kingdom keep | Oath.Keep |
| Ammit’s Bloodline | Desert pass | Oath.Desert |
| Infernal Dragon Demon | VolcanoLand | Oath.Volcano |
| Abyssal Empress | Pirate Beach ridge | Optional encounter |
| Vaelith, Celestial Sentinel | Village approach | Optional encounter |

Run `Scripts/prepare_boss_animations.py` in Blender from the project directory with the seven original Fab packs in the local cache. Run `Scripts/import_boss_animations.py` in Unreal’s editor Python environment to create the boss meshes, materials, and animations.

Set `SCALEBORN_BOSS_NEW_CLIPS_ONLY=1` for both scripts to update the latest animation set on already imported boss rigs. Set `SCALEBORN_BOSS_TEST_EXTENDED=1` when running `Scripts/test_world_bosses.py` to exercise the new encounter sequences in Play In Editor.

## Scarlett’s home and Roman Volcanic Temple

Use **E** at the timber doorway near the Pirate Beach start to enter Scarlett’s home. Use **E** at the Hyper Farming planters to plant, water, and harvest strawberries or blackberries. Use **E** near the hearth to rest and resupply. Use the porch doorway to return to Pirate Beach.

The two construction bays in the yard use Hyper Building. Use **Shift+E** to select a growing plot, timber foundation, or timber railing. Press **E** to place or rotate the piece, and **Ctrl+E** to dismantle it.

Use **E** at the Roman stone doorway in VolcanoLand to enter the temple. Defeat the shield guard and archer, then press **E** at the sanctum seal to start Hyper Lockpicking. Move the mouse to position the pick, hold **Left Mouse Button** to turn the lock, or press **Esc** to cancel. Return to VolcanoLand through the vestibule.

Run `python Scripts/import_hyper_locations.py` with the three Hyper packs in the local VaultCache. After building the Scaleborn editor target, run `Scripts/setup_hyper_location_data.py` followed by `Scripts/setup_fab_locations.py` in Unreal’s editor Python environment. The original `Alchemy_Hut` and `Volcanic_temple` directories must be in `Content/`. Run `Scripts/test_fab_locations.py` in a dedicated UnrealEditor-Cmd session to exercise the two locations.

## Dwarven Citadel and Elven Winter Watchtower

Use **E** at the Dwarven Citadel arch in Dragon Cave. Cross the chasm bridge and defeat the shield guard, bridgehead archer, and treasury charger to open the treasury. The arrival hall has the return to Dragon Cave.

Use **E** at the Elven Winter Watchtower arch in the Medieval Kingdom. The approach leads into the tower and up both spiral stair flights. Scarlett switches between ascending and descending animations automatically. Hold **Left Shift** for the faster stair animations. Clear the courtyard and tower guards to open the outlook balcony. The courtyard has the return to the Medieval Kingdom. Both sites have a resupply hearth beyond the encounter gate.

With both packs downloaded through Fab, run `Scripts/install_fab_outposts.ps1` with the VaultCache folder, then run `Scripts/setup_fab_outposts.py` in Unreal Editor to build the two gameplay levels. The installer preserves the original content paths and external actor packages. Run `Scripts/test_fab_outposts.py` in UnrealEditor-Cmd to exercise both routes in PIE.

## Villagers and regional enemies

The villager and enemy archives populate Pirate Beach, the village, the keep, the desert, Dragon Cave, and VolcanoLand. Residents notice Scarlett, change gestures on successive **E** or **Y** interactions, and say farewell when she leaves a conversation. They alternate ambient activities while idle. Enemies brace before stronger strikes, sidestep during recovery when there’s room, and vary their reactions and falls with the direction of the hit.

Keep `Fantasy_Villagers_And_NPCs_20_GLB.zip` and `RPG_Enemies_Vol2_29_GLB.zip` beside the project folder, or point `SCALEBORN_CHARACTER_ARCHIVES` to their directory. Run `python Scripts/prepare_world_population.py` with NumPy installed to prepare the GLBs and generate missing rigs. Run `Scripts/import_world_population.py` and then `Scripts/build_population_animations.py` in Unreal’s editor Python environment. The models, skeletons, and clips go under `Content/Scaleborn/World/Population/`. Run `Scripts/test_world_population.py` in UnrealEditor-Cmd to check placement and gameplay in PIE.

The guards and townsfolk use retargeted Bitpart fidgets, and suitable villagers use Bitpart weeding and dance sequences. Download the pack through Fab and run `Scripts/build_bitpart_population.ps1` after importing the population. Set `SCALEBORN_BITPART_CONTENT` if the downloaded pack’s `Content` directory is outside the default Epic VaultCache. The build script resolves the source skeleton through the installed UE5 mannequin and writes animation sequences for Scaleborn’s existing residents. [Bitpart Medieval Archetypes on Fab](https://www.fab.com/listings/ba2be968-a246-4b58-83bd-778505862315)
