#include "ScalebornFabRegions.h"
#include "ScalebornWorldLayout.h"

#include "Algo/Find.h"
#include "Components/BoxComponent.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Components/PostProcessComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "LandscapeProxy.h"
#include "Materials/MaterialInterface.h"
#include "Misc/Crc.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"

namespace
{
	TAutoConsoleVariable<int32> RegionColorGrading(TEXT("scaleborn.World.RegionColorGrading"), 1,
		TEXT("Apply bounded color grading to the keep, desert, and volcanic regions when they stream in."));

	struct FPlant
	{
		const TCHAR* MeshName;
		float ScaleMin;
		float ScaleMax;
		int32 Count;
	};

	const FPlant Grass{ TEXT("SM_Grass_01_NoAlpha"), 0.85f, 1.65f, 5 };
	const FPlant Meadow{ TEXT("SM_Patchy_Grass_02_NoAlpha"), 0.9f, 1.9f, 6 };
	const FPlant Brush{ TEXT("SM_Bush_Set01_01_NoAlpha"), 0.75f, 1.35f, 2 };
	const FPlant Reed{ TEXT("SM_Phragmites_01_NoAlpha"), 0.8f, 1.30f, 4 };
	const FPlant Oak{ TEXT("SM_Oak_01_Spring_NoAlpha"), 0.73f, 1.06f, 1 };
	const FPlant Maple{ TEXT("SM_Maple_01_Autumn_NoAlpha"), 0.72f, 1.07f, 1 };
	const FPlant DryGrass{ TEXT("SM_Dried_Grass_01_NoAlpha"), 0.72f, 1.6f, 4 };
	const FPlant RedFlowers{ TEXT("SM_Everlasting_01a_Red_NoAlpha"), 0.8f, 1.3f, 3 };

	struct FHabitat
	{
		FName Region;
		FVector2D Min;
		FVector2D Max;
		float Spacing;
		float Chance;
		float MaxHeight;
		TArray<FPlant> Plants;
	};

	const FHabitat Habitats[] = {
		{ TEXT("PirateBeach"), { 3200, -37500 }, { 38000, 37000 }, 1920, 0.56f, 9000, { Grass, Meadow, Reed, Brush, Oak } },
		{ TEXT("VolcanoLand"), { 136500, -39000 }, { 211500, 39000 }, 2050, 0.40f, 16800, { DryGrass, DryGrass, RedFlowers } },
		{ TEXT("PostApocalypticDesert"), { -37200, 60800 }, { 37200, 148000 }, 2050, 0.36f, 13000, { DryGrass, DryGrass, Brush } },
		{ TEXT("MedievalKingdom"), { -167500, -45000 }, { -62000, 45000 }, 1950, 0.68f, 20000, { Grass, Meadow, RedFlowers, Brush, Oak, Maple } },
		{ TEXT("NativeAmericanVillage"), { -44300, -148000 }, { 39000, -58800 }, 1900, 0.71f, 18000, { Grass, Meadow, Reed, Brush, Oak, Maple } }
	};

	bool TraceGround(const UWorld& World, FVector2D Site, float Ceiling, FHitResult& Ground)
	{
		FCollisionQueryParams Query(SCENE_QUERY_STAT(ScalebornFoliagePlacement));
		return World.LineTraceSingleByObjectType(Ground, FVector(Site, Ceiling), FVector(Site, 300.f),
			FCollisionObjectQueryParams(ECC_WorldStatic), Query)
			&& Ground.GetActor() && (Cast<ALandscapeProxy>(Ground.GetActor())
				|| Ground.GetActor()->ActorHasTag(TEXT("ScalebornReferenceTerrain"))) && Ground.ImpactNormal.Z >= 0.79f;
	}

	void AddParticles(AActor& Owner, const TCHAR* Path, FVector Position, float Scale, FName Tag)
	{
		UNiagaraSystem* System = LoadObject<UNiagaraSystem>(nullptr, Path);
		if (!System)
			return;
		UNiagaraComponent* Particles = NewObject<UNiagaraComponent>(&Owner);
		Owner.AddInstanceComponent(Particles);
		Particles->SetupAttachment(Owner.GetRootComponent());
		Particles->SetRelativeLocation(Position);
		Particles->SetRelativeScale3D(FVector(Scale));
		Particles->SetAsset(System);
		Particles->ComponentTags.Add(Tag);
		Particles->RegisterComponent();
	}

	void AddHeatHaze(AActor& Owner, UMaterialInterface& Heat, FVector Position)
	{
		UBoxComponent* Bounds = NewObject<UBoxComponent>(&Owner);
		Owner.AddInstanceComponent(Bounds);
		Bounds->SetupAttachment(Owner.GetRootComponent());
		Bounds->SetRelativeLocation(Position + FVector(0, 0, 650));
		Bounds->SetBoxExtent(FVector(5100, 5100, 1450));
		Bounds->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		// The post-process volume still needs a valid shape for its internal distance query.
		Bounds->bAlwaysCreatePhysicsState = true;
		Bounds->RegisterComponent();

		UPostProcessComponent* Haze = NewObject<UPostProcessComponent>(&Owner);
		Owner.AddInstanceComponent(Haze);
		Haze->SetupAttachment(Bounds);
		Haze->bUnbound = false;
		Haze->Priority = 4.f;
		Haze->BlendRadius = 2000.f;
		Haze->BlendWeight = 0.58f;
		Haze->Settings.AddBlendable(&Heat, 1.f);
		Haze->ComponentTags.Add(TEXT("ScalebornVolcanicHeatHaze"));
		Haze->RegisterComponent();
	}

