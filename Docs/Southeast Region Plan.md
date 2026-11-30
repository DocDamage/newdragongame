# Southeast Region Plan

**Status** First local build saved in UE 5.9 with assets from all five packs.

The Southeast Coast begins at the harbor landing about 2.5 km from the Pirate Beach map origin. The walk-in arena sits outside the town. The inland road crosses a separate fortress, climbs to the Messenger Shrine, then descends into the cursed village and cemetery.

## Locations and Fab packs

- **Coastal castle town.** Use Medieval Kingdom’s modular buildings and interiors to create a distinct coastal hub. Scaleborn’s existing Medieval Kingdom keep already uses this kit. [Medieval Kingdom on Fab](https://www.fab.com/listings/42d4a792-2b66-423d-9b20-84d6b2c578d8)
- **Roadside fortress.** Use Modular Castle for a separate fortress overlooking the road from the coast to the shrine and Demonic Village. [Modular Castle on Fab](https://www.fab.com/listings/826f1b55-01e2-4272-993d-ea142a264f9f)
- **Mountain shrine.** Use Ancient Mountain for the highland landmark, shrine destination, and pass that connects the inland road to the far side of the mountain. [Ancient Mountain on Fab](https://www.fab.com/listings/05571320-3950-409f-a77f-e3ee4b36b5b5)
- **Cursed village and cemetery.** Use Demonic Village’s preassembled settlement and cemetery for the hostile area beyond the mountain pass. [Demonic Village on Fab](https://www.fab.com/listings/04e7146d-05a9-4be4-8b83-958f0af36b7a)
- **Gladiator arena.** Place a walk-in arena just outside the coastal town. Use Scaleborn’s existing enemies for combat trials. [Modular Gladiator Arena on Fab](https://www.fab.com/listings/13f7220f-0865-4cac-b80e-d1259c8a8683)

## World placement and setup

The region streams around world coordinates **X −172,000 cm, Y +192,000 cm**. Fly southeast from Pirate Bay and land on the harbor side, at about **X −161,500 cm, Y +187,300 cm**. From the landing, follow the cobbled road into town. The arena is on the road just outside town, and the inland fork leads to the fortress, shrine, village, and cemetery.

The harbor has a resupply hearth. The fortress, village, and arena use authored groups of existing Scaleborn enemies. The arena has a south entrance, and the first group includes a shield guard, charger, and archer.

1. With the five packs unpacked in Epic's vault, run [`install_southeast_packs.ps1`](../Scripts/install_southeast_packs.ps1). Use `-Vault` for a custom vault or `-ArenaCache` when the unpacked arena is in a different vault.
2. Run [`setup_southeast_coast.py`](../Scripts/setup_southeast_coast.py) in UE 5.9 with Geometry Scripting enabled. It writes `/Game/Scaleborn/World/Locations/LV_SoutheastCoast` and its terrain. The project already enables HDRI Backdrop and virtual textures. The coast uses the main world’s ocean and lighting.
3. Start Pirate Beach. Use [`test_southeast_coast.py`](../Scripts/test_southeast_coast.py) in a dedicated Play In Editor session to check the stream boundaries, landmark collision, enemy roles, and the harbor and arena paths.

## Verified in UE 5.9

The editor unity build and the automated Pirate Beach playtest passed. The playtest checked the island loading from the sea approach and unloading on return, walkable collision at all seven landmarks and 100 road points, keyboard movement from the landing to the harbor and through both directions of the arena entrance, and the roles of all seven encounter enemies. The local results are in `Saved/southeast_coast_playtest.json`.

## Remaining work

- Fly the full route from Pirate Bay and back in the rendered game and review the landing approach, light, terrain materials, and sightlines.
- Balance the first arena fight and the encounters on the inland route. The first build has one starting arena group.
- Review the building interiors and the mountain pass for collision, environmental detail, and opportunities for side paths.
