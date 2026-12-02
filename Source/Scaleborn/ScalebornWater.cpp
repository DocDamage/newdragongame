#include "ScalebornWater.h"

#include "Components/BrushComponent.h"
#include "Engine/Level.h"
#include "Engine/World.h"
#include "GameFramework/PhysicsVolume.h"
#include "HAL/IConsoleManager.h"
#include "ScalebornExpedition.h"
#include "ScalebornWorldLayout.h"

namespace
{
	TAutoConsoleVariable<bool> CVarOceanCoveragePilot(
		TEXT("scaleborn.ReferenceCoast.OceanCoveragePilot"), false,
		TEXT("At world startup, cover the reference map bounds with a lower-priority ocean physics volume."), ECVF_Default);

	bool IsVisibleVolume(const APhysicsVolume* Volume)
	{
		return IsValid(Volume) && Volume->GetLevel() && Volume->GetLevel()->bIsVisible;
	}

	bool ContainsPoint(const APhysicsVolume& Volume, const UPrimitiveComponent* Shape, const FVector& Point)
	{
		if (!Shape || Shape == Volume.GetBrushComponent()) return Volume.EncompassesPoint(Point);

		FVector ClosestPoint;
		float DistanceSquared = 0.f;
		return Shape->GetSquaredDistanceToCollision(Point, DistanceSquared, ClosestPoint) && DistanceSquared == 0.f;
	}

	float WaterOffset(const APhysicsVolume& Volume, float Fallback)
	{
		const FStringView Prefix(TEXT("ScalebornWaterOffset="));
		for (FName Tag : Volume.Tags)
		{
			const FString Text = Tag.ToString();
			if (!FStringView(Text).StartsWith(Prefix)) continue;
			const TCHAR* Number = *Text + Prefix.Len();
			const float Offset = FCString::Atof(Number);
			if (FCString::IsNumeric(Number) && FMath::IsFinite(Offset) && Offset >= 0.f)
				return Offset;
		}
		return Fallback;
	}

	bool FindSurface(const UWorld& World, const FVector& Point, float& OutZ, float Offset, bool bImmersion,
		const APhysicsVolume* Active, double MaxDrop, double MaxRise)
	{
		const APhysicsVolume* Best = nullptr;
		double BestZ = 0.0;
		TOptional<int32> HighestDryPriority;
		for (auto It = World.GetNonDefaultPhysicsVolumeIterator(); It; ++It)
		{
			const APhysicsVolume* Volume = It->Get();
			if (!IsVisibleVolume(Volume)) continue;
			const auto* Shape = Cast<UPrimitiveComponent>(Volume->GetRootComponent());
			if (!Volume->bWaterVolume)
			{
				if (bImmersion && (!HighestDryPriority || Volume->Priority > *HighestDryPriority) && ContainsPoint(*Volume, Shape, Point))
					HighestDryPriority = Volume->Priority;
				continue;
			}
			const FBox Bounds = Shape ? Shape->Bounds.GetBox() : Volume->GetComponentsBoundingBox();
			const double Z = Bounds.Max.Z - WaterOffset(*Volume, Offset);
			if (!Bounds.IsInsideOrOnXY(Point) || Z <= Bounds.Min.Z + 1.0) continue;
			if (bImmersion ? (Point.Z > Z || !ContainsPoint(*Volume, Shape, Point))
				: (Point.Z - Z > MaxDrop || Z - Point.Z > MaxRise
					|| !ContainsPoint(*Volume, Shape, FVector(Point.X, Point.Y, Z - 1.0)))) continue;

			const bool bDifferentHeight = !FMath::IsNearlyEqual(Z, BestZ, 0.01);
			bool bBetter = !Best;
			if (Best)
			{
				if (bImmersion && Volume->Priority != Best->Priority) bBetter = Volume->Priority > Best->Priority;
				else if (bImmersion && Active && (Volume == Active || Best == Active)) bBetter = Volume == Active;
				else if (bDifferentHeight) bBetter = Z > BestZ;
				else if (Volume->Priority != Best->Priority) bBetter = Volume->Priority > Best->Priority;
				else bBetter = Volume->GetPathName().Compare(Best->GetPathName()) < 0;
			}
			if (bBetter)
			{
				Best = Volume;
				BestZ = Z;
			}
		}
		if (!Best || (bImmersion && HighestDryPriority &&
			(*HighestDryPriority > Best->Priority || (*HighestDryPriority == Best->Priority && Best != Active)))) return false;
		OutZ = BestZ;
		return true;
	}
}

