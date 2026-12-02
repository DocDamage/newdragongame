#include "ScalebornPopulation.h"
#include "ScalebornReferenceCoast.h"

#include "Engine/AssetManager.h"
#include "Engine/Level.h"
#include "Engine/StreamableManager.h"
#include "Engine/World.h"
#include "Misc/PackageName.h"
#include "ScalebornPopulationCharacter.h"

namespace
{
	using ERole = EScalebornPopulationRole;

	struct FAttendant
	{
		const TCHAR* Id;
		ERole Role;
		float Height;
		FVector Offset;
		const TCHAR* Line = TEXT("");
		float VisualYaw = -90.f;
		const TCHAR* Name = TEXT("");
	};

	struct FSettlement
	{
		FName Region;
		FVector Anchor;
		double SearchHeight;
		TConstArrayView<FAttendant> People;
		TAsyncLoadPriority Priority = FStreamableManager::DefaultAsyncLoadPriority;
	};

	const FAttendant BeachResidents[] = {
		{TEXT("Armored_Footman"), ERole::Resident, 185, {200, 250, 0}, TEXT("The path inland is clear. The wreck is another matter.")},
		{TEXT("Hooded_Wanderer"), ERole::Resident, 173, {-370, 240, 0}, TEXT("Watch the bay at low tide. You'll see the old stonework under the water.")},
		{TEXT("Shadow_Rogue"), ERole::Resident, 177, {-160, -420, 0}, TEXT("I give the ballista above the wreck a wide berth. You'll find another way around.")},
	};
	const FAttendant WreckEnemies[] = {
		{TEXT("Crouching_Goblin"), ERole::Quick, 126, {100, 180, 0}},
		{TEXT("Skeleton_Knight"), ERole::Heavy, 207, {-1650, 180, 0}},
		{TEXT("Headless_Horseman"), ERole::Heavy, 242, {1550, -420, 0}},
	};
	const FAttendant CoveEnemies[] = {
		{TEXT("Bloodbound_Skeleton_Berserker"), ERole::Heavy, 231, {0, 0, 0}},
	};
	const FAttendant VillageResidents[] = {
		{TEXT("Village_Elder_Rigged"), ERole::Resident, 173, {100, 90, 0}, TEXT("If you're looking for the sentinel, take the path past the last shelter.")},
		{TEXT("Village_Girl_Rigged"), ERole::Resident, 154, {310, 210, 0}, TEXT("I can hear your dragon from the other side of the hill.")},
		{TEXT("Old_Woman_Rigged"), ERole::Resident, 158, {-350, 270, 0}, TEXT("Stay for a spell, Scarlett. The giants keep their distance from our fires.")},
		{TEXT("Peasant_Man_Rigged"), ERole::Resident, 176, {-620, -290, 0}, TEXT("The northern slope has a gentler path if you're on foot.")},
		{TEXT("Peasant_Woman_Rigged"), ERole::Resident, 172, {500, -260, 0}, TEXT("I can smell the sea when the wind comes up this way.")},
		{TEXT("Shepherd_Rigged"), ERole::Resident, 179, {-290, -580, 0}, TEXT("The ox won't stray far. Just listen for its bells.")},
		{TEXT("Ox_With_Bells"), ERole::Animal, 155, {-520, -745, 0}, TEXT("The ox snorts and its bells jingle.")},
		{TEXT("Elyndra_Fairy_Saint_Rigged"), ERole::Resident, 183, {815, 385, 0}, TEXT("You and Onyx carry the scent of salt and smoke.")},
	};
	const FAttendant VillageEnemies[] = {
		{TEXT("Axe_Giant_Rigged"), ERole::Heavy, 298, {-1400, 850, 0}},
		{TEXT("Bearded_Giant_Rigged"), ERole::Heavy, 306, {600, 1600, 0}},
		{TEXT("Leather_Giant_Rigged"), ERole::Heavy, 302, {2400, 1000, 0}},
		{TEXT("Ogre_Giant_Rigged"), ERole::Heavy, 281, {-2500, 2050, 0}},
		{TEXT("Troll_Giant_Rigged"), ERole::Heavy, 320, {1250, 3150, 0}},
	};
	const FAttendant KeepResidents[] = {
		{TEXT("Dragon_Shield_Knight"), ERole::Resident, 185, {-290, 315, 0}, TEXT("The road to the keep is watched. Keep your hands where I can see them.")},
		{TEXT("Dark_Knight"), ERole::Resident, 189, {410, -350, 0}, TEXT("The Revenant guards a blade fragment. The keep has kept that secret long enough.")},
		{TEXT("Ice_Sorceress"), ERole::Resident, 173, {805, 480, 0}, TEXT("Ice clings to the old stones even after the sun reaches them.")},
		{TEXT("Time_Guardian_Rigged"), ERole::Resident, 192, {1280, -770, 0}, TEXT("Ask me again after you've climbed the keep. Time feels different up there.")},
	};
	const FAttendant KeepEnemies[] = {
		{TEXT("Crimson_Dark_Knight"), ERole::Quick, 186, {1350, 390, 0}},
		{TEXT("Azure_Deathlord"), ERole::Mystic, 216, {-1380, -1190, 0}},
		{TEXT("Azure_Iceblade_Guardian"), ERole::Heavy, 205, {-2800, 550, 0}},
		{TEXT("Frost_Giant_Rigged"), ERole::Heavy, 342, {-4160, -1550, 0}},
		{TEXT("Halloween_Butcher"), ERole::Quick, 193, {-310, -2540, 0}},
	};
	const FAttendant DesertEnemies[] = {
		{TEXT("Desert_Devil_Rigged"), ERole::Quick, 189, {120, -340, 0}},
		{TEXT("Desert_Ghoul_Rigged"), ERole::Quick, 175, {-1590, 310, 0}},
		{TEXT("Mutated_Humanoid"), ERole::Quick, 178, {1780, -660, 0}},
		{TEXT("Neon_Ironfang_Tiger"), ERole::Quick, 132, {-2230, -2380, 0}},
		{TEXT("Two_Headed_Giant_Rigged"), ERole::Heavy, 321, {3130, 540, 0}},
		{TEXT("Cyclops_Giant_Rigged"), ERole::Heavy, 312, {2680, -2600, 0}},
	};
	const FAttendant CaveResidents[] = {
		{TEXT("Aurelion_Winged_Saint"), ERole::Resident, 206, {-590, -200, 0}, TEXT("Mind the ceiling in there. Even a dragon can't see everything in the dark.")},
		{TEXT("Sophion_Dark_Winged_Saint"), ERole::Resident, 206, {-760, 820, 0}, TEXT("I can hear the spider moving through the stone.")},
	};
	const FAttendant CaveEnemies[] = {
		{TEXT("Hollow_Bone_Horror"), ERole::Heavy, 224, {415, -1700, 0}},
		{TEXT("The_Wailing_Horror"), ERole::Mystic, 200, {1550, 680, 0}},
		{TEXT("Skull_Lich_Villain"), ERole::Mystic, 206, {2930, 1500, 0}},
		{TEXT("Shardbound_Wraith"), ERole::Mystic, 219, {-760, 2190, 0}},
		{TEXT("Minotaur_Rigged"), ERole::Heavy, 271, {1200, 3350, 0}},
	};
	const FAttendant VolcanoResidents[] = {
		{TEXT("Hooded_Time_Keeper_Rigged"), ERole::Resident, 182, {150, -720, 0}, TEXT("The temple stayed shut long after the last priest left.")},
		{TEXT("Seraphiel_Dark_Saint"), ERole::Resident, 200, {850, -1010, 0}, TEXT("Those guards answer to the seal. You won't talk your way past them.")},
		{TEXT("Time_Executioner_Rigged"), ERole::Resident, 214, {590, 640, 0}, TEXT("The foothills are safer. The infernal dragon can see every step you take here.")},
	};
	const FAttendant VolcanoEnemies[] = {
		{TEXT("Abyss_Lord_Demon"), ERole::Mystic, 233, {-1250, 850, 0}},
		{TEXT("Goraktul_Four_Armed_Warlord"), ERole::Heavy, 266, {1500, 1350, 0}},
		{TEXT("Molten_Forge_Guardian"), ERole::Heavy, 235, {-2200, -675, 0}},
		{TEXT("Shadowbane_Archon"), ERole::Mystic, 224, {980, -1850, 0}},
	};
	const FAttendant BayArchive[] = {
		{TEXT("Librarian"), ERole::Resident, 172, {0, 0, 0}, TEXT("The old lighthouse still casts a shadow over the bay. I came to see if its keeper left any records.")},
	};
	const FAttendant WreckArchive[] = {
		{TEXT("Orc_Raider"), ERole::Quick, 183, {0, 0, 0}},
		{TEXT("Black_Orc"), ERole::Heavy, 230, {615, 205, 0}},
	};
	const FAttendant KingdomArchive[] = {
		{TEXT("Wayfarer"), ERole::Resident, 176, {0, 0, 0}, TEXT("There is a forge beyond the road. I heard the hammer there before I saw the smoke.")},
		{TEXT("Orc_Brute"), ERole::Heavy, 254, {-5270, 1340, 0}},
	};
	const FAttendant VillageArchive[] = {
		{TEXT("Orc_Wieh"), ERole::Quick, 177, {-660, 1250, 0}},
		{TEXT("Orc_Jil"), ERole::Heavy, 218, {1090, 1630, 0}},
	};
	const FAttendant DuneArchive[] = {
		{TEXT("Desert_Titan"), ERole::Heavy, 335, {0, 0, 0}},
		{TEXT("Orc_Monster"), ERole::Heavy, 258, {-1300, -1200, 0}},
	};
	const FAttendant VolcanoArchive[] = {
		{TEXT("Crimson_Eyed_Hellhound"), ERole::Quick, 139, {0, 0, 0}},
	};
	const FAttendant VolcanoRidgeArchive[] = {
		{TEXT("Fire_Demon_Hellhound"), ERole::Mystic, 213, {0, 0, 0}, TEXT(""), -90.f, TEXT("Fire Demon")},
	};
	const FAttendant VolcanoFoothillsArchive[] = {
		{TEXT("Cinder_Hellhound"), ERole::Quick, 131, {0, 0, 0}},
	};
	const FAttendant ReachArchive[] = {
		{TEXT("Orc_Warden"), ERole::Heavy, 231, {0, 0, 0}},
	};
	const FAttendant TombTrailArchive[] = {
		{TEXT("Monkey_King"), ERole::Mystic, 164, {0, 0, 0}},
	};

