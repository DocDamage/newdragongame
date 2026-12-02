#include "ScalebornSiegeSites.h"

#include "Engine/Level.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerStart.h"
#include "ScalebornBallista.h"
#include "ScalebornBeachSentry.h"
#include "ScalebornOathShard.h"
#include "ScalebornOutdoorEncounters.h"
#include "ScalebornPlayerController.h"
#include "ScalebornReferenceCoast.h"
#include "ScalebornWorldBoss.h"

namespace
{
	bool FindSiegeFloor(UWorld& World, const FVector& At, double Height, FVector& Ground)
	{
		const FCollisionQueryParams Query(SCENE_QUERY_STAT(SiegeSiteFloor), false);
		const auto Trace = [&](const FVector& Spot, FHitResult& Hit)
		{
			return World.LineTraceSingleByObjectType(Hit, Spot + FVector::UpVector * Height, Spot - FVector::UpVector * Height,
				FCollisionObjectQueryParams(ECC_WorldStatic), Query);
		};
		FHitResult Hit;
		if (!Trace(At, Hit) || Hit.ImpactNormal.Z < .72f || !Hit.GetActor()
			|| Hit.GetActor()->GetClass()->GetName().Contains(TEXT("WaterBody"))) return false;
		Ground = Hit.ImpactPoint;
		return true;
	}

	bool ReserveOathPad(UWorld& World, const FVector& Site, double Height, FVector& Ground)
	{
		const FVector Stops[] = {FVector::ZeroVector, FVector(200, 0, 0), FVector(-200, 0, 0),
			FVector(0, 200, 0), FVector(0, -200, 0), FVector(350, 350, 0), FVector(-350, -350, 0),
			FVector(-650, 420, 0), FVector(560, -480, 0)};
		for (const FVector& Offset : Stops)
		{
			FVector Floor;
			if (!FindSiegeFloor(World, Site + Offset, Height, Floor)) continue;
			const FVector FitAt = Floor + FVector::UpVector * 103.0;
			if (!World.OverlapBlockingTestByChannel(FitAt, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(45.0, 89.0)))
			{
				Ground = Floor + FVector::UpVector * 23.0;
				return true;
			}
		}
		return false;
	}

	AScalebornOathShard* PlaceOathShard(UWorld& World, ULevel* Level, int32 Index, const TArray<FVector>& Sites, double Height)
	{
		for (TActorIterator<AScalebornOathShard> It(&World); It; ++It)
		{
			if (It->GetShardIndex() == Index) return *It;
		}
		for (const FVector& Site : Sites)
		{
			FVector Floor;
			const FName Regions[] = { TEXT("PirateBeach"), TEXT("DragonCave"), TEXT("MedievalKingdom"),
				TEXT("PostApocalypticDesert"), TEXT("VolcanoLand") };
			if (!ReserveOathPad(World, Site, Height, Floor)
				&& !ReserveOathPad(World, UScalebornReferenceCoast::GroundSite(World, Regions[Index], Site, 800.0), Height, Floor)) continue;
			FActorSpawnParameters Spawn;
			Spawn.OverrideLevel = Level;
			Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			if (auto* Shard = World.SpawnActor<AScalebornOathShard>(Floor, FRotator::ZeroRotator, Spawn))
			{
				Shard->Configure(Index);
				return Shard;
			}
		}
		UE_LOG(LogTemp, Warning, TEXT("No walkable location for Shattered Oath gate %s"), *ScalebornOath::GateForShard(Index).ToString());
		return nullptr;
	}

	void PlaceBoss(UWorld& World, ULevel* Level, EScalebornBoss Kind, const TArray<FVector>& Sites,
		const FVector& Approach, double TraceHeight, int32 ShardIndex = INDEX_NONE, double MinimumElevation = -BIG_NUMBER)
	{
		World.GetSubsystem<UScalebornOutdoorEncounters>()->Register(Level ? *Level : *World.PersistentLevel,
			Kind, Sites, Approach, TraceHeight, ShardIndex, MinimumElevation);
	}
}

