#include "ScalebornFabRegions.h"
#include "ScalebornBeachSentry.h"
#include "ScalebornFabLocationDoor.h"
#include "ScalebornPopulation.h"
#include "ScalebornSiegeSites.h"

#include "Algo/AllOf.h"
#include "Components/BoxComponent.h"
#include "Components/LightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/Level.h"
#include "Engine/LevelStreamingDynamic.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/StaticMeshActor.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Misc/PackageName.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "TimerManager.h"
#include "UObject/UnrealType.h"

namespace
{
	TSoftObjectPtr<UWorld> Map(const TCHAR* Package)
	{
		const FString Path(Package);
		return TSoftObjectPtr<UWorld>(FSoftObjectPath(Path + TEXT(".") + FPaths::GetCleanFilename(Path)));
	}

	bool IsShowcaseActor(const AActor& Actor)
	{
		const FString Type = Actor.GetClass()->GetName();
		return Type.Contains(TEXT("Sky")) || Type.Contains(TEXT("Fog"))
			|| Type.Contains(TEXT("VolumetricCloud")) || Type.Contains(TEXT("DirectionalLight"))
			|| Type.Contains(TEXT("WaterBodyOcean")) || Type.Contains(TEXT("WaterZone"))
			|| Type.Contains(TEXT("PostProcessVolume")) || Type.Contains(TEXT("PlayerStart"))
			|| Type.Contains(TEXT("CineCamera")) || Type.Contains(TEXT("LevelSequenceActor"));
	}
}

AScalebornFabRegions::AScalebornFabRegions()
{
	PrimaryActorTick.bCanEverTick = false;
}

void AScalebornFabRegions::BeginPlay()
{
	Super::BeginPlay();
	// Pirate Beach's landscape spans ±50,400 cm. +X is north and +Y is east.
	Regions = {
		{ TEXT("VolcanoLand"), FVector::ForwardVector, FTransform(FQuat::Identity, FVector(562000, 275000, 7800), FVector(0.30)),
			{ Map(TEXT("/Game/VolcanoLand/Levels/VolcanoLand")) } },
		// Align the entrance path with the surveyed volcanic foothill shelf.
		{ TEXT("DragonCave"), FVector::ForwardVector, FTransform(FQuat::Identity, FVector(154550, -192, 7260), FVector(0.55)),
			{ Map(TEXT("/Game/DragonCave/Maps/LV_VolcanoDragonCave")) } },
		{ TEXT("PostApocalypticDesert"), FVector::RightVector, FTransform(FVector(0, 116500, 1050)),
			{ Map(TEXT("/Game/JustBStudios/PostApo/Levels/PostApo")) } },
		{ TEXT("MedievalKingdom"), -FVector::ForwardVector, FTransform(FQuat::Identity, FVector(-118000, 0, 1300), FVector(0.62)),
			{ Map(TEXT("/Game/CastleTown/Levels/Persistant/PL_CastleTown")),
			  Map(TEXT("/Game/CastleTown/Levels/SubLevels/SL_Landscape")),
			  Map(TEXT("/Game/CastleTown/Levels/SubLevels/SL_Castle")),
			  Map(TEXT("/Game/CastleTown/Levels/SubLevels/SL_Castle_Walls")),
			  Map(TEXT("/Game/CastleTown/Levels/SubLevels/SL_Courtyard")),
			  Map(TEXT("/Game/CastleTown/Levels/SubLevels/SL_Houses")),
			  Map(TEXT("/Game/CastleTown/Levels/SubLevels/SL_Roads")),
			  Map(TEXT("/Game/CastleTown/Levels/SubLevels/SL_Town_Props")),
			  Map(TEXT("/Game/CastleTown/Levels/SubLevels/SL_BridgesAndWalls")),
			  Map(TEXT("/Game/CastleTown/Levels/SubLevels/SL_Mountain")) } },
		{ TEXT("NativeAmericanVillage"), -FVector::RightVector, FTransform(FVector(0, -105000, 500)),
			{ Map(TEXT("/Game/NativeAmericanVillage/Levels/Persistant/PL_Village")),
			  Map(TEXT("/Game/NativeAmericanVillage/Levels/SubLevels/SL_Landscape")),
			  Map(TEXT("/Game/NativeAmericanVillage/Levels/SubLevels/SL_Tipi")),
			  Map(TEXT("/Game/NativeAmericanVillage/Levels/SubLevels/SL_Props")),
			  Map(TEXT("/Game/NativeAmericanVillage/Levels/SubLevels/SL_Foliage")) } },
	};
	// The southeast island is authored separately from the vendor showcase levels.
	const TCHAR* SoutheastMap = TEXT("/Game/Scaleborn/World/Locations/LV_SoutheastCoast");
	if (FPackageName::DoesPackageExist(SoutheastMap))
	{
		// Give the coast time to stream during a boosted crossing from Pirate Beach.
		Regions.Add({ TEXT("SoutheastCoast"), FVector::ZeroVector, FTransform(FVector(-172000, 192000, 0)),
			{ Map(SoutheastMap) }, 170000.0 });
	}
	const TCHAR* NortheastMap = TEXT("/Game/Scaleborn/World/Locations/LV_NortheastReach");
	if (FPackageName::DoesPackageExist(NortheastMap))
	{
		Regions.Add({ TEXT("NortheastReach"), FVector::ZeroVector, FTransform(FVector(248000, 233000, 0)),
			{ Map(NortheastMap) }, 135000.0 });
	}
	bool bAtlantisLoaded = false;
	ULevelStreamingDynamic::LoadLevelInstanceBySoftObjectPtr(this,
		Map(TEXT("/Game/Atlantis_Ruins/Levels/LV_PirateBay_Atlantis")), FTransform::Identity, bAtlantisLoaded);
	if (!bAtlantisLoaded)
	{
		UE_LOG(LogTemp, Warning, TEXT("Pirate Bay could not stream the Atlantis ruins level"));
	}
	AddBeachEffects();
	AddLandscapeEnvironment(TEXT("PirateBeach"));
	UpdateStreaming();
	GetWorldTimerManager().SetTimer(StreamingTimer, this, &AScalebornFabRegions::UpdateStreaming, 0.35f, true);
}

