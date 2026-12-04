# Scaleborn — Quest scenes and playable route v1

Source baseline: 03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca. Authored on December 3, 2026. **New design and offline state specification; not installed gameplay.**

## Purpose and boundaries

This packet turns three existing world-bible branches into authored scenes and explicit state transitions. The current Tide Cave, Ice Caves, Lava Vents, settlement services and sword gates remain the underlying anchors. New dialogue, residents, outcomes, schedules and local state keys are proposed additions. User approval to do this design work does not silently ratify every proposed lore name in the earlier bible.

Dani is 21 and keeps her ancestral knowledge. Onyx remains her traveling partner. The antagonist learns of her survival at the midpoint through an authored information chain. Five guardian fragments restore Shattered Oath from the starting hilt; Rime Warden is a separate keep prerequisite and awards no fragment. Only the Dani + Shattered Oath finale action delivers the required killing blow. Both survive the hopeful ending.

## Runtime state contract

Native completion is bit 256 in ExpeditionSteps; Started is bit 1 and TurnedIn is bit 2. Read native progress through GetExpeditionSteps. Do not overwrite an existing cave bitfield with a new local-state ordinal. The new Local.* IDs live in a separate proposed LocalQuestStates map, with a separate LocalQuestOutcomes map and RewardReceipts set in the same campaign snapshot transaction.

Native observation adapters emit prerequisite events only after verifying the current world. A generated resident reply cannot emit any of these events, set outcomes, mint rewards or supply an authoritative clue. Dialogue display and voices may be interrupted; state commits only after the explicit authored action completes.

Each final branch shares one quest-level completion receipt. Re-entry, streaming, dialogue replay and duplicate callbacks never grant a second payout. Completing a native cave keeps its native entitlement; a new local branch is a distinct activity with its own receipt. A missing reward definition aborts the entire proposed transaction. A failed save does not partially grant the outcome.

Old saves initialize the three new quests to Locked, then reevaluate native prerequisites. They preserve owned equipment, attributes, currencies, ammo, shard flags, resident memory and native services. Completed native activities never replay their original rewards during migration. Scene actors derive from native and new states after each stream-in.

Onyx speaks privately to Dani through telepathy. Lines marked Onyx have audience Dani_private_telepathy; other residents cannot hear them. Dani explicitly relays a remark before any resident answers its content. Text-only dialogue is sufficient for first-route acceptance. Nonessential voice, bespoke resident meshes and cinematic camera work can follow. These scenes use a fixed authored script for quest facts and choices.

## The Story He Came Home With

**ID:** Local.Tidemark.ErenReturn · **Location:** Tidemark

Help Eren choose how to return to ordinary deck work after the beacon brings him home.

**Availability:** native.TideCave.complete, native.Tidemark.beacon_lit, native.Tidemark.Eren.present.

**Reward:** Bounty.LocalTask, once through Local.Tidemark.ErenReturn.Completion. Both resolutions receive the same gameplay payout. Proposed economy amounts are defined in the companion progression package.

| From | Player/world event | Required facts | To | Reward |
| --- | --- | --- | --- | --- |
| Locked | native_prerequisites_observed | native.TideCave.complete, native.Tidemark.beacon_lit, native.Tidemark.Eren.present | Available | — |
| Available | defer | — | Deferred | — |
| Deferred | resume | — | Available | — |
| Available | hear_eren_confession | resident.eren.available | Confided | — |
| Confided | speak_at_moored_boat | boat.moored, resident.eren.available | LaunchStopped | — |
| LaunchStopped | discuss_safe_choices | boat.moored | ChoiceReady | — |
| ChoiceReady | choose_public_truth | — | PublicTruth | — |
| ChoiceReady | choose_private_practice | — | PrivatePractice | — |
| PublicTruth | finish_supper_scene | scene.supper.finished | CompletePublic | Bounty.LocalTask |
| PrivatePractice | finish_landing_practice | scene.practice.finished | CompletePrivate | Bounty.LocalTask |

Leaving, streaming, combat and cancelled dialogue preserve the last committed state. Resume at the next authored beat; never restart a reward transaction.
The player may defer without failing the main campaign; original settlement services remain available.

### The reserved bowl

**Scene:** TD.Arrival · **Trigger:** First greeting after Eren is restored

