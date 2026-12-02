enum class EVillageLayout : uint8 { Harbor, LongStreet, Terrace, Crescent, Square, Ring, Walled, Ruin, Existing, Fjord };
enum class EVillageKit : uint8 { Viking, Castle, Demonic, Plains };
enum class EVillageService : uint8 { Hearth, Inn, Smith, Supply };

struct FVillage
{
	const TCHAR* Id;
	const TCHAR* Name;
	const TCHAR* Region;
	FVector2D Offset;
	double Yaw;
	EVillageLayout Layout;
	EVillageKit Kit;
	EVillageService Service;
	const TCHAR* Resident;
	const TCHAR* Clue;
	const TCHAR* Cave;
	const TCHAR* Cache;
	const TCHAR* ResidentVoice;
};

namespace Villages
{
	using L = EVillageLayout;
	using K = EVillageKit;
	using S = EVillageService;
	const FVillage All[] = {
		{TEXT("Rimeharbor"), TEXT("Rimeharbor"), TEXT("SouthwestIsland"), {-15733,120896}, 18, L::Harbor, K::Viking, S::Inn,
			TEXT("Inga Snowline"), TEXT("The ice caves begin above the cove. Find the blue stone where two ridges almost touch."), TEXT("IceCaves"), TEXT(""),
			TEXT("Inga guides the cove's travelers. She is patient and describes landmarks precisely.")},
		{TEXT("Shelterpine"), TEXT("Shelterpine"), TEXT("SouthwestIsland"), {4100,-2800}, 110, L::LongStreet, K::Viking, S::Hearth,
			TEXT("Yrsa Splitwood"), TEXT("A storm took my spare saw. Look uphill past the last woodpile, where the path turns into wind."), TEXT(""), TEXT("Yrsa's lost saw"),
			TEXT("Yrsa cuts wood for the village. She is direct and talks about the prevailing wind and what she can see from the woodpiles.")},
		{TEXT("Whitevein"), TEXT("Whitevein"), TEXT("SouthwestIsland"), {16700,7100}, -24, L::Terrace, K::Viking, S::Smith,
			TEXT("Edda Deepcut"), TEXT("There is a survey box above the last mine shed. Bring back the claim ledger before it freezes shut."), TEXT(""), TEXT("Whitevein claim ledger"),
			TEXT("Edda keeps the mining claims in order. She gives short, exact descriptions and cares about recovering the ledger.")},
		{TEXT("BasaltWatch"), TEXT("Basalt Watch"), TEXT("VolcanoLand"), {-16900,11200}, 95, L::Terrace, K::Demonic, S::Hearth,
			TEXT("Soren Flint"), TEXT("One of the vent runners left a warning stake beside the cliff. Bring it in before the next tremor."), TEXT(""), TEXT("Vent runner's stake"),
			TEXT("Soren keeps watch over the cliff path. He is vigilant and keeps warnings brief.")},
		{TEXT("Emberforge"), TEXT("Emberforge"), TEXT("VolcanoLand"), {14900,-2800}, 135, L::Square, K::Demonic, S::Smith,
			TEXT("Branka Cinders"), TEXT("Listen between blasts. The quiet pipe beyond the slag road leads down into the vents."), TEXT("LavaVents"), TEXT(""),
			TEXT("Branka works the forge. She is matter-of-fact and watches for the rhythm of the vents.")},
		{TEXT("LastAsh"), TEXT("Last Ash"), TEXT("VolcanoLand"), {-4500,-19100}, -32, L::Ruin, K::Demonic, S::Hearth,
			TEXT(""), TEXT("Two paths left the village. The lower road buried the last bell."), TEXT(""), TEXT("The last bell"), TEXT("")},
		{TEXT("PlainsVillage"), TEXT("Plains Village"), TEXT("NativeAmericanVillage"), {-100,1500}, 70, L::Existing, K::Plains, S::Hearth,
			TEXT("Mara Reed"), TEXT("Find the sanctuary where the old path leaves the plain. Follow the three stacked stones downhill."), TEXT("BuriedSanctuary"), TEXT(""),
			TEXT("Mara tends the old path. She speaks quietly and uses the stones and slopes to give directions.")},
		{TEXT("Reedcross"), TEXT("Reedcross"), TEXT("NativeAmericanVillage"), {-12500,13300}, 152, L::Crescent, K::Plains, S::Supply,
			TEXT("Tavi Reed"), TEXT("The river rolled a pouch of weights up onto the ridge. Look beyond the stalls where the slope turns back."), TEXT(""), TEXT("Reedcross trade weights"),
			TEXT("Tavi trades at the river stalls. He is talkative but gives practical directions by the river and ridge.")},
		{TEXT("KeepMarket"), TEXT("Keep Market"), TEXT("MedievalKingdom"), {-32700,-15300}, -108, L::Existing, K::Castle, S::Smith,
			TEXT("Odel Frost"), TEXT("The undercroft is below the market road. Follow the lamps toward the hill and look for an arch marked with a winter blade."), TEXT("Frostbound"), TEXT(""),
			TEXT("Odel keeps the market road lamps. He speaks formally and identifies places by their signs.")},
		{TEXT("Saltglass"), TEXT("Saltglass Harbor"), TEXT("SoutheastCoast"), {-11179,-1242}, 182, L::Harbor, K::Viking, S::Inn,
			TEXT("Nessa Saltglass"), TEXT("Our first catch bought that brass sextant. It fell off the last cart into the gorse above the pier."), TEXT(""), TEXT("Saltglass sextant"),
			TEXT("Nessa fishes out of the harbor. She speaks warmly about the crew's first catch and gives directions from the pier.")},
		{TEXT("GaleWatch"), TEXT("Gale Watch"), TEXT("NorthwestIsland"), {10500,6200}, -25, L::Walled, K::Viking, S::Supply,
			TEXT("Viggo Galeson"), TEXT("The lookout's spare signal plate is on the shelf beyond the north fence. Bring it back before dark."), TEXT(""), TEXT("Gale Watch signal plate"),
			TEXT("Viggo tends the lookout's signals. He speaks in short instructions and cares about what can be done before dark.")},
		{TEXT("Keelwick"), TEXT("Keelwick"), TEXT("NorthwestIsland"), {-9300,-8100}, 37, L::Crescent, K::Viking, S::Smith,
			TEXT("Anwen Keel"), TEXT("The sea grotto has two mouths. The dry one is above the rack where we season the keel timbers."), TEXT("SeaGrotto"), TEXT(""),
			TEXT("Anwen is a shipwright. She speaks plainly and uses working landmarks like the timber rack.")},
		{TEXT("ThreeWells"), TEXT("Three Wells"), TEXT("PostApocalypticDesert"), {-5500,-6800}, 72, L::Ring, K::Castle, S::Inn,
			TEXT("Samira of Three Wells"), TEXT("The cistern seal lies beyond the wells, where the dunes fold toward the pass. Turn the spring wheel before the sluices."), TEXT("SealedCistern"), TEXT(""),
			TEXT("Samira looks after the village water supply. She is patient and gives instructions in the order they must happen.")},
		{TEXT("CopperWall"), TEXT("Copper Wall"), TEXT("PostApocalypticDesert"), {18000,7800}, -11, L::Walled, K::Demonic, S::Supply,
			TEXT("Tarek Rivet"), TEXT("My sister hid our salvage tally under the spur above the gate. Only the east marker still stands."), TEXT(""), TEXT("Copper Wall salvage tally"),
			TEXT("Tarek keeps a salvage tally with his sister. He is guarded and relies on the surviving markers for directions.")},
		{TEXT("Fjordstead"), TEXT("Fjordstead"), TEXT("NortheastReach"), {-14800,-5100}, 36, L::Fjord, K::Viking, S::Inn,
			TEXT("Anwen Keel"), TEXT("The smugglers cut their door into the slope above the fjord. Find the lantern that faces inland."), TEXT("SmugglerTunnels"), TEXT(""),
			TEXT("Anwen knows the fjord's approaches. She is discreet and describes hidden entrances by visible signs.")},
		{TEXT("Tidemark"), TEXT("Tidemark"), TEXT("PirateBeach"), {2200,3100}, -58, L::LongStreet, K::Viking, S::Hearth,
			TEXT("Mara Reed"), TEXT("At the head of the tide line, look for three stones in a row. The middle one points to the little cave."), TEXT("TideCave"), TEXT(""),
			TEXT("Mara keeps track of the local tides and remembers the old tide journal. She speaks patiently and uses shore landmarks.")},
	};
}

