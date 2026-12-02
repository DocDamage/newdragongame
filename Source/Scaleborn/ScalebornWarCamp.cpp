#include "ScalebornWarCamp.h"

#include "ScalebornCampGear.h"
#include "ScalebornExpedition.h"
#include "ScalebornHUD.h"
#include "HAL/IConsoleManager.h"
#include "ScalebornPlayerController.h"
#include "ScalebornPopulation.h"
#include "ScalebornPopulationCharacter.h"
#include "ScalebornReferenceCoast.h"
#include "ScalebornWorldMap.h"
#include "ScalebornArchiveArchitecture.h"
#include "ScalebornWorldLayout.h"
#include "Components/SceneComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"

enum class ECampLoss { Scatter, Succession, GuardBody, Charge, FallBack, Ambush, HoldRoad, EnragePack, ShieldWall, FanOut };
struct FCampDefinition
{
	const TCHAR* Region;
	const TCHAR* Approach;
	const TCHAR* Name;
	const TCHAR* Structure;
	double StructureWidth;
	const TCHAR* Leader;
	const TCHAR* Models[3];
	const TCHAR* Day;
	const TCHAR* Night;
	ECampLoss Loss;
	bool bNocturnal;
	const TCHAR* WorkProp;
};

namespace
{
	using ELoss = ECampLoss;
	const FCampDefinition Camps[] = {
		{TEXT("PirateBeach"),TEXT("Tidemark"),TEXT("Wreckers' salvage yard"),TEXT("Ruined_Cottage"),600,TEXT("Wreckmaster"),
			{TEXT("Black_Orc"),TEXT("Orc_Raider"),TEXT("Crouching_Goblin")},TEXT("hauling salvage from the tide road"),TEXT("guarding the salvage piles"),ELoss::Scatter,false,TEXT("/Game/Viking_Village/Meshes/Props/WoodCart/SM_WoodCart_01a")},
		{TEXT("NativeAmericanVillage"),TEXT("PlainsVillage"),TEXT("Splitstone hunting lodge"),TEXT("Stone_Ritual_Circle"),635,TEXT("Splitstone huntmaster"),
			{TEXT("Axe_Giant_Rigged"),TEXT("Leather_Giant_Rigged"),TEXT("Orc_Wieh")},TEXT("tracking game along the sanctuary trail"),TEXT("keeping watch at the stone circle"),ELoss::Charge,false,TEXT("/Game/Viking_Village/Meshes/Props/FishnMeat/SM_Meat_01b")},
		{TEXT("MedievalKingdom"),TEXT("KeepMarket"),TEXT("Broken Banner watchtower"),TEXT("Ruined_Gothic_Tower"),680,TEXT("Banner captain"),
			{TEXT("Azure_Deathlord"),TEXT("Azure_Iceblade_Guardian"),TEXT("Crimson_Dark_Knight")},TEXT("inspecting the market road"),TEXT("changing the tower watch"),ELoss::Succession,false,TEXT("/Game/Viking_Village/Meshes/Props/VikingShield/SM_VikingShield_01c")},
		{TEXT("PostApocalypticDesert"),TEXT("ThreeWells"),TEXT("Copper Jackal toll fort"),TEXT("Sandstone_Fortress_Ruins"),950,TEXT("Jackal tollmaster"),
			{TEXT("Orc_Monster"),TEXT("Desert_Devil_Rigged"),TEXT("Desert_Ghoul_Rigged")},TEXT("sheltering beside the toll stores"),TEXT("intercepting cistern caravans"),ELoss::FallBack,true,TEXT("/Game/Viking_Village/Meshes/Props/FoodBag_01a/SM_FoodBagPack_01b")},
		{TEXT("DragonCave"),TEXT("DragonCave"),TEXT("Ossuary watch"),TEXT("Jade_Skeleton_Throne"),635,TEXT("Ossuary cantor"),
			{TEXT("Skull_Lich_Villain"),TEXT("Hollow_Bone_Horror"),TEXT("Shardbound_Wraith")},TEXT("holding vigil at the ossuary"),TEXT("walking the burial passage"),ELoss::GuardBody,true,TEXT("/Game/Scaleborn/World/ArchiveArchitecture/Silent_Echo_Skull_Block/SM_Silent_Echo_Skull_Block")},
		{TEXT("VolcanoLand"),TEXT("Emberforge"),TEXT("Cinderjaw den"),TEXT("Ancient_Lava_Gateway_Ruins"),635,TEXT("Cinderjaw alpha"),
			{TEXT("Crimson_Eyed_Hellhound"),TEXT("Cinder_Hellhound"),TEXT("Crimson_Eyed_Hellhound")},TEXT("bedding down at the vent"),TEXT("hunting the vent trail together"),ELoss::EnragePack,true,TEXT("/Game/Cave/Asset/FirePit/FirePit_B/SM_FirePit_B")},
		{TEXT("NortheastReach"),TEXT("Fjordstead"),TEXT("Mistbound tollhouse"),TEXT("Stone_Longhouse"),710,TEXT("Mistbound road warden"),
			{TEXT("Orc_Warden"),TEXT("Orc_Raider"),TEXT("Black_Orc")},TEXT("collecting tolls on the fjord road"),TEXT("guarding the longhouse doors"),ELoss::HoldRoad,false,TEXT("/Game/Viking_Village/Meshes/Props/WoodChest/SM_WoodChest_01a")},
		{TEXT("SoutheastCoast"),TEXT("Saltglass"),TEXT("Blackwake customs post"),TEXT("Ruined_Stone_Courtyard"),810,TEXT("Blackwake smuggler chief"),
			{TEXT("Orc_Raider"),TEXT("Crouching_Goblin"),TEXT("Orc_Jil")},TEXT("posting a lookout above the harbor"),TEXT("moving contraband inland"),ELoss::Ambush,true,TEXT("/Game/Viking_Village/Meshes/Props/WoodBarrel_01a/SM_WoodBarrel_01a")},
		{TEXT("NorthwestIsland"),TEXT("Keelwick"),TEXT("Stormglass signal post"),TEXT("Blue_Stone_Citadel_Ruins"),635,TEXT("Stormglass shield captain"),
			{TEXT("Azure_Iceblade_Guardian"),TEXT("Crimson_Dark_Knight"),TEXT("Skeleton_Knight")},TEXT("escorting the signal watch"),TEXT("watching the grotto approach"),ELoss::ShieldWall,false,TEXT("/Game/Viking_Village/Meshes/Props/Brasero/SM_Brasero_01a")},
		{TEXT("SouthwestIsland"),TEXT("Whitevein"),TEXT("Rimefang claim camp"),TEXT("Lanternrock_Mine_Entrance"),920,TEXT("Rimefang claim boss"),
			{TEXT("Frost_Giant_Rigged"),TEXT("Bearded_Giant_Rigged"),TEXT("Neon_Ironfang_Tiger")},TEXT("escorting ore down the claim road"),TEXT("guarding the mine stores"),ELoss::FanOut,false,TEXT("/Game/Viking_Village/Meshes/Props/WoodCart/SM_WoodCart_01c")},
	};
	FName CampKey(const FCampDefinition& Site) { return FName(FString(TEXT("Camp.")) + Site.Region); }
	constexpr int32 AllLost = 7;
	void Tell(AScalebornPlayerController& PC, const FString& Title, const FString& Message)
	{
		if (auto* HUD = PC.GetHUD<AScalebornHUD>()) HUD->NotifyExpedition(Title, Message);
		PC.ClientMessage(Message);
	}