void ScalebornWater::InstallReferenceOceanCoverage(UWorld& World)
{
	if (!CVarOceanCoveragePilot.GetValueOnGameThread()) return;
	const APhysicsVolume* Primary = nullptr;
	FBox PrimaryBounds(ForceInit);
	for (auto It = World.GetNonDefaultPhysicsVolumeIterator(); It; ++It)
	{
		const APhysicsVolume* Volume = It->Get();
		if (!IsVisibleVolume(Volume) || !Volume->bWaterVolume || Volume->GetClass() != APhysicsVolume::StaticClass()
			|| Volume->GetLevel() != World.PersistentLevel) continue;
		const USceneComponent* Root = Volume->GetRootComponent();
		if (!Root) continue;
		const FBox Bounds = Root->Bounds.GetBox();
		if (!Bounds.Min.Equals(FVector(-320000.0, -320000.0, -29800.0), .5)
			|| !Bounds.Max.Equals(FVector(320000.0, 320000.0, 200.0), .5)) continue;
		Primary = Volume;
		PrimaryBounds = Bounds;
		break;
	}
	if (!Primary)
	{
		UE_LOG(LogTemp, Warning, TEXT("Ocean coverage pilot could not find the measured persistent ocean volume"));
		return;
	}
	FVector2D Minimum, Maximum;
	ScalebornWorldLayout::MapBounds(Minimum, Maximum);
	const FBox Bounds(FVector(Minimum, PrimaryBounds.Min.Z), FVector(Maximum, PrimaryBounds.Max.Z));
	const FTransform Transform(FQuat::Identity, Bounds.GetCenter());
	auto* Ocean = World.SpawnActorDeferred<AScalebornExpeditionPool>(AScalebornExpeditionPool::StaticClass(),
		Transform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Ocean)
	{
		UE_LOG(LogTemp, Warning, TEXT("Ocean coverage pilot could not register the supplemental physics volume"));
		return;
	}
	Ocean->Tags.Remove(TEXT("ScalebornWaterOffset=0"));
	Ocean->Tags.Add(TEXT("ScalebornOceanCoveragePilot"));
	Ocean->Priority = Primary->Priority - 1;
	Ocean->bPhysicsOnContact = Primary->bPhysicsOnContact;
	Ocean->FluidFriction = Primary->FluidFriction;
	Ocean->SetPoolExtent(Bounds.GetExtent());
	Ocean->FinishSpawning(Transform);
	UE_LOG(LogTemp, Display, TEXT("Ocean coverage pilot registered %s at lower priority than %s"),
		*Bounds.ToString(), *Primary->GetName());
}

bool ScalebornWater::SurfaceBelow(const UWorld& World, const FVector& Point, float& OutZ,
	float DefaultOffset, double MaxDrop, double MaxRise)
{
	return FindSurface(World, Point, OutZ, DefaultOffset, false, nullptr, MaxDrop, MaxRise);
}

bool ScalebornWater::Immersion(const UWorld& World, const FVector& Point, float& OutZ,
	float DefaultOffset, const APhysicsVolume* Active)
{
	return FindSurface(World, Point, OutZ, DefaultOffset, true, Active, 0.0, 0.0);
}