enum class ECaveStyle : uint8 { Ice, Lava, Sanctuary, Grotto, Tunnel, Tide, Cistern, Undercroft };
struct FCave
{
	const TCHAR* Id;
	const TCHAR* Name;
	const TCHAR* Village;
	FVector2D Offset;
	ECaveStyle Style;
	const TCHAR* Clue;
	const TCHAR* Reward;
};

namespace Caves
{
	using S = ECaveStyle;
	const FCave All[] = {
		{TEXT("IceCaves"), TEXT("Rimeharbor Ice Caves"), TEXT("Rimeharbor"), {4200,2500}, S::Ice,
			TEXT("Keep to the high branch at the first cairn, then look behind the blue wall."), TEXT("Inga's ice chart")},
		{TEXT("LavaVents"), TEXT("Emberforge Lava Vents"), TEXT("Emberforge"), {-5200,3700}, S::Lava,
			TEXT("The vents flare in pulses. Cross the lower vents between bursts or use the longer shelf."), TEXT("The forge's blackglass mould")},
		{TEXT("BuriedSanctuary"), TEXT("Buried Sanctuary"), TEXT("PlainsVillage"), {2600,-4700}, S::Sanctuary,
			TEXT("The watcher faces sunrise. Turn the oldest stone before the one that hears the river."), TEXT("The buried bell charter")},
		{TEXT("SeaGrotto"), TEXT("Keelwick Sea Grotto"), TEXT("Keelwick"), {-3600,2400}, S::Grotto,
			TEXT("Swim through the lower cut or keep your feet dry on the shelf. Look past the stranded keel."), TEXT("A sealed shipwright's pattern")},
		{TEXT("SmugglerTunnels"), TEXT("Fjordstead Smuggler Tunnels"), TEXT("Fjordstead"), {5800,3200}, S::Tunnel,
			TEXT("Look for the ledger where two passages rejoin."), TEXT("The smugglers' ledger. Take it to Anwen at Keelwick.")},
		{TEXT("TideCave"), TEXT("Tidemark Tide Cave"), TEXT("Tidemark"), {-3400,2780}, S::Tide,
			TEXT("The tide scratched a line across the first ledge. Climb over it and follow the shell marks."), TEXT("Mara's old tide journal")},
		{TEXT("SealedCistern"), TEXT("Sealed Cistern"), TEXT("ThreeWells"), {3200,4100}, S::Cistern,
			TEXT("Open the spring wheel first, then each sluice. The far seal releases when the water has somewhere to go."), TEXT("The desert pass is open. Ammit's Bloodline waits above the cistern.")},
		{TEXT("Frostbound"), TEXT("Frostbound Undercroft"), TEXT("KeepMarket"), {-2900,2100}, S::Undercroft,
			TEXT("Pass through the crypt and defeat the Rime Warden. Its seal opens the upper keep."), TEXT("The keep route is open. The Bloodfrost Revenant awaits above.")},
	};
}