Mara checks the tide marks; Bessa leaves a bowl beside the shared fire. Eren is never spawned before the native restoration.

**Mara:** The beacon held. Eren came in with the last boat.

**Dani:** You sound as if you counted him twice.

**Mara:** Three times. The first was through spray.

**Bessa:** His portion is cold. He has been explaining his courage to everyone except his supper.

**Eren:** You make it sound like I stood on a table.

**Bessa:** You borrowed a crate. I noticed.

**Onyx:** Does a crate make the story taller?

**Dani:** Only until somebody asks him to climb down.

### A place below the gunwale

**Scene:** TD.Confession · **Trigger:** Player speaks privately with Eren

Eren splices a net at the sheltered landing. Do not stage a dangerous unsupervised departure.

**Eren:** I was under the sail when the light came. I thought if nobody saw me shaking, it would stop.

**Dani:** Did the boat need you standing up?

**Eren:** It needed another pair of hands. I could not make mine move.

**Dani:** Then tell Mara that. She cannot plan around the person in your story.

**Eren:** Bessa has already given that person a second bowl.

**Dani:** Bessa feeds people. You are allowed to be one.

**Eren:** I said I would take the night approach alone. Give them something true to repeat.

**Dani:** Where is the boat?

**Eren:** Still tied. I have not gone yet.

### Before the rope comes loose

**Scene:** TD.Launch · **Trigger:** Interact with Eren at the moored boat

Boat remains moored. A dialogue interaction replaces any timed death or escort-failure requirement.

**Dani:** Leave the rope where it is.

**Eren:** I know the approach.

**Onyx:** You are looking at the rope, not the water.

**Dani:** Onyx says you have been looking at the rope, not the water.

**Eren:** I know that too.

**Dani:** You can go back to work without making the sea judge you tonight.

**Eren:** What do I tell them?

**Dani:** We can tell the truth at supper. Or ask Mara for a daylight practice run, with somebody beside you.

**Eren:** And if I cannot make it funny?

**Dani:** Then I will survive a quiet supper.

### The shorter story

**Scene:** TD.Public · **Trigger:** PublicTruth branch; meal gathering

Stage the existing fire and seating. Bessa can use a shared resident rig.

**Eren:** I was frightened. I hid under the sail. The beacon brought the boat in; I did not.

**Mara:** Thank you for telling me.

**Bessa:** Was anybody hurt waiting for your hands?

**Eren:** No. But they should not have had to wonder where I was.

**Dani:** He is telling you now so the next crew can know.

**Mara:** Tomorrow, the nets. Day after, we see what your shoulder can bear.

**Bessa:** And tonight, the bowl you have been avoiding.

**Eren:** No speech with it?

**Bessa:** Eat before I find one.

### A daylight approach

**Scene:** TD.Practice · **Trigger:** PrivatePractice branch; player observes a short landing drill

Use the landing and moored boat as a short authored rehearsal. A fully simulated sailing sequence is unnecessary.

**Mara:** Say the markers back to me.

**Eren:** Split post. Pale stone. The beacon behind the shoulder.

**Mara:** And if the shoulder disappears?

**Eren:** We stop. We ask. We do not turn uncertainty into speed.

**Onyx:** That last one sounds like a rule Dani should keep.

**Dani:** I am standing perfectly still.

**Bessa:** So the great night voyage has become a lesson?

**Eren:** It has become tomorrow's work.

**Bessa:** Good. Tell me the rest when you are ready.

### A place at the fire

**Scene:** TD.ReturnPublic · **Trigger:** CompletePublic; later visit

Eren does light deck work; Bessa and Mara include him in supper.

**Eren:** Mara put me on nets. Apparently they do not care how brave I sound.

**Dani:** Excellent judges, nets.

**Bessa:** He has been on time. I am trying not to make a story of it.

**Onyx:** I could make it a very short story.

**Mara:** Let him have an ordinary day.

### The work is easier than the story

**Scene:** TD.ReturnPrivate · **Trigger:** CompletePrivate; later visit

Eren works more confidently. Bessa remains cordial but waits for an honest account.

**Eren:** I made the daylight approach twice. With Mara.

**Dani:** And stopped when you were unsure?

**Eren:** Before she had to tell me.

