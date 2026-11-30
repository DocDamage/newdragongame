# Southeast Region Plan

The playable coast uses all five Fab packs in UE 5.9.

The Southeast Coast begins at the harbor landing about 2.5 km from the Pirate Beach map origin. The walk-in arena sits outside the town. The inland road crosses a separate fortress, climbs to the Messenger Shrine, then descends into the cursed village and cemetery.

## Locations and Fab packs

- **Coastal castle town.** A timber pier leads to the harbor market and a walk-in inn with a resupply hearth. [Medieval Kingdom on Fab](https://www.fab.com/listings/42d4a792-2b66-423d-9b20-84d6b2c578d8)
- **Roadside fortress.** A shield guard and archer defend the courtyard between two gates. [Modular Castle on Fab](https://www.fab.com/listings/826f1b55-01e2-4272-993d-ea142a264f9f)
- **Mountain shrine.** The road climbs to the Messenger Shrine before descending through the pass. A side trail leads to an overlook and a resupply hearth. [Ancient Mountain on Fab](https://www.fab.com/listings/05571320-3950-409f-a77f-e3ee4b36b5b5)
- **Cursed village and cemetery.** A charger and archer guard the village. A shield guard patrols the cemetery lane below it. [Demonic Village on Fab](https://www.fab.com/listings/04e7146d-05a9-4be4-8b83-958f0af36b7a)
- **Gladiator arena.** Enter from the harbor road. Clear the opening shield guard, charger, and archer, then defeat the two reinforcements to unlock the winners’ brazier. [Modular Gladiator Arena on Fab](https://www.fab.com/listings/13f7220f-0865-4cac-b80e-d1259c8a8683)

## World placement and setup

The region streams around world coordinates **X −172,000 cm, Y +192,000 cm**. Fly southeast from Pirate Bay and land on the harbor side, at about **X −161,500 cm, Y +187,300 cm**. From the landing, follow the cobbled road into town. The arena is on the road just outside town, and the inland fork leads to the fortress, shrine, village, and cemetery.

Use **E** at the Harbor Inn hearth, the shrine overlook, and the arena brazier after clearing both rounds. You can leave the ring through the main entrance throughout the trial.

1. With the five packs unpacked in Epic's vault, run [`install_southeast_packs.ps1`](../Scripts/install_southeast_packs.ps1). Use `-Vault` for a custom vault or `-ArenaCache` when the unpacked arena is in a different vault.
2. Run [`setup_southeast_coast.py`](../Scripts/setup_southeast_coast.py) in UE 5.9 with Geometry Scripting enabled. It writes `/Game/Scaleborn/World/Locations/LV_SoutheastCoast` and its terrain. The project already enables HDRI Backdrop and virtual textures. The coast uses the main world’s ocean and lighting.
3. Run [`test_southeast_coast.py`](../Scripts/test_southeast_coast.py) in a dedicated Play In Editor session to check streamed collision, foot routes, the arena trial, and the inland fights. Set `SCALEBORN_SOUTHEAST_TEST_SECTION=arena` or `inland` to replay either route on its own. Set `SCALEBORN_CAPTURE_SOUTHEAST=1` with rendering enabled to capture views during the run.
4. Run [`test_southeast_flight.py`](../Scripts/test_southeast_flight.py) with rendering enabled to repeat the mounted crossing and return. It writes its report and screenshots under `Saved/`.

## Verified in UE 5.9

The rendered UE 5.9 round trip covered about 2.49 km each way between Pirate Beach and the Southeast Coast. The coast streamed in about 796 m before the harbor landing after the southeast crossing was given an earlier load and kept clear of competing Castle Town and desert loads. Scarlett landed and dismounted at both ends. The island unloaded on the return. The flight report is in `Saved/southeast_flight_playtest.json`, with screenshots under `Saved/Review/SoutheastCoast`.

The arena playtest walked from the pier through the inn and into the ring. Scarlett defeated all five enemies across both rounds using rifle shots and evasions, gained 200 health at the unlocked brazier, and walked out through the arena entrance. The report is in `Saved/southeast_coast_arena_playtest.json`.

The inland playtest defeated two guards at the fortress, two in the cursed village, and one at the cemetery. Scarlett crossed the mountain pass, walked the overlook trail in both directions, and recovered 105 health at the shrine hearth. The tests verified 10 landmarks, 107 road surface samples, and 567 capsule sweeps for headroom and side clearance. The report is in `Saved/southeast_coast_inland_playtest.json`.
