#pragma once

#include "CoreMinimal.h"

namespace ScalebornWorldLayout
{
	FVector RegionCenter(FName Name);
	FVector MoveLegacyPosition(FName Name, FVector Position);
	FVector LegacyOrigin(FName Name);
	FVector VolcanoTerrainOffset();
	void MapBounds(FVector2D& WorldMin, FVector2D& WorldMax);
}
