#include "ScalebornReferenceCoast.h"

#include "Components/CapsuleComponent.h"
#include "Components/SceneComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Level.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerStart.h"
#include "HAL/IConsoleManager.h"
#include "LandscapeProxy.h"
#include "Materials/MaterialInterface.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "PhysicsEngine/BodySetup.h"
#include "ScalebornVolcanicApproach.h"
#include "ScalebornWorldLayout.h"

namespace
{
	constexpr int32 ReferenceGridSize = 3072;
	constexpr int32 Pixels = ReferenceGridSize * ReferenceGridSize;
	constexpr double Pixel = 1271896.82 / ReferenceGridSize;
	const TCHAR* Islands[] = { TEXT("PirateBeach"), TEXT("NativeAmericanVillage"), TEXT("VolcanoLand"),
		TEXT("PostApocalypticDesert"), TEXT("MedievalKingdom"), TEXT("NortheastReach"), TEXT("NorthwestIsland"), TEXT("SouthwestIsland") };
	const FName GroundTag(TEXT("ScalebornReferenceTerrain"));
	const FName LandAssemblyTag(TEXT("ScalebornLandAssembly"));
	const FName WaterfrontAssemblyTag(TEXT("ScalebornWaterfrontAssembly"));
	const FName SoutheastInnTag(TEXT("Assembly.Southeast.Inn"));
	TAutoConsoleVariable<int32> CVarReferenceCoastSurfacePilot(
		TEXT("scaleborn.ReferenceCoast.SurfacePilot"), 1,
		TEXT("Select the classified coast assets and volcanic approach at world startup. Set 0 before loading the world to use the original coast."),
		ECVF_Default);

	bool IncludesAny(const FString& Name, std::initializer_list<const TCHAR*> Terms)
	{
		for (const TCHAR* Term : Terms)
			if (Name.Contains(Term)) return true;
		return false;
	}

	void Suppress(AActor& Actor)
	{
		Actor.SetActorHiddenInGame(true);
		Actor.SetActorEnableCollision(false);
		TInlineComponentArray<UPrimitiveComponent*> Components(&Actor);
		for (UPrimitiveComponent* Component : Components)
			Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}

	bool IsLegacySurface(const AActor& Actor, bool bCastle)
	{
		const FString Kind = Actor.GetClass()->GetName();
		return Actor.IsA<ALandscapeProxy>() || Kind.Contains(TEXT("InstancedFoliageActor"))
			|| Kind.Contains(TEXT("RocksSpawner")) || (bCastle && Kind == TEXT("WaterBodyOcean"));
	}

	const UStaticMeshComponent* FindReplacedVillageMountain(const AActor& Actor)
	{
		const FName Name = Actor.GetFName();
		const bool bFirstMountain = Name == TEXT("StaticMeshActor_77");
		if (!bFirstMountain && Name != TEXT("StaticMeshActor_138")) return nullptr;
		const AStaticMeshActor* Static = Cast<AStaticMeshActor>(&Actor);
		const UStaticMeshComponent* Component = Static ? Static->GetStaticMeshComponent() : nullptr;
		const UStaticMesh* Mesh = Component ? Component->GetStaticMesh() : nullptr;
		const TCHAR* Expected = bFirstMountain
			? TEXT("/Game/NativeAmericanVillage/StaticMesh/Rock_Kit/Large/SM_Mountain_01.SM_Mountain_01")
			: TEXT("/Game/NativeAmericanVillage/StaticMesh/Rock_Kit/Large/SM_Mountain_02.SM_Mountain_02");
		return Mesh && Mesh->GetPathName() == Expected ? Component : nullptr;
	}

	bool SuppressLegacySurface(AActor& Actor, bool bCastle)
	{
		if (!IsLegacySurface(Actor, bCastle)) return false;
		Suppress(Actor);
		return true;
	}