void UScalebornOutdoorEncounters::Register(ULevel& Level, EScalebornBoss Kind, const TArray<FVector>& Sites,
	const FVector& Approach, double TraceHeight, int32 ShardIndex, double MinimumElevation)
{
	const FName Id = AScalebornWorldBoss::GetDefeatId(Kind);
	const FPlacement& Site = Placements.Add(Id, {&Level, Kind, Sites, Approach, TraceHeight, ShardIndex, MinimumElevation});
	TryPlace(Id, Site, Cast<AScalebornPlayerController>(GetWorld()->GetFirstPlayerController()));
}

void UScalebornOutdoorEncounters::Reconcile(const AScalebornPlayerController& Player)
{
	TArray<AScalebornWorldBoss*> Existing;
	for (TActorIterator<AScalebornWorldBoss> It(GetWorld()); It; ++It)
	{
		const FPlacement* Site = Placements.Find(It->GetEncounterId());
		if (Site && Site->Level.Get() == It->GetLevel()) Existing.Add(*It);
	}
	for (auto* Boss : Existing) Boss->Destroy();
	for (auto It = Placements.CreateIterator(); It; ++It)
	{
		if (!It.Value().Level.IsValid()) It.RemoveCurrent();
		else TryPlace(It.Key(), It.Value(), &Player);
	}
}

void UScalebornOutdoorEncounters::TryPlace(FName Id, const FPlacement& Placement, const AScalebornPlayerController* Player)
{
	UWorld& World = *GetWorld();
	ULevel* Level = Placement.Level.Get();
	if (!Level || (Level != World.PersistentLevel && !Level->bIsVisible)) return;
	const auto& [OwningLevel, Kind, Sites, Approach, TraceHeight, ShardIndex, MinimumElevation] = Placement;
	if (Player && (ShardIndex == INDEX_NONE ? Player->IsOptionalBossDefeated(Id) : Player->IsOathBossDefeated(Id))) return;
		for (TActorIterator<AScalebornWorldBoss> Boss(&World); Boss; ++Boss)
		{
			if (Boss->GetEncounterId() == Id) return;
		}
		const FVector2D Capsule = AScalebornWorldBoss::GetCapsuleSize(Kind);
		const FCollisionShape Fit = FCollisionShape::MakeCapsule(Capsule.X + 8.f, Capsule.Y + 8.f);
		const FCollisionQueryParams Query(SCENE_QUERY_STAT(ScalebornBossSite), false);
		for (const FVector& Site : Sites)
		{
			FVector Floor;
			if (!FindSiegeFloor(World, Site, TraceHeight, Floor) || Floor.Z < MinimumElevation) continue;
			const FVector Center = Floor + FVector::UpVector * (Capsule.Y + 16.f);
			if (World.OverlapBlockingTestByChannel(Center, FQuat::Identity, ECC_Pawn, Fit, Query)) continue;
			int32 Exits = 0;
			for (const FVector& Offset : {FVector(240,0,0), FVector(0,240,0), FVector(-240,0,0), FVector(0,-240,0)})
			{
				FVector ExitFloor;
				if (FindSiegeFloor(World, Floor + Offset, 100.f, ExitFloor) && FMath::Abs(ExitFloor.Z - Floor.Z) < 70.f
					&& !World.OverlapBlockingTestByChannel(ExitFloor + FVector::UpVector * (Capsule.Y + 16.f), FQuat::Identity, ECC_Pawn, Fit, Query)) ++Exits;
			}
			if (Exits < 2) continue;
			FActorSpawnParameters Spawn;
			Spawn.OverrideLevel = Level;
			Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			const FRotator Facing = (Approach - Floor).GetSafeNormal2D().Rotation();
			if (auto* Boss = World.SpawnActor<AScalebornWorldBoss>(Center, Facing, Spawn))
			{
				if (Boss->Configure(Kind, Id, ShardIndex)) return;
				Boss->Destroy();
				UE_LOG(LogTemp, Warning, TEXT("Missing playable boss assets for %s"), *Id.ToString());
				return;
			}
		}
		UE_LOG(LogTemp, Warning, TEXT("No walkable boss arena for %s"), *Id.ToString());
}