	bool Floor(UWorld& World, FVector Probe, double Up, double Down, FVector& Out)
	{
		FHitResult Hit;
		if (!World.LineTraceSingleByObjectType(Hit, Probe + FVector(0,0,Up), Probe - FVector(0,0,Down),
			FCollisionObjectQueryParams(ECC_WorldStatic)) || !Hit.GetActor() || Hit.ImpactNormal.Z < .72
			|| Hit.GetActor()->GetClass()->GetName().Contains(TEXT("Water"))
			|| Hit.GetActor()->ActorHasTag(TEXT("ScalebornExpedition"))) return false;
		Out = Hit.ImpactPoint;
		return !World.OverlapBlockingTestByChannel(Out + FVector(0,0,108), FQuat::Identity, ECC_Pawn,
			FCollisionShape::MakeCapsule(48, 93));
	}

	// Seat the structure against the lowest supported corner. Search behind the
	// camp so moving a large ruin onto flatter ground cannot block the road.
	bool BuildingFooting(UWorld& World, FVector Anchor, FRotator Facing, FVector Size, FVector& Feet, double& Rise)
	{
		double BestScore = TNumericLimits<double>::Max();
		for (double Back : {0., 185., 370.})
			for (double Side : {0., -205., 205., -410., 410.})
			{
				FVector Center;
				if (!Floor(World, Anchor + Facing.RotateVector({-Back, Side, 0.}), 480., 600., Center)) continue;
				double Low = Center.Z, High = Center.Z;
				bool bSupported = true;
				for (const FVector2D& Corner : {FVector2D(-1,-1), FVector2D(-1,1), FVector2D(1,-1), FVector2D(1,1)})
				{
					const FVector Offset = Facing.RotateVector({Corner.X * Size.X * .40, Corner.Y * Size.Y * .40, 0.});
					FVector Edge;
					if (!Floor(World, Center + Offset, 280., 330., Edge)) { bSupported = false; break; }
					Low = FMath::Min(Low, Edge.Z);
					High = FMath::Max(High, Edge.Z);
				}
				const double Score = High - Low + .035 * (Back + FMath::Abs(Side));
				if (bSupported && High - Low <= 80. && Score < BestScore)
				{
					Feet = FVector(Center.X, Center.Y, Low);
					Rise = High - Low;
					BestScore = Score;
					if (Score < 5.) return true;
				}
			}
		return BestScore < TNumericLimits<double>::Max();
	}

