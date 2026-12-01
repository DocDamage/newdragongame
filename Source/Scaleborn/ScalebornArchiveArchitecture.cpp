#include "ScalebornArchiveArchitecture.h"
#include "ScalebornReferenceCoast.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/AssetManager.h"
#include "Engine/Level.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/StreamableManager.h"
#include "Engine/World.h"
#include "Misc/PackageName.h"

namespace
{
	struct FLandmark
	{
		FName Region;
		const TCHAR* Mesh;
		FVector Anchor;
		double GroundSearch;
		double Width;
		double Heading;
	};

	// Anchors are local to each region's landscape. Footprints are in playable world centimeters.
	const FLandmark Landmarks[] = {
		{TEXT("PirateBeach"), TEXT("Stormwatch_Lighthouse"), {-11150, -8750, 430}, 1050, 540, -25},
		{TEXT("PirateBeach"), TEXT("Stone_Village_Well"), {-9390, -9590, 345}, 620, 165, 0},
		{TEXT("MedievalKingdom"), TEXT("Ruined_Gothic_Tower"), {-4150, 4050, 510}, 1300, 680, 30},
		{TEXT("MedievalKingdom"), TEXT("Blacksmith_Forge"), {1280, 3900, 295}, 1000, 540, -90},
		{TEXT("MedievalKingdom"), TEXT("Medieval_Tavern_Blue"), {4270, 2750, 350}, 1000, 670, 110},
		{TEXT("NativeAmericanVillage"), TEXT("Moongate_Ruins"), {4380, 3650, 1420}, 1300, 480, 15},
		{TEXT("NativeAmericanVillage"), TEXT("Ruined_Cottage"), {-2080, 2900, 1420}, 1300, 600, -10},
		{TEXT("PostApocalypticDesert"), TEXT("Sandstone_Fortress_Ruins"), {6200, 2280, 170}, 1400, 950, -20},
		{TEXT("PostApocalypticDesert"), TEXT("Desert_Sandstone_Portal"), {4270, -1930, 170}, 1400, 385, 70},
		{TEXT("PostApocalypticDesert"), TEXT("Desert_Arch_Ruins_B"), {2580, 1910, 200}, 1400, 690, -65},
		{TEXT("VolcanoLand"), TEXT("Obsidian_Dragon_Gate"), {5670, -2480, 27200}, 1600, 470, 20},
		{TEXT("VolcanoLand"), TEXT("Molten_Monolith"), {-1370, -3780, 26150}, 1500, 350, 12},
		{TEXT("NortheastReach"), TEXT("Lost_Stone_Lighthouse"), {-16500, -11100, 615}, 370, 500, -28},
		{TEXT("NortheastReach"), TEXT("Stone_Longhouse"), {-13200, -7850, 735}, 575, 710, 22},
		{TEXT("NortheastReach"), TEXT("Skull_Rock_Temple"), {-3700, 8020, 1560}, 650, 570, -34},
		{TEXT("SoutheastCoast"), TEXT("Sea_Cliff_Fortress"), {6460, -3990, 1140}, 1000, 660, 18},
		{TEXT("SoutheastCoast"), TEXT("Twin_Ring_Gate"), {-6430, 3850, 2060}, 1250, 400, -70},
		{TEXT("SoutheastCoast"), TEXT("Stone_Cottage_A"), {-9530, 3910, 1720}, 1000, 510, 40},
	};