namespace
{
	void PlaceShardBoss(UWorld& World, ULevel* Level, EScalebornBoss Kind, const AScalebornOathShard* Shard, const FVector& Approach)
	{
		if (!Shard) return;
		const FVector Anchor = Shard->GetActorLocation();
		const FVector Direction = Approach.GetSafeNormal2D();
		TArray<FVector> Candidates;
		for (double Distance : {660.0, 880.0, 490.0, 1100.0})
		{
			for (double Turn : {0.0, 32.0, -32.0, 66.0, -66.0, 110.0, -110.0, 180.0})
			{
				Candidates.Add(Anchor + Direction.RotateAngleAxis(Turn, FVector::UpVector) * Distance);
			}
		}
		double MinimumElevation = Anchor.Z - 240.0;
		if (const auto* Coast = World.GetSubsystem<UScalebornReferenceCoast>(); Coast && Coast->IsInstalled()
			&& Kind == EScalebornBoss::Revenant)
		{
			// The Keep's sculpted shore opens lower approaches onto the same island.
			MinimumElevation = 285.0;
			for (double Radius : {1600.0, 2600.0, 4100.0, 6600.0, 10000.0, 15000.0})
				for (int32 Step = 0; Step < 12; ++Step)
				{
					FVector Ground;
					const FVector Probe = Anchor + FRotator(0, Step * 30.0, 0).Vector() * Radius;
					if (Coast->FindLand(TEXT("MedievalKingdom"), Probe, 650.0, Ground, 1800.0))
						Candidates.AddUnique(Ground);
				}
		}
		PlaceBoss(World, Level, Kind, Candidates, Anchor + Direction * 1800.f, 360.f, Shard->GetShardIndex(), MinimumElevation);
	}

	bool PlaceSiegeBallista(UWorld& World, ULevel* Level, const TArray<FVector>& Sites, const FVector& Watch, double Height, FName Label)
	{
		const AScalebornBallista* Defaults = GetDefault<AScalebornBallista>();
		if (!Defaults->HasValidMeshes()) return false;
		const FCollisionQueryParams Query(SCENE_QUERY_STAT(BallistaFieldOfFire), false);
		const FCollisionObjectQueryParams Static(ECC_WorldStatic);
		const FVector Search[] = {FVector::ZeroVector, FVector(170, 0, 0), FVector(-170, 0, 0),
			FVector(0, 220, 0), FVector(0, -220, 0), FVector(320, 280, 0), FVector(-320, -280, 0)};
		for (const FVector& Site : Sites)
		{
			for (const FVector& Offset : Search)
			{
				FVector Floor, Rear;
				if (!FindSiegeFloor(World, Site + Offset, Height, Floor)
					&& !FindSiegeFloor(World, UScalebornReferenceCoast::GroundSite(World, Level ? NAME_None : FName(TEXT("PirateBeach")),
						Site + Offset, 650.0), Height, Floor)) continue;
				const FVector Axis = (Watch - Floor).GetSafeNormal2D();
				if (Axis.IsNearlyZero() || !FindSiegeFloor(World, Floor - Axis * 133.0, 145.0, Rear)
					|| FMath::Abs(Floor.Z - Rear.Z) > 57.f)
				{
					continue;
				}
				const FVector Pivot = Floor + FVector::UpVector * 39.0;
				const FVector GunnerSpot = Rear + FVector::UpVector * 97.0;
				const FVector Muzzle = Floor + Axis * 219.0 + FVector::UpVector * 96.0;
				FHitResult Cover;
				if (World.OverlapBlockingTestByChannel(Pivot + FVector::UpVector * 14.0, Axis.Rotation().Quaternion(), ECC_Pawn,
						FCollisionShape::MakeBox(FVector(56, 53, 33)))
					|| World.OverlapBlockingTestByChannel(GunnerSpot, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(44, 88))
					|| World.LineTraceSingleByObjectType(Cover, Muzzle, Muzzle + Axis * 870.0 + FVector::UpVector * 70.0, Static, Query))
				{
					continue;
				}
				FActorSpawnParameters Params;
				Params.OverrideLevel = Level;
				Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
				auto* Ballista = World.SpawnActor<AScalebornBallista>(Pivot, Axis.Rotation(), Params);
				if (!Ballista) continue;
				if (auto* Gunner = World.SpawnActor<AScalebornBeachSentry>(GunnerSpot, Axis.Rotation(), Params))
				{
					Ballista->Tags.AddUnique(Label);
					Gunner->Tags.AddUnique(TEXT("ScalebornSiegeGunner"));
					Gunner->AssignBallista(*Ballista);
					return true;
				}
				Ballista->Destroy();
			}
		}
		UE_LOG(LogTemp, Warning, TEXT("No clear emplacement for %s"), *Label.ToString());
		return false;
	}