	void AddRegionColorGrade(AActor& Owner, FName Region, const FVector& Center, const FVector& Extent)
	{
		UBoxComponent* Bounds = NewObject<UBoxComponent>(&Owner);
		Owner.AddInstanceComponent(Bounds);
		Bounds->SetupAttachment(Owner.GetRootComponent());
		Bounds->SetRelativeLocation(Center);
		Bounds->SetBoxExtent(Extent);
		Bounds->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Bounds->bAlwaysCreatePhysicsState = true;
		Bounds->SetCanEverAffectNavigation(false);
		Bounds->RegisterComponent();

		UPostProcessComponent* Grade = NewObject<UPostProcessComponent>(&Owner);
		Owner.AddInstanceComponent(Grade);
		Grade->SetupAttachment(Bounds);
		Grade->bUnbound = false;
		Grade->Priority = 1.f;
		Grade->BlendRadius = 12000.f;
		Grade->ComponentTags.Add(TEXT("ScalebornRegionColorGrade"));
		auto& Settings = Grade->Settings;
		// Retain a smaller version of the source grade under the shared sky and exposure.
		if (Region == TEXT("MedievalKingdom"))
		{
			Settings.bOverride_ColorContrastHighlights = true;
			Settings.ColorContrastHighlights = FVector4(1.09, 1.09, 1.09, 1.);
		}
		else if (Region == TEXT("PostApocalypticDesert"))
		{
			Settings.bOverride_ColorSaturation = true;
			Settings.ColorSaturation = FVector4(.96, .96, .96, 1.);
			Settings.bOverride_ColorContrastShadows = true;
			Settings.ColorContrastShadows = FVector4(.92, .92, .92, 1.);
		}
		else
		{
			Settings.bOverride_ColorSaturationShadows = true;
			Settings.ColorSaturationShadows = FVector4(.92, .84, .93, 1.);
		}
		Grade->RegisterComponent();
	}
}