	bool TerrainHeight(UWorld& World, const FVector& Probe, double Search, FName Region, FHitResult& Hit)
	{
		FCollisionQueryParams Query(SCENE_QUERY_STAT(ScalebornArchiveTerrain), true);
		if (!World.LineTraceSingleByObjectType(Hit, Probe + FVector::UpVector * Search,
			Probe - FVector::UpVector * Search, FCollisionObjectQueryParams(ECC_WorldStatic), Query)) return false;
		const AActor* Actor = Hit.GetActor();
		if (!Actor || Hit.ImpactNormal.Z < .7 || Hit.ImpactPoint.Z <= 24.
			|| Actor->GetClass()->GetName().Contains(TEXT("WaterBody"))) return false;
		if (Actor->GetClass()->GetName().StartsWith(TEXT("Landscape"))
			|| Actor->ActorHasTag(TEXT("ScalebornReferenceTerrain"))
			|| Actor->ActorHasTag(TEXT("ScalebornNortheastTerrain"))
			|| Actor->ActorHasTag(TEXT("ScalebornSoutheastTerrain"))) return true;
		const UStaticMeshComponent* Component = Cast<UStaticMeshComponent>(Hit.GetComponent());
		const UStaticMesh* Mesh = Component ? Component->GetStaticMesh() : nullptr;
		if (Mesh && Mesh->GetName().StartsWith(TEXT("SM_TerrainMesh"))) return true;
		if (Region == TEXT("VolcanoLand") && Mesh && !Mesh->GetName().Contains(TEXT("Lava")))
		{
			const FVector Extents = Component->Bounds.BoxExtent;
			return Extents.X >= 550. && Extents.Y >= 550.;
		}
		// Some streamed environments support their authored landscape with a broad, flat collision surface.
		const UPrimitiveComponent* GroundComponent = Hit.GetComponent();
		if (Region != TEXT("NativeAmericanVillage") || !GroundComponent) return false;
		const FVector Extents = GroundComponent->Bounds.BoxExtent;
		return Extents.X >= 1250. && Extents.Y >= 1250. && Extents.Z <= 80.;
	}

	bool FindFooting(UWorld& World, FVector Anchor, const FLandmark& Site, const FQuat& Orientation,
		FVector2D Footprint, FVector& Location)
	{
		for (double Radius : {0., 425., 800., 1250., 1900., 2700., 3600.})
		{
			const int32 Directions = Radius == 0. ? 1 : (Radius <= 800. ? 8 : 16);
			for (int32 Side = 0; Side < Directions; ++Side)
			{
				const FVector Center = Anchor + FRotator(0, Side * (360. / Directions), 0).Vector() * Radius;
				FHitResult Ground;
				if (!TerrainHeight(World, Center, Site.GroundSearch, Site.Region, Ground)) continue;
				double Low = Ground.ImpactPoint.Z;
				double High = Low;
				bool bSupported = true;
				for (const FVector2D& Corner : {FVector2D(-1, -1), FVector2D(-1, 1), FVector2D(1, -1), FVector2D(1, 1)})
				{
					const FVector Step = Orientation.RotateVector(FVector(Corner.X * Footprint.X, Corner.Y * Footprint.Y, 0) * .36);
					FHitResult Edge;
					if (!TerrainHeight(World, Ground.ImpactPoint + Step, 225., Site.Region, Edge))
					{
						bSupported = false;
						break;
					}
					Low = FMath::Min(Low, Edge.ImpactPoint.Z);
					High = FMath::Max(High, Edge.ImpactPoint.Z);
				}
				if (!bSupported || High - Low > FMath::Min(90., Site.Width * .15)) continue;
				Location = FVector(Center.X, Center.Y, Low - 8.);
				return true;
			}
		}
		return false;
	}