	TArray<FVector> RegionCandidates(ULevel& Level, const FTransform& Transform, const FVector& Site)
	{
		TArray<FVector> Candidates = {Transform.TransformPosition(Site), Transform.TransformPosition(Site + FVector(1250, 0, 0)),
			Transform.TransformPosition(Site + FVector(-1100, 1150, 0)), Transform.TransformPosition(Site + FVector(1900, -1300, 0))};
		for (const AActor* Actor : Level.Actors)
		{
			if (Actor && Actor->IsA<APlayerStart>())
			{
				const FVector At = Actor->GetActorLocation();
				Candidates.Add(At + FVector(1200, 0, 0));
				Candidates.Add(At + FVector(-700, 1100, 0));
			}
		}
		return Candidates;
	}

	void PlaceRegionalBoss(UWorld& World, ULevel& Level, const FTransform& Placement, EScalebornBoss Kind,
		const FVector& Site, const FVector& Approach)
	{
		PlaceBoss(World, &Level, Kind, RegionCandidates(Level, Placement, Site), Placement.TransformPosition(Approach), 1200.0);
	}
}

void ScalebornSiegeSites::PlaceBeach(UWorld& World)
{
	TArray<FVector> WreckSites{FVector(-20250, -18600, 325), FVector(-20700, -18380, 330), FVector(-19860, -18370, 310)};
	const auto* Coast = World.GetSubsystem<UScalebornReferenceCoast>();
	if (Coast && Coast->IsInstalled())
	{
		// The original wreck approach crosses a channel in the reference. Keep its shard and guardian on the adjacent shore.
		WreckSites.Insert(FVector(-6210, -10351, 508), 0);
	}
	const auto* Wreck = PlaceOathShard(World, nullptr, 0, WreckSites, 550.0);
	if (Wreck)
	{
		const FVector Approach(-19150, -20270, 270);
		TArray<FVector> Sites{FVector(-20520, -19680, 270), FVector(-20760, -19440, 250), FVector(-21000, -19680, 265)};
		if (Coast && Coast->IsInstalled())
		{
			const FVector Anchor = Wreck->GetActorLocation();
			for (double Radius : {850.0, 1450.0, 2450.0, 3900.0, 6600.0, 9600.0, 14500.0, 19800.0})
				for (int32 Step = 0; Step < 12; ++Step)
				{
					FVector Ground;
					const FVector Probe = Anchor + FRotator(0, Step * 30.0, 0).Vector() * Radius;
					if (Coast->FindLand(TEXT("PirateBeach"), Probe, 570.0, Ground, 1200.0)
						&& FVector::DistSquared2D(Ground, Anchor) > FMath::Square(520.0))
						Sites.AddUnique(Ground);
				}
		}
		PlaceBoss(World, nullptr, EScalebornBoss::Reaper, Sites, Approach, 180.f, Wreck->GetShardIndex(), 215.f);
	}
	PlaceBoss(World, nullptr, EScalebornBoss::Empress,
		{FVector(-6520, -7360, 244), FVector(-5960, -8480, 296), FVector(-5960, -7920, 323),
		 FVector(-6520, -9600, 437), FVector(-7640, -11280, 745)},
		FVector(-9600, -8500, 345), 325.0, INDEX_NONE, 205.0);
	PlaceSiegeBallista(World, nullptr,
		{FVector(-19710, -18080, 300), FVector(-20600, -17600, 330), FVector(-19000, -17500, 400)},
		FVector(-16650, -15800, 400), 700.0, TEXT("Ballista.WreckApproach"));
	PlaceSiegeBallista(World, nullptr,
		{FVector(-5400, -10160, 565), FVector(-6520, -9600, 435), FVector(-7640, -11280, 745)},
		FVector(-9600, -8500, 345), 525.0, TEXT("Ballista.CoveBluff"));
}

