#pragma once

#include "FSLTypes.h"
#include "ScalebornFootstepBridge.h"
#include "UObject/Object.h"
#include "ScalebornFootstepListener.generated.h"

UCLASS()
class UScalebornFootstepListener : public UObject
{
	GENERATED_BODY()

public:
	void Connect(UFSLFootstepComponent& NewSource, ScalebornFootstepBridge::FOnPlantedFootstep NewCallback);
	bool IsConnected() const { return Source.IsValid(); }
	void Disconnect();
	virtual void BeginDestroy() override;

private:
	UFUNCTION()
	void OnFootstep(const FFSLStep& Step);

	TWeakObjectPtr<UFSLFootstepComponent> Source;
	ScalebornFootstepBridge::FOnPlantedFootstep Callback;
};