**Bessa:** That is a better story. I wish I knew why it was the second one.

**Eren:** I know. I am working on that part too.

### A very exact shell

**Scene:** TD.OffDuty · **Trigger:** Post-restoration ambient; no quest advancement

Bessa operates two shells on a low crate; no dedicated puppet asset required for prototype.

**Bessa:** This shell will not enter the harbor until the other shell completes its paperwork.

**Mara:** That shell is protecting everyone from a tide it has measured.

**Eren:** This third shell would like supper.

**Dani:** Finally, a position I can support.

**Onyx:** I would like the shell.

### Persistent outcomes

- **CompletePublic:** Eren is welcomed at supper; Bessa openly supports him; light deck work continues.
- **CompletePrivate:** Eren resumes work after a safe rehearsal; Bessa remains uneasy about the embellished story. No services or main quest gates close.

### Asset needs

- Reuse existing Tidemark beacon, fire, boat, lantern and net/rope props.
- Bessa is a proposed resident; reuse a compatible resident rig for the first route.
- Optional final dialogue voice recordings and simple seated/eating gestures.

## First Ice, Second Chances

**ID:** Local.Rimeharbor.SecondChances · **Location:** Rimeharbor

Find Orven on the existing Ice Caves approach and help him abandon an unsafe proof of courage.

**Availability:** native.Rimeharbor.discovered, native.Rimeharbor.greeting_heard.

**Reward:** Bounty.LocalTask, once through Local.Rimeharbor.SecondChances.Completion. Both resolutions receive the same gameplay payout. Proposed economy amounts are defined in the companion progression package.

| From | Player/world event | Required facts | To | Reward |
| --- | --- | --- | --- | --- |
| Locked | native_prerequisites_observed | native.Rimeharbor.discovered, native.Rimeharbor.greeting_heard | Available | — |
| Available | defer | — | Deferred | — |
| Deferred | resume | — | Available | — |
| Available | inspect_departure_marker | — | TracksFound | — |
| TracksFound | reach_safe_overlook | orven.on_safe_ground | OrvenStopped | — |
| OrvenStopped | hear_orven | — | ChoiceReady | — |
| ChoiceReady | choose_paired_return | — | PairedReturn | — |
| ChoiceReady | choose_refuse_challenge | — | MarkerRefused | — |
| PairedReturn | finish_safe_return | scene.safe_return.finished | CompletePaired | Bounty.LocalTask |
| MarkerRefused | finish_marker_scene | scene.marker.finished | CompleteRefused | Bounty.LocalTask |

Leaving, streaming, combat and cancelled dialogue preserve the last committed state. Resume at the next authored beat; never restart a reward transaction.
The player may defer without failing the main campaign; original settlement services remain available.

### Directions repeated

**Scene:** RH.Arrival · **Trigger:** First arrival scene

Inga briefs travelers; Pellan portions food; Orven repairs a boot.

**Inga:** Tell me the route back.

**Dani:** Blue wall, lower cairn, the cove on my left.

**Inga:** Good. People hear a direction differently when they say it.

**Orven:** Some of us have said it often enough.

**Pellan:** Some of us also said one bowl was enough. I have learned to check.

**Onyx:** I have made no such claim.

**Dani:** He would like you to keep his options open.

**Inga:** Then you are our easiest guest.

### The old challenge

**Scene:** RH.Departure · **Trigger:** Inspect Orven's abandoned work and departure marker

His repaired boot and fresh tracks point along an existing route. Do not require a new cave or a blizzard simulation.

**Pellan:** The song is older than any of us. Walk the ice road without looking back, and come home worth listening to.

**Dani:** A poor song for someone with an injured knee.

**Pellan:** He thinks Inga remembers only the day he needed carrying.

**Inga:** I remember the day I nearly left without him because he said he was fine.

**Dani:** Where does the safe path narrow?

**Inga:** Before the second blue wall. Catch him before it. Please.

### Where the tracks stop

**Scene:** RH.Orven · **Trigger:** Reach safe overlook

Orven sits before the hazardous stretch; no player-speed failure timer.

**Orven:** You can stop looking at my knee.

**Dani:** It is being more honest than your mouth.

**Orven:** She tells the story as if I am still on the rope behind her.

