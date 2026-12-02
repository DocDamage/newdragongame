#include "ScalebornVolcanicApproach.h"

#include "Components/DecalComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/DecalActor.h"
#include "Engine/Level.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"
#include "Math/RotationMatrix.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "ScalebornReferenceCoast.h"
#include "ScalebornGroundSurface.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace
{
	const FName VolcanicApproachRegion(TEXT("VolcanoLand"));
	constexpr const TCHAR* AssetPrefix = TEXT("/Game/Scaleborn/World/ReferenceCoast/SurfacePilot/");
	constexpr const TCHAR* Manifest = TEXT("Scaleborn/World/ReferenceCoast/SurfacePilot/VolcanicApproach.json");

	void PlaceDressing(ULevel& Level, UWorld& World, const UScalebornReferenceCoast& Coast, const FJsonObject& Prop)
	{
		FString MeshPath;
		double X = 0., Y = 0., Z = 0., Yaw = 0., Scale = 1.;
		bool bCollision = false;
		if (!Prop.TryGetStringField(TEXT("mesh"), MeshPath) || !MeshPath.StartsWith(AssetPrefix)
			|| !Prop.TryGetNumberField(TEXT("x_cm"), X) || !Prop.TryGetNumberField(TEXT("y_cm"), Y)
			|| !Prop.TryGetNumberField(TEXT("hint_z_cm"), Z) || !Prop.TryGetNumberField(TEXT("yaw"), Yaw)
			|| !Prop.TryGetNumberField(TEXT("scale"), Scale) || !FMath::IsFinite(Scale) || Scale <= 0.0
			|| !Prop.TryGetBoolField(TEXT("collision"), bCollision))
		{
			return;
		}
		FVector Ground;
		if (!Coast.FindLand(VolcanicApproachRegion, FVector(X, Y, Z), 75.0, Ground, 0.0)) return;
		FCollisionQueryParams Query(SCENE_QUERY_STAT(ScalebornVolcanicApproach), false);
		const float Clearance = bCollision ? 76.f : 24.f;
		if (World.OverlapBlockingTestByChannel(Ground + FVector(0, 0, 2.0 * Clearance), FQuat::Identity,
			ECC_Pawn, FCollisionShape::MakeSphere(Clearance), Query)) return;

		auto* Mesh = LoadObject<UStaticMesh>(nullptr, *MeshPath, nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (!Mesh) return;
		const FBoxSphereBounds Bounds = Mesh->GetBounds();
		Ground.Z -= Scale * (Bounds.Origin.Z - Bounds.BoxExtent.Z) + 4.;
		const FTransform Transform(FRotator(0.0, Yaw, 0.0), Ground, FVector(Scale));
		FActorSpawnParameters Spawn;
		Spawn.OverrideLevel = &Level;
		Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AStaticMeshActor* Actor = World.SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(), Transform, Spawn);
		if (!Actor) return;
		Actor->Tags = { TEXT("ScalebornVolcanicDressing"), bCollision ? FName(TEXT("BurnedTree")) : FName(TEXT("GroundDressing")) };
		UStaticMeshComponent* Part = Actor->GetStaticMeshComponent();
		Part->SetStaticMesh(Mesh);
		Part->SetCollisionProfileName(bCollision ? TEXT("BlockAll") : TEXT("NoCollision"));
		Part->SetCanEverAffectNavigation(bCollision);
		FString MaterialPath;
		if (Prop.TryGetStringField(TEXT("material"), MaterialPath) && MaterialPath.StartsWith(AssetPrefix))
		{
			if (auto* Material = LoadObject<UMaterialInterface>(nullptr, *MaterialPath, nullptr, LOAD_NoWarn | LOAD_Quiet))
			{
				Part->SetMaterial(0, Material);
			}
		}
	}

	void PlaceGrassDecal(ULevel& Level, UWorld& World, const UScalebornReferenceCoast& Coast, const FJsonObject& Prop)
	{
		FString MaterialPath;
		double X = 0., Y = 0., Z = 0., Yaw = 0., HalfSize = 0.;
		if (!Prop.TryGetStringField(TEXT("material"), MaterialPath) || !MaterialPath.StartsWith(AssetPrefix)
			|| !Prop.TryGetNumberField(TEXT("x_cm"), X) || !Prop.TryGetNumberField(TEXT("y_cm"), Y)
			|| !Prop.TryGetNumberField(TEXT("hint_z_cm"), Z) || !Prop.TryGetNumberField(TEXT("yaw"), Yaw)
			|| !Prop.TryGetNumberField(TEXT("half_size_cm"), HalfSize) || HalfSize < 10. || HalfSize > 150.)
		{
			return;
		}
		FVector Ground;
		if (!Coast.FindLand(VolcanicApproachRegion, FVector(X, Y, Z), HalfSize, Ground, 0.)) return;
		FHitResult Hit;
		const FVector Check(0, 0, 45);
		if (!ScalebornGroundSurface::Trace(World, Ground + Check, Ground - Check, nullptr, Hit)
			|| UScalebornGroundSurfaceLibrary::ClassifyGroundHit(&World, Hit) != EScalebornGroundSurface::BurntSoil)
		{
			return;
		}
		auto* Material = LoadObject<UMaterialInterface>(nullptr, *MaterialPath, nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (!Material) return;
		FActorSpawnParameters Spawn;
		Spawn.OverrideLevel = &Level;
		const FVector Along = FRotator(0., Yaw, 0.).Vector();
		const FRotator Rotation = FRotationMatrix::MakeFromXY(-Hit.ImpactNormal, Along).Rotator();
		if (auto* Actor = World.SpawnActor<ADecalActor>(Hit.ImpactPoint, Rotation, Spawn))
		{
			Actor->Tags = { TEXT("ScalebornVolcanicDressing"), TEXT("BurntGrassDecal") };
			Actor->GetDecal()->DecalSize = FVector(17., HalfSize, HalfSize);
			Actor->SetDecalMaterial(Material);
		}
	}
}

void ScalebornVolcanicApproach::Install(ULevel& Level, const UScalebornReferenceCoast& Coast)
{
	UWorld* World = Level.GetWorld();
	if (!World || World->bIsTearingDown) return;
	FString Source;
	if (!FFileHelper::LoadFileToString(Source, *(FPaths::ProjectContentDir() / Manifest))) return;
	TSharedPtr<FJsonObject> Document;
	const TArray<TSharedPtr<FJsonValue>>* Props = nullptr;
	if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Source), Document)
		|| !Document || !Document->TryGetArrayField(TEXT("props"), Props)) return;
	for (const auto& Value : *Props)
	{
		const TSharedPtr<FJsonObject>* Prop = nullptr;
		if (Value && Value->TryGetObject(Prop) && Prop && *Prop)
		{
			PlaceDressing(Level, *World, Coast, **Prop);
		}
	}
	const TArray<TSharedPtr<FJsonValue>>* Decals = nullptr;
	if (!Document->TryGetArrayField(TEXT("decals"), Decals)) return;
	for (const auto& Value : *Decals)
	{
		const TSharedPtr<FJsonObject>* Decal = nullptr;
		if (Value && Value->TryGetObject(Decal) && Decal && *Decal)
		{
			PlaceGrassDecal(Level, *World, Coast, **Decal);
		}
	}
}