	bool FindSiteLayout(UWorld& World, const FCampDefinition& Site, FVector Approach, FVector Along,
		FVector& Base, FVector& Road)
	{
		const bool bCave = FName(Site.Region) == TEXT("DragonCave");
		const auto* Coast = World.GetSubsystem<UScalebornReferenceCoast>();
		for (double Distance : {2100., 2850., 1550., 3700., 1050.})
		{
			for (double Angle : {0., 18., -18., 38., -38., 75., -75., 140., -140., 180.})
			{
				const FVector Direction = Along.RotateAngleAxis(Angle, FVector::UpVector);
				FVector Probe = Approach + Direction * Distance;
				if (!bCave && Coast && Coast->IsInstalled() && !Coast->FindLand(Site.Region, Probe, 120., Probe, 1200.)) continue;
				if (!Floor(World, Probe, bCave ? 800 : 680, bCave ? 1500 : 950, Road)) continue;
				for (double Side : {1., -1.})
				{
					const FVector Across = Direction.RotateAngleAxis(90. * Side, FVector::UpVector);
					FVector Point = Road;
					bool bPassable = true;
					for (int32 Step = 0; Step < 8; ++Step)
					{
						FVector Next;
						if (!Floor(World, Point + Across * 110., 150, 150, Next) || FMath::Abs(Next.Z - Point.Z) > 86.)
						{ bPassable = false; break; }
						Point = Next;
					}
					if (!bPassable) continue;
					Base = Point;
					return true;
				}
			}
		}
		return false;
	}
}

double ScalebornCamps::DayHour(const UWorld& World)
{
	static TAutoConsoleVariable<float> Override(TEXT("scaleborn.WorldHour"),-1.f,TEXT("Preview world lighting and camp shifts at hour 0-24. -1 resumes the clock."),ECVF_Cheat);
	const float Hour = Override.GetValueOnGameThread();
	return Hour >= 0.f ? FMath::Fmod(Hour,24.f) : FMath::Fmod(9. + World.GetTimeSeconds() / 60., 24.);
}

FName ScalebornCamps::ApproachForRegion(FName Region)
{
	const auto* Site = MakeArrayView(Camps).FindByPredicate([Region](const FCampDefinition& S){return Region == S.Region;});
	return Site ? FName(Site->Approach) : NAME_None;
}

AScalebornWarCamp* ScalebornCamps::Place(UWorld& World, ULevel& Level, FName ApproachId, FVector Approach, FVector Along)
{
	const auto* Site = MakeArrayView(Camps).FindByPredicate([ApproachId](const FCampDefinition& S){return ApproachId == S.Approach;});
	if (!Site) return nullptr;
	const FName Id = CampKey(*Site);
	for (TActorIterator<AScalebornWarCamp> It(&World); It; ++It)
		if (It->ActorHasTag(Id)) return *It;
	FVector Base, Road;
	bool bPlaced = false;
	// On the reference coast the former yards sit under the beach rock and on the
	// edge of the plains ravine. Put the work stations on the nearby open terraces.
	const bool bBeachYard = ApproachId == TEXT("Tidemark");
	if (const auto* Coast = World.GetSubsystem<UScalebornReferenceCoast>(); Coast && Coast->IsInstalled()
		&& (bBeachYard || ApproachId == TEXT("PlainsVillage")))
	{
		const FVector2D Offset = bBeachYard ? FVector2D(828,1480) : FVector2D(414,-7214);
		const FVector Terrace = ScalebornWorldLayout::RegionCenter(Site->Region) + FVector(Offset,0.);
		bPlaced = FindSiteLayout(World,*Site,Terrace - FVector::ForwardVector*2100.,FVector::ForwardVector,Base,Road);
	}
	if (!bPlaced && !FindSiteLayout(World, *Site, Approach, Along, Base, Road))
	{
		UE_LOG(LogTemp, Warning, TEXT("Camp has no walkable approach: %s"), Site->Name);
		return nullptr;
	}
	FActorSpawnParameters Params;
	Params.OverrideLevel = &Level;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	auto* Camp = World.SpawnActor<AScalebornWarCamp>(Base, (Road - Base).GetSafeNormal2D().Rotation(), Params);
	if (Camp) Camp->Initialize(*Site, Road);
	return Camp;
}