	const FSettlement Settlements[] = {
		{TEXT("PirateBeach"), {-8130, -8960, 350}, 310, BeachResidents},
		{TEXT("PirateBeach"), {-20150, -18100, 320}, 620, WreckEnemies},
		{TEXT("PirateBeach"), {-6150, -8050, 315}, 525, CoveEnemies},
		{TEXT("NativeAmericanVillage"), {830, 1800, 380}, 1100, VillageResidents},
		{TEXT("NativeAmericanVillage"), {5900, 4850, 470}, 1500, VillageEnemies},
		{TEXT("MedievalKingdom"), {2550, 1150, 330}, 1600, KeepResidents},
		{TEXT("MedievalKingdom"), {-3350, 2300, 510}, 1600, KeepEnemies},
		{TEXT("PostApocalypticDesert"), {3750, -380, 170}, 1650, DesertEnemies},
		{TEXT("DragonCave"), {-450, 400, 110}, 1450, CaveResidents},
		{TEXT("DragonCave"), {2500, 2050, 75}, 1500, CaveEnemies},
		{TEXT("VolcanoLand"), {-1166, 833, 26000}, 800, VolcanoResidents},
		{TEXT("VolcanoLand"), {4900, -2800, 27000}, 1400, VolcanoEnemies},
		{TEXT("PirateBeach"), {-10900, -9700, 360}, 850, BayArchive},
		{TEXT("PirateBeach"), {-21300, -19860, 210}, 900, WreckArchive},
		{TEXT("MedievalKingdom"), {1860, 3540, 330}, 1350, KingdomArchive, FStreamableManager::AsyncLoadHighPriority},
		{TEXT("NativeAmericanVillage"), {4480, 4900, 450}, 1350, VillageArchive},
		{TEXT("PostApocalypticDesert"), {6980, 2600, 185}, 1450, DuneArchive},
		{TEXT("VolcanoLand"), {8000, -4300, 26800}, 2100, VolcanoArchive},
		{TEXT("VolcanoLand"), {10700, 4250, 27000}, 1550, VolcanoRidgeArchive},
		{TEXT("VolcanoLand"), {-3850, -110, 26000}, 1550, VolcanoFoothillsArchive},
		{TEXT("NortheastReach"), {-3070, 6600, 1520}, 730, ReachArchive},
		{TEXT("NortheastReach"), {5450, -7150, 1450}, 1050, TombTrailArchive},
	};