	bool SeatSoutheastInn(AActor& Assembly, const TArray<AActor*>& Pieces,
		TFunctionRef<bool(const FVector&, FHitResult&)> TraceTerrain)
	{
		const UStaticMeshComponent* Floor = nullptr;
		const AActor* Door = nullptr;
		for (const AActor* Piece : Pieces)
		{
			if (Piece->ActorHasTag(TEXT("ScalebornSoutheastInnFloor"))) Floor = Piece->FindComponentByClass<UStaticMeshComponent>();
			if (Piece->ActorHasTag(TEXT("ScalebornSoutheastInnDoorMarker"))) Door = Piece;
		}
		UStaticMesh* Block = Floor ? Floor->GetStaticMesh() : nullptr;
		if (!Block || !Door) return false;
		const FVector Out = -Door->GetActorForwardVector().GetSafeNormal2D();
		const FVector Side = FVector::CrossProduct(FVector::UpVector, Out);
		if (Out.IsNearlyZero()) return false;
		const FBox LocalFloor = Block->GetBoundingBox();
		const FVector LocalSize = LocalFloor.GetSize();
		if (LocalSize.GetMin() <= UE_SMALL_NUMBER) return false;
		const FTransform FloorTransform = Floor->GetComponentTransform();
		const FVector Center = FloorTransform.TransformPosition(LocalFloor.GetCenter());
		const FVector HalfX = FloorTransform.TransformVector(FVector(LocalFloor.GetExtent().X, 0, 0));
		const FVector HalfY = FloorTransform.TransformVector(FVector(0, LocalFloor.GetExtent().Y, 0));
		const double HalfDepth = FMath::Abs(HalfX | Out) + FMath::Abs(HalfY | Out);
		const double HalfWidth = FMath::Abs(HalfX | Side) + FMath::Abs(HalfY | Side);
		const double DoorOffset = (Door->GetActorLocation() - Center) | Side;
		constexpr double StairWidth = 180.0;
		if (HalfDepth < 100.0 || FMath::Abs(DoorOffset) + StairWidth * .5 >= HalfWidth) return false;
		double Low = TNumericLimits<double>::Max();
		double High = TNumericLimits<double>::Lowest();
		for (double Depth : {-HalfDepth, 0.0, HalfDepth})
			for (double Width : {-HalfWidth, 0.0, HalfWidth})
			{
				FHitResult Hit;
				if (!TraceTerrain(Center + Out * Depth + Side * Width, Hit) || Hit.ImpactNormal.Z < .73) return false;
				Low = FMath::Min(Low, Hit.ImpactPoint.Z);
				High = FMath::Max(High, Hit.ImpactPoint.Z);
			}
		if (High - Low > 155.0) return false;

		UWorld& World = *Assembly.GetWorld();
		const APlayerController* Player = World.GetFirstPlayerController();
		const ACharacter* Rider = Player ? Cast<ACharacter>(Player->GetPawn()) : nullptr;
		const UCapsuleComponent* Capsule = Rider ? Rider->GetCapsuleComponent() : nullptr;
		const double HalfHeight = Capsule ? Capsule->GetScaledCapsuleHalfHeight() : 96.0;
		const FCollisionShape Clearance = FCollisionShape::MakeCapsule(Capsule ? Capsule->GetScaledCapsuleRadius() : 42.0, HalfHeight);
		FCollisionQueryParams Query(SCENE_QUERY_STAT(ScalebornInnEntrance), false, &Assembly);
		Query.AddIgnoredActors(Pieces);
		Query.AddIgnoredActor(Rider);
		const FQuat Facing = Out.Rotation().Quaternion();
		const FVector Edge = Center + Out * HalfDepth + Side * DoorOffset;
		const double WalkZ = High + 10.0;
		constexpr double Tread = 38.0;
		TArray<FTransform, TInlineAllocator<6>> Approach;
		for (int32 Count = 2; Count <= 6 && Approach.IsEmpty(); ++Count)
		{
			FHitResult Landing;
			const FVector Start = Edge + Out * ((Count - 1) * Tread + 10.0);
			if (!TraceTerrain(Start, Landing) || Landing.ImpactNormal.Z < .73) continue;
			const double Riser = (WalkZ - Landing.ImpactPoint.Z) / Count;
			if (Riser < 8.0 || Riser > 22.0) continue;
			TArray<FTransform, TInlineAllocator<6>> Steps;
			for (int32 Index = 0; Index < Count - 1; ++Index)
			{
				FVector CenterXY = Edge + Out * ((Index + .5) * Tread);
				const double Top = WalkZ - Riser * (Index + 1);
				double Bottom = Top;
				bool bCornersSupported = true;
				for (const FVector& Corner : {Out * (Tread * .5) + Side * (StairWidth * .5),
						Out * (Tread * .5) - Side * (StairWidth * .5), -Out * (Tread * .5) + Side * (StairWidth * .5),
						-Out * (Tread * .5) - Side * (StairWidth * .5)})
				{
					FHitResult FloorHit;
					if (!TraceTerrain(CenterXY + Corner, FloorHit) || FloorHit.ImpactNormal.Z < .73 || FloorHit.ImpactPoint.Z >= Top)
					{
						bCornersSupported = false;
						break;
					}
					Bottom = FMath::Min(Bottom, FloorHit.ImpactPoint.Z - 10.0);
				}
				CenterXY.Z = Top + HalfHeight + 2.0;
				if (!bCornersSupported || Top - Bottom > 155.0
					|| World.OverlapBlockingTestByChannel(CenterXY, FQuat::Identity, ECC_Pawn, Clearance, Query)) break;
				CenterXY.Z = (Top + Bottom) * .5;
				Steps.Emplace(Facing, CenterXY, FVector(Tread + 1.0, StairWidth, Top - Bottom) / LocalSize);
			}
			if (Steps.Num() == Count - 1) Approach = MoveTemp(Steps);
		}
		auto* Stone = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/CastleTown/Materials/Instances/MI_BrickWall.MI_BrickWall"));
		if (Approach.IsEmpty() || !Stone) return false;
		USceneComponent* Root = Assembly.GetRootComponent();
		const double Lift = WalkZ - Floor->Bounds.GetBox().Max.Z;
		Root->SetRelativeLocation_Direct(Root->GetRelativeLocation() + FVector::UpVector * Lift);
		Root->UpdateComponentToWorld(EUpdateTransformFlags::None, ETeleportType::TeleportPhysics);

		const double BaseBottom = Low - 12.0;
		const double BaseTop = WalkZ - 6.0;
		FVector BaseCenter = Center;
		BaseCenter.Z = (BaseBottom + BaseTop) * .5;
		const auto AddStone = [&](const FTransform& Transform, FName Role)
		{
			auto* Component = NewObject<UStaticMeshComponent>(&Assembly);
			Component->SetupAttachment(Root);
			Component->SetRelativeTransform(Transform.GetRelativeTransform(Root->GetComponentTransform()));
			Component->SetStaticMesh(Block);
			Component->SetMaterial(0, Stone);
			Component->SetCollisionProfileName(TEXT("BlockAll"));
			Component->ComponentTags.Add(Role);
			Component->RegisterComponent();
		};
		AddStone(FTransform(Facing, BaseCenter, FVector(2.0 * HalfDepth, 2.0 * HalfWidth, BaseTop - BaseBottom) / LocalSize),
			TEXT("ScalebornArchitectureFooting"));
		for (const FTransform& Step : Approach) AddStone(Step, TEXT("ScalebornArchitectureApproach"));
		UE_LOG(LogTemp, Display, TEXT("Refitted Southeast harbor inn by %.1f cm with %d surveyed treads"), Lift, Approach.Num());
		return true;
	}
}