AActor* AScalebornFabRegions::AddLandscapeEnvironment(FName Name)
{
	const FHabitat* Habitat = Algo::FindBy(Habitats, Name, &FHabitat::Region);
	if (!Habitat)
		return nullptr;
	const FVector2D Offset(Name == TEXT("VolcanoLand") ? ScalebornWorldLayout::VolcanoTerrainOffset()
		: ScalebornWorldLayout::MoveLegacyPosition(Name, FVector::ZeroVector));

	AActor* Decor = GetWorld()->SpawnActor<AActor>();
	if (!Decor)
		return nullptr;
	Decor->Tags = { TEXT("ScalebornLandscapeEnvironment"), Name };
	USceneComponent* Root = NewObject<USceneComponent>(Decor);
	Decor->SetRootComponent(Root);
	Decor->AddInstanceComponent(Root);
	Root->RegisterComponent();

	if (RegionColorGrading.GetValueOnGameThread() != 0)
	{
		if (Name == TEXT("MedievalKingdom") || Name == TEXT("PostApocalypticDesert"))
		{
			const FVector2D Center = Offset + (Habitat->Min + Habitat->Max) * .5;
			const FVector2D HalfSize = (Habitat->Max - Habitat->Min) * .5;
			AddRegionColorGrade(*Decor, Name, FVector(Center, Habitat->MaxHeight * .5),
				FVector(HalfSize, Habitat->MaxHeight * .5));
		}
		else if (Name == TEXT("VolcanoLand"))
		{
			const FVector Crater = FVector(231568., 6890., Habitat->MaxHeight * .5) + FVector(Offset, 0.);
			AddRegionColorGrade(*Decor, Name, Crater, FVector(34500, 36500, Habitat->MaxHeight * .5));
			AddRegionColorGrade(*Decor, Name, ScalebornWorldLayout::RegionCenter(Name), FVector(39500, 29500, 9200));
		}
	}

	TArray<FVector> Lava;
	if (Name == TEXT("VolcanoLand"))
	{
		for (TActorIterator<AActor> It(GetWorld()); It; ++It)
		{
			if (It->GetClass()->GetName().StartsWith(TEXT("BP_LavaRiver")))
				Lava.Add(It->GetActorLocation());
		}
		Lava.Sort([](const FVector& A, const FVector& B) { return A.X < B.X; });
		UMaterialInterface* Heat = LoadObject<UMaterialInterface>(nullptr,
			TEXT("/Game/Heat_Haze_PP/Materials/MI_Heat_Haze_PP.MI_Heat_Haze_PP"));
		TArray<FVector> Vents;
		for (const FVector& Site : Lava)
		{
			if (Vents.ContainsByPredicate([&Site](const FVector& Vent) { return FVector::DistSquared2D(Site, Vent) < FMath::Square(8200.0); }))
				continue;
			if (Heat)
				AddHeatHaze(*Decor, *Heat, Site);
			AddParticles(*Decor, TEXT("/Game/SmokePack/Niagara/EnvironmentSmokes/Plume/NS_Plume03.NS_Plume03"),
				Site + FVector(0, 0, 60), 1.8f, TEXT("ScalebornVolcanicSmoke"));
			Vents.Add(Site);
			if (Vents.Num() == 4)
				break;
		}
	}

	const bool bValleyFog = Name == TEXT("NativeAmericanVillage") || Name == TEXT("MedievalKingdom");
	const FVector2D FogCenters[] = { Offset + Habitat->Min * 0.32 + Habitat->Max * 0.68,
		Offset + Habitat->Min * 0.68 + Habitat->Max * 0.32 };
	TOptional<FVector> FogGround[UE_ARRAY_COUNT(FogCenters)];
	double FogDistance[UE_ARRAY_COUNT(FogCenters)] = { TNumericLimits<double>::Max(), TNumericLimits<double>::Max() };

	TMap<FName, UHierarchicalInstancedStaticMeshComponent*> Foliage;
	for (const FPlant& Plant : Habitat->Plants)
	{
		const FName Key(Plant.MeshName);
		if (Foliage.Contains(Key))
			continue;
		const FString Path = FString::Printf(TEXT("/Game/Foliage_Meshingun/Foliage_01_General/Mesh/TrueNanite/%s.%s"), Plant.MeshName, Plant.MeshName);
		UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *Path);
		if (!Mesh)
			continue;
		auto* Instances = NewObject<UHierarchicalInstancedStaticMeshComponent>(Decor);
		Decor->AddInstanceComponent(Instances);
		Instances->SetupAttachment(Root);
		Instances->SetStaticMesh(Mesh);
		Instances->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Instances->SetCullDistances(45000, Plant.Count == 1 ? 105000 : 76000);
		Instances->bAutoRebuildTreeOnInstanceChanges = false;
		Instances->ComponentTags.Add(Key);
		Foliage.Add(Key, Instances);
	}

	FRandomStream Random(static_cast<int32>(FCrc::StrCrc32(*Name.ToString())));
	for (double X = Habitat->Min.X; X < Habitat->Max.X; X += Habitat->Spacing)
	{
		for (double Y = Habitat->Min.Y; Y < Habitat->Max.Y; Y += Habitat->Spacing)
		{
			if (Random.FRand() > Habitat->Chance)
				continue;
			const FPlant& Plant = Habitat->Plants[Random.RandRange(0, Habitat->Plants.Num() - 1)];
			auto* Instances = Foliage.FindRef(FName(Plant.MeshName));
			if (!Instances)
				continue;
			const FVector2D Cluster = Offset + FVector2D(X + Random.FRandRange(-430.f, 430.f), Y + Random.FRandRange(-430.f, 430.f));
			for (int32 Index = 0; Index < Plant.Count; ++Index)
			{
				const FVector2D Site = Cluster + FVector2D(Random.FRandRange(-310.f, 310.f), Random.FRandRange(-310.f, 310.f));
				if (Lava.ContainsByPredicate([&Site](const FVector& River) { return FVector2D::DistSquared(Site, FVector2D(River)) < FMath::Square(4600.0); }))
					continue;
				FHitResult Ground;
				if (TraceGround(*GetWorld(), Site, Habitat->MaxHeight, Ground))
				{
					const float Scale = Random.FRandRange(Plant.ScaleMin, Plant.ScaleMax);
					Instances->AddInstance(FTransform(FRotator(0, Random.FRandRange(0.f, 360.f), 0), Ground.ImpactPoint, FVector(Scale)));
					if (bValleyFog)
					{
						for (int32 Fog = 0; Fog < UE_ARRAY_COUNT(FogCenters); ++Fog)
						{
							const double Distance = FVector2D::DistSquared(Site, FogCenters[Fog]);
							if (Distance < FogDistance[Fog])
							{
								FogDistance[Fog] = Distance;
								FogGround[Fog] = Ground.ImpactPoint;
							}
						}
					}
				}
			}
		}
	}
	for (const auto& Item : Foliage)
	{
		Item.Value->bAutoRebuildTreeOnInstanceChanges = true;
		if (Item.Value->GetInstanceCount() > 0)
		{
			Item.Value->RegisterComponent();
			Item.Value->BuildTreeIfOutdated(true, true);
		}
	}
	for (const TOptional<FVector>& Site : FogGround)
	{
		if (Site.IsSet())
		{
			AddParticles(*Decor, TEXT("/Game/SmokePack/Niagara/EnvironmentSmokes/FogCards/NS_Fogcard.NS_Fogcard"),
				Site.GetValue() + FVector(0, 0, 110), 2.f, TEXT("ScalebornValleyFog"));
		}
	}
	return Decor;
}
