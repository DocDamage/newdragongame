# Scaleborn

**A third-person fantasy action adventure about Scarlett and her dragon, built in Unreal Engine 5.9.**

Explore an island world on foot, in the saddle, in the air, and under the sea. Climb cliffs, swing on ropes, slide down dunes and snowfields, and take to the sky on dragonback. Fight with blades, bows, firearms, chains, and magic. Hunt down seven world bosses to restore a broken sword, or slow down at home to fish, farm, and build.

![North-up Scaleborn world map showing Pirate Beach and the surrounding islands after the coastline update](Docs/Media/world_map.jpg)

[The game](#the-game) · [The world](#the-world) · [Features](#features) · [Play as Scarlett](#play-as-scarlett) · [Ride the dragon](#ride-the-dragon) · [Getting started](#getting-started) · [Where to get the assets](#where-to-get-the-assets) · [Development status](Docs/Development%20Status.md) · [Equipment design](Docs/Equipment/README.md) · [Combat and progression design](Docs/Combat/README.md)

## The game

Scarlett is a warrior who rides with her dragon. The game starts on Pirate Beach with the hilt of a shattered sword, **Shattered Oath**, in her Story Items. Five shards of the blade are held by world bosses spread across the regions around the beach. Each region streams in as you travel, by dragon or on foot, so the world plays as one connected space with no loading screens between areas.

Scaleborn mixes four ways of playing:

- **Exploration and traversal.** Scarlett sprints, sneaks, crawls, vaults, mantles, climbs ledges, swings on ropes, swims, and slides down sand, ash, and snow slopes. A north-up minimap and a full world map show the regions, entrances, and resting hearths.
- **Combat.** More than a dozen loadouts, each with its own moves: katanas and paired blades, greatswords, spear, staff, axe, hammer, sword and shield, daggers, chain knives, bow, pistols, rifle, shuriken, unarmed Boxing and Capoeira, and magic. There's lock-on targeting, parrying, cover, stealth takedowns, paired executions, and kill-cam finishers.
- **Dragonriding.** The dragon walks, charges, takes off from land, cliffs, or water, flies with banking and aerobatics, dives, glides, swims underwater, breathes fire, grabs things with its talons, and fights on the ground and in the air. Scarlett can leap off mid-flight and call the dragon back to catch her.
- **Life at home.** Scarlett's alchemist house has a resting hearth, berry planters, and construction bays. Around the world she can fish, milk cows, haul crates in a wheelbarrow, talk to villagers who answer with an on-device language model, and level up her stats at camp.

## The world

Pirate Beach sits at the center of the map. The other regions lie in every direction across the sea, and each one streams in as Scarlett approaches.

| Region | Where | What's there |
| --- | --- | --- |
| **Pirate Beach** | Center, the starting area | Beaches, sand dunes you can slide down, a wreck and a ridge that each hold a boss, fish schools in the bay, sea ambience, and the timber doorway to Scarlett's home. The ruins of Atlantis lie off Pirate Bay. |
| **Scarlett's Home** | Entered from Pirate Beach | Alchemist house with a resting hearth, porch planters, two carpentry bays, and a work yard for farming, storage, and provisions. |
| **Dragon Cave** | Northeast | Cave dungeon and the Demonic Spider's arena. An arch leads to the **Dwarven Citadel**, a dungeon with a chasm bridge, guard encounters, and a treasury. |
| **Volcano Land** | Northeast, beyond Dragon Cave | Volcanic peaks, lava, and ash slopes you can slide down, starting just north of the Dragon Cave. Home of the Infernal Dragon Demon. A stone doorway leads to the **Roman Volcanic Temple**, a guarded dungeon with a lockpicking puzzle at its inner sanctum. |
| **Medieval Kingdom** | Southeast | Castle town and keep, guarded by the Bloodfrost Revenant. An arch leads to the **Elven Winter Watchtower**, with spiral stairs, guards, and an outlook balcony. |
| **Plains Village** | West | Native American village and the approach where Vaelith, Celestial Sentinel, waits. |
| **Ashen Wastes** | East | Post-apocalyptic desert with dunes to slide down and a pass guarded by Ammit's Bloodline. |
| **Southeast Coast** | Far southeast | A harbor with a walkable pier and inn, a two-round Gladiator Arena trial, a roadside fortress, the Messenger Shrine and overlook, and a cursed village and cemetery. The south and southeast of the island lie under snow, with footprints, snow-capped rocks, snowfall, and slopes to slide down. [Route and setup](Docs/Southeast%20Region%20Plan.md) |
| **Northeast Reach** | Far northeast | Viking harbor, churchyard, the Bone Temple, the Castle of Eternal Mist, and two guarded dungeons, the Hidden Tomb and CryptForge. [Route and setup](Docs/Northeast%20Region.md) |

### Shattered Oath and the world bosses

Scarlett begins with the hilt of Shattered Oath. Five bosses guard its shards. Defeating a guardian shows a cryptic clue on screen, claiming a shard shows your progress, and the last shard restores the sword. The **Inventory → Story Items** checklist tracks every defeat and shard.

| Boss | Encounter | Shattered Oath gate |
| --- | --- | --- |
| Abyssal Reaper | Pirate Beach wreck | Oath.Wreck |
| Demonic Spider | Dragon Cave | Oath.Cave |
| Bloodfrost Revenant | Medieval Kingdom keep | Oath.Keep |
| Ammit's Bloodline | Ashen Wastes pass | Oath.Desert |
| Infernal Dragon Demon | Volcano Land | Oath.Volcano |
| Abyssal Empress | Pirate Beach ridge | Optional encounter |
| Vaelith, Celestial Sentinel | Plains Village approach | Optional encounter |

Each boss challenges Scarlett on approach, taunts her when she evades, and gestures through new lines when it enrages. Four-hit combos telegraph each hit on the ground. After enraging, every boss adds a phase-only strike and can unleash a two-stage super at low health. The Abyssal Reaper, Vaelith, and the Infernal Dragon Demon also take off, dive into a marked landing zone, and recover on the ground. Each boss has at least 49 animation clips.

More optional encounters: the Tideback, Hollow Tollkeeper, and Ironhide of the Mist in Northeast Reach, and Briarbreaker and the Ashbound Marksman on the Southeast Coast.

### Villages and caves

Ten faction camps guard settlement approaches and the Dragon Cave passage. Look toward a camp from outside the watch to mark it on the map and learn its shifts in the Expedition Journal. Follow the patrol, skirt it, or use **E / Y** beside a cache to take its contents. Killing the leader changes how the surviving guards fight. Clearing the garrison secures that patrol's stretch of road. Discoveries, casualties and searched caches are saved.

Each camp has three caches of named equipment. Choose **Equip recovered gear** in Inventory on foot to use a recovered weapon, shield, or fitted outfit. The recovered armor includes the Scarlett fittings for the two GLB armor packs. A full day lasts 24 minutes of unpaused play.

Scarlett can discover 16 settlements. Speak with the locals for jobs, rumors, and services. The **Expedition Journal** in the pause menu keeps their directions. Settlements are added to the map and minimap after Scarlett visits. Cave entrances are added when she finds them.

Samira at Three Wells can open the path to the Sealed Cistern. Odel at Keep Market can direct Scarlett to Frostbound Undercroft. Clearing these caves allows Scarlett to reach Ammit's Bloodline and the Bloodfrost Revenant. Six optional caves include the Tide Cave near Tidemark and the ice caves above Rimeharbor.

Return to Three Wells after clearing the Sealed Cistern to find water in the trough and the water carriers back in the square. Rest at the spring inn with your dragon landed nearby to restore its health. After recovering the tide journal, Tidemark relights its beacon and the fishing crews bring their catch back to shore.

## Features

- **Streamed open world.** Seven regions around Pirate Beach load and unload as you travel, with authored dungeons behind doorways.
- **World map and minimap.** A north-up minimap zooms out from 700 m on foot to 2.6 km in flight. The full-screen map pauses the game and shows the whole world rendered from above, with region names, entrances, hearths, Scarlett, and the dragon. Mark a waypoint and it also appears on the compass.
- **Sliding on sand, ash, and snow.** Run straight down a 15–45° slope of sand, volcanic ash, or snow and Scarlett drops into a slide, picking up speed, leaning into turns, and kicking up dust or snow spray. It works on the Ashen Wastes dunes, Pirate Beach's sand, Volcano Land's ash, and the Southeast Coast snow. Rock, grass, lava, and paved ground don't slide.
- **Snow.** Snow covers Rimeharbor, its sheltered cove, and the Southwest Island highlands. On the Southeast Coast it gathers in the uplands and breaks into patches along exposed docks and cliffs. Scarlett leaves boot prints that fade after about two minutes, and sliding leaves a groove. Snow falls around her and caps rocks, roofs, and fences. Steep ground turns to snowy stone and ice.
- **Water.** Scarlett and the dragon both swim. The dragon dives underwater at reduced speed, catches fish, skims the surface, and takes off from water. Fish schools move through Pirate Bay, and the shore has layered wave ambience.
- **Weather.** A volumetric storm can form over the player's position (`ScalebornStorm 1` and `ScalebornStorm 0` in the console, or from Blueprint weather events).
- **Combat depth.** Directional and aerial chains, parries, heavy and charged moves, lock-on, cover shooting, stealth takedowns, chain-knife grapples, paired executions, and a boss kill cam. Enemies brace before heavy hits, sidestep, and react to the direction they're struck from.
- **A populated world.** Villagers greet Scarlett, cycle gestures as she talks to them, and go about ambient activities. Regional enemies, ballista crews, and sentries hold their ground.
- **Customization and progression.** Mutable-based outfit, hair, and cape editing with custom colors and saved looks. Inventory and equipment save to a slot. Stats level up at camp.
- **Animation browser.** **F2** opens an in-game browser for Scarlett's clips, including preview-only ones.

| Sliding and snow | |
| --- | --- |
| ![Sliding down a dune in the Ashen Wastes](Docs/Media/slide_ashen_wastes.jpg) | ![Sliding down a sand dune on Pirate Beach](Docs/Media/slide_pirate_beach.jpg) |
| ![Sliding down volcanic ash north of the Dragon Cave](Docs/Media/slide_volcano_ash.jpg) | ![Sliding through snow on the Southeast Coast, leaving a groove](Docs/Media/snow_slide.jpg) |
| ![The snowed-over south of the Southeast Coast](Docs/Media/snow_island.jpg) | ![Boot prints in the snow](Docs/Media/snow_footprints.jpg) |

## Play as Scarlett

### Movement and traversal

| Action | Controls |
| --- | --- |
| Move, jump, and swim | **WASD** or left stick to move, mouse or right stick to look, **Space / gamepad A** to jump. Enter the water to swim. |
| Sprint, sneak, crawl, and skip | Hold **Left Shift** to sprint, or double-tap and hold it for Run Like Hell. Hold **Left Ctrl** to sneak, press **X** to toggle crawling, or hold **Right Shift+W** to skip. Aim at a grapple point and press **Shift+X** to grapple. |
| Vault, mantle, and climb | Press **Z / gamepad A** near a valid obstacle, ledge, or rope. On a ledge, **A/D** shimmies, **A/D+Space** hops sideways, **W / Space** climbs, and **S / Q / gamepad B** drops. Face out and press **Left Ctrl+Z** to climb down to a reachable lower surface. |
| Swing on a rope | **W/S** pumps the swing, **Space** jumps off, and **Q** lets go. |
| Slide | Run straight down a slope of sand, ash, or snow for about half a second. The slide ends when the ground flattens out. |
| Take stairs | Walk up or down to trigger the matching stair animation. Hold **Left Shift** for the faster versions. |
| Dodge and recover | **Q / gamepad B** evades or rolls. From a standstill with weapons stowed, **Left Shift+Q** flips. Add **A/D** for a cartwheel or **W** for a parkour roll. In the default stance, **Left Ctrl+Q** with **A/D** side-skips. Time **Q / B** near touchdown to roll out of a fall. Attack during the early knockdown window for a ground counter. |
| Jump from the dragon | Press **E / gamepad Y** in flight. While falling, **Q / gamepad B** rolls, **Space / gamepad A** flips, **C** dives, **Shift+C** uses the shield dive, **H** casts an air brake, and **5** flourishes. Press **E / gamepad Y** again to call the airborne dragon back for a catch. |

### Combat and equipment

Use **left click / RT** to attack, **V / gamepad X** to kick or use the equipped weapon's secondary move, and **right click / LT** to guard or aim. Time a guard to parry. **Left Alt / RB** performs a weapon-specific heavy move or charges the bow. Hold **gamepad X** to reload a firearm. Click the mouse wheel or press **R3** to lock on. Use **[** or **]** to switch targets.

The pause menu's **Controls** page shows the current on-foot shortcuts and can rebind or restore the crawl, psychokinesis, and target cycle keys. The Shift combinations follow their assigned keys. **Audio and Video** stores master volume, graphics quality, and vertical sync as user settings. In standalone play, a display mode preview returns to the previous mode after 15 seconds unless you keep it.

| Loadout | Equip or stow | In play |
| --- | --- | --- |
| Unarmed | Stow weapons, then press **Shift+M** to cycle Default, Boxing, and Capoeira | Default uses punches, kicks, and evasions. Boxing has **A/D+Q** sidesteps, with **Left Ctrl** for the short step and **Left Shift** for the long step. Capoeira adds ginga footwork, directional kicks on left click, a **V** finisher, **Q** esquivas, and **9** to cycle celebration routines. |
| Katana and paired blades | **R / RB** | Draw or stow both blades. Press during an unarmed punch chain to draw a single blade into the next hit, or use a kick chain to draw both. Drawn blades have their own directional, aerial, and sprint attacks. |
| Spear and staff | **1** for spear, **/** for staff | Polearm thrusts and sweeps, staff melee, and a staff casting stance. **Caps Lock** changes spear grip, with **Shift** to cycle back. **4** cycles staff models. |
| Axe, hammer, and greatsword | **2 / D-pad Left** for axe, **0** for hammer, **=** for greatsword | Heavy strikes, directional chains, and loadout-specific attacks. **4** cycles axe or greatsword models, or hammer attacks while a hammer is held. **Shift+4** changes hammer models. |
| Dagger, sword and shield, and torch | **-** for dagger, **Shift+]** for sword and shield, **L** for torch | Dagger combos and rear assassinations, sword-and-shield guarding, bash and dive attacks, and a torch for light. **4** changes equipped blade models, and **Shift+4** changes shields. |
| Bow | **3 / D-pad Up** | Draw, aim, and fire on foot or from the saddle. Hold and release **Left Alt** to charge a shot on foot. **4** changes bow models. |
| Pistol and rifle | **Comma** for pistol, **Period** for rifle | Aim with right click, shoot with left click, and reload with **R / RB**. Firearms have equipped, aimed, and crouched locomotion, cover shooting, recoil, and reload animations. |
| Chain knives | **Shift+Backslash** | Left click for an eight-move neutral chain or add movement for a directional combo. **Left Alt** uses a heavy strike or late-combo spiral finisher. **V** adds rising and low strikes. Sprint into an attack to cast both chains forward. Attack in the air for swings or use **V** for a diving strike. Solid cover stops the chains. |
| Twin handguns | **Shift+Comma** | Left click alternates hands. Hold right click to aim, press **Left Alt** to fire both, and press **R** to reload. Move forward during the volley for the advancing shot. The HUD tracks each gun's rounds. |
| Twin daggers | **Shift+-** | Left click chains strikes, movement changes the chain, **Left Alt** uses heavy attacks, and **V** performs the double stab and flourish. Right click guards or parries, **Q** dodges, and **4** cycles models. |
| Shuriken | **Backslash** | Aim with the camera and left click to throw. Press **4** to switch between Leaf Blade and Serrated shuriken. |
| Shattered Oath | **O** | Equip the restored sword after collecting all five boss shards. |
| Pause | **Esc** / **F4** / **Menu** | Resume, save or load the current slot, or view inventory and Story Items. Use **F4** in Play In Editor. |
| Rider appearance | Pause → **Rider Appearance** | Preview Scarlett's outfit, hairstyle, cape, and headwear. The wardrobe includes Royal Dress, Poncho, Blue Armor, Plate Armor, and Viking Set. Mix in Oni Mask, Jingasa, Fantasy Helmet, or Blue Crown under **Headwear**. Use **Custom…** to pick colors or enter a six-digit hex code. **Done** keeps the preview edit and **Apply** saves the look across sessions. |
| Saved looks | **Rider Appearance** → **Saved Looks** | Name the look in the preview and choose **Save Look**. Select a saved look to preview it, then choose **Apply** to wear it. To replace a saved look, enter its name and choose **Update Look**. |

Open **Face** to adjust Scarlett's features, skin tone, eye color, and makeup. Open **Body** to adjust build and proportions. Fitted outfits and headwear follow those changes, and the quiver and stowed Shattered Oath move outward for broader builds. Face and body settings are included in saved looks and applied appearances.

The Royal Guard's Golden Axe is in the axe model cycle.

Press **E / gamepad Y** near a suitable wall for cover. **A/D** slides along it, **W** peeks, **Left Ctrl** lowers the stance, and **E / Q** leaves. Near a sentry, the same interaction can start a takedown, shield slam, crouching throw, rear subdue, dagger assassination, or firearm hostage hold, depending on the approach and loadout. Crouch in front of a sentry in Capoeira for the flying shoulder throw. **E** releases a restrained target and **Q** disengages.

With chain knives equipped, aim at an eligible enemy within **4.8 m** and press **E** to catch and pull them in. Left click slams them, **V** throws them forward, **A/D+V** throws them sideways, **E** releases them, and **Q** cancels. Sentries and supported regional humanoids play their own synced reactions.

### Weapon wheel and paired combat

| Action | Controls |
| --- | --- |
| Weapon wheel | Hold **F11 / LB**, point with the mouse or right stick, and release to equip. Select **Next set** and reopen the wheel to browse the other weapons. |
| Quick-swap weapons | Choose two owned weapons in Pause → **Inventory**. Tap **LB** to swap. When the quick-swap combo prompt appears during an attack, **LB** queues the next weapon's follow-up. |
| Controller settings | Pause → **Controller Settings** lets you remap gameplay buttons, change the stick deadzone and camera sensitivity, invert vertical camera movement, and choose Xbox or PlayStation prompts and hold or toggle settings. |
| Crowd spin | With twin katanas drawn, press **V / B** without a movement direction. |
| Heavy sword sweep | Press **Left Alt** with the greatsword or single katana drawn on the ground. |
| Dash slash | With twin katanas drawn, sprint forward and press **left click / X or RT**. |
| Unarmed takedown or tackle | Face a sentry and press **E / Y**. Approach angle and movement speed select the takedown. Sprinting into range selects a running tackle. |
| Unarmed shove | Face a nearby sentry and press **Alt+V / LT+B**. |

The weapon wheel reads equipped and carried weapons from the Advanced Inventory System. Inventory changes and weapon selection autosave to the Scaleborn progress slot, which loads at startup. Use **Save Game** or **Load Game** in the pause menu to use that slot during play. Reload while Scarlett is on foot and idle.

### Single-katana moves

| Move | Controls |
| --- | --- |
| Aerial Combo | Attack in midair with **left click / X or RT** for two strikes. |
| Ground Pound | Press **Left Alt**, **C**, or **RB** in midair. The hit lands when Scarlett touches down. |
| Inward Parry | Time **right click / LT** just before a frontal hit. |
| Low Parry | Hold **Left Ctrl** or **back** while timing the same guard. |
| Seated Sword Rest | Press **F6** on foot with one katana drawn. Press **F6** again or move to stand. |

### Fatal executions

- **LMB / RT** can trigger a paired execution when a strike would kill a compatible enemy. Automatic executions share a 20-second cooldown and are less frequent when other enemies are close.
- Press **E / gamepad Y** when **Execute** appears on a staggered enemy or one at 25% health or below. Some moves require a rear approach.
- A boss's final hit can start a camera-only shot. Use the console command `ScalebornKillCam 0` to turn off the camera and slow motion, or `ScalebornKillCam 1` to enable them. The setting is saved in your game user settings.

### Magic, exploration, and everyday actions

| Action | Controls |
| --- | --- |
| World map | **; / gamepad View** opens the full-screen map and pauses the game. Scroll or use the triggers to zoom, drag or use the stick to pan. Right-click a point, or press **A** to mark the map center, to set a waypoint on the map and compass. Mark the same point again to clear it. **; / Esc / gamepad B** closes the map. |
| Cast and hover | Hold and release **G** for the ground spell or **H** for hover magic. Press **G** with a staff equipped or while holding **Left Ctrl** for the alternate casting startup. |
| Special techniques | **J** channels a portal, **K** wards the nearby dragon, **N** casts a distraction, **P** plants or recalls a sword, and **Y** marks and strikes. **T** throws or catches a compatible sword. Hold **M** to move a suitable physics prop with psychokinesis. |
| Rope | Aim and press **Insert** to throw or retrieve the Dynamic Rope. Hold **Delete** to pull when the rope wraps a target. |
| Call the dragon and gesture | **B** recalls the dragon to a captured roost. **I** uses a crew gesture. **F5** meditates, **F6** waits, and **F7** signals quietly. **6** flourishes drawn blades, **7** balances with the bow, **8** salutes, and **9** celebrates. |
| Use objects and talk | **E / gamepad Y** handles doors, levers, villagers, crops, and ready objects. Villagers answer through Cometforge dialogue with their own identity and the bundled on-device model. Pick up and place crates with the interaction key or throw a carried crate with left click. |
| Fish | Use **F / D-pad Down** at the water. Use the same input to cast and reel when the bite prompt appears. **Q** packs up the rod. |
| Milk and haul supplies | Stow weapons and use **E** at a cow to milk it. Press **E** with a crate at an empty wheelbarrow to load it. Press **E** to start pushing or to park it, and left click while pushing to dump the load. |
| Farm and build at home | Use **E** or **Y** to use a station. In the carpentry bays, build a growing plot, timber foundation, or railing. In the work yard, gather timber at the woodpile and build beds, rain barrels, storage chests, and drying racks. **Shift+E** or **D-pad Right** cycles pieces, seeds, and recipes. **Ctrl+E** or **D-pad Left** dismantles an empty station. |
| Pick locks | At the Roman Volcanic Temple's sanctum seal, press **E**, move the mouse to position the pick, hold **left mouse button** to turn the lock, or press **Esc** to cancel. |
| Rest, advance, and recover | **U** warms up at camp and **Shift+U** rests. **Tab** opens stats, **Page Up / Page Down** select an attribute, and **Enter** upgrades it. Scarlett has hit, knockdown, recovery, and defeat states and respawns after defeat. |
| Animation browser | **F2** opens Scarlett's animation browser and **F3** replays the selected clip. **F8 / F9** cycle weapon animation groups and clips. **Ctrl+F8 / Ctrl+F9** do the same for Mixamo, and **F10** plays or stops the Mixamo selection. Hold **Shift** to cycle backward. |

### Scarlett's homestead

Water a planted bed by hand or build a rain barrel nearby. The porch planters grow berries. In the yard, choose strawberries, blackberries, hemp, or cannabis. Hemp yields fiber that replaces one timber when building a drying rack or smoker. Cannabis shows its mature plant when ready, yields flower, and can be cured at the rack.

Choose **Smoke cured cannabis** in Inventory to equip and light a joint. Press **E / Y** to take a puff and **Q / B** to put it away. Scarlett can walk with it and puts it away before sprinting, fighting, or mounting. Each joint gives ten puffs. **Resume joint** in Inventory takes out a partly used joint, and its remaining puffs carry across saves. New joints alternate between the Mixamo and UE4 mannequin animation sets.

Humanoid residents, sentries, and enemies occasionally play a smoking routine while idle. Conversation, patrols, and combat take priority, and the joint is put away when the routine is interrupted.

Use the drying rack to make berry trail rations or dried fish. Fish caught with Scarlett's rod go into her pack. Restoring the Three Wells spring unlocks a bed that waters itself and grows crops faster. Relighting Tidemark's beacon unlocks the fish smoker. Eat provisions from Inventory to recover health or store supplies in a chest. Save progress to keep placed structures, crops, chest contents, and batches in progress. Watered crops and batches continue to mature while you're away.

The mature crop uses [Marijuana Plant by Jota_542](https://sketchfab.com/3d-models/marijuana-plant-751ec505a35044cab280f48233871ac2) under [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/), with the source meshes combined, simplified, and repositioned for the garden bed.

## Ride the dragon

Press **E / gamepad Y** near the dragon to mount from land or water. A running approach can use the running mount. Press the same key to dismount, or hold **Left Ctrl** while pressing **E** for a grounded neck slide when there's clearance. Scarlett can use her bow or mounted melee from the saddle.

### Ground, air, and water

| Action | Controls |
| --- | --- |
| Walk, stalk, back away, or charge | Steer with movement controls. Hold **Left Ctrl** to stalk, add **S** to back up while facing forward, or press **Left Shift** while moving to charge. |
| Take off and land | **Space / gamepad A** takes off from land or the surface. A suitable ledge gives a cliff launch. Fly down toward terrain for a normal, hard, or dive landing, or toward water to skim or enter a swim. Approach speed and angle affect the transition. |
| Climb, dive, boost, and hover | **Space / gamepad A** climbs in flight. **Left Ctrl / C / gamepad B** descends or dives. Hold **Left Shift / L3** to boost or **Tab / LT** to brake. Ease off to hover, then steer to strafe. Turns bank, and flying level can transition into a glide. At altitude, a dive can become a high-speed stoop. |
| Fly aerobatics | **B / D-pad Up** loops, **1 / D-pad Left** aileron-rolls, **2 / D-pad Right** barrel-rolls, **3** performs an Immelmann, **4** performs a Split-S, and **5** performs a hammerhead, with room to complete the move. Double-tap **A/D** for a hard roll at speed or press **O** to evade. |
| Swim, dive, and rise | Steer with movement controls. Hold **Left Ctrl / C / gamepad B** to dive and **Space / gamepad A** to rise. Underwater, **Tab / LT** brakes, steer while braking to pivot, and **Z / gamepad X** catches a nearby fish. Surface before taking off, or approach a walkable bank to return to land. |
| Grab and carry with talons | In flight and in reach, **T / L3** grabs a small object or character below the dragon. Press again to drop from a hover or fling while flying. |

### Dragon combat and behavior

| Action | Controls |
| --- | --- |
| Ground melee | Tap **Z** for bites and tap again for a follow-up, or hold for a heavy bite. **J** claws, **K** tail-whips, **[** stomps, and **]** uses a wing buffet. **P** pounces and pins, **L** leaps, and **O** dodges. |
| Fire breath and fireballs | Hold **G / RB** to breathe fire on the ground or in flight. **Left Shift+G** sweeps the flame on the ground. Press **N** or select Fireball from the **D-pad Down** dragon actions wheel. Fire sets things alight. |
| Saddle combat | Press **D-pad Right** while mounted to switch between direct dragon attacks and Scarlett's weapon controls. |
| Aerial melee and roar | **Z** bites in flight, **J** claws from a hover, and **Y** roars. On the ground, tap **Y** to roar, hold it for a rage roar, or use **U** to taunt. |
| Defend and recover | Hold **I** for a wing shield on the ground. Hits can cause directional reactions, staggering, knockdown, or a downed state followed by recovery. |
| Rest and interact | On the ground, **M** lies down or wakes, **Comma** bows, **Period** nuzzles, **/** shows a happy reaction, and **Apostrophe** eats or drinks according to what is ahead. The dragon also uses automatic idle, rider-check, and landing reactions. |

## Getting started

### Requirements

- **Unreal Engine 5.9** (Epic Games Launcher).
- **Visual Studio 2022** with the C++ game development workload, to build the `Scaleborn` module.
- **Python 3.10+** with Pillow and NumPy, for the texture and archive preparation scripts.
- **Blender 4.5 or newer**, for the scripts that prepare meshes, animations, and EXR textures.
- **ffmpeg** on `PATH`, for review videos.
- The marketplace packs listed in [Where to get the assets](#where-to-get-the-assets), downloaded through your own Fab library.

### What's in this repository

The repository holds the C++ source (`Source/Scaleborn`), configuration, documentation, and the build, import, setup, and playtest scripts (`Scripts/`). It doesn't contain any marketplace content. `Content/`, `SourceArt/`, the vendor plugins under `Plugins/`, and build outputs are ignored by git. They come from your own downloads or a local project backup, and are rebuilt with the scripts.

### Set up a checkout

1. Clone the repository and install Unreal Engine 5.9.
2. Acquire the packs below on Fab. Use the Epic Games Launcher to add Unreal Engine content to the project or install engine plugins as the listing directs, and download the FBX, GLB, and texture-set listings. The import scripts expect the Fab cache at `VaultCache/FabLibrary`, two directories above the project. [Epic's Fab download and export guide](https://dev.epicgames.com/documentation/fab/exporting-assets-from-fab-in-launcher)
3. Copy the code plugins into `Plugins/` using their descriptor names: Advanced Interaction System, Advanced Inventory System, CMC Plus, Cloth Setup Kit, Cometforge NPC, Dynamic Rope, Easy Display Custom Notification Widget, Footstep Kit Lite, Gm Simple Fish Movement Template, Kawaii Physics, Radial Weapon Wheel, Solid Compass System, and Volumetric Super Storm. Several ship only for UE 5.8; copy everything except `Binaries/` and `Intermediate/` and let the 5.9 build compile them. Cometforge's `Source/ThirdParty/LlamaCpp` libraries and `Content/Models` are part of its runtime.
4. Run `python Scripts/patch_cmc_plus.py` once. CMC Plus needs integer casts to pass Unreal 5.9's log-format check.
5. Build the `ScalebornEditor` target (Development, Win64) and open `Scaleborn.uproject`.
6. Restore the assembled maps, rigs, and generated assets from the local content snapshot, or rebuild them with the scripts described below.
7. Open `/Game/Maps/PirateBeach/LV_PirateBeach` and press Play.

### Rebuilding content with the scripts

Run the Unreal scripts in the Unreal 5.9 editor's Python environment (`-ExecutePythonScript=` or `-run=pythonscript`), the Blender scripts from the project directory, and the plain Python scripts with system Python.

| Area | Scripts |
| --- | --- |
| Scarlett's weapons and loadouts | `prepare_rider_loadout.py` (Blender), then `import_rider_loadout.py` and `import_firearm_locomotion.py`. `prepare_throwing_weapons.py` and `prepare_chain_knife.py` (Blender) build the shuriken, Golden Axe, and chain knives, and `build_chain_knives.py` builds their animations. |
| Animation packs | `import_mixamo_animations.py` and `build_mixamo_traversal.py` for Mixamo, `import_katana_animations.py` for the katana takes, `import_actorcore_dual_wield.py` and `build_dual_wield.py` for the twin weapons, `build_paragon_combat.py` for the Paragon Manny archive, and `build_gasp_pairs.py` for the GASP takedowns. Put `GaspAnimationHolding58.zip` in `SourceArt/` or set `SCALEBORN_GASP_ARCHIVE`. |
| Executions | `build_executions.py` generates `DA_ScarlettExecutions`. Register extra clips through a JSON manifest in `SCALEBORN_EXECUTION_FBX`. |
| Bosses and encounters | `prepare_boss_animations.py` (Blender) and `import_boss_animations.py`. `install_fab_encounters.ps1` and `import_paragon_encounters.py` for the Paragon encounters. `prepare_siege_equipment.py` (Blender) for the ballistae. |
| Locations | `import_hyper_locations.py`, `setup_hyper_location_data.py`, and `setup_fab_locations.py` for the home and temple. `install_fab_outposts.ps1` and `setup_fab_outposts.py` for the Citadel and Watchtower. `setup_southeast_coast.py` and the Northeast Reach scripts build the two island regions. |
| Homestead crops | Keep `../cannabis plant/marijuana_plant.glb` and the supplied Quixel texture packs beside the project. Run `prepare_cannabis_meshes.py` in Blender, then run `import_homestead_cannabis.py` in the Unreal editor with rendering enabled and `-InterchangeDisableFbx`. |
| Homestead smoking | Keep `Smoking.fbx`, `anim-ue4-smoking-01.zip`, and `cannabis-joint-pre-rolled.zip` in `../cannabis plant/`. Run `prepare_smoking_prop.py` in Blender, then `import_homestead_smoking.py` in the Unreal editor with rendering enabled. |
| Population | Keep `Fantasy_Villagers_And_NPCs_20_GLB.zip` and `RPG_Enemies_Vol2_29_GLB.zip` beside the project folder or set `SCALEBORN_CHARACTER_ARCHIVES`. Run `prepare_world_population.py`, then `import_world_population.py` and `build_population_animations.py`. `build_bitpart_population.ps1` adds the Bitpart fidgets. |
| Camp armory | Keep the Nightfall Armory sword ZIP beside the project and the RPG Armor and Fantasy Weapons Armor Vol 2 Part 2 ZIPs under `../new animations/new armor/`. Run `Scripts/import_camp_armory.py` in the UE 5.9 Python commandlet with rendering enabled to import the 64 archive models. For the 27 reviewed armor fittings, run `Scripts/export_fitted_camp_armor.py` in Blender against `Saved/Review/Fitted Equipment`, then `Scripts/import_fitted_camp_armor.py` with `-InterchangeDisableFbx` in Unreal. Use `Scripts/export_fitted_camp_weapons.py` and `Scripts/import_fitted_camp_weapons.py` for the 17 reviewed weapon grips. Camps also use the existing rider weapon and wardrobe imports. |
| Archive landmarks and encounters | Keep `RPG_Monsters_And_Characters_14_GLB.zip` beside the project and the three `Fantasy_Architecture_Vol2_83_GLB` ZIPs in `Architecture to add to game`. Run `python Scripts/prepare_archive_world.py`, then run `Scripts/import_archive_world.py` in the UE 5.9 Python commandlet. Set `SCALEBORN_ARCHITECTURE_ARCHIVES` or `SCALEBORN_CHARACTER_ARCHIVES` for alternate archive locations. Set `SCALEBORN_BLENDER` if Blender is installed outside its default location. |
| Appearance | `prepare_rider_appearance.py` builds the Mutable torso, hair, and cape graphs from the Mutable Sample project next to `ScalebornUnreal` (or `SCALEBORN_MUTABLE_SAMPLE`). Then run `import_fab_scarlett_armor.py` with `-AllowCommandletRendering` to fit and import the armor and build the headwear graph. It uses Blender on `PATH` (or `SCALEBORN_BLENDER`) and the original packs in `../new animations/new armor` (or `SCALEBORN_ARMOR_SOURCES`). |
| World map | `bash Scripts/run_world_map_capture.sh` renders every region from above in Play In Editor, stitches the tiles, and imports `DA_WorldMap`. Re-run it after changing the world. |
| Sand and ash sliding | `setup_sand_slide.py` retargets the slide animations onto Scarlett and marks the Ashen Wastes as sand. `setup_beach_sand_slide.py` and `setup_volcano_ash_slide.py` mark Pirate Beach's sand layer and Volcano Land's ash layer. |
| Snow | `convert_snow_textures.py` turns the 8K Megascans EXRs into 2K textures (it decodes them through Blender), `make_snow_print_textures.py` draws the boot print and groove, and `build_snow_materials.py` imports everything and builds the snow materials. |
| Three Wells spring | `build_spring_material.py` builds the trough's animated water material in the Unreal editor with rendering enabled. |

Most systems have a matching `test_*.py` playtest and some a `record_*.py` review recorder. The [development status](Docs/Development%20Status.md) lists what each one covers.

## Where to get the assets

Scaleborn is built on marketplace and free assets that aren't redistributed in this repository. Get each one from its creator under its own license. Most come from [Fab](https://www.fab.com), and many are free; the storefront shows the current price and formats. Where a listing's exact page isn't recorded in the project, the table links a Fab search or says so.

### Environments and regions

| Pack | Used for |
| --- | --- |
| [Pirate Island](https://www.fab.com/listings/3074f764-da0c-4b18-8687-1c246fe361f4) | Pirate Beach and Pirate Bay |
| [Atlantis Ruins](https://www.fab.com/listings/7daaf336-d19a-4510-8151-92818bb48cf6) | The ruins off Pirate Bay |
| [Fantasy Alchemist House Environment](https://www.fab.com/listings/19260bce-0be4-4aec-b011-a2e842ccc9a0) | Scarlett's home |
| [Dragon Cave](https://www.fab.com/listings/a7000a7c-c5fe-45f3-b8df-3e85c576b6c1) | Dragon Cave and the Demonic Spider arena |
| [Dwarven Citadel Megapack](https://www.fab.com/listings/836bcc0d-025f-437c-bc0c-42c8b644b0eb) | Dungeon off Dragon Cave |
| [Volcano Land](https://www.fab.com/listings/16d3e88d-6e0c-44e1-9d5d-b421d3ff1ca1) | Volcano Land and the Infernal Dragon Demon arena |
| [Roman Volcanic Temple](https://www.fab.com/listings/5607bf58-41c0-4363-9ba2-676a4f86727c) | Temple dungeon off Volcano Land |
| [Medieval Kingdom](https://www.fab.com/listings/42d4a792-2b66-423d-9b20-84d6b2c578d8) | Castle town and keep, and the Southeast Coast harbor |
| [Elven Winter Watchtower Environment](https://www.fab.com/listings/e93a90d1-9e74-4ca1-b757-1c08afc9469f) | Outpost off the Medieval Kingdom, and the snowfall effect |
| [Native American Village](https://www.fab.com/listings/1f2589eb-6279-4991-a3c3-b593b77598f8) | Plains Village and Vaelith's approach |
| [Modular Post Apocalyptic Desert Environment](https://www.fab.com/listings/be5ed72e-f542-41f4-b747-bdb343eef609) | The Ashen Wastes |
| [Mountain (Ancient Mountain)](https://www.fab.com/listings/05571320-3950-409f-a77f-e3ee4b36b5b5), [Demonic Village](https://www.fab.com/listings/04e7146d-05a9-4be4-8b83-958f0af36b7a), [Modular Castle](https://www.fab.com/listings/826f1b55-01e2-4272-993d-ea142a264f9f), [Modular Gladiator Arena](https://www.fab.com/listings/13f7220f-0865-4cac-b80e-d1259c8a8683) | Southeast Coast shrine, village, fortress, and arena |
| [Modular Viking Village](https://www.fab.com/listings/a72879ea-577a-4125-bde8-25fdd51060cf), [The Bone Temple](https://www.fab.com/listings/6e0f1619-2a1f-4184-b61a-4b35985dc8d7), [Graveyard, Cemetery](https://www.fab.com/listings/a91e07d8-8535-4afd-9125-e8ba9ffdc71a) | Northeast Reach harbor, temple terrace, and churchyard |
| [Modular Castle & Dungeon](https://www.fab.com/listings/580d5f13-5e27-4f99-8b6b-a2223874d7cc), [Modular Cave](https://www.fab.com/listings/59d4daf0-4424-4ad0-a4b5-47e95ff840aa), [CryptForge](https://www.fab.com/listings/c298771f-fb40-4a3f-9d41-57c930e91677) | Castle of Eternal Mist, Hidden Tomb, and CryptForge |
| [Free Dark Fantasy Stone Statue, Pedestal, and Sword](https://www.fab.com/listings/9aceb3ef-8c74-432b-b83a-4edfa957926f) | The Vigil of Stone in Northeast Reach |
| [Modular Medieval Town, Docks](https://www.fab.com/listings/9bec871e-2d9b-4261-aa26-868d4300f81a) | Environment asset library |
| [Nanite Foliage Vol1](https://www.fab.com/listings/166f44e3-a98e-499d-8e2e-99ca905a9798) | Vegetation |

### Terrain, sky, water, and effects

| Pack | Used for |
| --- | --- |
| [DynamicDesert+SlideSystem](https://www.fab.com/listings/a33124ee-0210-45fd-a738-b8dd5b02f866) (free, UE 5.1) | The slide system on sand, ash, and snow, its animations and dust, and the sand physical material |
| Quixel Megascans surfaces (free on Fab): [Fresh Windswept Snow](https://www.fab.com/listings/ec86c3b5-c11c-4746-a98b-45c7f0da0821), [Snow Covered Ground](https://www.fab.com/listings/0c8fb9d6-36d5-4eac-9ecf-abbe2bfe4d46), [Windswept Snowy Stones](https://www.fab.com/listings/3a3c3231-76c5-417e-a133-16851b9be193), [Ice Cliff](https://www.fab.com/listings/8a645df2-10b3-4960-ac1b-25d1ea0ddf9d), [Ice Wall](https://www.fab.com/listings/3dc62a92-623c-4641-8adf-f820da772e40) | Southeast Coast snow: main cover, edge with grass showing, steep snowy stone, and ice on the coastal drops. Download the 8K EXR texture sets. |
| More Megascans surfaces, imported for later use: [Snow Covered Ground (patchy)](https://www.fab.com/listings/1b647055-1e55-4d1b-88e8-8d7cb721339a), [Fresh Snow](https://www.fab.com/listings/b863b084-b253-4bb6-8acd-8b703d04aba7), [Chunky Snow](https://www.fab.com/listings/12e9ad8b-b21a-4a99-bcac-833bf6ab8c3d), [Old Trampled Snow](https://www.fab.com/listings/7340b3cf-5503-4ba3-bb9c-9f52b0f2df3c), [Dirty Snow](https://www.fab.com/listings/8b972763-c5cc-49b7-8812-c82cf41d7080), [Snow Cliff](https://www.fab.com/listings/3e6971d7-95c0-4d0b-a9c0-0430758de77f), [Icelandic Glacier](https://www.fab.com/listings/e2b4598e-5123-4f8c-b274-2027db038b82), [Frozen Lake](https://www.fab.com/listings/3c70ccb9-fdb3-4e06-84fc-78c166fc7222), [Footprints on Snow](https://www.fab.com/listings/4ec640b7-023e-4252-b05f-cdc1b77675b9) | Converted by `convert_snow_textures.py` and imported under `Scaleborn/Environment/Snow/Textures` |
| [Good SKY](https://www.fab.com/listings/6eb8de95-710e-45cf-a029-e48e709aef03) | Sky |
| [Volumetric Super Storm](https://www.fab.com/search?q=Volumetric%20Super%20Storm) (Fab search) | Volumetric storms (`ScalebornStorm`) |
| [Procedural Sea Waves](https://www.fab.com/listings/2b11f781-970a-4c37-9ab2-90d16137555f) | Shore and open-water wave ambience (a MetaSounds audio pack) |
| [Heat Haze Post Process](https://www.fab.com/listings/f8892564-3a68-4030-aea9-03e7aaaf5c10) | Heat distortion |
| [Smoke Pack](https://www.fab.com/listings/646a9bf6-ee9c-49f9-b997-540a81207eea), [Wind VFX](https://www.fab.com/listings/9a43e3f8-1375-4dbc-b8c6-bfe10fe8a7cd), [Free Blood VFX](https://www.fab.com/listings/e91427a9-d3dd-448e-96ce-357a7c233107) | Smoke, wind, and combat effects |

### Games By Hyper

| Pack | Used for |
| --- | --- |
| [Hyper Building System v4](https://www.fab.com/listings/711b4825-55da-4f9a-a8bb-70b2b2fbb8fe) | Construction bays at Scarlett's home |
| [Hyper Farming System v4](https://www.fab.com/listings/d6034204-f415-4130-8743-888897a4ee17) | Berry planters at Scarlett's home |
| [Hyper Lock and Lockpicking System v4](https://www.fab.com/listings/ed7c7d68-85bf-4269-82f5-6ffa172ac162) | The temple sanctum lock |
| [Hyper Actor Health System v4](https://www.fab.com/listings/aad34d8d-6ad7-4c64-b48b-6cea2548842a), [Hyper Cave Building Toolkit v4](https://www.fab.com/listings/746db2af-35ce-4b2c-8f21-8b780cfa4cc0), [Hyper Character Previewer v4](https://www.fab.com/listings/586deaea-be5d-4954-8eca-71231260df06), [Hyper Combat Framework v4](https://www.fab.com/listings/36478bd2-e827-4381-9b82-c3e20a3c59b0), [Hyper Footstep System v4](https://www.fab.com/listings/006d979f-317d-4296-b12b-37c4b63e7c1a), [Hyper Object Pooler v4](https://www.fab.com/listings/190185e3-c014-4fca-b64e-f0f3af85a7f5) | Imported and smoke-tested, not yet used in play |

### Characters, bosses, and the dragon

| Pack | Used for |
| --- | --- |
| [F3 Warrior Girl Scarlett](https://www.fab.com/listings/fb427ff5-aefd-431c-b4cb-7fede3313fe4) | Scarlett |
| [12+ Cape And Cloaks Vol 02 + Metahuman Guide](https://www.fab.com/listings/3c833f8d-9079-4728-bae1-ea413c0eb801) | Scarlett's capes |
| [Mutable Sample](https://www.fab.com/listings/209e82f6-ad40-4253-b565-d2f65b12efe7) | The rider appearance graphs |
| The dragon (`Content/Dragon`: `SK_Dragon`, 62 animations, control rig, `BP_DragonCharacter`) | A Fab purchase; the exact listing isn't recorded in the project. Restore it from the local backup. |
| PolyReady free bosses: [Abyssal Empress](https://www.fab.com/listings/279e302c-0aa1-4872-aa33-6b67808cfa5e), [Abyssal Reaper](https://www.fab.com/listings/3bc87444-d244-47c6-96d0-1528b3321214), [Ammit's Bloodline](https://www.fab.com/listings/6ba4e46b-645f-4896-918d-96d8be1b8b79), [Bloodfrost Revenant](https://www.fab.com/listings/b92dff36-567a-4f09-9726-688ed23267ab), [Demonic Spider](https://www.fab.com/listings/6cd4cfee-3247-49e6-af10-9fadb0c7f0e4), [Infernal Dragon Demon](https://www.fab.com/listings/03ec6f2b-9512-4cb3-831a-530271759649), [Vaelith](https://www.fab.com/listings/f0c29993-736c-4339-a58d-978f3c553753) | The seven world bosses. The import scripts add their expanded animation sets. |
| Paragon: [Rampage](https://www.fab.com/listings/0807cf74-08fd-4a33-8c8d-f33c9439fb1f), [Sevarog](https://www.fab.com/listings/a4882b5e-cfad-4830-a3dd-46a6c31a79b2), [Boris](https://www.fab.com/listings/2e32cbb8-b415-4c39-962f-a687c64263bd), [Grux](https://www.fab.com/listings/8c4bac2c-f7f7-4632-a644-47f4e104f5d8), [Revenant](https://www.fab.com/listings/a5f05f30-d6bd-48b4-9b41-5f3012c7e95d) | Optional encounters in Northeast Reach and the Southeast Coast |
| Fantasy Villagers and NPCs (20, GLB) and RPG Enemies Vol 2 (29, GLB) | Villagers and regional enemies. Local archives; the storefront isn't recorded in the project. |
| [Bitpart Medieval Archetypes](https://www.fab.com/listings/ba2be968-a246-4b58-83bd-778505862315) | Villager fidgets, weeding, and dancing |
| Fish meshes (`Content/Fish`, from `Fish.zip`, a UE 4.24 project, plus the Fab fish under `SourceArt/Fish`) | Fish schools and catchable fish. The exact listings aren't recorded in the project. |

### Animation

| Pack | Used for |
| --- | --- |
| [Dragon Ride Animation](https://www.fab.com/listings/ba0f80b2-036d-458a-b2c9-c8403f55f5bb) | Mounting, riding, and dismounting |
| [Close Combat Animation Bundle](https://www.fab.com/listings/36a976db-34aa-4b1e-b31a-b276dbbbe06e), [Dual Sword Kit](https://www.fab.com/listings/8e231044-e5e5-4585-b4df-d21b83b8ed80) | Swords and hand-to-hand |
| [Motifect Martial Arts Motion Pack](https://motifect.itch.io/motifect-martial-arts-motion-pack) (itch.io) | Martial arts |
| [BOW Animation Pack](https://www.fab.com/listings/1c108318-e577-4a67-9ab2-cc2b4464773c), [Mega Spear Animation Pack](https://www.fab.com/listings/a6f8de4a-b0a3-4b9b-8afc-bd6f1bf20bfa), [Giant Hammer Animations](https://www.fab.com/listings/1be590f1-320f-4ed1-aae6-5a32d334ad5f), [Psychokinesis Force](https://www.fab.com/listings/6a5e0c10-ddfe-4aa5-8fa9-11a049aaaf53) | Bow, spear, hammer, and psychokinesis |
| [Pistol and Rifle Locomotion Animations 1700](https://www.fab.com/listings/509f8c0a-3eb8-46cb-bda9-3cf1a48d6aa0) | Firearms |
| [Fishing Animation Pack](https://www.fab.com/listings/94175c6d-3791-4a83-aefd-cd1da9adedb1), [Free Animation Library](https://www.fab.com/listings/481ef75b-892b-424f-a213-f1cc058c9c19), [Free Crawl Animation](https://www.fab.com/listings/4a257c13-e58d-4078-b431-d41eea9516c7) | Fishing, swimming, crawling, and field actions |
| [Game Animation Sample, retargeted to the UE5 mannequin](https://www.fab.com/listings/259f8545-f820-47b3-8fc1-e8ec5458214d) | Takedowns, running tackles, and shoves (`GaspAnimationHolding58.zip`) |
| [Adobe Mixamo](https://www.mixamo.com/) | Traversal, field actions, and many combat moves |
| [Reallusion ActorCore](https://actorcore.reallusion.com/) | Twin handgun and dual-wield motions (three ActorCore ZIPs in `new animations/Human Animations`) |
| RamsterZ Free Anims Volume 1 and the Paragon Manny archive (`paragonanimationsretargetedtomanny.zip`) | Execution and combat clips. Local archives; the storefronts aren't recorded in the project. |

### Weapons and equipment

| Equipment | Fab listings |
| --- | --- |
| Firearms and siege | [45-70 Lever Action Rifle](https://www.fab.com/listings/af0cc18d-6601-4d22-a102-b2a848169816), [Free Revolver / Handcanon](https://www.fab.com/listings/89f1b307-8675-4eef-b706-6718105468c4), [Ballista Mounted Crossbow](https://www.fab.com/listings/3dfd95d1-6f6f-4c06-a659-b2bd374b713a) |
| Greatswords | [Ashen Oath](https://www.fab.com/listings/202054ca-4eda-45be-914a-8e2d66a699eb), [Blackthorn](https://www.fab.com/listings/75af1412-95b6-4755-a1ca-eb3b70baefc1), [Cursed Dark Fantasy Greatsword](https://www.fab.com/listings/024b1a4a-ce92-4615-9667-44e475e6a382), [Violet Shadow](https://www.fab.com/listings/f5b4c1d5-89a9-4d2b-8a22-bce864e111b7) |
| Swords and katanas | [Shattered Oath](https://www.fab.com/listings/9a341477-f9e2-44d6-95be-e8752e93ba6c), [Excalibur](https://www.fab.com/listings/7f46f5fa-fb1e-4242-b5d7-5c673db6030c), [Cosmic Galaxy](https://www.fab.com/listings/624ee5c1-cab4-4f0e-8bdb-2efe605d738e), [Rosethorn](https://www.fab.com/listings/962bd99c-59d1-4c34-98b1-6afb44289774), [Sapphire Katana](https://www.fab.com/listings/f9e0ab3f-ee06-45d2-b5d2-9f821a620ebf), [Obsidian Fang](https://www.fab.com/listings/fe845797-9ac3-4432-9e4c-452b00e5bbde), [Kage Ryu](https://www.fab.com/listings/d9fb4aad-76ca-4721-b4bf-cc4439bea6d0) |
| Shields | [Kraken Shield](https://www.fab.com/listings/109902aa-1bc5-4069-aff9-c0828d7fbead), [Medieval Knight Shield](https://www.fab.com/listings/5c421f6b-0cbe-43b0-9fd3-5b38e6d262eb), [Stylized Royal Fantasy Shield](https://www.fab.com/listings/1859968c-6485-42f3-87e2-2ca588de96d5), [Blooming Eclipse](https://www.fab.com/listings/20e3ca55-d703-4717-a9bb-c04024acdb1f) |
| Daggers and axes | [Dark Fantasy Curved Dagger](https://www.fab.com/listings/ee068a21-58b1-4815-a0b7-7dfe33472737), [Atris Axes](https://www.fab.com/listings/3905779c-7035-4a17-a28d-9d215336ea53), [The Royal Guard's Golden Axe](https://www.fab.com/listings/4371f025-b271-4023-b83a-339e90bf9195) |
| Thrown weapons | [Dark Leaf Blade Shuriken](https://www.fab.com/listings/69d802ad-6111-425f-a780-022656cbacd1), [Dark Fantasy Serrated Shuriken](https://www.fab.com/listings/22d7fcf2-d268-40c0-8c8e-f7cd5bf60254) |
| Chain knives | [Espadas del caos](https://www.fab.com/listings/7bd0562b-7b67-47c9-ab8c-deda36f8d737) (FBX) |
| Staffs and hammers | [RPG Magic Staff Pack](https://www.fab.com/listings/4ec48834-0b5e-4817-865e-0160950900b7), [Arcanexus Staff](https://www.fab.com/listings/364f1d9e-1d3a-49d4-8578-54847ae7c9fe), [Ruinbreaker Hammer](https://www.fab.com/listings/eab00515-e130-4e22-b23e-b7d709fca8bc), [Forged Disc Maul](https://www.fab.com/listings/4f4859b7-b1fa-48d2-80c8-63bb9554b5d1) |

### Gameplay plugins and systems

| Use | Sources |
| --- | --- |
| Movement, rope physics, and interaction | [CMC Plus](https://www.fab.com/listings/4c57a41f-4446-4299-b22f-e24d5ad5c138), [Dynamic Rope](https://www.fab.com/listings/17f62a8f-387b-48b0-9198-af7273dc3733), [Advanced Interaction System](https://www.fab.com/listings/7ff75833-1c75-45c8-99d2-bf05646b81c4), [Velocity Reflect Launch System](https://www.fab.com/listings/621cba9c-2d6c-4158-915a-b11b6dc31d7a) |
| Inventory and saving | [Advanced Modular Inventory System AAA](https://www.fab.com/search?q=Advanced%20Modular%20Inventory%20System%20AAA) (Fab search) |
| NPC dialogue | [Cometforge NPC](https://www.fab.com/search?q=Cometforge%20NPC) (Fab search) |
| Combat support | [Advanced Lock-on System](https://www.fab.com/listings/64d7a427-0ef8-4024-9fb8-d883975fa2b1), [Handy Action Base via Handy Combat Framework](https://www.fab.com/listings/f7d85aaa-09c6-49dd-97d7-299e384ba101), [RPG/Soulslike Stats System](https://www.fab.com/listings/924bce12-5249-4e27-83b2-cb7369859758) |
| UI and feedback | [Easy Display Custom Notification Widget](https://www.fab.com/listings/9283989c-bd26-4f2b-913b-2570300f1b4f), [Solid Compass and Ping System](https://www.fab.com/library/assets/985c3abe-c6e1-46f0-843e-ef58c6d1169e), [Radial Weapon Wheel](https://www.fab.com/listings/cd303657-74a6-48b8-9087-40969be0598d), [Screen Damage Indicator](https://www.fab.com/listings/eabd932e-a6e9-45aa-a93a-78a77f492709), [Footstep Kit Lite](https://www.fab.com/listings/a590fe62-bbb6-4ee6-9bde-971ca77589df) |
| Cloth and secondary motion | [Kawaii Physics](https://www.fab.com/listings/f870c07e-0a02-4a78-a888-e52a22794572), [Cloth Setup Kit](https://www.fab.com/listings/ba124e92-3dc5-4bcc-ac2f-8a2de165b248) (optional) |
| Fish movement | [Simple Fish Movement Template](https://www.fab.com/listings/f6ea4830-16b9-48ea-ae09-9510cb637d87) (Fab lists UE 5.2–5.3; the project carries a 5.9 port) |

## Project layout

| Path | Contents |
| --- | --- |
| `Source/Scaleborn/` | The game module: rider and dragon controllers, animation and action components, regions and streaming, bosses, executions, population, world map, sliding, snow, fish, and sea ambience |
| `Scripts/` | Unreal, Blender, and Python scripts for imports, content builds, map setup, playtests, and review recordings |
| `Config/` | Engine, game, and input configuration |
| `Docs/` | [Development status](Docs/Development%20Status.md), [Southeast Coast](Docs/Southeast%20Region%20Plan.md), [Northeast Reach](Docs/Northeast%20Region.md), [Fatal executions plan](Docs/Fatal%20Executions%20Plan.md), and the README images in `Docs/Media/` |
| `Content/`, `SourceArt/`, vendor `Plugins/` | Local only (not in git): marketplace content, source art, and installed vendor plugins |

## Development status

The [development status](Docs/Development%20Status.md) records what's implemented, which playtests cover it, and what's left. Open items include the shared fatal-execution system, integrating the remaining Hyper packs, a full end-to-end dragon dive and resurfacing check, and an integrated regression across all bosses and shard gates.
