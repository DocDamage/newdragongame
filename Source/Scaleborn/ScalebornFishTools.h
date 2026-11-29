#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "ScalebornFishTools.generated.h"

class USkeleton;

/** Editor helpers for the shared fish skeleton (used by Scripts/import_fab_fish.py). */
UCLASS()
class SCALEBORN_API UScalebornFishTools : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/**
	 * Lets one set of clips (the Arapaima's) drive fish of any size on the same skeleton: the root bone uses
	 * AnimationScaled (root motion and bob scale with the fish), every other bone uses Skeleton (only rotations
	 * come from the clip; bone lengths stay the mesh's own). Returns the number of bones set. Editor only.
	 */
	UFUNCTION(BlueprintCallable, Category = "Scaleborn|Fish")
	static int32 SetFishRetargeting(USkeleton* Skeleton, FName RootBone);
};