bool UScalebornReferenceCoast::Install()
{
	if (IsInstalled()) return true;
	TArray<uint8> File;
	const FString Path = FPaths::ProjectContentDir() / TEXT("Scaleborn/World/ReferenceCoast/Shoreline.bin");
	if (!FPaths::FileExists(Path) || !FFileHelper::LoadFileToArray(File, *Path) || File.Num() != 8 + Pixels * 3
		|| FMemory::Memcmp(File.GetData(), "SBC1", 4) != 0) return false;
	int32 Width = 0;
	FMemory::Memcpy(&Width, File.GetData() + 4, sizeof(Width));
	if (Width != ReferenceGridSize) return false;
	const bool bUseSurfacePilot = CVarReferenceCoastSurfacePilot.GetValueOnGameThread() != 0;
	bVolcanicPilotInstalled = false;
	TArray<UStaticMesh*> Assets;
	for (const TCHAR* Island : Islands)
	{
		const FString Asset = FString::Printf(TEXT("/Game/Scaleborn/World/ReferenceCoast/SM_%s.SM_%s"), Island, Island);
		const bool bVolcano = FCString::Strcmp(Island, TEXT("VolcanoLand")) == 0;
		const int32 ContactSections = FCString::Strcmp(Island, TEXT("PirateBeach")) == 0 ? 3
			: bVolcano || FCString::Strcmp(Island, TEXT("PostApocalypticDesert")) == 0 ? 2 : 0;
		const auto HasTerrainCollision = [](const UStaticMesh* Mesh)
		{
			return Mesh && Mesh->GetBodySetup() && Mesh->GetBodySetup()->GetCollisionTraceFlag() == CTF_UseComplexAsSimple;
		};
		UStaticMesh* Mesh = nullptr;
		if (bUseSurfacePilot && ContactSections > 0)
		{
			const FString Pilot = FString::Printf(TEXT("/Game/Scaleborn/World/ReferenceCoast/SurfacePilot/SM_%s.SM_%s"), Island, Island);
			UStaticMesh* Candidate = LoadObject<UStaticMesh>(nullptr, *Pilot, nullptr, LOAD_NoWarn | LOAD_Quiet);
			if (HasTerrainCollision(Candidate))
			{
				const int32 Sections = Candidate->GetStaticMaterials().Num();
				if (Sections == ContactSections || (bVolcano && (Sections == 3 || Sections == 5)))
				{
					Mesh = Candidate;
					if (bVolcano) bVolcanicPilotInstalled = Sections > ContactSections;
				}
			}
		}
		if (!Mesh) Mesh = LoadObject<UStaticMesh>(nullptr, *Asset);
		if (!HasTerrainCollision(Mesh))
		{
			UE_LOG(LogTemp, Error, TEXT("Reference coast terrain is missing walkable collision: %s"), *Asset);
			return false;
		}
		Assets.Add(Mesh);
	}
	Heights.SetNumUninitialized(Pixels);
	Owners.SetNumUninitialized(Pixels);
	FMemory::Memcpy(Heights.GetData(), File.GetData() + 8, Pixels * sizeof(int16));
	FMemory::Memcpy(Owners.GetData(), File.GetData() + 8 + Pixels * sizeof(int16), Pixels);
	for (int32 Index = 0; Index < Assets.Num(); ++Index)
	{
		AStaticMeshActor* Actor = GetWorld()->SpawnActor<AStaticMeshActor>();
		if (!Actor)
		{
			for (AStaticMeshActor* Placed : Terrain) Placed->Destroy();
			Terrain.Reset();
			return false;
		}
		Actor->Tags = { GroundTag, FName(Islands[Index]) };
		UStaticMeshComponent* Mesh = Actor->GetStaticMeshComponent();
		Mesh->SetStaticMesh(Assets[Index]);
		Mesh->SetCollisionProfileName(TEXT("BlockAll"));
		Mesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		Terrain.Add(Actor);
	}
	FWorldDelegates::LevelAddedToWorld.AddUObject(this, &UScalebornReferenceCoast::LevelAdded);
	return true;
}