**Dani:** Have you told her what you need now?

**Orven:** To finish a road without being watched.

**Onyx:** A road is not a witness. It will not tell anyone you won.

**Dani:** We can bring Inga and make a proper return. Or you can end this challenge where everyone can see it.

**Orven:** I would like to stop proving I deserve to come home.

### A shared pace

**Scene:** RH.Paired · **Trigger:** PairedReturn branch

Short grounded return between safe markers; rope and lantern are visual props. Assist restores positions if streaming interrupts.

**Inga:** I brought the shorter rope.

**Orven:** You expected to drag me?

**Inga:** I expected us to disagree about the distance between us.

**Dani:** Agree on the next marker first.

**Orven:** Slow at the blue wall. Rest before the slope. You ask before taking my pack.

**Inga:** And you answer before your knee gives out.

**Orven:** Yes.

**Pellan:** I will put two bowls by the fire. Neither is a prize.

### A marker is not a debt

**Scene:** RH.Refusal · **Trigger:** MarkerRefused branch

Orven lays the ceremonial challenge marker flat; preserve actual navigation markers. A simple rigid prop animation is sufficient.

**Orven:** This is the challenge marker. The route cairns stay.

**Inga:** We both came back from that crossing.

**Orven:** I know. I do not want to keep walking it for an audience.

**Dani:** He is leaving the route intact. He is choosing what it asks of him.

**Inga:** I need time to hear that without hearing that day.

**Orven:** Take it. I will be at the bench. There are boots waiting.

**Pellan:** Then we can have a song about boots.

**Dani:** Surely we have suffered enough.

### Ask before lifting

**Scene:** RH.ReturnPaired · **Trigger:** CompletePaired return

The pair rehearse route directions together.

**Inga:** We changed the departure list. It includes what each porter can carry today.

**Orven:** She asked. I answered. A revolutionary arrangement.

**Dani:** Try it twice. See if it lasts.

**Pellan:** It has already improved supper.

### An ordinary bench

**Scene:** RH.ReturnRefused · **Trigger:** CompleteRefused return

Orven repairs boots; Inga maintains route notes; their meal remains awkward but shared.

**Orven:** The challenge is gone. The boots keep arriving.

**Inga:** The new directions name the resting place before the blue wall.

**Dani:** That sounds useful.

**Inga:** It is. We can agree on useful for now.

**Onyx:** Useful is a good place to sit.

### The wrong verse

**Scene:** RH.OffDuty · **Trigger:** Ambient after arrival

Pellan sings without a required composed melody in prototype; subtitle the exchange.

**Pellan:** And her eyes were like the soup at dawn—

**Inga:** Stars. Her eyes were stars.

**Pellan:** You do know every word.

**Inga:** Somebody has to protect the words.

**Orven:** Nobody has protected us from the tune.

### Persistent outcomes

- **CompletePaired:** Inga and Orven rehearse routes together; supervision becomes negotiated.
- **CompleteRefused:** The ceremonial challenge ends; they keep separate duties while repairing their relationship. Inn and guiding stay available.

### Asset needs

- Reuse Rimeharbor and existing Ice Caves approach.
- Orven and Pellan can use existing resident rigs; new named identities and schedules are code/data work.
- Use existing rope/lantern/boot props; one challenge-marker variant can be built from existing wood.

## The Quiet Pipe

**ID:** Local.Emberforge.QuietPipe · **Location:** Emberforge

Use the vent evidence to agree on an inspected, sustainable restart of the workshop.

**Availability:** native.LavaVents.complete.

**Reward:** Bounty.LocalTask, once through Local.Emberforge.QuietPipe.Completion. Both resolutions receive the same gameplay payout. Proposed economy amounts are defined in the companion progression package.