bool AScalebornFabRegions::IsRegionVisible(FName Name) const
{
	for (const FRegion& Region : Regions)
	{
		if (Region.Name == Name && Region.Streams.Num() == Region.Maps.Num())
		{
			return Algo::AllOf(Region.Streams, [](const auto& Stream)
			{
				return Stream.IsValid() && Stream->IsLevelVisible();
			});
		}
	}
	return false;
}

FString AScalebornFabRegions::GetStreamingStatus(FName Name) const
{
	for (const FRegion& Region : Regions)
	{
		if (Region.Name != Name)
			continue;
		FString Status = Region.bRequested ? TEXT("requested") : TEXT("out of range");
		for (const TWeakObjectPtr<ULevelStreamingDynamic>& Stream : Region.Streams)
		{
			if (Stream.IsValid())
				Status += FString::Printf(TEXT(" %s=%d"), *Stream->GetWorldAssetPackageName(), static_cast<int32>(Stream->GetLevelStreamingState()));
		}
		return Status;
	}
	return TEXT("unknown region");
}

void AScalebornFabRegions::UpdateStreaming()
{
	const FRegion* Southeast = Regions.FindByPredicate([](const FRegion& Region)
	{
		return Region.Name == TEXT("SoutheastCoast");
	});
	const FVector SoutheastBearing = Southeast ? Southeast->Placement.GetLocation().GetSafeNormal2D() : FVector::ZeroVector;
	const bool bNortheastAvailable = Regions.ContainsByPredicate([](const FRegion& Region)
	{
		return Region.Name == TEXT("NortheastReach");
	});
	for (FRegion& Region : Regions)
	{
		const bool bDragonCave = Region.Name == TEXT("DragonCave");
		const bool bVolcano = Region.Name == TEXT("VolcanoLand");
		const bool bSharesSoutheastApproach = Region.Name == TEXT("MedievalKingdom")
			|| Region.Name == TEXT("PostApocalypticDesert");
		const bool bSharesNortheastApproach = bDragonCave || bVolcano || Region.Name == TEXT("PostApocalypticDesert");

		bool bNearby = false;
		for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
		{
			const APlayerController* PC = It->Get();
			if (const APawn* Pawn = PC ? PC->GetPawn() : nullptr)
			{
				const FVector At = Pawn->GetActorLocation();
				if (Region.LoadRadius > 0.0)
				{
					const double Radius = Region.LoadRadius + (Region.bRequested ? 23000.0 : 0.0);
					if (FVector::DistSquared2D(At, Region.Placement.GetLocation()) < FMath::Square(Radius))
					{
						bNearby = true;
						break;
					}
					continue;
				}
				// Cardinal regions overlap on the open-water diagonals.
				// Keep their original approach rules closer to either mainland.
				const double NorthSouth = FMath::Abs(At.X);
				const double East = At.Y;
				const bool bIslandApproach = At.X > 0.0 ? bNortheastAvailable && bSharesNortheastApproach
					: Southeast && bSharesSoutheastApproach;
				// A dragon leaving Pirate Bay on this bearing enters the mainland load radii
				// before the position-only diagonal rule applies.
				const bool bFlyingToSoutheast = Southeast && bSharesSoutheastApproach && At.X < 0.0 && East > 0.0
					&& Pawn->ActorHasTag(TEXT("ScalebornDragon"))
					&& (At - SoutheastBearing * FVector::DotProduct(At, SoutheastBearing)).SizeSquared2D() < FMath::Square(18000.0)
					&& FVector::DotProduct((Southeast->Placement.GetLocation() - At).GetSafeNormal2D(),
						Pawn->GetVelocity().GetSafeNormal2D()) > .94;
				if (bFlyingToSoutheast || (bIslandApproach && NorthSouth > 33500.0 && East > 33500.0
					&& FMath::Abs(NorthSouth - East) < 0.38 * FMath::Min(NorthSouth, East)))
				{
					continue;
				}
				const double Along = FVector::DotProduct(At, Region.Axis);
				const double Across = (At - Region.Axis * Along).Size2D();
				// The cave is the first northern destination. Queue the much larger volcano past its approach.
				const double Preload = bDragonCave ? (Region.bRequested ? 96000.0 : 114000.0)
					: bVolcano ? (Region.bRequested ? 180000.0 : 202000.0)
					: (Region.bRequested ? 17000.0 : 29000.0);
				const bool bBeyondCave = bDragonCave && Along > (Region.bRequested ? 228000.0 : 206000.0);
				if (Along > Preload && !bBeyondCave && Across < Along + 18000.0)
				{
					bNearby = true;
					break;
				}
			}
		}
		const bool bWasRequested = Region.bRequested;
		Region.bRequested = bNearby;
		Region.Streams.RemoveAll([](const TWeakObjectPtr<ULevelStreamingDynamic>& Stream)
		{
			return !Stream.IsValid() || Stream->GetLevelStreamingState() == ELevelStreamingState::Removed;
		});
		if (bNearby && Region.Streams.IsEmpty())
		{
			for (const TSoftObjectPtr<UWorld>& Asset : Region.Maps)
			{
				bool bLoaded = false;
				ULevelStreamingDynamic* Level = ULevelStreamingDynamic::LoadLevelInstanceBySoftObjectPtr(
					this, Asset, Region.Placement, bLoaded);
				if (bLoaded && Level)
				{
					Region.Streams.Add(Level);
					Level->OnLevelLoaded.AddDynamic(this, &AScalebornFabRegions::PrepareRegionScatter);
					Level->OnLevelShown.AddDynamic(this, &AScalebornFabRegions::ApplyRegionLighting);
				}
				else
				{
					UE_LOG(LogTemp, Error, TEXT("Could not stream %s for %s"), *Asset.ToString(), *Region.Name.ToString());
				}
			}
		}
		else if (!bNearby && bWasRequested)
		{
			Region.bSitesPlaced = false;
			if (AActor* Environment = Region.Environment.Get())
			{
				Environment->Destroy();
				Region.Environment.Reset();
			}
			for (const TWeakObjectPtr<ULevelStreamingDynamic>& Stream : Region.Streams)
			{
				if (ULevelStreamingDynamic* Level = Stream.Get())
				{
					Level->SetShouldBeVisible(false);
					Level->SetShouldBeLoaded(false);
					Level->SetIsRequestingUnloadAndRemoval(true);
				}
			}
		}
		else if (bNearby && IsRegionVisible(Region.Name))
		{
			if (!bDragonCave && !Region.Environment.IsValid()) Region.Environment = AddLandscapeEnvironment(Region.Name);
			if (!Region.bSitesPlaced)
			{
				ULevel* Level = Region.Streams.IsEmpty() ? nullptr : Region.Streams[0]->GetLoadedLevel();
				if (Level)
				{
					if (Region.LoadRadius > 0.0)
					{
						for (AActor* Actor : Level->Actors)
						{
							AScalebornBeachSentry* Guard = Cast<AScalebornBeachSentry>(Actor);
							if (!Guard || (!Guard->ActorHasTag(TEXT("ScalebornSoutheastGuard"))
								&& !Guard->ActorHasTag(TEXT("ScalebornLocationGuard"))))
								continue;
							if (Guard->ActorHasTag(TEXT("ScalebornLocationShield")))
								Guard->SetRole(EScalebornBeachRole::Shield);
							else if (Guard->ActorHasTag(TEXT("ScalebornLocationArcher")))
								Guard->SetRole(EScalebornBeachRole::Archer);
							else if (Guard->ActorHasTag(TEXT("ScalebornLocationCharger")))
								Guard->SetRole(EScalebornBeachRole::Charger);
						}
					}
					ScalebornSiegeSites::PlaceRegion(*GetWorld(), *Level, Region.Name, Region.Placement);
					AScalebornFabLocationDoor::PlaceRegional(*GetWorld(), *Level, Region.Name, Region.Placement);
					ScalebornPopulation::PlaceRegion(*GetWorld(), *Level, Region.Name, Region.Placement);
					Region.bSitesPlaced = true;
				}
			}
		}
	}
}