bool UScalebornReferenceCoast::HasVolcanicGravel() const
{
	const int32 Island = RegionOwner(TEXT("VolcanoLand")) - 1;
	const AStaticMeshActor* Actor = Terrain.IsValidIndex(Island) ? Terrain[Island].Get() : nullptr;
	const UStaticMesh* Mesh = Actor ? Actor->GetStaticMeshComponent()->GetStaticMesh() : nullptr;
	return Mesh && Mesh->GetMaterialIndex(FName(TEXT("Gravel"))) != INDEX_NONE;
}

void UScalebornReferenceCoast::Deinitialize()
{
	FWorldDelegates::LevelAddedToWorld.RemoveAll(this);
	Super::Deinitialize();
}

void UScalebornReferenceCoast::LevelAdded(ULevel* Level, UWorld* World)
{
	if (!Level || World != GetWorld() || World->bIsTearingDown) return;
	// World Partition can add Castle Town's landscape cells after the explicit level is visible.
	const FString Package = Level->GetOutermost()->GetName();
	const bool bCastle = Package.Contains(TEXT("CastleTown"))
		|| (Package.StartsWith(TEXT("/Memory/")) && Package.Contains(TEXT("SL_Landscape_LevelInstance")));
	if (!bCastle) return;
	const TArray<TObjectPtr<AActor>> Actors = Level->Actors;
	for (AActor* Actor : Actors)
		if (IsValid(Actor)) SuppressLegacySurface(*Actor, true);
}

uint8 UScalebornReferenceCoast::RegionOwner(FName Region)
{
	if (Region == TEXT("DragonCave")) Region = TEXT("VolcanoLand");
	if (Region == TEXT("SoutheastCoast")) Region = TEXT("MedievalKingdom");
	for (uint8 Index = 0; Index < UE_ARRAY_COUNT(Islands); ++Index)
		if (Region == Islands[Index]) return Index + 1;
	return 0;
}

