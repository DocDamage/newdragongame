#pragma once

#include "CoreMinimal.h"

class AActor;
class UFSLFootstepComponent;
class UObject;
class UPhysicalMaterial;

namespace ScalebornFootstepBridge
{
	struct FPlantedFootstep
	{
		FVector Location;
		FVector Normal;
		UPhysicalMaterial* PhysicalMaterial;
		AActor* GroundActor;
		bool bRightFoot;
	};

	using FOnPlantedFootstep = TFunction<void(const FPlantedFootstep&)>;

	// Keep the returned listener on the owning component until Disconnect.
	SCALEBORNFOOTSTEPBRIDGE_API UObject* Connect(UObject& Owner, UFSLFootstepComponent& Source, FOnPlantedFootstep Callback);
	SCALEBORNFOOTSTEPBRIDGE_API bool IsConnected(const UObject* Listener);
	SCALEBORNFOOTSTEPBRIDGE_API void Disconnect(UObject* Listener);
}