AScalebornWarCamp::AScalebornWarCamp()
{
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Camp")));
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = .35f;
}

void AScalebornWarCamp::Initialize(const FCampDefinition& Site, FVector Road)
{
	Definition = &Site;
	RoadPoint = Road;
	FallenAt = GetActorLocation();
	Tags.Add(CampKey(Site));
	Tags.Add(Site.Region);
	BuildCamp();
}

void AScalebornWarCamp::Destroyed()
{
	const auto Dependents = Children;
	for (AActor* Child : Dependents)
		if (IsValid(Child)) Child->Destroy();
	Super::Destroyed();
}

void AScalebornWarCamp::BuildCamp()
{
	const FVector Base = GetActorLocation();
	auto Ground = [this,Base](FVector Offset)
	{
		FVector Result;
		const FVector Desired = GetActorTransform().TransformPosition(Offset);
		if (Floor(*GetWorld(), Desired, 390., 430., Result)) return Result;
		for (double Radius : {120.,250.,400.})
			for (int32 Side = 0; Side < 8; ++Side)
				if (Floor(*GetWorld(), Desired + FRotator(0,Side*45.,0).Vector()*Radius, 480.,600.,Result)) return Result;
		return Base;
	};
	const FName Id = CampKey(*Definition);
	const FRotator Facing = GetActorRotation();
	const FVector Building = Ground({-540,0,0});
	auto* Shelter = AScalebornExpeditionSite::Place(*GetWorld(), *GetLevel(), Building, Facing, Id,
		AScalebornExpeditionSite::ESite::Scenery, Definition->Name);
	if (Shelter)
	{
		Shelter->SetOwner(this);
		const FString Package = FString::Printf(TEXT("/Game/Scaleborn/World/ArchiveArchitecture/%s/SM_%s"), Definition->Structure, Definition->Structure);
		if (auto* Mesh = LoadObject<UStaticMesh>(nullptr, *Package))
		{
			const FBox Box = Mesh->GetBoundingBox();
			const double Scale = Definition->StructureWidth / FMath::Max(1., FMath::Max(Box.GetSize().X, Box.GetSize().Y));
			// Lanternrock's rail bed and door open on the imported mesh's +Y face.
			const bool bLanternrock = FCString::Strcmp(Definition->Structure, TEXT("Lanternrock_Mine_Entrance")) == 0;
			const double EntranceOffset = bLanternrock ? (170.0 - Box.GetCenter().X) * Scale : 0.0;
			TOptional<ScalebornArchiveArchitecture::FEntranceApproach> Entrance;
			if (bLanternrock) Entrance = ScalebornArchiveArchitecture::FEntranceApproach{FVector(0, 1, 0), EntranceOffset};
			const FVector ToRoad = (RoadPoint - Building).GetSafeNormal2D();
			const FRotator ShelterFacing = bLanternrock && !ToRoad.IsNearlyZero()
				? FRotator(0.0, ToRoad.Rotation().Yaw - 90.0, 0.0) : Facing;
			FVector Feet;
			const FName Region(Definition->Region);
			double Rise = 0.;
			const bool bRequiresTerrainLot = Region == TEXT("NativeAmericanVillage") || Region == TEXT("NorthwestIsland")
				|| Region == TEXT("SouthwestIsland") || Region == TEXT("PirateBeach");
			const bool bHasLot = bRequiresTerrainLot
				? ScalebornArchiveArchitecture::FindLot(*GetWorld(), Region, Building, ShelterFacing.Quaternion(),
					Box.GetSize() * Scale, Base + GetActorForwardVector() * 330., 395., bLanternrock ? 2600. : 1920., Feet, Rise, Entrance)
				: BuildingFooting(*GetWorld(), Building, Facing, Box.GetSize() * Scale, Feet, Rise);
			if (bHasLot)
			{
				Shelter->SetActorLocationAndRotation(Feet, ShelterFacing);
				const TOptional<FVector> Approach = bLanternrock
					? TOptional<FVector>(Feet + ShelterFacing.RotateVector(FVector(0, 500, 0))) : TOptional<FVector>{};
				const FVector Top = ScalebornArchiveArchitecture::SeatOnGrade(*Shelter, Region, Feet, ShelterFacing.Quaternion(),
					Box.GetSize() * Scale, Rise, Approach, EntranceOffset);
				const FVector Lift = FVector::UpVector * (Top.Z - Feet.Z);
				Shelter->AddMesh(*Mesh, FTransform(FQuat::Identity,
					Lift - FVector(Box.GetCenter().X, Box.GetCenter().Y, Box.Min.Z) * Scale, FVector(Scale)), true);
			}
			else UE_LOG(LogTemp, Warning, TEXT("Camp lot rejected for %s in %s"), Definition->Structure, Definition->Region);
		}
	}
	// The work party stops beside its cargo, kill, or watch post on the roadward leg.
	const FVector Station = Ground({625,180,0});
	if (Shelter)
	{
		if (auto* Prop = LoadObject<UStaticMesh>(nullptr,Definition->WorkProp))
		{
			const FBox Box = Prop->GetBoundingBox();
			const double Scale = 128./FMath::Max(1.,Box.GetSize().GetMax());
			const FVector Pivot(Box.GetCenter().X,Box.GetCenter().Y,Box.Min.Z);
			const FVector Local = Shelter->GetActorTransform().InverseTransformPosition(Station);
			Shelter->AddMesh(*Prop,FTransform(FQuat::Identity,Local-Pivot*Scale,FVector(Scale)),true);
		}
	}
	for (int32 Slot = 0; Slot < 3; ++Slot)
	{
		Posts[Slot] = Ground({80., (Slot-1)*218., 0});
		const FVector At = Ground({-90., (Slot-1)*370.,0});
		auto* Rack = AScalebornExpeditionSite::Place(*GetWorld(),*GetLevel(),At,Facing,Id,AScalebornExpeditionSite::ESite::CampRack,Definition->Name);
		if (!Rack) continue;
		Rack->SetOwner(this);
		Rack->SetStep(Slot);
		Rack->Tags.Add(ScalebornCampGear::RackKey(Definition->Region, Slot));
		Racks[Slot] = Rack;
		if (auto* Crate = LoadObject<UStaticMesh>(nullptr,TEXT("/Game/Viking_Village/Meshes/Props/WoodCrate/SM_WoodCrate_01a")))
		{
			const FBox Box = Crate->GetBoundingBox();
			const FVector Scale(110./FMath::Max(1.,Box.GetSize().X), 180./FMath::Max(1.,Box.GetSize().Y),65./FMath::Max(1.,Box.GetSize().Z));
			Rack->AddMesh(*Crate,FTransform(FQuat::Identity,-FVector(Box.GetCenter().X,Box.GetCenter().Y,Box.Min.Z)*Scale,Scale),true);
		}
	}
}

