#include "ScalebornGroundSurface.h"

#include "Components/CapsuleComponent.h"
#include "Engine/Level.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "ScalebornSnow.h"
#include "ScalebornWater.h"

namespace
{
	using ESurface = EScalebornGroundSurface;

	bool IsVolcanicGround(const AActor* Ground)
	{
		return Ground && (Ground->ActorHasTag(TEXT("VolcanoLand"))
			|| (Ground->GetLevel() && Ground->GetLevel()->GetOutermost()->GetName().StartsWith(TEXT("/Game/VolcanoLand/"))));
	}
}

EScalebornGroundSurface ScalebornGroundSurface::Classify(const UObject* Context, const UPhysicalMaterial* Material,
	const AActor* Ground, const FVector& Point)
{
	if (!Ground) return ESurface::Unknown;
	if (const UWorld* World = Context ? Context->GetWorld() : nullptr)
	{
		float WaterHeight = 0.f;
		if (ScalebornWater::Immersion(*World, Point + FVector(0., 0., 4.), WaterHeight))
		{
			return ESurface::Water;
		}
	}
	const FName Name = Material ? Material->GetFName() : NAME_None;
	if (Name == TEXT("PM_SB_Snow"))
	{
		return UScalebornSnowLibrary::GetSnowAmount(Context, Point) > .5f ? ESurface::Snow : ESurface::Unknown;
	}
	if (Name == TEXT("PhyMat_Sand"))
	{
		return IsVolcanicGround(Ground) ? ESurface::Ash : ESurface::DrySand;
	}
	static const TPair<FName, ESurface> NamedSurfaces[] = {
		{TEXT("PM_SB_WetSand"), ESurface::WetSand},
		{TEXT("PM_SB_Ash"), ESurface::Ash},
		{TEXT("PM_SB_Stone"), ESurface::Stone},
		{TEXT("PM_SB_Grass"), ESurface::Grass},
		{TEXT("PM_SB_Gravel"), ESurface::Gravel},
		{TEXT("PM_SB_VolcanicSand"), ESurface::VolcanicSand},
		{TEXT("PM_SB_BurntSoil"), ESurface::BurntSoil},
		{TEXT("PM_SB_Road"), ESurface::Road},
		{TEXT("PM_SB_Wood"), ESurface::Wood},
	};
	for (const TPair<FName, ESurface>& Surface : NamedSurfaces)
	{
		if (Name == Surface.Key) return Surface.Value;
	}
	return ESurface::Unknown;
}

EScalebornGroundSurface UScalebornGroundSurfaceLibrary::ClassifyGroundHit(const UObject* WorldContext, const FHitResult& Hit)
{
	return Hit.bBlockingHit
		? ScalebornGroundSurface::Classify(WorldContext, Hit.PhysMaterial.Get(), Hit.GetActor(), Hit.ImpactPoint)
		: ESurface::Unknown;
}

bool UScalebornGroundSurfaceLibrary::TraceCharacterGround(const ACharacter* Character, FHitResult& OutHit)
{
	if (!Character || !Character->GetWorld() || !Character->GetCapsuleComponent())
	{
		OutHit = FHitResult();
		return false;
	}
	const FVector Feet = Character->GetActorLocation() - FVector(0, 0, Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	return ScalebornGroundSurface::Trace(*Character->GetWorld(), Feet + FVector(0, 0, 35), Feet - FVector(0, 0, 75), Character, OutHit);
}

bool ScalebornGroundSurface::Trace(const UWorld& World, const FVector& Start, const FVector& End, const AActor* Ignored, FHitResult& OutHit)
{
	OutHit = FHitResult();
	FCollisionQueryParams Params(SCENE_QUERY_STAT(ScalebornCharacterSurface), true, Ignored);
	Params.bReturnPhysicalMaterial = true;
	Params.bReturnFaceIndex = true;
	ScalebornWater::IgnoreVolumes(World, Params);
	return World.LineTraceSingleByChannel(OutHit, Start, End, ECC_Visibility, Params);
}
