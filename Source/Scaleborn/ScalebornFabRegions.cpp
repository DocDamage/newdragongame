#include "ScalebornFabRegions.h"
#include "ScalebornArchiveArchitecture.h"
#include "ScalebornBeachSentry.h"
#include "ScalebornExpedition.h"
#include "ScalebornFabLocationDoor.h"
#include "ScalebornPopulation.h"
#include "ScalebornReferenceCoast.h"
#include "ScalebornSiegeSites.h"
#include "ScalebornSnow.h"
#include "ScalebornWarCamp.h"
#include "ScalebornWorldLayout.h"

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
#include "LevelUtils.h"
#include "Misc/PackageName.h"
#if UE_BUILD_DEVELOPMENT && PLATFORM_WINDOWS && !WITH_EDITOR
#include "HAL/PlatformProperties.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#endif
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
	const auto Placement = [](const TCHAR* Name, double Scale = 1.0)
	{
		return FTransform(FQuat::Identity, ScalebornWorldLayout::RegionCenter(Name), FVector(Scale));
	};
	Regions = {
		{ TEXT("VolcanoLand"), Placement(TEXT("VolcanoLand"), .30),
			{ Map(TEXT("/Game/VolcanoLand/Levels/VolcanoLand")) }, 128000.0 },
		{ TEXT("DragonCave"), Placement(TEXT("DragonCave"), .55),
			{ Map(TEXT("/Game/DragonCave/Maps/LV_VolcanoDragonCave")) }, 82000.0 },
		{ TEXT("PostApocalypticDesert"), Placement(TEXT("PostApocalypticDesert")),
			{ Map(TEXT("/Game/JustBStudios/PostApo/Levels/PostApo")) }, 108000.0 },
		{ TEXT("MedievalKingdom"), Placement(TEXT("MedievalKingdom"), .62),
			{ Map(TEXT("/Game/CastleTown/Levels/Persistant/PL_CastleTown")),
			  Map(TEXT("/Game/CastleTown/Levels/SubLevels/SL_Landscape")),
			  Map(TEXT("/Game/CastleTown/Levels/SubLevels/SL_Castle")),
			  Map(TEXT("/Game/CastleTown/Levels/SubLevels/SL_Castle_Walls")),
			  Map(TEXT("/Game/CastleTown/Levels/SubLevels/SL_Courtyard")),
			  Map(TEXT("/Game/CastleTown/Levels/SubLevels/SL_Houses")),
			  Map(TEXT("/Game/CastleTown/Levels/SubLevels/SL_Roads")),
			  Map(TEXT("/Game/CastleTown/Levels/SubLevels/SL_Town_Props")),
			  Map(TEXT("/Game/CastleTown/Levels/SubLevels/SL_BridgesAndWalls")),
			  Map(TEXT("/Game/CastleTown/Levels/SubLevels/SL_Mountain")) }, 150000.0 },
		{ TEXT("NativeAmericanVillage"), Placement(TEXT("NativeAmericanVillage")),
			{ Map(TEXT("/Game/NativeAmericanVillage/Levels/Persistant/PL_Village")),
			  Map(TEXT("/Game/NativeAmericanVillage/Levels/SubLevels/SL_Landscape")),
			  Map(TEXT("/Game/NativeAmericanVillage/Levels/SubLevels/SL_Tipi")),
			  Map(TEXT("/Game/NativeAmericanVillage/Levels/SubLevels/SL_Props")),
			  Map(TEXT("/Game/NativeAmericanVillage/Levels/SubLevels/SL_Foliage")) }, 124000.0 },
	};
	// The southeast island is authored separately from the vendor showcase levels.
	const TCHAR* SoutheastMap = TEXT("/Game/Scaleborn/World/Locations/LV_SoutheastCoast");