void AScalebornFabRegions::PrepareRegionScatter()
{
	// The original volcano predates the persisted PCG bounds field. Keep the baked scatter, with bounds
	// in the streamed coordinate space so the newer PCG execution subsystem can register it.
	for (const FRegion& Region : Regions)
	{
		if (Region.Name != TEXT("VolcanoLand"))
			continue;
		for (const TWeakObjectPtr<ULevelStreamingDynamic>& Stream : Region.Streams)
		{
			const ULevel* Loaded = Stream.IsValid() ? Stream->GetLoadedLevel() : nullptr;
			if (!Loaded)
				continue;
			for (AActor* Actor : Loaded->Actors)
			{
				if (!Actor)
					continue;
				TInlineComponentArray<UActorComponent*> Components(Actor);
				for (UActorComponent* Component : Components)
				{
					if (!Component || !Component->GetClass()->GetName().Contains(TEXT("PCGComponent")))
						continue;
					const FStructProperty* Field = FindFProperty<FStructProperty>(Component->GetClass(), TEXT("LastGeneratedBounds"));
					if (!Field || Field->Struct->GetFName() != TEXT("Box") || Field->Struct->GetStructureSize() != sizeof(FBox))
						continue;
					FBox* Previous = Field->ContainerPtrToValuePtr<FBox>(Component);
					if (Previous && !Previous->IsValid)
					{
						const FBox Local = Actor->GetComponentsBoundingBox(true);
						const FVector Point = Actor->GetActorLocation();
						*Previous = (Local.IsValid ? Local : FBox(Point - FVector(50), Point + FVector(50)))
							.TransformBy(Region.Placement.ToMatrixWithScale());
					}
				}
			}
		}
	}
}