void ScalebornWater::IgnoreVolumes(const UWorld& World, FCollisionQueryParams& Query)
{
	for (auto It = World.GetNonDefaultPhysicsVolumeIterator(); It; ++It)
		if (const APhysicsVolume* Volume = It->Get(); IsVisibleVolume(Volume) && Volume->bWaterVolume) Query.AddIgnoredActor(Volume);
}

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "GameFramework/GameModeBase.h"
#include "GameFramework/WorldSettings.h"
#include "PhysicsEngine/BodySetup.h"
#include "Tests/AutomationCommon.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FScalebornWaterSurfaceTest, "Scaleborn.World.WaterSurface",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FScalebornWaterSurfaceTest::RunTest(const FString& Parameters)
{
	FTestWorldWrapper Fixture;
	if (!TestTrue(TEXT("Can create the fixture world"), Fixture.CreateTestWorld(EWorldType::Game))) return false;
	UWorld& World = *Fixture.GetTestWorld();
	World.GetWorldSettings()->DefaultGameMode = AGameModeBase::StaticClass();
	if (!TestTrue(TEXT("Can initialize actor registration"), Fixture.BeginPlayInTestWorld())) return false;

	const auto SpawnVolume = [&](FVector Point, FVector Size, int32 Priority, bool bWet, float Yaw = 0.f)
	{
		const FTransform Transform(FRotator(0.f, Yaw, 0.f), Point);
		auto* Volume = World.SpawnActorDeferred<APhysicsVolume>(APhysicsVolume::StaticClass(), Transform,
			nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		if (!Volume) return Volume;
		UBrushComponent* Brush = Volume->GetBrushComponent();
		Brush->BrushBodySetup = NewObject<UBodySetup>(Brush);
		Brush->BrushBodySetup->CollisionTraceFlag = CTF_UseSimpleAsComplex;
		Brush->BrushBodySetup->AggGeom.BoxElems.Emplace(Size.X, Size.Y, Size.Z);
		Brush->RecreatePhysicsState();
		Brush->UpdateBounds();
		Volume->Priority = Priority;
		Volume->bWaterVolume = bWet;
		Volume->FinishSpawning(Transform);
		return Volume;
	};

	const FVector Point(0, 0, 0);
	float Height = 0.f;
	TestFalse(TEXT("New world has no landing surface"), ScalebornWater::SurfaceBelow(World, Point, Height));
	auto* Ocean = SpawnVolume(Point, FVector(1000, 1000, 200), 1, true);
	if (!TestNotNull(TEXT("Can create ocean volume"), Ocean)) return false;
	TestTrue(TEXT("A newly registered ocean is immediately found"), ScalebornWater::Immersion(World, Point, Height));
	TestEqual(TEXT("Ocean uses the default offset"), Height, 78.f);
	TestFalse(TEXT("An XY match under the brush does not count as immersion"),
		ScalebornWater::Immersion(World, FVector(0, 0, -150), Height));
	TestFalse(TEXT("A point below water does not find an airborne landing surface"),
		ScalebornWater::SurfaceBelow(World, FVector(0, 0, -150), Height));

	auto* Local = SpawnVolume(FVector(0, 0, 100), FVector(260, 100, 260), 3, true, 45.f);
	if (!TestNotNull(TEXT("Can create a rotated elevated pool"), Local)) return false;
	Local->Tags.Add(TEXT("ScalebornWaterOffset=30"));
	TestTrue(TEXT("A higher priority pool overrides the active ocean"), ScalebornWater::Immersion(World, Point, Height, 22.f, Ocean));
	TestEqual(TEXT("The pool uses its authored offset"), Height, 200.f);
	TestTrue(TEXT("A point in the rotated AABB but outside the pool finds ocean"),
		ScalebornWater::SurfaceBelow(World, FVector(80, -80, 350), Height));
	TestEqual(TEXT("The rotated brush controls membership"), Height, 78.f);
	TestTrue(TEXT("The higher surface accepts an airborne landing"), ScalebornWater::SurfaceBelow(World, FVector(0, 0, 350), Height));
	TestEqual(TEXT("Landing reports the elevated pool"), Height, 200.f);
	TestFalse(TEXT("A maximum landing drop rejects a distant surface"),
		ScalebornWater::SurfaceBelow(World, FVector(0, 0, 350), Height, 22.f, 100.0));

	auto* Dry = SpawnVolume(Point, FVector(150, 150, 100), 3, false);
	if (!TestNotNull(TEXT("Can create a dry interior"), Dry)) return false;
	TestTrue(TEXT("The current water volume wins an equal priority overlap"),
		ScalebornWater::Immersion(World, Point, Height, 22.f, Local));
	Dry->Priority = 4;
	TestFalse(TEXT("A higher priority dry interior prevents immersion"),
		ScalebornWater::Immersion(World, Point, Height, 22.f, Local));
	Dry->Destroy();
	Local->Destroy();
	TestTrue(TEXT("Destroying the pool reveals the ocean"), ScalebornWater::Immersion(World, Point, Height));
	TestEqual(TEXT("The destroyed pool no longer wins"), Height, 78.f);
	Ocean->Destroy();
	TestFalse(TEXT("Destroying all volumes clears the landing query"),
		ScalebornWater::SurfaceBelow(World, FVector(0, 0, 350), Height));

	const auto PoolRotation = FRotator(0.f, 45.f, 0.f);
	auto* CavePool = World.SpawnActor<AScalebornExpeditionPool>(FVector(0, 0, 150), PoolRotation);
	if (!TestNotNull(TEXT("Can create a grotto pool with a box root"), CavePool)) return false;
	CavePool->SetPoolExtent(FVector(200, 40, 180));
	TestTrue(TEXT("The actual cave volume supports immersion"), ScalebornWater::Immersion(World, Point, Height));
	TestEqual(TEXT("The cave pool resolves the authored water plane at its box ceiling"), Height, 330.f);
	TestTrue(TEXT("The cave pool resolves a landing from above"),
		ScalebornWater::SurfaceBelow(World, FVector(0, 0, 350), Height));
	TestFalse(TEXT("A rotated cave pool rejects the unoccupied corner of its bounds"),
		ScalebornWater::SurfaceBelow(World, FVector(100, -100, 350), Height));
	CavePool->Destroy();
	TestFalse(TEXT("Removing the grotto clears its surface"), ScalebornWater::Immersion(World, Point, Height));
	return !HasAnyErrors();
}

#endif