#if UE_BUILD_DEVELOPMENT && PLATFORM_WINDOWS && !WITH_EDITOR
	if (FParse::Param(FCommandLine::Get(), TEXT("ScalebornArenaCandidate")))
	{
		FString FixtureRoot, UserDir;
		const TCHAR* Cmd = FCommandLine::Get();
		bool bValid = FPlatformProperties::RequiresCookedData()
			&& FParse::Value(Cmd, TEXT("ScalebornFixtureRoot="), FixtureRoot)
			&& FParse::Value(Cmd, TEXT("UserDir="), UserDir);
		FPaths::NormalizeDirectoryName(FixtureRoot);
		FPaths::NormalizeDirectoryName(UserDir);
		FString SavedDir = FPaths::ProjectSavedDir();
		FPaths::NormalizeDirectoryName(SavedDir);
		const FString Leaf = FPaths::GetCleanFilename(FixtureRoot);
		const FString Prefix(TEXT("ScalebornPackagedArenaCandidate-"));
		bValid = bValid && Leaf.StartsWith(Prefix) && Leaf.Len() == Prefix.Len() + 8;
		if (bValid)
		{
			for (TCHAR C : Leaf.Right(8)) { if (!FChar::IsHexDigit(C)) { bValid = false; break; } }
		}
		bValid = bValid && FPaths::IsSamePath(FixtureRoot, UserDir)
			&& FPaths::IsSamePath(SavedDir, FixtureRoot / TEXT("Saved"))
			&& FPaths::IsSamePath(FPaths::GetPath(FixtureRoot), TEXT("F:/ScalebornWork/Temp"));
		if (!bValid)
		{
			UE_LOG(LogTemp, Error, TEXT("Arena candidate refused: cooked isolated fixture required"));
			return;
		}
		SoutheastMap = TEXT("/ScalebornArenaCandidate/Maps/LV_SoutheastCandidate");
		if (!FPackageName::DoesPackageExist(SoutheastMap))
		{
			UE_LOG(LogTemp, Error, TEXT("Arena candidate refused: cooked candidate map absent"));
			return;
		}
		UE_LOG(LogTemp, Log, TEXT("Arena candidate uses isolated map %s"), SoutheastMap);
	}
#endif
	if (FPackageName::DoesPackageExist(SoutheastMap))
	{
		Regions.Add({ TEXT("SoutheastCoast"), Placement(TEXT("SoutheastCoast")), { Map(SoutheastMap) }, 105000.0 });
	}
	const TCHAR* NortheastMap = TEXT("/Game/Scaleborn/World/Locations/LV_NortheastReach");
	if (FPackageName::DoesPackageExist(NortheastMap))
	{
		Regions.Add({ TEXT("NortheastReach"), Placement(TEXT("NortheastReach")), { Map(NortheastMap) }, 105000.0 });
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
	UScalebornSnowLibrary::ApplyWorldLayout(*GetWorld());
	UpdateStreaming();
	GetWorldTimerManager().SetTimer(StreamingTimer, this, &AScalebornFabRegions::UpdateStreaming, 0.35f, true);
}