void AScalebornFabRegions::ApplyRegionLighting()
{
	for (const FRegion& Region : Regions)
	{
		for (const TWeakObjectPtr<ULevelStreamingDynamic>& Stream : Region.Streams)
		{
			const ULevel* Loaded = Stream.IsValid() ? Stream->GetLoadedLevel() : nullptr;
			if (!Loaded)
			{
				continue;
			}
			for (AActor* Actor : Loaded->Actors)
			{
				if (!Actor || !IsShowcaseActor(*Actor))
				{
					continue;
				}
				Actor->SetActorHiddenInGame(true);
				Actor->SetActorEnableCollision(false);
				if (APostProcessVolume* PostProcess = Cast<APostProcessVolume>(Actor))
					PostProcess->bEnabled = false;
				TInlineComponentArray<USceneComponent*> Components;
				Actor->GetComponents(Components);
				for (USceneComponent* Component : Components)
				{
					Component->SetVisibility(false, true);
					if (ULightComponent* Light = Cast<ULightComponent>(Component))
						Light->SetIntensity(0.f);
					if (USkyLightComponent* Light = Cast<USkyLightComponent>(Component))
						Light->SetIntensity(0.f);
				}
			}
		}
	}
}

void AScalebornFabRegions::AddBeachEffects()
{
	if (UClass* SkyClass = LoadClass<AActor>(nullptr, TEXT("/Game/GoodSkyV3/Blueprints/BP_GoodSkyV3.BP_GoodSkyV3_C")))
	{
		AActor* Sky = GetWorld()->SpawnActorDeferred<AActor>(SkyClass, FTransform::Identity);
		if (Sky)
		{
			for (TActorIterator<ADirectionalLight> Sun(GetWorld()); Sun; ++Sun)
			{
				for (TFieldIterator<FObjectProperty> Field(SkyClass); Field; ++Field)
				{
					const FString Name = Field->GetName().Replace(TEXT("_"), TEXT("")).Replace(TEXT(" "), TEXT(""));
					if (Name.Equals(TEXT("DirectionalLight"), ESearchCase::IgnoreCase)
						&& Sun->IsA(Field->PropertyClass))
					{
						Field->SetObjectPropertyValue_InContainer(Sky, *Sun);
						break;
					}
				}
				break;
			}
			Sky->FinishSpawning(FTransform::Identity);
			Sky->SetActorEnableCollision(false);
		}
	}
	if (UNiagaraSystem* Breeze = LoadObject<UNiagaraSystem>(nullptr,
		TEXT("/Game/Vefects/Wind_VFX/VFX/Particles/NS_Wind_Debris_Grass_Blades_01.NS_Wind_Debris_Grass_Blades_01")))
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, Breeze, FVector(-9660, -9100, 365), FRotator(0, 34, 0));
	}
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	const APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	if (!Pawn)
		return;
	const FVector Start = Pawn->GetActorLocation();
	const auto Ground = [this, Pawn](FVector Around, FVector& Location)
	{
		FHitResult Hit;
		const FCollisionQueryParams Query(SCENE_QUERY_STAT(ScalebornFabBeachTraining), false, Pawn);
		if (!GetWorld()->LineTraceSingleByChannel(Hit, Around + FVector(0, 0, 200), Around - FVector(0, 0, 340),
			ECC_Visibility, Query) || Hit.ImpactNormal.Z < 0.7)
			return false;
		Location = Hit.ImpactPoint;
		return true;
	};
	FVector Floor;
	const FVector Forward = Pawn->GetActorForwardVector();
	const FVector Right = Pawn->GetActorRightVector();
	const auto IsPracticeFloor = [this, &Ground, Start](const FVector& Site, FVector& Result)
	{
		if (!Ground(Site, Result) || Result.Z < Start.Z - 135.f)
			return false;
		for (TActorIterator<APawn> Dragon(GetWorld()); Dragon; ++Dragon)
		{
			if (Dragon->ActorHasTag(TEXT("ScalebornDragon"))
				&& FVector::DistSquared2D(Dragon->GetActorLocation(), Result) < FMath::Square(1250.0))
				return false;
		}
		return true;
	};
	const FVector PropSites[] = { Start + Forward * 1580 + Right * 1080, Start - Forward * 1400 + Right * 1080,
		Start + Right * 2060, Start - Right * 2060, Start - Forward * 2100 };
	for (const FVector& Site : PropSites)
	{
		if (!IsPracticeFloor(Site, Floor))
			continue;
		if (UStaticMesh* Barrel = LoadObject<UStaticMesh>(nullptr,
			TEXT("/Game/PIrateIsland/StaticMeshes/Props/WoodBarrel_01a/SM_WoodBarrel_01a.SM_WoodBarrel_01a")))
		{
			if (AStaticMeshActor* Prop = GetWorld()->SpawnActor<AStaticMeshActor>(Floor + FVector(0, 0, 62), FRotator::ZeroRotator))
			{
				UStaticMeshComponent* Shape = Prop->GetStaticMeshComponent();
				Shape->SetMobility(EComponentMobility::Movable);
				Shape->SetStaticMesh(Barrel);
				Shape->SetCollisionProfileName(TEXT("PhysicsActor"));
				Shape->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
				Shape->SetSimulatePhysics(true);
				Prop->Tags.Add(TEXT("ScalebornForceProp"));
			}
		}
		break;
	}
	const FVector PadApproaches[] = { Start + Forward * 1600 + Right * 650, Start - Forward * 1400 + Right * 650,
		Start + Right * 1700, Start - Right * 1700, Start - Forward * 1750 };
	for (const FVector& Site : PadApproaches)
	{
		if (!IsPracticeFloor(Site, Floor))
			continue;
		if (UClass* Reflect = LoadClass<AActor>(nullptr, TEXT("/Game/VelocityReflectLaunchSystemUE5/Blueprints/BP_VelocityReflectBox.BP_VelocityReflectBox_C")))
		{
			if (AActor* Pad = GetWorld()->SpawnActor<AActor>(Reflect, Floor + FVector(0, 0, 25), FRotator::ZeroRotator))
				Pad->Tags.Add(TEXT("ScalebornReflectPad"));
		}
		break;
	}
}