void ScalebornSiegeSites::PlaceRegion(UWorld& World, ULevel& Level, FName Region, const FTransform& Placement)
{
	if (Region == TEXT("DragonCave"))
	{
		const auto* Shard = PlaceOathShard(World, &Level, 1, RegionCandidates(Level, Placement, FVector(1950, 1400, 75)), 1900.0);
		PlaceShardBoss(World, &Level, EScalebornBoss::Spider, Shard, FVector(-1, -.8, 0));
	}
	else if (Region == TEXT("MedievalKingdom"))
	{
		const auto* Shard = PlaceOathShard(World, &Level, 2, RegionCandidates(Level, Placement, FVector(-4100, 1500, 500)), 1800.0);
		PlaceShardBoss(World, &Level, EScalebornBoss::Revenant, Shard, FVector(1, -.4, 0));
		PlaceSiegeBallista(World, &Level, RegionCandidates(Level, Placement, FVector(-1200, 950, 220)),
			Placement.TransformPosition(FVector(4000, 1200, 210)), 1800.0, TEXT("Ballista.KeepRoad"));
	}
	else if (Region == TEXT("PostApocalypticDesert"))
	{
		const auto* Shard = PlaceOathShard(World, &Level, 3, RegionCandidates(Level, Placement, FVector(2900, 2000, 150)), 3200.0);
		PlaceShardBoss(World, &Level, EScalebornBoss::Pharaoh, Shard, FVector(-.35, -1, 0));
		PlaceSiegeBallista(World, &Level, RegionCandidates(Level, Placement, FVector(1050, 2700, 150)),
			Placement.TransformPosition(FVector(1150, -3500, 180)), 3200.0, TEXT("Ballista.DesertPass"));
	}
	else if (Region == TEXT("VolcanoLand"))
	{
		const auto* Shard = PlaceOathShard(World, &Level, 4, RegionCandidates(Level, Placement, FVector(4900, -2800, 27000)), 2800.0);
		PlaceShardBoss(World, &Level, EScalebornBoss::Infernal, Shard, FVector(-1, -.6, 0));
	}
	else if (Region == TEXT("NativeAmericanVillage"))
	{
		PlaceBoss(World, &Level, EScalebornBoss::Vaelith, RegionCandidates(Level, Placement, FVector(3500, 4600, 360)),
			Placement.TransformPosition(FVector(800, 8200, 360)), 2950.0);
	}
	else if (Region == TEXT("NortheastReach"))
	{
		PlaceRegionalBoss(World, Level, Placement, EScalebornBoss::Tideback, FVector(-15850, -4550, 690), FVector(-15000, -7350, 660));
		PlaceRegionalBoss(World, Level, Placement, EScalebornBoss::Tollkeeper, FVector(-800, 8400, 1570), FVector(-1600, 3970, 1430));
		PlaceRegionalBoss(World, Level, Placement, EScalebornBoss::Ironhide, FVector(11530, 4970, 2390), FVector(10300, 2600, 2610));
	}
	else if (Region == TEXT("SoutheastCoast"))
	{
		PlaceRegionalBoss(World, Level, Placement, EScalebornBoss::Briarbreaker, FVector(1550, 1800, 1200), FVector(2150, -1820, 1280));
		PlaceRegionalBoss(World, Level, Placement, EScalebornBoss::Marksman, FVector(-6200, 1860, 2020), FVector(-9050, 1900, 1800));
	}
}