	void SpawnLandmark(UWorld& World, ULevel& Level, const FLandmark& Site, const FTransform& Placement, UStaticMesh& Mesh)
	{
		const FBox Bounds = Mesh.GetBoundingBox();
		const FVector Span = Bounds.GetSize();
		const double LargestSide = FMath::Max(Span.X, Span.Y);
		if (LargestSide < 1.) return;
		const double Scale = Site.Width / LargestSide;
		const FQuat Rotation = Placement.GetRotation() * FRotator(0, Site.Heading, 0).Quaternion();
		FVector Base;
		const FVector Anchor = UScalebornReferenceCoast::GroundSite(World, Site.Region, Placement.TransformPosition(Site.Anchor), Site.Width * .5);
		const FVector2D Footprint = FVector2D(Span) * Scale;
		bool bFound = FindFooting(World, Anchor, Site, Rotation, Footprint, Base);
		if (const auto* Coast = World.GetSubsystem<UScalebornReferenceCoast>(); Coast && Coast->IsInstalled() && !bFound)
		{
			for (double Distance : { 5400.0, 8500.0, 13500.0 })
			{
				for (int32 Side = 0; Side < 8; ++Side)
				{
					FVector Candidate;
					const FVector Around = Anchor + FRotator(0, Side * 45.0, 0).Vector() * Distance;
					if (Coast->FindLand(Site.Region, Around, Site.Width * .5, Candidate, Distance * .5)
						&& FindFooting(World, Candidate, Site, Rotation, Footprint, Base))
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
			UE_LOG(LogTemp, Warning, TEXT("Scaleborn architecture: no terrain footing for %s in %s"), Site.Mesh, *Site.Region.ToString());
			return;
		}
		const FVector Center = Bounds.GetCenter();
		const FVector Pivot(Center.X, Center.Y, Bounds.Min.Z);
		const FTransform Transform(Rotation, Base - Rotation.RotateVector(Pivot * Scale), FVector(Scale));
		FActorSpawnParameters Spawn;
		Spawn.OverrideLevel = &Level;
		Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Spawn.bDeferConstruction = true;
		if (auto* Actor = World.SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(), Transform, Spawn))
		{
			Actor->Tags.Append({TEXT("ScalebornArchiveArchitecture"), Site.Region, FName(Site.Mesh)});
			UStaticMeshComponent* Component = Actor->GetStaticMeshComponent();
		Component->SetMobility(EComponentMobility::Movable);
			Component->SetStaticMesh(&Mesh);
			Component->SetCollisionProfileName(TEXT("BlockAll"));
		Component->SetMobility(EComponentMobility::Static);
			Actor->FinishSpawning(Transform);
		}
	}
}

void ScalebornArchiveArchitecture::PlaceRegion(UWorld& World, ULevel& Level, FName Region, const FTransform& Placement)
{
	TArray<const FLandmark*> Sites;
	TArray<FSoftObjectPath> Meshes;
	for (const FLandmark& Site : Landmarks)
	{
		if (Site.Region != Region) continue;
		const FString Package = FString::Printf(TEXT("/Game/Scaleborn/World/ArchiveArchitecture/%s/SM_%s"), Site.Mesh, Site.Mesh);
		if (!FPackageName::DoesPackageExist(Package)) continue;
		Sites.Add(&Site);
		Meshes.Emplace(Package + TEXT(".SM_") + Site.Mesh);
	}
	if (Meshes.IsEmpty()) return;
	const TArray<FSoftObjectPath> Dependencies = Meshes;
	const TAsyncLoadPriority Priority = Region == TEXT("MedievalKingdom") ? FStreamableManager::AsyncLoadHighPriority
		: FStreamableManager::DefaultAsyncLoadPriority;
	UAssetManager::GetStreamableManager().RequestAsyncLoad(Dependencies, FStreamableDelegate::CreateLambda(
		[Sites = MoveTemp(Sites), Meshes = MoveTemp(Meshes), WorldRef = TWeakObjectPtr<UWorld>(&World),
		 LevelRef = TWeakObjectPtr<ULevel>(&Level), Placement]()
		{
			if (!WorldRef.IsValid() || !LevelRef.IsValid() || !LevelRef->bIsVisible) return;
			for (int32 Index = 0; Index < Sites.Num(); ++Index)
			{
				if (auto* Mesh = Cast<UStaticMesh>(Meshes[Index].ResolveObject()))
					SpawnLandmark(*WorldRef.Get(), *LevelRef.Get(), *Sites[Index], Placement, *Mesh);
			}
		}), Priority);
}
