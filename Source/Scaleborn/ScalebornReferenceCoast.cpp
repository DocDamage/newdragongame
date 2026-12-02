#include "ScalebornReferenceCoast.h"

#include "Components/SceneComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Level.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerStart.h"
#include "LandscapeProxy.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "ScalebornWorldLayout.h"

namespace
{
	constexpr int32 ReferenceGridSize = 3072;
	constexpr int32 Pixels = ReferenceGridSize * ReferenceGridSize;
	constexpr double Pixel = 1271896.82 / ReferenceGridSize;
	const TCHAR* Islands[] = { TEXT("PirateBeach"), TEXT("NativeAmericanVillage"), TEXT("VolcanoLand"),
		TEXT("PostApocalypticDesert"), TEXT("MedievalKingdom"), TEXT("NortheastReach"), TEXT("NorthwestIsland"), TEXT("SouthwestIsland") };
	const FName GroundTag(TEXT("ScalebornReferenceTerrain"));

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

	bool RemoveLegacySurface(AActor& Actor, bool bCastle)
	{
		if (!IsLegacySurface(Actor, bCastle)) return false;
		Suppress(Actor);
		Actor.Destroy();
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
	TArray<UStaticMesh*> Assets;
	for (const TCHAR* Island : Islands)
	{
		const FString Asset = FString::Printf(TEXT("/Game/Scaleborn/World/ReferenceCoast/SM_%s.SM_%s"), Island, Island);
		UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *Asset);
		if (!Mesh) return false;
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
		Terrain.Add(Actor);
	}
	FWorldDelegates::LevelAddedToWorld.AddUObject(this, &UScalebornReferenceCoast::LevelAdded);
	return true;
}

void UScalebornReferenceCoast::Deinitialize()
{
	FWorldDelegates::LevelAddedToWorld.RemoveAll(this);
	Super::Deinitialize();
}

void UScalebornReferenceCoast::LevelAdded(ULevel* Level, UWorld* World)
{
	if (!Level || World != GetWorld()) return;
	// World Partition can add Castle Town's landscape cells after the explicit level is visible.
	const FString Package = Level->GetOutermost()->GetName();
	const bool bCastle = Package.Contains(TEXT("CastleTown"))
		|| (Package.StartsWith(TEXT("/Memory/")) && Package.Contains(TEXT("SL_Landscape_LevelInstance")));
	if (!bCastle) return;
	const TArray<TObjectPtr<AActor>> Actors = Level->Actors;
	for (AActor* Actor : Actors)
		if (IsValid(Actor)) RemoveLegacySurface(*Actor, true);
}

uint8 UScalebornReferenceCoast::RegionOwner(FName Region)
{
	if (Region == TEXT("DragonCave")) Region = TEXT("VolcanoLand");
	if (Region == TEXT("SoutheastCoast")) Region = TEXT("MedievalKingdom");
	for (uint8 Index = 0; Index < UE_ARRAY_COUNT(Islands); ++Index)
		if (Region == Islands[Index]) return Index + 1;
	return 0;
}

bool UScalebornReferenceCoast::Sample(FVector2D Point, uint8 Owner, double& Height) const
{
	const int32 U = FMath::RoundToInt(Point.Y / Pixel + 1427.0);
	const int32 V = FMath::RoundToInt(1572.0 - Point.X / Pixel);
	if (U < 0 || U >= ReferenceGridSize || V < 0 || V >= ReferenceGridSize) return false;
	const int32 Index = V * ReferenceGridSize + U;
	if (Owners[Index] == 0 || (Owner != 0 && Owners[Index] != Owner)) return false;
	Height = Heights[Index] * 4.0;
	return true;
}