enum class ESettlementFeature : uint8 { Spring, Beacon };

struct FSettlementChange
{
	const TCHAR* Village;
	const TCHAR* Quest;
	ESettlementFeature Feature;
	const TCHAR* ResidentLine;
	const TCHAR* JournalLine;
	const TCHAR* ReturningResidentId;
	const TCHAR* ReturningResident;
	const TCHAR* ReturningGreeting;
	const TCHAR* ReturningVoice;
};

const FSettlementChange SettlementChanges[] = {
	{TEXT("ThreeWells"), TEXT("SealedCistern"), ESettlementFeature::Spring,
		TEXT("Look at that. The trough is full again, and the water carriers are back. Bring your dragon to the inn and we'll water it while you rest."),
		TEXT("The spring feeds Three Wells again. The inn can care for a dragon that lands nearby, and Scarlett can build irrigated beds at home."),
		TEXT("ThreeWells.Hadi"), TEXT("Hadi the Water Carrier"), TEXT("I can fill the jars here again. Samira drew up plans for an irrigated bed you can build back home."),
		TEXT("Hadi carries water for Three Wells. He is relieved to be back at work and speaks plainly about jars and irrigation.")},
	{TEXT("Tidemark"), TEXT("TideCave"), ESettlementFeature::Beacon,
		TEXT("The journal showed us where the old tide beacon stood. Relighting it brought the fishing boats home. Go see what they caught."),
		TEXT("Tidemark's tide beacon is lit. Fishing has returned to the shore, and Scarlett can build a fish smoker at home."),
		TEXT("Tidemark.Eren"), TEXT("Eren Tidehand"), TEXT("Saw the beacon through the spray and got the catch in. Take my fish smoker plan so you can put some up for the road."),
		TEXT("Eren is a deckhand. He is cheerful and blunt and talks about the beacon, the spray, and putting up the catch.")},
};