| From | Player/world event | Required facts | To | Reward |
| --- | --- | --- | --- | --- |
| Locked | native_prerequisites_observed | native.LavaVents.complete | Available | — |
| Available | defer | — | Deferred | — |
| Deferred | resume | — | Available | — |
| Available | inspect_cooled_seam | pipe.cool | SeamInspected | — |
| SeamInspected | compare_mould_and_vent_record | native.LavaVents.complete | EvidenceCompared | — |
| EvidenceCompared | isolate_work_section | crew.clear, pipe.cool | SectionIsolated | — |
| SectionIsolated | witness_controlled_restart | crew.clear, inspection.complete | RestartWitnessed | — |
| RestartWitnessed | discuss_schedule | — | ChoiceReady | — |
| ChoiceReady | choose_steady_heat | — | SteadyHeat | — |
| ChoiceReady | choose_timed_heat | — | TimedHeat | — |
| SteadyHeat | finish_work_schedule | schedule.recorded | CompleteSteady | Bounty.LocalTask |
| TimedHeat | finish_work_schedule | schedule.recorded | CompleteTimed | Bounty.LocalTask |

Leaving, streaming, combat and cancelled dialogue preserve the last committed state. Resume at the next authored beat; never restart a reward transaction.
The player may defer without failing the main campaign; original settlement services remain available.

### Two taps

**Scene:** EF.Arrival · **Trigger:** After Lava Vents completion

Branka taps a cold hammer twice; Issen answers once and work pauses.

**Branka:** Hold the next heat.

**Jeren:** The carrier hooks are already late.

**Issen:** And the lining is already thin. Those facts do not repair each other.

**Dani:** The lower vents have changed their rhythm.

**Branka:** Then put what you saw beside what we have been pretending not to hear.

**Onyx:** I can hear it from the doorway.

**Dani:** Onyx hears it from the doorway.

**Branka:** Good. Stay there. I need one opinion that has not spent all day in the noise.

### The maker of this seam

**Scene:** EF.Seam · **Trigger:** Inspect a cooled seam

Dani holds an existing lantern; no magical ancestral knowledge unlock or repair minigame is required.

**Dani:** That patch is newer than the scoring around it.

**Jeren:** Mine. I meant it to last until the order was done.

**Issen:** You meant my next inspection to happen after your next promise.

**Branka:** I put the order ahead of the inspection. Say all of it.

**Dani:** The mould shows the old working heat. The channel is being asked for more.

**Branka:** You can remember a thousand smiths, Dani. This seam is mine. Hold the light where I can see it.

**Dani:** Tell me when you are ready.

### One answer is enough

**Scene:** EF.Restart · **Trigger:** Section isolated and inspection complete

Use a bounded audio/light/material cue on the existing forge. This is authored workshop staging, not a new fluid simulation.

**Branka:** Two taps. Everyone clear?

**Issen:** One answer. Hold it while I check the mouth.

**Jeren:** I marked the patch this time.

**Issen:** I see it. Now I can inspect the work instead of guessing who remembers it.

**Dani:** The lower vent is settling.

**Onyx:** And the pipe has stopped arguing with it.

**Branka:** A quieter workshop. I may learn to enjoy it.

### What the heat is for

**Scene:** EF.Choice · **Trigger:** ChoiceReady discussion

Both schedules are viable. The crew makes the operating decision after hearing Dani; no service lockout.

**Branka:** Steady heat keeps the household repairs moving. The big order will wait.

**Jeren:** Timed hot work finishes the carriers sooner. We cool between runs, and pay Issen for every inspection.

**Issen:** Whichever we choose, the inspection is in the schedule. It is not a favor after supper.

**Dani:** Then write who waits under each plan where they can read it.

**Branka:** Steady work, or measured hot windows. Which consequence would you ask the customers to accept?

**Onyx:** I like the plan with a quiet place to stand.

**Dani:** He votes for somewhere quiet to stand.

**Issen:** Both plans have one. That is part of the repair.

### A mark in plain sight

**Scene:** EF.Steady · **Trigger:** SteadyHeat resolution

Collection stack favors household fittings; the larger order has an honest revised date.

**Jeren:** I put my mark beside the old one. It looks small.

**Branka:** It is meant to identify the maker, not shout over the work.

**Issen:** The next inspection is tomorrow before the first heat. It is paid.

**Dani:** And the carrier order?

**Branka:** Late, with a date we can keep. They will hear it from me.

**Onyx:** I think the pipe approves.

### Time counted as work

**Scene:** EF.Timed · **Trigger:** TimedHeat resolution

Alternate bulk-order and cooling windows; original forge service remains accessible.

**Jeren:** The hot window ends at the third bell. I wrote cooling after it, before the next order.

**Issen:** And my hours beside it. Good.