	FSoftObjectPath PopulationAsset(const FAttendant& Person)
	{
		const bool bFriendly = Person.Role == ERole::Resident || Person.Role == ERole::Animal;
		const FString Folder = FString::Printf(TEXT("/Game/Scaleborn/World/Population/%s/%s/"),
			bFriendly ? TEXT("Villagers") : TEXT("Enemies"), Person.Id);
		const TCHAR* Mesh = FPackageName::DoesPackageExist(Folder + TEXT("SK_Model")) ? TEXT("SK_Model") : TEXT("SM_Model");
		return FPackageName::DoesPackageExist(Folder + Mesh) ? FSoftObjectPath(Folder + Mesh + TEXT(".") + Mesh) : FSoftObjectPath();
	}

	bool FindFloor(UWorld& World, const FVector& Desired, double SearchHeight, const FVector2D& Capsule,
		const FQuat& Orientation, FVector& Centre)
	{
		const FCollisionQueryParams Query(SCENE_QUERY_STAT(ScalebornPopulationPlacement), false);
		const FCollisionObjectQueryParams Static(ECC_WorldStatic);
		const FCollisionShape Shape = FCollisionShape::MakeCapsule(Capsule.X + 4.0, Capsule.Y + 4.0);
		const auto Trace = [&](const FVector& Site, double Height, FHitResult& Hit)
		{
			return World.LineTraceSingleByObjectType(Hit, Site + FVector::UpVector * Height, Site - FVector::UpVector * Height,
					Static, Query) && Hit.ImpactNormal.Z >= .73f && Hit.GetActor()
				&& !Hit.GetActor()->GetClass()->GetName().Contains(TEXT("WaterBody"));
		};
		for (double Radius : {0., 240., 510., 850., 1320., 1880.})
		{
			const int32 Sides = Radius > 0. ? 8 : 1;
			for (int32 Side = 0; Side < Sides; ++Side)
			{
				const FVector Offset = Orientation.RotateVector(FRotator(0, Side * 45., 0).Vector() * Radius);
				FHitResult Hit;
				if (!Trace(Desired + Offset, SearchHeight, Hit)) continue;
				const FVector Candidate = Hit.ImpactPoint + FVector::UpVector * (Capsule.Y + 9.0);
				if (World.OverlapBlockingTestByChannel(Candidate, FQuat::Identity, ECC_Pawn, Shape, Query)) continue;
				int32 Exits = 0;
				for (const FVector& Direction : {FVector::ForwardVector, -FVector::ForwardVector, FVector::RightVector, -FVector::RightVector})
				{
					FHitResult Exit;
					if (Trace(Hit.ImpactPoint + Direction * (Capsule.X + 110.f), 90.0, Exit)
						&& FMath::Abs(Exit.ImpactPoint.Z - Hit.ImpactPoint.Z) < 58.0
						&& !World.OverlapBlockingTestByChannel(Exit.ImpactPoint + FVector::UpVector * (Capsule.Y + 9.0),
							FQuat::Identity, ECC_Pawn, Shape, Query)) ++Exits;
				}
				if (Exits < 2) continue;
				Centre = Candidate;
				return true;
			}
		}
		return false;
	}

