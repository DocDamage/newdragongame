# Scaleborn

Scaleborn is a third-person fantasy action adventure about Scarlett and her dragon. Explore on foot, climb cliffs, swing across gaps, take flight, and dive beneath the surface. Scarlett can fight with blades, bows, firearms, and magic, or spend time fishing, farming, and building at home.

[Scarlett’s controls](#play-as-scarlett) · [Dragon controls](#ride-the-dragon) · [Run the project](#run-the-project) · [Development status](Docs/Development%20Status.md)

## The world

Pirate Beach is the starting area. A wreck and a ridge each hold a boss, Atlantis ruins lie off Pirate Bay, and a timber doorway near the start leads to Scarlett’s alchemist house. The house has a hearth for resting and resupply, berry planters, and two construction bays.

Beyond the coast, the world opens into Dragon Cave, a medieval keep, a desert pass, a village approach, and the volcanic region of VolcanoLand. The Roman Volcanic Temple is an authored dungeon off VolcanoLand. Its guards defend the route to a locked inner sanctum. Dragon Cave leads to the Dwarven Citadel, and the Medieval Kingdom leads to the Elven Winter Watchtower.

Far southeast of Pirate Bay, the Southeast Coast begins at a harbor with a walkable pier and inn. The Gladiator Arena runs a two-round trial outside town. The inland road crosses a guarded fortress, climbs to the Messenger Shrine and overlook, then descends into the cursed village and cemetery. [Southeast Coast route and setup](Docs/Southeast%20Region%20Plan.md)

Far northeast of Pirate Bay, Northeast Reach has a Viking harbor, a churchyard, the Bone Temple, and the Castle of Eternal Mist. Scarlett can enter two guarded dungeons, the Hidden Tomb and CryptForge. [Northeast Reach route and setup](Docs/Northeast%20Region.md)

Scarlett begins with the hilt of Shattered Oath in her inventory's Story Items slot. Five shards lie behind boss encounters across the world. Collect all five to restore and unlock the sword. The [boss table](#siege-equipment-and-shattered-oath) shows which encounters guard a shard.

## Play as Scarlett

### Movement and traversal

| Action | Controls |
| --- | --- |
| Move, jump, and swim | **WASD** or left stick to move, mouse or right stick to look, **Space / gamepad A** to jump. Enter the water to swim. |
| Sprint, sneak, crawl, and skip | Hold **Left Shift** to sprint, or double-tap and hold it for Run Like Hell. Hold **Left Ctrl** to sneak, press **X** to toggle crawling, or hold **Right Shift+W** to skip. When aiming at a grapple point, **X** can grapple to it. |
| Vault, mantle, and climb | Press **Z / L3** near a valid obstacle, ledge, or rope. On a ledge, **A/D** shimmies, **A/D+Space** hops sideways, **W / Space** climbs, and **S / Q** drops. Face out and press **Left Ctrl+Z** to climb down to a reachable lower surface. |
| Swing on a rope | **W/S** pumps the swing, **Space** jumps off, and **Q** lets go. |
| Take stairs | Walk up or down to trigger the matching stair animation. Hold **Left Shift** for the faster versions. |
| Dodge and recover | **Q / LB** evades or rolls. From a standstill with weapons stowed, **Left Shift+Q** flips. Add **A/D** for a cartwheel or **W** for a parkour roll. In the default stance, **Left Ctrl+Q** with **A/D** side-skips. Time **Q / LB** near touchdown to roll out of a fall. Attack during the early knockdown window for a ground counter. |
| Jump from the dragon | Press **E / gamepad Y** in flight. While falling, **Q / LB** rolls, **Space / gamepad A** flips, **C / R3** dives, **Shift+C** uses the shield dive, **H** casts an air brake, and **5** flourishes. Press **E / gamepad Y** again to call the airborne dragon back for a catch. |

### Combat and equipment

Use **left click / gamepad X or RT** to attack, **V / gamepad B** to kick or use the equipped weapon’s secondary move, and **right click / LT** to guard or aim. Time a guard to parry. **Left Alt** performs a weapon-specific heavy move or charges the bow. Direction, sprinting, and being airborne change the available attacks. Click the mouse wheel to lock on and use **[** or **]** to switch targets.

| Loadout | Equip or stow | In play |
| --- | --- | --- |
| Unarmed | Stow weapons, then press **M** to cycle Default, Boxing, and Capoeira | Default uses punches, kicks, and evasions. Boxing has **A/D+Q** sidesteps, with **Left Ctrl** for the short step and **Left Shift** for the long step. Capoeira adds ginga footwork, directional kicks on left click, a **V** finisher, **Q** esquivas, and **9** to cycle celebration routines. |
| Katana and paired blades | **R / RB** | Draw or stow both blades. Press during an unarmed punch chain to draw a single blade into the next hit, or use a kick chain to draw both. Drawn blades have their own directional, aerial, and sprint attacks. |
| Spear and staff | **1** for spear, **/** for staff | Polearm thrusts and sweeps, staff melee, and a staff casting stance. **Caps Lock** changes spear grip, with **Shift** to cycle back. **4** cycles staff models. |
| Axe, hammer, and greatsword | **2 / D-pad Left** for axe, **0** for hammer, **=** for greatsword | Heavy strikes, directional chains, and loadout-specific attacks. **4** cycles axe or greatsword models, or hammer attacks while a hammer is held. **Shift+4** changes hammer models. |
| Dagger, sword and shield, and torch | **-** for dagger, **]** for sword and shield, **L** for torch | Dagger combos and rear assassinations, sword-and-shield guarding, bash and dive attacks, and a torch for light. **4** changes equipped blade models, and **Shift+4** changes shields. |
| Bow | **3 / D-pad Up** | Draw, aim, and fire on foot or from the saddle. Hold and release **Left Alt** to charge a shot on foot. **4** changes bow models. |
| Pistol and rifle | **Comma** for pistol, **Period** for rifle | Aim with right click, shoot with left click, and reload with **R / RB**. Firearms have equipped, aimed, and crouched locomotion, cover shooting, recoil, and reload animations. |
| Chain knives | **Shift+Backslash** | Left click for an eight-move neutral chain or add movement for a directional combo. **Left Alt** uses a heavy strike or late-combo spiral finisher. **V** adds rising and low strikes. Sprint into an attack to cast both chains forward. Attack in the air for swings or use **V** for a diving strike. Solid cover stops the chains. |
| Shattered Oath | **O** | Equip the restored sword after collecting all five boss shards. |
| Pause | **Esc** / **F4** / **Menu** | Resume, save or load the current slot, or view inventory and Story Items. Use **F4** in Play In Editor. |
| Rider appearance | Pause → **Rider Appearance** | Preview Scarlett’s outfit, hairstyle, and cape. Use **Custom…** to pick an outfit, hair, or cape color or enter a six-digit hex code. **Done** keeps the preview edit and **Apply** saves the look across sessions. |
| Saved looks | **Rider Appearance** → **Saved Looks** | Name the look in the preview and choose **Save Look**. Select a saved look to preview it, then choose **Apply** to wear it. To replace a saved look, enter its name and choose **Update Look**. |

Press **E / gamepad Y** near a suitable wall for cover. **A/D** slides along it, **W** peeks, **Left Ctrl** lowers the stance, and **E / Q** leaves. Near a sentry, the same interaction can start a takedown, shield slam, crouching throw, rear subdue, dagger assassination, or firearm hostage hold, depending on the approach and loadout. Crouch in front of a sentry in Capoeira for the flying shoulder throw. **E** releases a restrained target and **Q** disengages.

With chain knives equipped, aim at an eligible enemy within **4.8 m** and press **E** to catch and pull them in. Left click slams them, **V** throws them forward, **A/D+V** throws them sideways, **E** releases them, and **Q** cancels. Sentries and supported regional humanoids play their own synced reactions.

### Weapon wheel and paired combat

| Action | Controls |
| --- | --- |
| Weapon wheel | Hold **F4 / gamepad Menu**, point with the mouse or stick, and release to equip. Select **Next set** and reopen the wheel to browse the other weapons. |
| Crowd spin | With twin katanas drawn, press **V / B** without a movement direction. |
| Heavy sword sweep | Press **Left Alt** with the greatsword or single katana drawn on the ground. |
| Dash slash | With twin katanas drawn, sprint forward and press **left click / X or RT**. |
| Unarmed takedown or tackle | Face a sentry and press **E / Y**. Approach angle and movement speed select the takedown. Sprinting into range selects a running tackle. |
| Unarmed shove | Face a nearby sentry and press **Alt+V / LT+B**. |

Scarlett's weapon wheel reads equipped and carried weapons from Advanced Inventory System. Milking a cow adds milk to the same inventory. Inventory changes and weapon selection autosave to the existing Scaleborn progress slot, which the game loads at startup. Open the pause menu and choose **Save Game** or **Load Game** to use that slot during play. Reload while Scarlett is on foot and idle. The next wheel opening highlights the restored weapon on its page.

### Navigation, rope, and dialogue

- Open the world map with **; / gamepad View**. Right-click a point, or press **A** to mark the map center. The waypoint appears on the map and on the Solid Compass. Mark the same point again to clear it.
- Aim and press **Insert** to throw or retrieve the Dynamic Rope. Hold **Delete** to pull when the rope wraps a target.
- Press **E / Y** near a resident to open Cometforge dialogue. Residents use their own identity and the bundled on-device model.
- The `ScalebornStorm 1` console command forms a volumetric storm over the player's current location. Use `ScalebornStorm 0` to dissipate it. The same control is available to Blueprint weather events.

### Fatal executions

- **LMB / gamepad X or RT** can trigger a paired execution when a strike would kill a compatible enemy. Automatic executions share a 20-second cooldown and are less frequent when other enemies are close.
- Press **E / gamepad Y** when **Execute** appears on a staggered enemy or one at 25% health or below. Some moves require a rear approach. **M** cycles Default, Boxing, and Capoeira.
- A boss's final hit can start a camera-only shot. Use the console command `ScalebornKillCam 0` to turn off the camera and slow motion, or `ScalebornKillCam 1` to enable them. The selection is saved in your game user settings.

`Scripts/build_executions.py` generates `DA_ScarlettExecutions` and its rider animation library in Unreal Editor 5.9. It builds against the local Mixamo, RamsterZ, and Free Animation Library clips. The first catalogue covers Default, Boxing, and Capoeira against sentries and compatible upright population rigs. Katana entries require paired sword clips. Register clips directly in the data asset or pass a JSON manifest through `SCALEBORN_EXECUTION_FBX`. The manifest accepts local FBXs and installed Unreal animation asset paths.

`Scripts/test_executions.py` checks the catalogue, defeat rewards, live triggers, camera cleanup, and the mounted and swimming restrictions in Pirate Beach PIE. With a front-facing auto entry available for either katana style, the playtest also checks that a lethal attack triggers it. Run with `SCALEBORN_CAPTURE_EXECUTIONS=1` and a rendering RHI to export kill-cam frames and eight angles of the impact pose.

### Twin weapons and shuriken

| Loadout | Equip or stow | In play |
| --- | --- | --- |
| Twin handguns | **Shift+Comma** | Left click alternates hands. Hold right click to aim, press **Left Alt** to fire both, and press **R** to reload. Move forward during the volley for the advancing shot. The HUD tracks each gun’s rounds. |
| Twin daggers | **Shift+-** | Left click chains strikes, movement changes the chain, **Left Alt** uses heavy attacks, and **V** performs the double stab and flourish. Right click guards or parries, **Q** dodges, and **4** cycles models. |
| Shuriken | **Backslash** | Aim with the camera and left click to throw. Press **4** to switch between Leaf Blade and Serrated shuriken. |

The Royal Guard’s Golden Axe is in the axe model cycle. See the [development status](Docs/Development%20Status.md) for weapon playtest coverage.

### Magic, exploration, and everyday actions

| Action | Controls |
| --- | --- |
| Cast and hover | Hold and release **G** for the ground spell or **H** for hover magic. Press **G** with a staff equipped or while holding **Left Ctrl** for the alternate casting startup. |
| Use special techniques | **J** channels a portal, **K** wards the nearby dragon, **N** casts a distraction, **P** plants or recalls a sword, and **Y** marks and strikes. **T** throws or catches a compatible sword. Hold **M** to move a suitable physics prop with psychokinesis. |
| Call the dragon and gesture | **B** recalls the dragon to a captured roost. **I** uses a crew gesture. **F5** meditates, **F6** waits, and **F7** signals quietly. **6** flourishes drawn blades, **7** balances with the bow, **8** salutes, and **9** celebrates. |
| Use objects and talk | **E / gamepad Y** handles nearby interactions such as doors, levers, villagers, crops, and ready objects. Pick up and place crates with the interaction key or throw a carried crate with left click. |
| Fish | Use **F / D-pad Down** at the water. Use the same input to cast and reel when the bite prompt appears. **Q** packs up the rod. |
| Milk and haul supplies | Stow weapons and use **E** at a cow to milk it. Press **E** with a crate at an empty wheelbarrow to load it. Press **E** to start pushing or to park it, and left click while pushing to dump the load. |
| Farm, build, and pick locks | Plant, water, harvest, build, rest, and resupply at Scarlett’s home. Pick the inner sanctum lock at the Roman Volcanic Temple. See [location controls](#scarletts-home-and-roman-volcanic-temple). |
| Rest, advance, and recover | **U** warms up at camp and **Shift+U** rests. **Tab** opens stats, **Page Up / Page Down** select an attribute, and **Enter** upgrades it. Scarlett has hit, knockdown, recovery, and defeat states and can respawn after defeat. |

### Single-katana moves

| Move | Controls |
| --- | --- |
| Aerial Combo | Attack in midair with **left click / X or RT** for two strikes. |
| Ground Pound | Press **Left Alt**, **C**, or **click the right stick** in midair. The hit lands when Scarlett touches down. |
| Inward Parry | Time **right click / LT** just before a frontal hit. |
| Low Parry | Hold **Left Ctrl** or **back** while timing the same guard. |
| Seated Sword Rest | Press **F6** on foot with one katana drawn. Press **F6** again or move to stand. |

### Animation preview

**F2** opens Scarlett’s animation browser and **F3** replays the selected clip. **F8 / F9** cycle weapon animation groups and clips. **Ctrl+F8 / Ctrl+F9** do the same for Mixamo, and **F10** plays or stops the Mixamo selection. Hold **Shift** to cycle backward. Gameplay actions use clips when the matching move, interaction, or movement state occurs. The browser also contains preview-only clips.

Select `RisingSlash` and click **Use in gameplay** to assign it to the single-katana ground attack. `Scripts/import_katana_animations.py` imports and prepares the katana takes from `new animations/katana animations` in Unreal Editor. `Scripts/test_katana_moveset.py` tests the moves in PIE.

## Ride the dragon

Pirate Beach places the playable dragon from the project’s `BP_DragonCharacter` Blueprint. Press **E / gamepad Y** to mount from land or water. A running approach can use the running mount. Press the same key to dismount, or hold **Left Ctrl** while pressing **E** for a grounded neck slide when there is clearance. Scarlett can use her bow or mounted melee from the saddle.

### Ground, air, and water

| Action | Controls |
| --- | --- |
| Walk, stalk, back away, or charge | Steer with movement controls. Hold **Left Ctrl** to stalk, add **S** to back up while facing forward, or press **Left Shift** while moving to charge. |
| Take off and land | **Space / gamepad A** takes off from land or the surface. A suitable ledge gives a cliff launch. Fly down toward terrain for a normal, hard, or dive landing, or toward water to skim or enter a swim. Approach speed and angle affect the transition. |
| Climb, dive, boost, and hover | **Space / gamepad A** climbs in flight. **Left Ctrl / C / RB** descends or dives. Hold **Left Shift** to boost or **Tab** to brake. Ease off to hover, then steer to strafe. Turns bank, and flying level can transition into a glide. At altitude, a dive can become a high-speed stoop. |
| Fly aerobatics | **B / D-pad Up** loops, **1 / D-pad Left** aileron-rolls, **2 / D-pad Right** barrel-rolls, **3** performs an Immelmann, **4** performs a Split-S, and **5** performs a hammerhead, with room to complete the move. Double-tap **A/D** for a hard roll at speed or press **O** to evade. |
| Swim, dive, and rise | Steer with movement controls. Hold **Left Ctrl / C / RB** to dive and **Space / gamepad A** to rise. Underwater, **Tab** brakes, **Tab+A/D** pivots, and **Z** catches a nearby fish. Surface before taking off, or approach a walkable bank to return to land. |
| Grab and carry with talons | In flight and in reach, **T / L3** grabs a small object or character below the dragon. Press again to drop from a hover or fling while flying. |

### Dragon combat and behavior

| Action | Controls |
| --- | --- |
| Ground melee | Tap **Z** for bites and tap again for a follow-up, or hold for a heavy bite. **J** claws, **K** tail-whips, **[** stomps, and **]** uses a wing buffet. **P** pounces and pins, **L** leaps, and **O** dodges. |
| Fire breath and fireballs | Hold **G** to breathe fire on the ground or in flight. **Left Shift+G** sweeps the flame on the ground. Press **N** for a fireball. In flight, **gamepad B** also breathes fire. |
| Aerial melee and roar | **Z** bites in flight, **J** claws from a hover, and **Y** roars. On the ground, tap **Y** to roar, hold it for a rage roar, or use **U** to taunt. |
| Defend and recover | Hold **I** for a wing shield on the ground. Hits can cause directional reactions, staggering, knockdown, or a downed state followed by recovery. |
| Rest and interact | On the ground, **M** lies down or wakes, **Comma** bows, **Period** nuzzles, **/** shows a happy reaction, and **Apostrophe** eats or drinks according to what is ahead. The dragon also uses automatic idle, rider-check, and landing reactions. |

## Run the project

A playable checkout needs Unreal Engine 5.9, the project’s local `Content/` snapshot, and the external plugins listed in [`Scaleborn.uproject`](Scaleborn.uproject). The snapshot contains the assembled maps, character rigs, and generated assets. The repository carries the source, configuration, and import scripts. Vendor packs, source art, installed vendor plugins, and build outputs are restored locally.

The seven Fab integrations use project-local plugins. Advanced Inventory System, Cometforge NPC, and Volumetric Super Storm were installed from Fab's UE 5.8 packages and rebuilt with the UE 5.9 editor target. For a fresh checkout, copy those plugin source, content, and resources into `Plugins/` using their descriptor names. Cometforge's nested `Source/ThirdParty/LlamaCpp` libraries and `Content/Models` are part of its local runtime.

`Scripts/build_paragon_combat.py` uses the local Paragon Manny archive. `Scripts/build_gasp_pairs.py` builds 12 takedown, eight running tackle, and four shove scenes from the publisher's UE 5.8 archive. Put `GaspAnimationHolding58.zip` in `SourceArt/` or set `SCALEBORN_GASP_ARCHIVE` to its path. Use the Unreal 5.9 editor with `-run=pythonscript` to run the build scripts. [GASP publisher listing and UE 5.8 download](https://www.fab.com/listings/259f8545-f820-47b3-8fc1-e8ec5458214d)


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
| [Medieval Kingdom](https://www.fab.com/listings/42d4a792-2b66-423d-9b20-84d6b2c578d8) | Existing castle town and keep, plus the Southeast Coast harbor |
| [Native American Village](https://www.fab.com/listings/1f2589eb-6279-4991-a3c3-b593b77598f8) | Village region and Vaelith approach |
| [Modular Post Apocalyptic Desert Environment](https://www.fab.com/listings/be5ed72e-f542-41f4-b747-bdb343eef609) | Desert region and pass |
| [Volcano Land](https://www.fab.com/listings/16d3e88d-6e0c-44e1-9d5d-b421d3ff1ca1) | Volcanic region, temple approach, and Infernal Dragon Demon arena |
| [Fantasy Alchemist House Environment](https://www.fab.com/listings/19260bce-0be4-4aec-b011-a2e842ccc9a0) | Scarlett’s playable home |
| [Roman Volcanic Temple](https://www.fab.com/listings/5607bf58-41c0-4363-9ba2-676a4f86727c) | Playable temple dungeon |
| [Dwarven Citadel Megapack](https://www.fab.com/listings/836bcc0d-025f-437c-bc0c-42c8b644b0eb) | Playable dungeon off Dragon Cave |
| [Elven Winter Watchtower Environment](https://www.fab.com/listings/e93a90d1-9e74-4ca1-b757-1c08afc9469f) | Playable outpost off the Medieval Kingdom |
| [Ancient Mountain](https://www.fab.com/listings/05571320-3950-409f-a77f-e3ee4b36b5b5), [Demonic Village](https://www.fab.com/listings/04e7146d-05a9-4be4-8b83-958f0af36b7a), [Modular Castle](https://www.fab.com/listings/826f1b55-01e2-4272-993d-ea142a264f9f), [Modular Gladiator Arena](https://www.fab.com/listings/13f7220f-0865-4cac-b80e-d1259c8a8683) | Southeast Coast shrine, village, fortress, and arena |
| [Modular Viking Village](https://www.fab.com/listings/a72879ea-577a-4125-bde8-25fdd51060cf), [The Bone Temple](https://www.fab.com/listings/6e0f1619-2a1f-4184-b61a-4b35985dc8d7), [Graveyard, Cemetery](https://www.fab.com/listings/a91e07d8-8535-4afd-9125-e8ba9ffdc71a) | Northeast Reach’s fjord village, temple terrace, and churchyard |
| [Modular Castle & Dungeon](https://www.fab.com/listings/580d5f13-5e27-4f99-8b6b-a2223874d7cc), [Modular Cave](https://www.fab.com/listings/59d4daf0-4424-4ad0-a4b5-47e95ff840aa), [CryptForge](https://www.fab.com/listings/c298771f-fb40-4a3f-9d41-57c930e91677) | Northeast Reach’s keep, Hidden Tomb, and crypt dungeon |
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
| Chain knives | [Espadas del caos](https://www.fab.com/listings/7bd0562b-7b67-47c9-ab8c-deda36f8d737) FBX |
| Staffs and hammers | [RPG Magic Staff Pack](https://www.fab.com/listings/4ec48834-0b5e-4817-865e-0160950900b7), [Arcanexus Staff](https://www.fab.com/listings/364f1d9e-1d3a-49d4-8578-54847ae7c9fe), [Ruinbreaker Hammer](https://www.fab.com/listings/eab00515-e130-4e22-b23e-b7d709fca8bc), [Forged Disc Maul](https://www.fab.com/listings/4f4859b7-b1fa-48d2-80c8-63bb9554b5d1) |

### Other gameplay packs and plugins

| Use | Sources |
| --- | --- |
| Movement, rope physics, and interaction | [CMC Plus](https://www.fab.com/listings/4c57a41f-4446-4299-b22f-e24d5ad5c138), [Dynamic Rope](https://www.fab.com/listings/17f62a8f-387b-48b0-9198-af7273dc3733), [Advanced Interaction System](https://www.fab.com/listings/7ff75833-1c75-45c8-99d2-bf05646b81c4), [Velocity Reflect Launch System](https://www.fab.com/listings/621cba9c-2d6c-4158-915a-b11b6dc31d7a) |
| Combat support | [Advanced Lock-on System](https://www.fab.com/listings/64d7a427-0ef8-4024-9fb8-d883975fa2b1), [Handy Action Base via Handy Combat Framework](https://www.fab.com/listings/f7d85aaa-09c6-49dd-97d7-299e384ba101), [RPG/Soulslike Stats System](https://www.fab.com/listings/924bce12-5249-4e27-83b2-cb7369859758) |
| UI and feedback | [Easy Display Custom Notification Widget](https://www.fab.com/listings/9283989c-bd26-4f2b-913b-2570300f1b4f), [Solid Compass and Ping System](https://www.fab.com/library/assets/985c3abe-c6e1-46f0-843e-ef58c6d1169e), [Radial Weapon Wheel](https://www.fab.com/listings/cd303657-74a6-48b8-9087-40969be0598d), [Screen Damage Indicator](https://www.fab.com/listings/eabd932e-a6e9-45aa-a93a-78a77f492709), [Footstep Kit Lite](https://www.fab.com/listings/a590fe62-bbb6-4ee6-9bde-971ca77589df) |
| Cloth and secondary motion | [Kawaii Physics](https://www.fab.com/listings/f870c07e-0a02-4a78-a888-e52a22794572), [Cloth Setup Kit](https://www.fab.com/listings/ba124e92-3dc5-4bcc-ac2f-8a2de165b248) (optional) |
| Fish movement | [Simple Fish Movement Template](https://www.fab.com/listings/f6ea4830-16b9-48ea-ae09-9510cb637d87) |

Restore the dragon animation rig under `Content/Dragon/` and the prepared fish meshes under `SourceArt/Fish/` from the local project backup. The exact storefront listings for those source assets are unconfirmed.

## Scarlett loadout dependencies

Restore the base project content before importing the new loadouts. Run Blender from the Unreal project directory with Scripts/prepare_rider_loadout.py, then run Scripts/import_rider_loadout.py and Scripts/import_firearm_locomotion.py in Unreal's editor Python environment. The scripts use the downloaded Fab packs under VaultCache/FabLibrary two directories above the project.

The checked-in weapon animation catalog stores references to the locally retargeted clips. The original dairy cow mesh and its materials ship with this checkout.

Run `Scripts/import_mixamo_animations.py` to import the supplied Mixamo packs and loose FBXs onto Scarlett. Run `Scripts/build_mixamo_traversal.py` afterward to fit the ledge and rope clips to the in-game grips.

Run `Scripts/prepare_throwing_weapons.py` and `Scripts/prepare_chain_knife.py` in Blender from the Unreal project directory. The blade script takes `obj_fbx.zip` and the `texturas_extracted` folder. The same blade equips in both hands with base color, normal, metallic, roughness, and emissive maps. Run `Scripts/import_rider_loadout.py` in Unreal Editor to import the blades and chain links. Run `Scripts/build_chain_knives.py` after importing Mixamo and the world population to build Scarlett’s chain-knife animations and supported enemies’ reactions.

For the twin weapons, keep the three ActorCore dual-gun ZIPs under `new animations/Human Animations`, run `Scripts/import_actorcore_dual_wield.py`, then run `Scripts/build_dual_wield.py` in Unreal Editor after importing firearm locomotion and Mixamo. The build registers the handgun, dagger, and chain-knife clips under `Content/Scaleborn/Rider/DualWield`. The throwing-weapon preparation also builds both shuriken models and the Royal Guard’s Golden Axe from their downloads in the Fab cache.

## Siege equipment and Shattered Oath

Run Scripts/prepare_siege_equipment.py in Blender from the project directory, then rerun Scripts/import_rider_loadout.py and Scripts/import_firearm_locomotion.py in Unreal. Use the downloaded weapon, ballista, and firearm-motion packs from the local Fab cache.

Enemy crews use ballistae as fixed siege weapons. Scarlett can engage the crew while approaching the emplacement.

Defeating a Shattered Oath guardian briefly shows its shard’s cryptic clue on screen. Claiming a shard shows your progress out of five. The final notice announces **Shattered Oath restored** and points to the weapon wheel so you can equip it yourself. **O** also equips the restored sword. The **Inventory → Story Items** checklist records the guardian defeats and shard claims in the existing save slot.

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

### Optional encounters and appearance

The Tideback, Hollow Tollkeeper, and Ironhide of the Mist can be found in Northeast Reach. Briarbreaker and the Ashbound Marksman are on the Southeast Coast. The encounters use the native Fab meshes and animations from [Rampage](https://www.fab.com/listings/0807cf74-08fd-4a33-8c8d-f33c9439fb1f), [Sevarog](https://www.fab.com/listings/a4882b5e-cfad-4830-a3dd-46a6c31a79b2), [Boris](https://www.fab.com/listings/2e32cbb8-b415-4c39-962f-a687c64263bd), [Grux](https://www.fab.com/listings/8c4bac2c-f7f7-4632-a644-47f4e104f5d8), and [Revenant](https://www.fab.com/listings/a5f05f30-d6bd-48b4-9b41-5f3012c7e95d).

With the native packs in the Fab vault, `Scripts/install_fab_encounters.ps1` mounts the sources. Run `Scripts/import_paragon_encounters.py` in Unreal Editor to prepare the encounter meshes and clips. The Northeast Reach setup places the Vigil of Stone, using the three modular meshes from the [Fab statue pack](https://www.fab.com/listings/9aceb3ef-8c74-432b-b83a-4edfa957926f).

`Scripts/prepare_rider_appearance.py` builds Scarlett’s Mutable torso, hair, and cape graphs and prepares the appearance options. It uses the `MutableSample` project next to `ScalebornUnreal` when it needs the original graph. Set `SCALEBORN_MUTABLE_SAMPLE` to use another local path and `SCALEBORN_BLENDER` to choose the Blender executable for rebuilding the short hairstyle. [Mutable Sample](https://www.fab.com/listings/209e82f6-ad40-4253-b565-d2f65b12efe7)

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

## What’s left

The [development status](Docs/Development%20Status.md) records implemented features, the scope of existing playtests, local work, and open items. The [fatal executions plan](Docs/Fatal%20Executions%20Plan.md) covers new paired finishers and their camera. The [Southeast Coast guide](Docs/Southeast%20Region%20Plan.md) records the route, pack setup, and flight and combat playtests.