**Branka:** Household repairs take longer. I will tell people before accepting the work.

**Dani:** A delay people can plan around is something different from a promise nobody checks.

**Jeren:** I would like to get better at that.

**Branka:** Start with the third bell.

### A useful queue

**Scene:** EF.ReturnSteady · **Trigger:** CompleteSteady return

Domestic fittings appear in the collection stack.

**Branka:** Three pot handles, two lamp hooks, one very impatient carrier.

**Dani:** Has the carrier improved?

**Branka:** No. The hooks have.

**Issen:** The lining is holding. We have time to check.

### Between windows

**Scene:** EF.ReturnTimed · **Trigger:** CompleteTimed return

Crew visibly pauses for cooling and inspection.

**Jeren:** We are cooling. The next order can wait until the pipe agrees.

**Dani:** You sound almost patient.

**Jeren:** I am being paid to practice.

**Issen:** So am I. There is a lesson in that.

### A difficult flower

**Scene:** EF.OffDuty · **Trigger:** Ambient after inspection

Issen waters the small plant in an existing pot.

**Issen:** It flowers when nobody is looking.

**Branka:** Poor workmanship. A thing should demonstrate its purpose.

**Dani:** Perhaps it objects to inspections.

**Onyx:** I looked at it yesterday. Very gently.

**Dani:** Onyx says he inspected it yesterday. Gently.

**Issen:** Then we will blame him.

### Persistent outcomes

- **CompleteSteady:** Household repairs lead the queue; large orders take longer; paid inspection and signed patches persist.
- **CompleteTimed:** Bulk work uses short hot windows with paid cooling inspections; household work takes longer; signed patches persist.

### Asset needs

- Reuse existing forge, quiet-pipe vicinity and Lava Vents.
- Jeren and Issen can reuse resident rigs for prototype.
- A cooled-seam marker, schedule board text and collection-stack swap are simple authored props/material states.
- Blackglass mould can retain current generic reward presentation until an optional custom prop is supplied.

## Main campaign gates and information control

Keep the established act order from the narrative bible. The following is a dependency contract, not a replacement plot or a new set of level gates. The approximately 35-hour campaign target requires timed playthroughs; these scene packets do not establish its duration.

| Gate | Required state | Result |
| --- | --- | --- |
| Wreck guardian | Existing encounter access and Abyssal Reaper victory | Oath.Wreck opens; one fragment can be claimed. |
| Cave guardian | Existing Dragon Cave route and Demonic Spider victory | Oath.Cave opens; one fragment can be claimed. |
| Upper keep | Existing Frostbound introduction, mechanisms and Rime Warden resolution | Keep access; no fragment from Rime Warden. |
| Keep guardian | Upper keep access and Bloodfrost Revenant victory | Oath.Keep opens; one fragment can be claimed. |
| Desert guardian | Existing Sealed Cistern introduction and completion, then Ammit’s Bloodline victory | Oath.Desert opens; one fragment can be claimed. |
| Volcano guardian | Existing volcanic route and Infernal Dragon Demon victory | Oath.Volcano opens; one fragment can be claimed. |
| Sword restoration | Starting hilt plus all five unique fragment flags | Restore automatically; no fee, sixth item or optional-boss requirement. |
| Antagonist discovers survival | Authored midpoint witness/report/delivery event | Unlock the specific orders and characters entitled to know; ordinary recognition is insufficient. |
| Final death | Finale finishing state plus Dani’s validated Shattered Oath action | One committed finale outcome. Onyx damage, ticks, generic executions and repeat callbacks cannot complete final death. |

New optional local branches never become prerequisites for the main campaign. The Tidemark route ordering below is a test itinerary, not a newly enforced campaign order. Players who reach the Reaper first retain existing access.

## Proposed first complete playable route

Use one fresh isolated campaign profile. Record exact source, content, engine, plugin and package identities. Run each Unreal job serially on the project workstation. The current workspace has source and the supplied voxel archive, without the required Unreal runtime and complete licensed project content. No packaged gameplay result is claimed by this document.