void AScalebornWarCamp::SpawnMember(int32 Slot)
{
	const FString Name = Slot ? FString(Definition->Models[Slot]).Replace(TEXT("_Rigged"),TEXT("")).Replace(TEXT("_"),TEXT(" ")) : FString(Definition->Leader);
	const FName Id(FString::Printf(TEXT("Camp.%s.%d"), Definition->Region, Slot));
	AScalebornPopulationCharacter* Enemy = nullptr;
	for (const FVector& Ground : {Posts[Slot], RoadPoint})
	{
		Enemy = ScalebornPopulation::SpawnCampMember(*GetWorld(), *GetLevel(), Definition->Region,
			Definition->Models[Slot], Id, Name, Ground, GetActorRotation());
		if (Enemy) break;
	}
	if (!Enemy)
	{
		if (RetryAt[Slot] == 0.) UE_LOG(LogTemp, Warning, TEXT("Could not place %s at %s"), *Name, *Posts[Slot].ToString());
		return;
	}
	Members[Slot] = Enemy;
	Enemy->SetOwner(this);
	if (Slot==0) Enemy->MakeCampLeader();
	Enemy->Tags.Add(CampKey(*Definition));
	Enemy->Tags.Add(Slot ? TEXT("CampFollower") : TEXT("CampLeader"));
}