bool UScalebornReferenceCoast::FindLand(FName Region, FVector At, double Footprint, FVector& Ground, double MaxDistance) const
{
	if (!IsInstalled()) return false;
	const uint8 Owner = RegionOwner(Region);
	const auto Accept = [&](FVector2D Site, bool bFlat)
	{
		double Z = 0;
		if (!Sample(Site, Owner, Z)) return false;
		if (bFlat)
		{
			if (Z < 360.0) return false;
			const double RimDistance = FMath::Max(Footprint, Pixel * .75);
			for (const FVector2D Test : { FVector2D(RimDistance, 0), FVector2D(-RimDistance, 0),
				FVector2D(0, RimDistance), FVector2D(0, -RimDistance) })
			{
				double Rim = 0;
				if (!Sample(Site + Test, Owner, Rim) || FMath::Abs(Rim - Z) > FMath::Max(140.0, Footprint * .55)) return false;
			}
		}
		Ground = FVector(Site, Z);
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

void UScalebornReferenceCoast::DisableReplacedSurfaceCollision(ULevel& Level) const
{
	if (!IsInstalled()) return;
	// The reference island already supplies the walkable floor. A volcanic foliage
	// instance can carry hundreds of convex shapes on each rock before level visibility.
	for (AActor* Actor : Level.Actors)
		if (IsValid(Actor) && IsLegacySurface(*Actor, false)) Suppress(*Actor);
}

void UScalebornReferenceCoast::PrepareLevel(ULevel& Level, FName Region)
{
	if (!IsInstalled() || Prepared.Contains(&Level)) return;
	for (auto Item = Prepared.CreateIterator(); Item; ++Item)
		if (!Item->IsValid()) Item.RemoveCurrent();
	Prepared.Add(&Level);
	const FName Cave(TEXT("DragonCave"));
	const TArray<TObjectPtr<AActor>> SourceActors = Level.Actors;
	for (AActor* Actor : SourceActors)
	{
		if (!IsValid(Actor) || Actor->ActorHasTag(GroundTag)) continue;
		if (RemoveLegacySurface(*Actor, Region == TEXT("MedievalKingdom")) || Actor->GetAttachParentActor()) continue;
		USceneComponent* Root = Actor->GetRootComponent();
		if (!Root) continue;
		auto* Static = Cast<AStaticMeshActor>(Actor);
		const UStaticMesh* Asset = Static ? Static->GetStaticMeshComponent()->GetStaticMesh() : nullptr;
		const FString Name = Asset ? Asset->GetName() : Actor->GetName();
		FVector Center, Extent;
		Actor->GetActorBounds(false, Center, Extent);
		const bool bBuilding = IncludesAny(Name, {TEXT("Road"), TEXT("Path"), TEXT("Bridge"), TEXT("Pier"),
			TEXT("House"), TEXT("Castle"), TEXT("Temple"), TEXT("Wreck"), TEXT("Floor"), TEXT("CliffFortress")});
		if (Region != Cave && Asset && !bBuilding && (IncludesAny(Name,
			{TEXT("Terrain"), TEXT("Mountain"), TEXT("Landscape"), TEXT("Backdrop"), TEXT("FarGround"), TEXT("IslandBase")})
			|| (Extent.X > 3200.0 && Extent.Y > 3200.0)))
		{
			Suppress(*Actor);
			continue;
		}
		if (Region == Cave || (!Asset && !Actor->IsA<APlayerStart>() && !Actor->IsA<ACharacter>())) continue;
		const FVector Old = Root->GetComponentLocation();
		if (Old.Z < 60.0) continue; // Preserve underwater ruins and submerged equipment.
		const ACharacter* Character = Cast<ACharacter>(Actor);
		const bool bStart = Character || Actor->IsA<APlayerStart>();
		double Z = 0;
		if (!bStart && Sample(FVector2D(Old), RegionOwner(Region), Z)) continue;
		FVector Site;
		const bool bSite = bBuilding || bStart || !Actor->Tags.IsEmpty();
		if (bSite && FindLand(Region, Old, bBuilding ? 380.0 : 170.0, Site))
		{
			const double ToBase = FMath::Clamp(Old.Z - (Center.Z - Extent.Z), -1500.0, 1500.0);
			Site.Z += bStart ? FMath::Max(106.0, ToBase) : ToBase;
			Root->SetRelativeLocation_Direct(Site);
			Root->UpdateComponentToWorld(EUpdateTransformFlags::None, ETeleportType::TeleportPhysics);
		}
		else if (Asset) Suppress(*Actor);
	}
}
