#pragma once

#include "CoreMinimal.h"

class ULevel;
class UWorld;

namespace ScalebornArchiveArchitecture
{
	void PlaceRegion(UWorld& World, ULevel& Level, FName Region, const FTransform& Placement = FTransform::Identity);
}