	void SpawnOccupant(UWorld& World, ULevel& Level, const FSettlement& Settlement, const FAttendant& Person,
		const FTransform& Placement, UObject& Appearance)
	{
		const FVector Anchor = Placement.TransformPosition(Settlement.Anchor);
		// Preserve character spacing even for environment packs streamed at a reduced scale.
		const FVector2D Capsule = AScalebornPopulationCharacter::CapsuleSize(Person.Height, Person.Role);
		const FVector Authored = Anchor + Placement.TransformVectorNoScale(Person.Offset);
		const FVector Desired = Settlement.Region == TEXT("DragonCave") ? Authored
			: UScalebornReferenceCoast::GroundSite(World, Settlement.Region, Authored, Capsule.X + 110.0);
		FVector Centre;
		const FVector NearAnchor = UScalebornReferenceCoast::GroundSite(World, Settlement.Region,
			Anchor + (Desired - Anchor).GetClampedToMaxSize2D(620.0), Capsule.X + 110.0);
		bool bFound = FindFloor(World, Desired, Settlement.SearchHeight, Capsule, Placement.GetRotation(), Centre)
			|| FindFloor(World, NearAnchor, Settlement.SearchHeight, Capsule, Placement.GetRotation(), Centre);
		if (const auto* Coast = World.GetSubsystem<UScalebornReferenceCoast>(); Coast && Coast->IsInstalled() && !bFound)
		{
			for (double Radius : { 2600.0, 4200.0, 6500.0, 9500.0, 13500.0 })
			{
				for (int32 Side = 0; Side < 8; ++Side)
				{
					const FVector Around = Desired + FRotator(0, Side * 45.0, 0).Vector() * Radius;
					FVector Ground;
					if (Coast->FindLand(Settlement.Region, Around, Capsule.X + 110.0, Ground, Radius * .5)
						&& FindFloor(World, Ground, Settlement.SearchHeight, Capsule, Placement.GetRotation(), Centre))
					{
						bFound = true;
						break;
					}
				}
				if (bFound) break;
			}
		}
		if (!bFound)
		{
			UE_LOG(LogTemp, Warning, TEXT("Scaleborn population: no walkable placement for %s in %s"), Person.Id, *Settlement.Region.ToString());
			return;
		}
		FActorSpawnParameters Spawn;
		Spawn.OverrideLevel = &Level;
		Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		const FRotator Facing = (Anchor - Centre).GetSafeNormal2D().Rotation();
		if (auto* Actor = World.SpawnActor<AScalebornPopulationCharacter>(Centre, Facing, Spawn))
		{
			if (!Actor->Configure(FName(Person.Id), Settlement.Region, Person.Role, Person.Height, Person.VisualYaw, Person.Line, Person.Name, Appearance))
				Actor->Destroy();
		}
	}
}

