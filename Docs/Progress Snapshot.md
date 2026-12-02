# Progress snapshot

Campaign 1 continues to use `ScalebornShatteredOath`. Campaigns 2 and 3 add `_Campaign2` and `_Campaign3` to the slot name. Snapshot version 2 writes Scarlett’s player state, world state, and completed resident memory in the same serialized object. Explicit PIE saves use `ScalebornInventoryPIE` or a separate suffix supplied by `-ScalebornFixtureSlot`. PIE does not autosave to the production slot.

| Field | Live authority | Restore and migration rule |
| --- | --- | --- |
| Inventory, equipment, and quick swap | Scaleborn inventory and rider equipment | Preserve the existing inventory version and definition validation. Restore owned equipment after inventory, then update the quick-swap wheel. |
| Attributes | The loaded `BPC_stats` instance | Store internal enum names. Restore recognised values before recomputing derived stats. The initialized vendor defaults apply to missing fields. |
| Level, spendable currency, and next upgrade cost | The loaded `BPC_Leveling` instance | Restore the fields directly. Purchases and reward events only run during gameplay. Missing fields use initialized vendor defaults. |
| Current and maximum health | Native Fab gameplay component and vendor MaxHealth derivation | Recompute the maximum, then clamp saved health. An older save defaults to the derived maximum. A snapshot taken during defeat starts alive at full health. |
| Firearms | Native rider actions | Persist right and left handgun rounds independently, rifle rounds, each reserve, and the next handgun side. Clamp to current capacities. An older save gets the current first-session load. |
| Story, boss victories, settlements, camps, and homestead | Existing Shattered Oath progress fields | Keep existing IDs. Reconcile registered live outdoor encounters against the loaded victory flags and refresh their shard gates. |
| Resident memory | Scaleborn game-instance subsystem and Cometforge | Restore the memory in the same checkpoint as the world. Versions 0 and 1 start with empty resident memory. Saves capture completed turns. [Resident dialogue and saves](Resident%20Dialogue%20and%20Saves.md) |
| Input, audio, and graphics | User settings | Save separately from gameplay. |
| Temporary motions and dragon state | Current gameplay session | A load resets Scarlett's active combat transactions. Dragon recovery continues in a live session, and a new session starts a new dragon at its initial state. Defeat recovery uses the original Pirate Beach spawn. |

The use-provision operation validates eligibility, stages the heal, and spends one item inside the same guarded operation. A failed spend restores the original health. Loading clears a queued autosave before reading the slot.

The write path serializes the new snapshot, keeps the last readable snapshot in `_Previous`, and retains the first version-zero file in `_Legacy`. If the new primary file is unreadable, a readable previous backup is offered through the usual load path. A readable future schema is rejected and protected from writes. Health and ammunition changes mark the session dirty. Manual save, progress autosave, and normal session exit capture those resources together.

## Verified fixture

The Pirate Beach PIE fixture used an isolated slot and UE 5.9.0 build 60351404. Starting at 100 health with one trail ration, the test consumed the ration for 145 health, rejected a second use, and loaded back to 100 health and one ration in ten consecutive paused cycles. The version-zero fixture retained its collected shard, used the local default of 2,100 maximum health, and wrote a separate legacy backup. The outdoor Wreck guardian count was one before victory, zero after loading the victory, and one after each of three rewinds.

The same fixture bought one Vigor level and restored level 1, 900 currency, 1,962 of 2,200 health, and the recorded attributes after further changes in the live session. It restored 5 rounds in the right handgun and 6 in the left after a second shot. The production save's SHA-256 matched the initial backup after the PIE run.

A separate case corrupted the isolated primary slot after writing two snapshots. A load restored the previous save's health and preserved both files. The subsequent explicit save replaced the corrupt primary and kept the previous backup byte for byte.

The standalone fixture ran in two `UnrealEditor -game` processes on the same isolated `-UserDir`. The first exercised the pause menu and next-tick autosave. The second restored 145 health, zero rations, level 4, 675 currency, Strength 14, the corresponding melee modifier, expedition discovery and steps, all three loaded ammunition counts, both reserves, and the alternating handgun state. The two logs are `Saved/PlanVerification/StandaloneSnapshotWrite.log` and `Saved/PlanVerification/StandaloneSnapshotRead.log`.

The PIE fixture command-line flags are documented in `Scripts/test_master_repairs.py`. For a standalone rerun, use `-ExecCmds="scaleborn.TestStandaloneSave Write"` with `-UserDir` and `-ScalebornFixtureRoot` pointing to the same fresh folder whose name starts with `ScalebornStandaloneVerification-`. Start a new process in that folder with `scaleborn.TestStandaloneSave Read` for the cold-load check. Abrupt power-loss recovery remains open.
