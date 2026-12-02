#pragma once

#include "CoreMinimal.h"

class APhysicsVolume;
class UWorld;
struct FCollisionQueryParams;

namespace ScalebornWater
{
	inline constexpr float DefaultSurfaceOffset = 22.f;
	void InstallReferenceOceanCoverage(UWorld& World);
	bool SurfaceBelow(const UWorld& World, const FVector& Point, float& OutZ,
		float DefaultOffset = DefaultSurfaceOffset, double MaxDrop = BIG_NUMBER, double MaxRise = 0.0);
	bool Immersion(const UWorld& World, const FVector& Point, float& OutZ,
		float DefaultOffset = DefaultSurfaceOffset, const APhysicsVolume* Active = nullptr);
	void IgnoreVolumes(const UWorld& World, FCollisionQueryParams& Query);
}