AScalebornPopulationCharacter* ScalebornPopulation::SpawnCampMember(UWorld& World, ULevel& Level, FName Region,
	FName Model, FName MemberId, const FString& Name, FVector Feet, FRotator Facing)
{
	for (const FSettlement& Group : Settlements)
	{
		const auto* Person = Group.People.FindByPredicate([Model](const FAttendant& Entry){ return Model == Entry.Id; });
		if (!Person) continue;
		UObject* Visual = PopulationAsset(*Person).TryLoad();
		const FVector2D Capsule = AScalebornPopulationCharacter::CapsuleSize(Person->Height, Person->Role);
		FVector Center;
		if (!Visual || !FindFloor(World, Feet, 350., Capsule, Facing.Quaternion(), Center)) return nullptr;
		FActorSpawnParameters Params;
		Params.OverrideLevel = &Level;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		auto* Actor = World.SpawnActor<AScalebornPopulationCharacter>(Center, Facing, Params);
		if (Actor && Actor->Configure(MemberId, Region, Person->Role, Person->Height, Person->VisualYaw, {}, Name, *Visual))
			return Actor;
		if (Actor) Actor->Destroy();
		return nullptr;
	}
	return nullptr;
}

void ScalebornPopulation::PlaceRegion(UWorld& World, ULevel& Level, FName Region, const FTransform& Placement)
{
	for (const FSettlement& Settlement : Settlements)
	{
		if (Settlement.Region != Region) continue;
		const FSettlement* Group = &Settlement;
		TArray<FSoftObjectPath> Each;
		TArray<FSoftObjectPath> Dependencies;
		for (const FAttendant& Person : Settlement.People)
		{
			const FSoftObjectPath Mesh = PopulationAsset(Person);
			Each.Add(Mesh);
			if (Mesh.IsNull()) continue;
			Dependencies.Add(Mesh);
			const FString Folder = FPackageName::GetLongPackagePath(Mesh.GetLongPackageName());
			AScalebornPopulationCharacter::AppendAnimationDependencies(Folder, Dependencies);
		}
		if (Dependencies.IsEmpty()) continue;
		UAssetManager::GetStreamableManager().RequestAsyncLoad(Dependencies, FStreamableDelegate::CreateLambda(
			[Group, Paths = MoveTemp(Each), WorldRef = TWeakObjectPtr<UWorld>(&World), LevelRef = TWeakObjectPtr<ULevel>(&Level), Placement]()
			{
				if (!WorldRef.IsValid() || !LevelRef.IsValid() || !LevelRef->bIsVisible) return;
				for (int32 Index = 0; Index < Paths.Num(); ++Index)
				{
					if (UObject* Visual = Paths[Index].ResolveObject())
						SpawnOccupant(*WorldRef.Get(), *LevelRef.Get(), *Group, Group->People[Index], Placement, *Visual);
				}
			}), Settlement.Priority);
	}
}
