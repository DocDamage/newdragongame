#pragma once

#include "Kismet/BlueprintFunctionLibrary.h"
#include "ScalebornClothLibrary.generated.h"

class USkeletalMesh;
class UPhysicsAsset;

/** Editor-only helpers that expose skeletal-mesh clothing setup (normally UI-only) to Python. */
UCLASS()
class UScalebornClothLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/**
	 * Create a Chaos clothing asset from one render section of a skeletal mesh and bind it to that section.
	 * Max distance is painted from height: vertices at or above PinTopZ (component space, cm) stay on the
	 * skinned pose, and the allowed travel ramps linearly to MaxDistance over FadeLength below that.
	 * An optional backstop limits inward travel on the rear-facing cape surface while letting it lift outward.
	 * Returns an empty string on success, otherwise the error.
	 */
	UFUNCTION(BlueprintCallable, Category = "Scaleborn|Cloth")
	static FString CreateSectionCloth(USkeletalMesh* Mesh, int32 LodIndex, int32 SectionIndex, const FString& AssetName,
		UPhysicsAsset* CollisionPhysicsAsset, float PinTopZ, float FadeLength, float MaxDistance,
		float BackstopRadius = 0.0f, float BackstopDistance = 0.0f);

	/** Remove every clothing asset and section binding from the mesh, so a setup can be re-run. */
	UFUNCTION(BlueprintCallable, Category = "Scaleborn|Cloth")
	static int32 RemoveAllCloth(USkeletalMesh* Mesh);

	/**
	 * Tune the Chaos cloth config of every clothing asset on the mesh. Several of these properties are not
	 * reachable from Python (name clashes with deprecated fields), hence this helper.
	 * Returns a summary of the values written.
	 */
	UFUNCTION(BlueprintCallable, Category = "Scaleborn|Cloth")
	static FString TuneChaosCloth(USkeletalMesh* Mesh, float Density, float Damping, bool bBendingElements, float BucklingRatio,
		float BendingStiffness, bool bSelfCollision, float CollisionThickness, bool bContinuousCollision,
		float LinearVelocityScale, float AngularVelocityScale, float DragCoefficient);

	/** One entry per render section of a LOD: "materialIndex:slotName:vertexCount". */
	UFUNCTION(BlueprintCallable, Category = "Scaleborn|Cloth")
	static TArray<FString> DescribeSections(USkeletalMesh* Mesh, int32 LodIndex);
};