bool UScalebornReferenceCoast::TraceSurface(FVector2D Point, uint8 Owner, FHitResult& Hit) const
{
	const int32 U = FMath::RoundToInt(Point.Y / Pixel + 1427.0);
	const int32 V = FMath::RoundToInt(1572.0 - Point.X / Pixel);
	if (U < 0 || U >= ReferenceGridSize || V < 0 || V >= ReferenceGridSize) return false;
	const int32 Index = V * ReferenceGridSize + U;
	const uint8 Island = Owners[Index];
	if (!Terrain.IsValidIndex(Island - 1) || (Owner != 0 && Island != Owner)) return false;
	const FVector Surface(Point, Heights[Index] * 4.0);
	const FCollisionQueryParams Query(SCENE_QUERY_STAT(ScalebornReferenceFloor), false);
	return Terrain[Island - 1]->GetStaticMeshComponent()->LineTraceComponent(Hit,
		Surface + FVector(0, 0, 10000.0), Surface - FVector(0, 0, 10000.0), Query);
}

bool UScalebornReferenceCoast::FindLand(FName Region, FVector At, double Footprint, FVector& Ground, double MaxDistance) const
{
	if (!IsInstalled()) return false;
	const uint8 Owner = RegionOwner(Region);
	const auto Accept = [&](FVector2D Site, bool bFlat)
	{
		FHitResult Hit;
		if (!TraceSurface(Site, Owner, Hit)) return false;
		if (bFlat)
		{
			const double Z = Hit.ImpactPoint.Z;
			if (Z < 360.0 || Hit.ImpactNormal.Z < .73f) return false;
			const double RimDistance = FMath::Max(Footprint, Pixel * .75);
			for (const FVector2D Test : { FVector2D(RimDistance, 0), FVector2D(-RimDistance, 0),
				FVector2D(0, RimDistance), FVector2D(0, -RimDistance) })
			{
				FHitResult Rim;
				if (!TraceSurface(Site + Test, Owner, Rim) || FMath::Abs(Rim.ImpactPoint.Z - Z) > FMath::Max(140.0, Footprint * .55)) return false;
			}
		}
		Ground = Hit.ImpactPoint;
		return true;
	};
	const FVector2D Origin(At);
	if (Accept(Origin, true)) return true;
	for (double Radius = Pixel; Radius <= MaxDistance; Radius += FMath::Max(Pixel, Radius * .16))
		for (int32 I = 0; I < 32; ++I)
		{
			const double Angle = I * UE_TWO_PI / 32;
			if (Accept(Origin + FVector2D(FMath::Cos(Angle), FMath::Sin(Angle)) * Radius, true)) return true;
		}
	return Accept(Origin, false);
}

FVector UScalebornReferenceCoast::GroundSite(UWorld& World, FName Region, FVector At, double Footprint)
{
	const auto* Coast = World.GetSubsystem<UScalebornReferenceCoast>();
	FVector Ground;
	return Coast && Coast->FindLand(Region, At, Footprint, Ground) ? Ground : At;
}

void UScalebornReferenceCoast::DisableReplacedSurfaceCollision(ULevel& Level, FName Region) const
{
	if (!IsInstalled()) return;
	// Prevent the old terrain and foliage from registering overlapping collision during streaming.
	const bool bVillage = Region == TEXT("NativeAmericanVillage");
	for (AActor* Actor : Level.Actors)
	{
		if (!IsValid(Actor)) continue;
		// These two village mountains extend into Pirate Beach before the visible-level pass.
		const UStaticMeshComponent* Mountain = bVillage ? FindReplacedVillageMountain(*Actor) : nullptr;
		if (Mountain)
		{
			UE_LOG(LogTemp, Display, TEXT("Suppressing replaced village mountain %s (component registered: %d)"),
				*Actor->GetPathName(), Mountain->IsRegistered());
		}
		if (Mountain || IsLegacySurface(*Actor, false)) Suppress(*Actor);
	}
}

