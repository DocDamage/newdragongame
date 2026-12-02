#include "ScalebornArchiveArchitecture.h"
#include "ScalebornReferenceCoast.h"
#include "ScalebornWorldLayout.h"
#include "ScalebornExpedition.h"
#include "Materials/MaterialInterface.h"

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
		TOptional<FVector2D> CoastOffset;
	};

	// Anchors are local to each region's landscape. Footprints are in playable world centimeters.
	const FLandmark Landmarks[] = {
		{TEXT("PirateBeach"), TEXT("Stormwatch_Lighthouse"), {-11150, -8750, 430}, 1050, 540, -25, FVector2D(-9523, -9109)},
		{TEXT("PirateBeach"), TEXT("Stone_Village_Well"), {-9390, -9590, 345}, 620, 165, 0, FVector2D(-6100, -8150)},
		{TEXT("MedievalKingdom"), TEXT("Ruined_Gothic_Tower"), {-4150, 4050, 510}, 1300, 680, 30, FVector2D(-20050, -10875)},
		{TEXT("MedievalKingdom"), TEXT("Blacksmith_Forge"), {1280, 3900, 295}, 1000, 540, -90, FVector2D(-19411, -6028)},
		{TEXT("MedievalKingdom"), TEXT("Medieval_Tavern_Blue"), {4270, 2750, 350}, 1000, 670, 110, FVector2D(-23111, -7528)},
		{TEXT("NativeAmericanVillage"), TEXT("Moongate_Ruins"), {4380, 3650, 1420}, 1300, 480, 15, FVector2D(9523, -9108)},
		{TEXT("NativeAmericanVillage"), TEXT("Ruined_Cottage"), {-2080, 2900, 1420}, 1300, 600, -10, FVector2D(-4968, -4968)},
		{TEXT("PostApocalypticDesert"), TEXT("Sandstone_Fortress_Ruins"), {6200, 2280, 170}, 1400, 950, -20},
		{TEXT("PostApocalypticDesert"), TEXT("Desert_Sandstone_Portal"), {4270, -1930, 170}, 1400, 385, 70, FVector2D(-10960, 4400)},
		{TEXT("PostApocalypticDesert"), TEXT("Desert_Arch_Ruins_B"), {2580, 1910, 200}, 1400, 690, -65, FVector2D(-4140, 12421)},
		{TEXT("VolcanoLand"), TEXT("Obsidian_Dragon_Gate"), {5670, -2480, 27200}, 1600, 470, 20, FVector2D(12000,-6500)},
		{TEXT("VolcanoLand"), TEXT("Molten_Monolith"), {-1370, -3780, 26150}, 1500, 350, 12},
		{TEXT("NortheastReach"), TEXT("Lost_Stone_Lighthouse"), {-16500, -11100, 615}, 370, 500, -28},
		{TEXT("NortheastReach"), TEXT("Stone_Longhouse"), {-13200, -7850, 735}, 575, 710, 22},
		{TEXT("NortheastReach"), TEXT("Skull_Rock_Temple"), {-3700, 8020, 1560}, 650, 570, -34},
		{TEXT("SoutheastCoast"), TEXT("Sea_Cliff_Fortress"), {6460, -3990, 1140}, 1000, 660, 18, FVector2D(4554, -1242)},
		{TEXT("SoutheastCoast"), TEXT("Twin_Ring_Gate"), {-6430, 3850, 2060}, 1250, 400, -70},
		{TEXT("SoutheastCoast"), TEXT("Stone_Cottage_A"), {-9530, 3910, 1720}, 1000, 510, 40},
	};

	bool TerrainHeight(UWorld& World, const FVector& Probe, double Search, FName Region, FHitResult& Hit, double MinNormalZ = .7)
	{
		FCollisionQueryParams Query(SCENE_QUERY_STAT(ScalebornArchiveTerrain), true);
		if (!World.LineTraceSingleByObjectType(Hit, Probe + FVector::UpVector * Search,
			Probe - FVector::UpVector * Search, FCollisionObjectQueryParams(ECC_WorldStatic), Query)) return false;
		const AActor* Actor = Hit.GetActor();
		if (!Actor || Hit.ImpactNormal.Z < MinNormalZ || Hit.ImpactPoint.Z <= 24.
			|| Actor->GetClass()->GetName().Contains(TEXT("WaterBody"))) return false;
		if (Actor->GetClass()->GetName().StartsWith(TEXT("Landscape"))
			|| Actor->ActorHasTag(TEXT("ScalebornReferenceTerrain"))
			|| Actor->ActorHasTag(TEXT("ScalebornNortheastTerrain"))
			|| Actor->ActorHasTag(TEXT("ScalebornSoutheastTerrain"))) return true;
		const UStaticMeshComponent* Component = Cast<UStaticMeshComponent>(Hit.GetComponent());
		const UStaticMesh* Mesh = Component ? Component->GetStaticMesh() : nullptr;
		if (Mesh && Mesh->GetName().StartsWith(TEXT("SM_TerrainMesh"))) return true;
		if (Mesh && (Mesh->GetName().Contains(TEXT("Road")) || Mesh->GetName().Contains(TEXT("Street"))
			|| Mesh->GetName().Contains(TEXT("Path")) || Mesh->GetName().Contains(TEXT("Bridge")))) return false;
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

	// Narrow walls and kerbs can run between vertical footing samples. Sweep both
	// ways across the lot at boot and chest height, including a walking margin.
	bool CrossesScenery(UWorld& World, FVector Base, FQuat Rotation, FVector2D Footprint)
	{
		const FCollisionQueryParams Query(SCENE_QUERY_STAT(ScalebornLotClearance),true);
		for (double Height : {35.,125.})
			for (int32 Axis = 0; Axis < 2; ++Axis)
				for (double Side : {-.42,0.,.42})
				{
					FVector A(0,0,Height), B(0,0,Height);
					A[Axis] = -Footprint[Axis]*.5-55.;
					B[Axis] = -A[Axis];
					A[1-Axis] = B[1-Axis] = Side*Footprint[1-Axis];
					TArray<FHitResult> Hits;
					World.LineTraceMultiByObjectType(Hits,Base+Rotation.RotateVector(A),Base+Rotation.RotateVector(B),
						FCollisionObjectQueryParams(ECC_WorldStatic),Query);
					for (const FHitResult& Hit : Hits)
					{
						const AActor* Actor = Hit.GetActor();
						if (Actor && !Actor->IsHidden() && !Actor->ActorHasTag(TEXT("ScalebornReferenceTerrain"))
							&& !Actor->GetClass()->GetName().StartsWith(TEXT("Landscape"))) return true;
					}
				}
		return false;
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
				const FVector Candidate(Center.X, Center.Y, Low - 8.);
				if (CrossesScenery(World,Candidate,Orientation,Footprint)) continue;
				Location = Candidate;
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
		FVector Anchor = UScalebornReferenceCoast::GroundSite(World, Site.Region, Placement.TransformPosition(Site.Anchor), Site.Width * .5);
		if (const auto* Coast = World.GetSubsystem<UScalebornReferenceCoast>(); Coast && Coast->IsInstalled() && Site.CoastOffset)
		{
			const FVector Lot = ScalebornWorldLayout::RegionCenter(Site.Region) + FVector(*Site.CoastOffset, 0.);
			Coast->FindLand(Site.Region, Lot, 0., Anchor, 0.);
		}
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

bool ScalebornArchiveArchitecture::FindLot(UWorld& World, FName Region, FVector Anchor, FQuat Rotation, FVector Size,
	FVector KeepClear, double Clearance, double SearchRadius, FVector& Feet, double& Rise)
{
	const auto* Coast = World.GetSubsystem<UScalebornReferenceCoast>();
	const bool bMineSlope = Region == TEXT("SouthwestIsland");
	const double MaxRelief = bMineSlope ? FMath::Clamp(FMath::Max(Size.X,Size.Y) * .66, 95., 365.)
		: FMath::Clamp(FMath::Min(Size.X,Size.Y)*.5,95.,245.);
	double Best = TNumericLimits<double>::Max();
	for (double Radius = 0.; Radius <= SearchRadius; Radius += 120.)
	{
		if (Radius * .026 >= Best) break;
		const int32 Sides = Radius == 0. ? 1 : 16;
		for (int32 Side = 0; Side < Sides; ++Side)
		{
			FVector At = Anchor + FRotator(0,360.*Side/Sides,0).Vector()*Radius;
			const FVector Delta = Rotation.UnrotateVector(KeepClear-At).GetAbs();
			if (Delta.X < Size.X*.5 + Clearance && Delta.Y < Size.Y*.5 + Clearance) continue;
			if (Coast && Coast->IsInstalled() && !Coast->FindLand(Region, At, 0., At, 0.)) continue;
			double Low = TNumericLimits<double>::Max(), High = -Low;
			bool bSupported = true;
			for (int32 X = -1; X <= 1 && bSupported; ++X)
				for (int32 Y = -1; Y <= 1; ++Y)
				{
					const FVector Point = At + Rotation.RotateVector(FVector(X*Size.X*.45,Y*Size.Y*.45,0));
					FHitResult Hit;
					if (!TerrainHeight(World, Point, FMath::Max(420.,Size.Z+90.), Region, Hit, bMineSlope ? .58 : .7))
					{ bSupported = false; break; }
					Low = FMath::Min(Low, Hit.ImpactPoint.Z);
					High = FMath::Max(High, Hit.ImpactPoint.Z);
				}
			if (!bSupported) continue;
			const double Relief = High-Low;
			const double Score = Relief + Radius*.026;
			if (Relief > MaxRelief || Score >= Best) continue;
			const FVector Candidate(At.X,At.Y,Low-3.);
			if (CrossesScenery(World,Candidate,Rotation,FVector2D(Size))) continue;
			Best = Score;
			Feet = Candidate;
			Rise = Relief;
			if (Score <= 6.) return true;
		}
	}
	return Best != TNumericLimits<double>::Max();
}

FVector ScalebornArchiveArchitecture::SeatOnGrade(AScalebornExpeditionSite& Site, FVector Feet, FQuat Facing, FVector Size, double Rise)
{
	if (Rise <= 22.) return Feet;
	// A level masonry footing meets the uphill edge and extends below the downhill
	// edge. It stays inside the surveyed footprint, including at the forge counter.
	auto* Stone = LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/CastleTown/Materials/Instances/MI_BrickWall.MI_BrickWall"));
	auto* Block = LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (!Stone || !Block) return Feet;
	const double Height = Rise+12.;
	const FVector Center = Feet + FVector(0,0,Rise-Height*.5);
	const FTransform WorldFooting(Facing,Center,FVector(Size.X*.99,Size.Y*.99,Height)/100.);
	auto* Foundation = Site.AddMesh(*Block,WorldFooting.GetRelativeTransform(Site.GetActorTransform()),true);
	Foundation->SetMaterial(0,Stone);
	Foundation->ComponentTags.Add(TEXT("ScalebornArchitectureFooting"));
	return Feet+FVector(0,0,Rise-1.);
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
