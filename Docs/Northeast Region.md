# Northeast Reach

Northeast Reach is a coastal island far northeast of Pirate Bay. Its road runs from the fjord landing through a Viking village and churchyard, then climbs to the Castle of Eternal Mist. Two branches lead to the Bone Temple and the Hidden Tomb trailhead.

| Stop | What’s there | Fab source |
| --- | --- | --- |
| Fjord landing and village | A walkable timber pier, moored boats, a lookout, village buildings, and a resupply hearth | [Modular Viking Village](https://www.fab.com/listings/a72879ea-577a-4125-bde8-25fdd51060cf) |
| Churchyard | Grave rows, the Vigil of Stone monument, a watchful sentry, and the mausoleum approach to CryptForge | [Graveyard, Cemetery](https://www.fab.com/listings/a91e07d8-8535-4afd-9125-e8ba9ffdc71a), [Stone statue, pedestal, and sword](https://www.fab.com/listings/9aceb3ef-8c74-432b-b83a-4edfa957926f) |
| Bone Temple | A ritual terrace guarded by a charger and an archer | [The Bone Temple](https://www.fab.com/listings/6e0f1619-2a1f-4184-b61a-4b35985dc8d7) |
| Castle of Eternal Mist | An open courtyard between two gates, defended by a shield guard, charger, and archer | [Modular Castle & Dungeon](https://www.fab.com/listings/580d5f13-5e27-4f99-8b6b-a2223874d7cc) |
| Hidden Tomb | A rocky trailhead and a fixed dungeon with mural-lined chambers | [Modular Cave](https://www.fab.com/listings/59d4daf0-4424-4ad0-a4b5-47e95ff840aa) |
| CryptForge | A fixed crypt dungeon beyond the churchyard mausoleum | [CryptForge](https://www.fab.com/listings/c298771f-fb40-4a3f-9d41-57c930e91677) |

## Getting there

From Pirate Beach, fly northeast toward **X +230,500 cm, Y +224,400 cm**, about 3.2 km from the world origin. The pier and the walled keep on the ridge mark the coast. Land on the open ground above the pier or in the meadow behind the village, then follow the cobbled road to the village hearth and the inland fork.

Use **E** at the Hidden Tomb arch or the CryptForge entrance near the mausoleum. Each dungeon has three guards. Defeat all three to open the inner gate and reach a rest and resupply hearth. Return to the arrival chamber and use **E** at the exit to surface at the same trailhead or churchyard.

## Local setup in Unreal Engine 5.9

1. Acquire the six packs through Fab. Select **Unreal Engine** for Viking Village and add the native **5.8** package to Scaleborn. The village uses its meshes and materials under `/Game/Viking_Village`.
2. With the other five native Unreal packs unpacked in Epic’s vault, run [`install_northeast_packs.ps1`](../Scripts/install_northeast_packs.ps1). Use `-Vault` for a custom vault and `-VikingCache` if the unpacked Viking package is in a different cache. The installer accepts packs already in the project and can mount unpacked content at the original Unreal paths.
3. Run [`setup_northeast_reach.py`](../Scripts/setup_northeast_reach.py) in Unreal Editor with Geometry Scripting enabled. It saves `LV_NortheastReach`, `LV_NortheastHiddenTomb`, and `LV_NortheastCryptForge` under `/Game/Scaleborn/World/Locations`. The island streams into Pirate Beach and uses the main world’s ocean and sky.
4. Run [`test_northeast_reach.py`](../Scripts/test_northeast_reach.py) with `UnrealEditor-Cmd` and `-ExecutePythonScript` to repeat the Pirate Beach Play In Editor checks. The script writes `Saved/northeast_reach_playtest.json`.
   Set `SCALEBORN_TEST_NORTHEAST_FLIGHT=1` to start with the mounted crossing and save `Saved/northeast_reach_flight_playtest.json`. Set `SCALEBORN_CAPTURE_NORTHEAST=1` with rendering enabled to save screenshots under `Saved/Review/NortheastReach`.

## Verified in UE 5.9

The editor unity build passed. The automated flight mounted at Pirate Beach, crossed the sea, streamed the island in flight, and landed and dismounted near the village. The on-foot playtest walked the pier and the road into the village and checked ground collision at six landmarks and 128 road points. It verified 33 Viking Village architecture and prop placements from the native Unreal pack and the roles of all six outdoor guards.

Scarlett entered and exited both dungeons using normal interaction input. Scripted damage defeated the guards, and the test verified that each gate opened and that Scarlett could walk to the hearth and back to the exit. Using each of the three hearths restored Scarlett’s health. The island and both dungeons unloaded on return to Pirate Beach. Rendered screenshots cover the pier, village, and both vaults.
