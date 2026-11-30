#pragma once

#include "CoreMinimal.h"

class ULevel;
class UWorld;

namespace ScalebornPopulation
{
	void PlaceRegion(UWorld& World, ULevel& Level, FName Region, const FTransform& Placement = FTransform::Identity);
}