void AScalebornWarCamp::MemberLost(AScalebornPopulationCharacter& Member)
{
	auto* PC = Cast<AScalebornPlayerController>(GetWorld()->GetFirstPlayerController());
	if (!PC) return;
	for (int32 Slot=0; Slot<3; ++Slot)
	{
		if (Members[Slot].Get() != &Member) continue;
		const FName Id = CampKey(*Definition);
		const int32 Previous = PC->GetExpeditionSteps(Id);
		const int32 Losses = Previous | (1 << Slot);
		if (Previous == Losses) return;
		PC->SetExpeditionSteps(Id, Losses);
		if (!Slot)
		{
			FallenAt = Member.GetActorLocation();
			const TCHAR* Reaction = TEXT("");
			switch (Definition->Loss)
			{
			case ELoss::Scatter: Reaction=TEXT("The wreckers are scattering."); break;
			case ELoss::Succession: Reaction=TEXT("The surviving guards rally around their next captain."); break;
			case ELoss::GuardBody: Reaction=TEXT("The dead close ranks around the cantor's remains."); break;
			case ELoss::Charge: Reaction=TEXT("The hunters charge the trail."); break;
			case ELoss::FallBack: Reaction=TEXT("The toll guards are falling back to their stores."); break;
			case ELoss::HoldRoad: Reaction=TEXT("The toll guards are holding the fjord road."); break;
			case ELoss::Ambush: Reaction=TEXT("The smugglers split to ambush the approach."); break;
			case ELoss::ShieldWall: Reaction=TEXT("The shield watch is forming up across the post."); break;
			case ELoss::FanOut: Reaction=TEXT("The claim guards split to protect the ore stores."); break;
			case ELoss::EnragePack: Reaction=TEXT("The surviving hounds are hunting their alpha's attacker."); break;
			}
			if (Losses != AllLost) Tell(*PC,Definition->Name,Reaction);
		}
		if ((Losses & AllLost) == AllLost)
		{
			PC->DiscoverExpeditionSite(Id,GetActorLocation());
			Tell(*PC, Definition->Name, TEXT("Camp cleared. Its patrol no longer threatens this road."));
		}
		return;
	}
}

bool AScalebornWarCamp::IsDispersing() const
{
	return Definition->Loss == ELoss::Scatter && (AppliedLosses & 1);
}

bool AScalebornWarCamp::IsCarryingCargo(const AScalebornPopulationCharacter& Member) const
{
	if (AppliedLosses & 1 || bNight != Definition->bNocturnal || Members[0].Get()==&Member) return false;
	const bool bHauls = Definition->Loss == ELoss::Scatter || Definition->Loss == ELoss::Ambush || Definition->Loss == ELoss::FanOut;
	return bHauls && (RoutineStop == 3 || (RoutineStop==0 && FVector::DistSquared2D(Member.GetActorLocation(),GetActorLocation())>FMath::Square(250.)));
}