bool AScalebornFabRegions::IsRegionVisible(FName Name) const
{
	if (Name == TEXT("PirateBeach")) return true;
	if (Name == TEXT("NorthwestIsland") || Name == TEXT("SouthwestIsland")) Name = TEXT("NativeAmericanVillage");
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

#if UE_BUILD_DEVELOPMENT && PLATFORM_WINDOWS
const TArray<TWeakObjectPtr<ULevelStreamingDynamic>>* AScalebornFabRegions::FindTrackedRegionStreams(FName Name) const
{
	if (Name == TEXT("NorthwestIsland") || Name == TEXT("SouthwestIsland"))
		Name = TEXT("NativeAmericanVillage");
	const FRegion* Region = Regions.FindByPredicate([Name](const FRegion& Entry) { return Entry.Name == Name; });
	return Region ? &Region->Streams : nullptr;
}
#endif

FString AScalebornFabRegions::GetStreamingStatus(FName Name) const
{
	if (Name == TEXT("PirateBeach")) return TEXT("persistent");
	if (Name == TEXT("NorthwestIsland") || Name == TEXT("SouthwestIsland")) Name = TEXT("NativeAmericanVillage");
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

FVector AScalebornFabRegions::GetRegionCenter(FName Name)
{
	return ScalebornWorldLayout::RegionCenter(Name);
}

FVector AScalebornFabRegions::MoveLegacyRegionPosition(FName Name, FVector Position)
{
	return ScalebornWorldLayout::MoveLegacyPosition(Name, Position);
}

void AScalebornFabRegions::GetLayoutMapBounds(FVector2D& WorldMin, FVector2D& WorldMax)
{
	ScalebornWorldLayout::MapBounds(WorldMin, WorldMax);
}

void AScalebornFabRegions::UpdateStreaming()
{
	if (auto* Sun = CoastSun.Get())
	{
		const double Angle = (ScalebornCamps::DayHour(*GetWorld()) - 6.) * UE_PI / 12.;
		const FVector Direction(FMath::Cos(Angle), 0, -FMath::Sin(Angle));
		Sun->SetActorRotation(FRotator(0, SunriseYaw, 0).RotateVector(Direction).Rotation());
	}
	const auto Near = [](const FVector& Position, const FVector& Center, double Radius)
	{
		return FVector::DistSquared2D(Position, Center) < FMath::Square(Radius);
	};
	for (FRegion& Region : Regions)
	{
		const bool bDragonCave = Region.Name == TEXT("DragonCave");
		const double Radius = Region.LoadRadius + (Region.bRequested ? 23000.0 : 0.0);
		bool bNearby = false;
		for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
		{
			const APlayerController* PC = It->Get();
			if (const APawn* Pawn = PC ? PC->GetPawn() : nullptr)
			{
				const FVector At = Pawn->GetActorLocation();
				const bool bNearScenicIslands = Region.Name == TEXT("NativeAmericanVillage")
					&& (Near(At, GetRegionCenter(TEXT("NorthwestIsland")), Radius)
						|| Near(At, GetRegionCenter(TEXT("SouthwestIsland")), Radius));
				const bool bNearCrater = Region.Name == TEXT("VolcanoLand")
					&& Near(At, FVector(231568, 6890, 0) + ScalebornWorldLayout::VolcanoTerrainOffset(), Radius);
				if (Near(At, Region.Placement.GetLocation(), Radius) || bNearScenicIslands || bNearCrater)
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
		// These roads are on the persistent reference terrain. Their patrols can arrive
		// as the castle, harbor, and volcanic scenery stream in behind them.
		if (bNearby && !bWasRequested && (Region.Name == TEXT("MedievalKingdom") ||
			Region.Name == TEXT("SoutheastCoast") || Region.Name == TEXT("VolcanoLand")))
			Region.RoadCamp = ScalebornExpedition::PlaceRoadCamp(*GetWorld(), Region.Name);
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
					Level->OnLevelLoaded.AddDynamic(this, &AScalebornFabRegions::PrepareRegionLevels);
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
			if (auto* Camp = Region.RoadCamp.Get()) Camp->Destroy();
			Region.RoadCamp.Reset();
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
			if (auto* Coast = GetWorld()->GetSubsystem<UScalebornReferenceCoast>(); Coast && Coast->IsInstalled())
				for (const TWeakObjectPtr<ULevelStreamingDynamic>& Stream : Region.Streams)
					if (Stream.IsValid() && Stream->GetLoadedLevel()) Coast->PrepareLevel(*Stream->GetLoadedLevel(), Region.Name);
			if (!bDragonCave && !Region.Environment.IsValid()) Region.Environment = AddLandscapeEnvironment(Region.Name);
			if (!Region.bSitesPlaced)
			{
				ULevel* Level = Region.Streams.IsEmpty() ? nullptr : Region.Streams[0]->GetLoadedLevel();
				if (Level)
				{
					FTransform SitePlacement = Region.Placement;
					if (Region.Name == TEXT("VolcanoLand"))
					{
						// Keep the authored encounter offsets around the plateau's surveyed floor height.
						const FVector Center = Region.Placement.GetLocation();
						FHitResult Ground;
						if (GetWorld()->LineTraceSingleByObjectType(Ground, Center + FVector(0, 0, 48000),
							Center - FVector(0, 0, 7300), FCollisionObjectQueryParams(ECC_WorldStatic))
							&& Ground.GetActor() && (Ground.GetActor()->GetLevel() == Level
								|| Ground.GetActor()->ActorHasTag(TEXT("ScalebornReferenceTerrain"))))
						{
							const double AuthoredFloor = Region.Placement.TransformPosition(FVector(0, 0, 26000)).Z;
							SitePlacement.AddToTranslation(FVector(0, 0, Ground.ImpactPoint.Z - AuthoredFloor));
						}
						else
						{
							UE_LOG(LogTemp, Warning, TEXT("The volcanic encounter plateau has no streamed footing"));
						}
					}
					if (Region.Name == TEXT("SoutheastCoast") || Region.Name == TEXT("NortheastReach"))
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
					ScalebornSiegeSites::PlaceRegion(*GetWorld(), *Level, Region.Name, SitePlacement);
					AScalebornFabLocationDoor::PlaceRegional(*GetWorld(), *Level, Region.Name, SitePlacement);
					ScalebornPopulation::PlaceRegion(*GetWorld(), *Level, Region.Name, SitePlacement);
					ScalebornArchiveArchitecture::PlaceRegion(*GetWorld(), *Level, Region.Name, SitePlacement);
					ScalebornExpedition::PlaceRegion(*GetWorld(), *Level, Region.Name);
					if (Region.Name == TEXT("NativeAmericanVillage"))
					{
						ScalebornExpedition::PlaceRegion(*GetWorld(), *Level, TEXT("NorthwestIsland"));
						ScalebornExpedition::PlaceRegion(*GetWorld(), *Level, TEXT("SouthwestIsland"));
					}
					Region.bSitesPlaced = true;
				}
			}
		}
	}
}

void AScalebornFabRegions::PrepareRegionLevels()
{
	for (auto Item = PreparedLevels.CreateIterator(); Item; ++Item)
		if (!Item->IsValid()) Item.RemoveCurrent();
	for (auto Item = PlacedVolcanoLevels.CreateIterator(); Item; ++Item)
		if (!Item->IsValid()) Item.RemoveCurrent();

	for (const FRegion& Region : Regions)
	{
		const bool bVolcano = Region.Name == TEXT("VolcanoLand");
		if (Region.Name == TEXT("DragonCave"))
			continue;
		const FVector LegacyOrigin = ScalebornWorldLayout::LegacyOrigin(Region.Name);
		const FVector RegionOffset = Region.Placement.GetLocation() - LegacyOrigin;
		for (const TWeakObjectPtr<ULevelStreamingDynamic>& Stream : Region.Streams)
		{
			ULevel* Loaded = Stream.IsValid() ? Stream->GetLoadedLevel() : nullptr;
			if (!Loaded || PreparedLevels.Contains(Loaded))
				continue;
			PreparedLevels.Add(Loaded);
			if (const auto* Coast = GetWorld()->GetSubsystem<UScalebornReferenceCoast>())
				Coast->DisableReplacedSurfaceCollision(*Loaded, Region.Name);
			if (bVolcano)
			{
				if (Loaded->bAlreadyMovedActors)
					PlaceVolcanoTerrain(*Loaded, RegionOffset);
				else
					Loaded->OnApplyLevelTransform.AddWeakLambda(this, [this, Loaded, RegionOffset](const FTransform&)
					{
						PlaceVolcanoTerrain(*Loaded, RegionOffset);
					});
				continue;
			}
			if (Region.Name != TEXT("NativeAmericanVillage")) continue;
			for (AActor* Actor : Loaded->Actors)
			{
				if (!Actor || !Actor->IsA<AStaticMeshActor>())
					continue;
				// The detached mountain meshes on the reference are part of the village's terrain pack.
				const FName Island = Actor->GetFName() == TEXT("StaticMeshActor_199") ? FName(TEXT("NorthwestIsland"))
					: Actor->GetFName() == TEXT("StaticMeshActor_91") ? FName(TEXT("SouthwestIsland")) : NAME_None;
				if (Island.IsNone())
					continue;
				const FTransform Offset(ScalebornWorldLayout::MoveLegacyPosition(Island, FVector::ZeroVector) - RegionOffset);
				FLevelUtils::FApplyLevelTransformParams Params(Loaded, Offset);
				Params.Actor = Actor;
				Params.bSetRelativeTransformDirectly = true;
#if WITH_EDITOR
				Params.bDoPostEditMove = false;
#endif
				FLevelUtils::ApplyLevelTransform(Params);
			}
		}
	}
}

void AScalebornFabRegions::PlaceVolcanoTerrain(ULevel& Level, FVector ShelfOffset)
{
	if (Level.bIsVisible || PlacedVolcanoLevels.Contains(&Level))
		return;
	PlacedVolcanoLevels.Add(&Level);
	const FVector CraterOffset = ScalebornWorldLayout::VolcanoTerrainOffset() - ShelfOffset;
	int32 CraterActors = 0;
	for (AActor* Actor : Level.Actors)
	{
		if (!Actor)
			continue;
		USceneComponent* Root = Actor->GetRootComponent();
		if (Root && !Actor->GetAttachParentActor() && !IsShowcaseActor(*Actor))
		{
			const FVector Legacy = Root->GetRelativeLocation() - ShelfOffset;
			if (Legacy.X < 500000.0 && Legacy.Y < 218000.0)
			{
				// The level transform is already applied, and components have yet to register collision.
				Root->SetRelativeLocation_Direct(Root->GetRelativeLocation() + CraterOffset);
				Root->UpdateComponentToWorld(EUpdateTransformFlags::None, ETeleportType::TeleportPhysics);
				++CraterActors;
			}
		}
		// Older vendor PCG components need a valid box before they can register the baked scatter.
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
				const FBox Bounds = Actor->GetComponentsBoundingBox(true);
				const FVector Point = Actor->GetActorLocation();
				*Previous = Bounds.IsValid ? Bounds : FBox(Point - FVector(50), Point + FVector(50));
			}
		}
	}
	UE_LOG(LogTemp, Log, TEXT("Volcano layout relocated %d crater actors before registration"), CraterActors);
}

void AScalebornFabRegions::ApplyRegionLighting()
{
	auto* Coast = GetWorld()->GetSubsystem<UScalebornReferenceCoast>();
	for (const FRegion& Region : Regions)
	{
		for (const TWeakObjectPtr<ULevelStreamingDynamic>& Stream : Region.Streams)
		{
			ULevel* Loaded = Stream.IsValid() ? Stream->GetLoadedLevel() : nullptr;
			if (!Loaded)
			{
				continue;
			}
			if (Coast && Stream->IsLevelVisible()) Coast->PrepareLevel(*Loaded, Region.Name);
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
				if (Sun->GetLevel() != GetWorld()->PersistentLevel) continue;
				CoastSun = *Sun;
				SunriseYaw = Sun->GetActorRotation().Yaw;
				Sun->GetRootComponent()->SetMobility(EComponentMobility::Movable);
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