void UScalebornReferenceCoast::PrepareLevel(ULevel& Level, FName Region)
{
	if (!IsInstalled() || GetWorld()->bIsTearingDown || Region == TEXT("DragonCave") || Prepared.Contains(&Level)) return;
	for (auto Item = Prepared.CreateIterator(); Item; ++Item)
		if (!Item->IsValid()) Item.RemoveCurrent();
	Prepared.Add(&Level);
	const TArray<TObjectPtr<AActor>> SourceActors = Level.Actors;
	for (AActor* Actor : SourceActors)
	{
		if (!IsValid(Actor) || Actor->ActorHasTag(GroundTag)) continue;
		if (SuppressLegacySurface(*Actor, Region == TEXT("MedievalKingdom")) || Actor->GetAttachParentActor()) continue;
		USceneComponent* Root = Actor->GetRootComponent();
		if (!Root) continue;
		if (Actor->ActorHasTag(WaterfrontAssemblyTag)) continue; // Deck and pilings have an authored waterline datum.
		if (Actor->ActorHasTag(LandAssemblyTag))
		{
			TArray<AActor*> Pieces;
			Actor->GetAttachedActors(Pieces, true, true);
			if (Region == TEXT("SoutheastCoast") && Actor->ActorHasTag(SoutheastInnTag))
			{
				const uint8 Owner = RegionOwner(Region);
				if (!SeatSoutheastInn(*Actor, Pieces, [&](const FVector& Point, FHitResult& Hit)
					{ return TraceSurface(FVector2D(Point), Owner, Hit); }))
				{
					UE_LOG(LogTemp, Warning, TEXT("Rejected Southeast harbor inn without a supported footprint and clear entrance"));
					for (AActor* Piece : Pieces) Suppress(*Piece);
				}
				continue;
			}
			FBox Span(ForceInit);
			for (const AActor* Piece : Pieces) Span += Piece->GetComponentsBoundingBox();
			const FVector Original = Root->GetComponentLocation();
			FVector Ground;
			const double Radius = Span.IsValid ? FVector2D(Span.GetExtent()).Size() : 0.0;
			if (Radius > 0.0 && FindLand(Region, Original, Radius, Ground, 0.0))
			{
				const FVector Position(Original.X, Original.Y, Ground.Z - 12.0);
				Root->SetRelativeLocation_Direct(Position);
				Root->UpdateComponentToWorld(EUpdateTransformFlags::None, ETeleportType::TeleportPhysics);
				UE_LOG(LogTemp, Display, TEXT("Refitted settlement assembly %s by %.1f cm"),
					*Actor->GetName(), Position.Z - Original.Z);
			}
			else
			{
				UE_LOG(LogTemp, Warning, TEXT("Rejected settlement assembly %s without full terrain support in %s"),
					*Actor->GetName(), *Region.ToString());
				for (AActor* Piece : Pieces) Suppress(*Piece);
			}
			continue;
		}
		auto* Static = Cast<AStaticMeshActor>(Actor);
		const UStaticMesh* Asset = Static ? Static->GetStaticMeshComponent()->GetStaticMesh() : nullptr;
		const ACharacter* Character = Cast<ACharacter>(Actor);
		const bool bStart = Character || Actor->IsA<APlayerStart>();
		if (!Asset && !bStart) continue;
		const FString Name = Asset ? Asset->GetName() : Actor->GetName();
		FVector Center, Extent;
		Actor->GetActorBounds(false, Center, Extent);
		const bool bBuilding = IncludesAny(Name, {TEXT("Road"), TEXT("Path"), TEXT("Bridge"), TEXT("Pier"),
			TEXT("House"), TEXT("Castle"), TEXT("Temple"), TEXT("Wreck"), TEXT("Floor"), TEXT("CliffFortress")});
		if (Asset && !bBuilding && (IncludesAny(Name,
			{TEXT("Terrain"), TEXT("Mountain"), TEXT("Landscape"), TEXT("Backdrop"), TEXT("FarGround"), TEXT("IslandBase")})
			|| (Extent.X > 3200.0 && Extent.Y > 3200.0)))
		{
			Suppress(*Actor);
			continue;
		}
		const FVector Old = Root->GetComponentLocation();
		if (Old.Z < 60.0) continue; // Preserve underwater ruins and submerged equipment.
		FHitResult Ground;
		if (!bStart && TraceSurface(FVector2D(Old), RegionOwner(Region), Ground)) continue;
		FVector Site;
		const bool bSite = bBuilding || bStart || !Actor->Tags.IsEmpty();
		if (bSite && FindLand(Region, Old, bBuilding ? 380.0 : 170.0, Site))
		{
			const double ToBase = FMath::Clamp(Old.Z - (Center.Z - Extent.Z), -1500.0, 1500.0);
			Site.Z += Character ? Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 12.0
				: bStart ? 106.0 : ToBase;
			Root->SetRelativeLocation_Direct(Site);
			Root->UpdateComponentToWorld(EUpdateTransformFlags::None, ETeleportType::TeleportPhysics);
		}
		else if (Asset) Suppress(*Actor);
	}
	if (bVolcanicPilotInstalled && Region == TEXT("VolcanoLand"))
	{
		ScalebornVolcanicApproach::Install(Level, *this);
	}
}