bool AScalebornWarCamp::Orders(const AScalebornPopulationCharacter& Member, FVector& Destination, bool& bRetreat, bool& bRush) const
{
	int32 Slot = 0;
	while (Slot < 3 && Members[Slot].Get() != &Member) ++Slot;
	if (Slot == 3) return false;
	bRetreat = bRush = false;
	const FVector Right = GetActorRightVector();
	const FVector Forward = GetActorForwardVector();
	const bool bActive = bNight == Definition->bNocturnal;
	const bool bLeaderLost = (AppliedLosses & 1) != 0;
	const FVector Formation = (Slot == 1 ? -1. : 1.) * Right * 160. - Forward * 145.;
	int32 Captain = 0;
	if (bLeaderLost)
	{
		const auto Regroup = [&](FVector Post)
		{
			Destination = Post;
			bRetreat = FVector::DistSquared2D(Member.GetActorLocation(), Post) > FMath::Square(185.);
			return true;
		};
		switch (Definition->Loss)
		{
		case ELoss::Scatter: Destination = Posts[Slot] + Right * (Slot==1 ? -850. : 850.); bRetreat = true; return true;
		case ELoss::EnragePack:
			bRush = true;
			if (const APawn* Pawn = GetWorld()->GetFirstPlayerController()->GetPawn(); Pawn && FVector::DistSquared2D(Pawn->GetActorLocation(),RoadPoint)<FMath::Square(1700.))
				Destination = Pawn->GetActorLocation() + Formation*.55;
			else Destination = FallenAt + Formation;
			return true;
		case ELoss::ShieldWall: return Regroup(GetActorLocation()+Forward*285.+Right*(Slot==1 ? -90. : 90.));
		case ELoss::FanOut: return Regroup(Posts[Slot]+Right*(Slot==1 ? -310. : 310.));
		case ELoss::GuardBody: return Regroup(FallenAt + Formation);
		case ELoss::Charge: Destination = RoadPoint + Formation; bRush = true; return true;
		case ELoss::Ambush: return Regroup(RoadPoint + Right * (Slot==1 ? -420. : 420.));
		case ELoss::FallBack: Destination = Posts[Slot]; bRetreat = FVector::DistSquared2D(Member.GetActorLocation(), Destination)>FMath::Square(160.); return true;
		case ELoss::HoldRoad: return Regroup(RoadPoint + Right * (Slot==1 ? -120. : 120.));
		case ELoss::Succession: Captain = (AppliedLosses & 2) ? 2 : 1; break;
		}
	}
	const auto* Lead = Members[Captain].Get();
	if (bActive && Slot != Captain && Lead && Lead->GetPopulationHealth()>0)
	{
		Destination = Lead->GetActorLocation() - Lead->GetActorForwardVector()*155. + Lead->GetActorRightVector()*(Slot==1 ? -155. : 155.);
		return true;
	}
	if (bActive)
	{
		const double Stops[] = {0., .50, 1., .50};
		Destination = FMath::Lerp(Posts[Slot], RoadPoint, Stops[RoutineStop]);
	}
	else
	{
		// One sentry works the perimeter while the other two rest. Watches rotate.
		Destination = Slot == RoutineStop % 3 ? FMath::Lerp(Posts[Slot], RoadPoint, .64) : Posts[Slot];
	}
	return true;
}

void AScalebornWarCamp::Scout(AScalebornPlayerController& PC)
{
	const FName Id = CampKey(*Definition);
	if (PC.GetExpeditionDiscovery(Id).IsSet()) return;
	FVector Eye; FRotator Look;
	PC.GetPlayerViewPoint(Eye,Look);
	if (FVector::DistSquared(Eye,GetActorLocation()) > FMath::Square(4800.)) return;
	const FVector Focus[] = {GetActorLocation()+FVector(0,0,150), RoadPoint+FVector(0,0,120),
		Members[0].IsValid() ? Members[0]->GetActorLocation() : Posts[0]+FVector(0,0,90)};
	const FCollisionQueryParams Query(SCENE_QUERY_STAT(CampScout),false,PC.GetPawn());
	bool bSeen = false;
	for (const FVector& Point : Focus)
	{
		if (FVector::DotProduct((Point-Eye).GetSafeNormal(),Look.Vector()) < .74) continue;
		FHitResult Hit;
		if (!GetWorld()->LineTraceSingleByObjectType(Hit,Eye,Point,FCollisionObjectQueryParams(ECC_WorldStatic),Query)
			|| (Hit.GetActor() && Hit.GetActor()->ActorHasTag(Id))) { bSeen=true; break; }
	}
	if (!bSeen) return;
	if (PC.DiscoverExpeditionSite(Id,GetActorLocation()))
		Tell(PC, Definition->Name, FString::Printf(TEXT("Scouted %s. The watch is %s."),Definition->Name,bNight?Definition->Night:Definition->Day));
}