| Step | Route | Acceptance | Checkpoint |
| --- | --- | --- | --- |
| Route.01 | Arrive at Pirate Beach | New isolated campaign loads the intended starting health, owned gear, ammo and stable IDs. Record plugin-derived health rather than assuming 250. | Save and cold resume at selected boundary |
| Route.02 | Meet Mara at Tidemark | Ordinary interaction opens authored clue and resident dialogue. False claims cannot change quests or gear. | Continuous play |
| Route.03 | Recover journal and restore beacon | Existing mechanisms and completion flag restore beacon and Eren exactly once. Preserve the current fish-smoker entitlement. | Save and cold resume at selected boundary |
| Route.04 | Recover camp equipment | Existing Wreckers recovery racks grant original equipment identities. Duplicate recovery cannot duplicate saleable items or reroll perks. | Save and cold resume at selected boundary |
| Route.05 | Compare and use equipment | Use isolated fixture ownership for off-region representatives; that is test setup, not new first-region loot. Single/pair, projectile, cast, armor and active guard each resolve once. | Continuous play |
| Route.06 | Ride and return with Onyx | Mount, travel, dismount, shore transition and weapon handoff preserve ownership and controls. Measure current visuals; keep unaccepted pilots disabled. | Continuous play |
| Route.07 | Defeat Abyssal Reaper | Attack budgets, tells, phase thresholds and permitted Onyx support work. Victory opens only Oath.Wreck; optional camp and local story remain optional. | Save and cold resume at selected boundary |
| Route.08 | Claim fragment and return | Exactly one fragment persists. Show an authored aftermath without broadcasting Dani survival to the antagonist. | Save and cold resume at selected boundary |
| Route.09 | Resolve Eren story and upgrade | Either branch grants one receipt; perform one proposed reinforcement transaction at an existing eligible service or an explicitly marked test fixture. | Save and cold resume at selected boundary |
| Route.10 | Cold resume | Fresh isolated process restores native world progress plus new stable equipment ranks, local outcome and reward receipts. Test failure preserves previous snapshot. | Save and cold resume at selected boundary |

### Representative equipment and actual ownership

The ordinary player route uses equipment actually owned or recovered at existing racks. The controlled calibration fixture additionally grants Katana, CurvedDagger, AnimalSkinBow, Staff_Goblin_Tinker_Staff, KnightShield, Warrior and PlateArmor to exercise distinct systems. Fixture grants are isolated from production saves, are logged, and do not add foreign-region loot to Tidemark. A separate status fixture adds one supported status weapon.

Inspect a single-hit action, a paired action, a chain action, a projectile and a spell. Attribute and equipment scaling apply exactly once. Active frontal shields add one block layer; back hits bypass it. Integrated outfits reserve their covered slots; a boot or glove cannot add overlapping defense. Switching color or equipment never refills posture or clears cooldowns.

### Evidence required before calling the route complete

- Fresh packaged gameplay with normal inputs and gameplay camera, including mounted travel and dismount.
- Actual starting health and attribute values captured from the loaded stats component.
- Before/after equipped item cards and combat event budgets, including guard and one status proc.
- Both Eren resolutions tested in separate isolated profiles; each completion receipt grants once.
- Unload/reload residents and encounters; a fresh process restores ownership, reinforcement, local choices, memory and fragment count.
- Interrupted dialogue, defeated-player recovery and one denied-save path preserve a consistent checkpoint.
- Cold and warm frame-time/inference measurements on the intended target hardware with the same package.
- A separate finale fixture proves Shattered Oath +0 works after other builds do the fight, and Onyx/status/duplicate events cannot steal the required final blow.

## Sources

- [Docs/Scaleborn_World_and_Cast_Bible_v1.md](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Docs/Scaleborn_World_and_Cast_Bible_v1.md)
- [Source/Scaleborn/ScalebornExpeditionSites.inl](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornExpeditionSites.inl)
- [Source/Scaleborn/ScalebornExpedition.cpp](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornExpedition.cpp)
- [Source/Scaleborn/ScalebornExpedition.h](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornExpedition.h)
- [Source/Scaleborn/ScalebornProgress.cpp](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornProgress.cpp)
- [Source/Scaleborn/ScalebornOathShard.cpp](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Source/Scaleborn/ScalebornOathShard.cpp)
- [Docs/Implementation Checkpoint.md](https://github.com/DocDamage/newdragongame/blob/03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca/Docs/Implementation%20Checkpoint.md)