void AScalebornWarCamp::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	auto* PC = Cast<AScalebornPlayerController>(GetWorld()->GetFirstPlayerController());
	if (!Definition || !PC || !PC->GetPawn()) return;
	const double Hour = ScalebornCamps::DayHour(*GetWorld());
	bNight = Hour < 6. || Hour >= 18.;
	const int32 Losses = PC->GetExpeditionSteps(CampKey(*Definition));
	const bool bNear = FVector::DistSquared2D(GetActorLocation(), PC->GetPawn()->GetActorLocation()) < FMath::Square(7000.);
	if (!bNear && Losses == AppliedLosses) return;
	for (int32 Slot=0; Slot<3; ++Slot)
	{
		auto* Member = Members[Slot].Get();
		if (Losses & (1 << Slot))
		{
			if (Member && Member->GetPopulationHealth()>0) Member->Destroy();
		}
		else if (bNear && (!Member || Member->GetPopulationHealth()<=0) && GetWorld()->GetTimeSeconds()>=RetryAt[Slot])
		{
			if (Member) Member->Destroy();
			SpawnMember(Slot);
			RetryAt[Slot] = GetWorld()->GetTimeSeconds()+3.;
		}
		if (auto* Rack=Racks[Slot].Get(); Rack && FVector::DistSquared(Rack->GetActorLocation(),PC->GetPawn()->GetActorLocation()) < FMath::Square(2600.))
		{
			const bool bTaken = PC->GetExpeditionSteps(ScalebornCampGear::RackKey(Definition->Region,Slot)) != 0;
			if (!bTaken && !bDisplayed[Slot])
			{
				int32 Index = 0;
				for (const auto& Gear : ScalebornCampGear::All())
					if (FName(Definition->Region)==Gear.Region && Gear.Rack==Slot) ScalebornCampGear::Display(*Rack,Gear,Index++);
				bDisplayed[Slot] = true;
			}
			if (bDisplayed[Slot] && bTaken != bHidden[Slot])
			{
				TInlineComponentArray<USceneComponent*> Parts(Rack);
				for (auto* Part : Parts) if (Part->ComponentHasTag(TEXT("CampTreasure"))) Part->SetVisibility(!bTaken);
				bHidden[Slot] = bTaken;
			}
		}
	}
	AppliedLosses = Losses;
	if (!bNear) return;
	const double Now = GetWorld()->GetTimeSeconds();
	if (Now >= NextStop)
	{
		RoutineStop = (RoutineStop + 1) % 4;
		NextStop = Now + (bNight == Definition->bNocturnal ? 10. : 27.);
	}
	Scout(*PC);
}

FString AScalebornWarCamp::LootPrompt(int32 Rack) const
{
	const auto* PC = Cast<AScalebornPlayerController>(GetWorld()->GetFirstPlayerController());
	return PC && PC->GetExpeditionSteps(ScalebornCampGear::RackKey(Definition->Region,Rack)) ? TEXT("Searched cache") : TEXT("E / Y  Raid equipment cache");
}

bool AScalebornWarCamp::Loot(ACharacter& Rider, int32 Rack)
{
	auto* PC = Cast<AScalebornPlayerController>(Rider.GetController());
	if (!PC || Rack<0 || Rack>=3 || !Racks[Rack].IsValid() || FVector::DistSquared(Rider.GetActorLocation(), Racks[Rack]->GetActorLocation())>FMath::Square(340.)) return false;
	const FName Key = ScalebornCampGear::RackKey(Definition->Region,Rack);
	if (PC->GetExpeditionSteps(Key)) return true;
	TArray<FString> Names;
	for (const auto& Item : ScalebornCampGear::All()) if (FName(Definition->Region)==Item.Region && Item.Rack==Rack) Names.Add(Item.Label);
	PC->DiscoverExpeditionSite(CampKey(*Definition), GetActorLocation());
	PC->SetExpeditionSteps(Key,1);
	Tell(*PC,TEXT("Recovered equipment"),FString::Join(Names,TEXT(", ")));
	return true;
}

void ScalebornCamps::AppendJournal(const AScalebornPlayerController& PC, FString& Journal)
{
	for (const auto& Site : Camps)
	{
		const FName Id = CampKey(Site);
		if (!PC.GetExpeditionDiscovery(Id).IsSet()) continue;
		const int32 Losses = PC.GetExpeditionSteps(Id);
		int32 Taken = 0;
		for (int32 I=0; I<3; ++I) Taken += PC.GetExpeditionSteps(ScalebornCampGear::RackKey(Site.Region,I)) != 0;
		const FString Status = Losses==AllLost ? TEXT("Road secured") : FString::Printf(TEXT("%s. Day: %s. Night: %s"),Losses&1?TEXT("Leader defeated"):Site.Leader, Site.Day, Site.Night);
		Journal += FString::Printf(TEXT("\n%s — %s. Caches %d/3.\n"),Site.Name,*Status,Taken);
	}
}
void ScalebornCamps::AppendMarkers(const AScalebornPlayerController& PC, TArray<FScalebornMapMarker>& Markers)
{
	for (const auto& Site : Camps)
		if (const auto At=PC.GetExpeditionDiscovery(CampKey(Site)); At.IsSet())
			Markers.Add({EScalebornMapMarkerKind::Camp, FString(Site.Name)+(PC.GetExpeditionSteps(CampKey(Site))==AllLost?TEXT(" (cleared)"):TEXT("")),*At});
}
