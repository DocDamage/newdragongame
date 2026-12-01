#pragma once

#include "RWWheelComponent.h"
#include "ScalebornFabWeaponWheel.generated.h"

UCLASS()
class UScalebornFabWeaponWheel : public URWWheelComponent
{
	GENERATED_BODY()

public:
	enum class EMode : uint8 { Weapons, Techniques, Commands, Aerobatics, DragonActions };

	UScalebornFabWeaponWheel();
	void RefreshRestoredInventory(FName Equipped);
	void OpenMode(EMode InMode);

	virtual void GatherEntries_Implementation(TArray<FRWWheelEntry>& OutEntries, int32& OutActiveIndex) override;
	virtual bool CanOpenWheel_Implementation() const override;
	virtual bool ActivateEntry_Implementation(int32 Index, const FRWWheelEntry& Entry, FText& OutReason) override;

private:
	UFUNCTION()
	void ResetMode();

	int32 Page = 0;
	EMode Mode = EMode::Weapons;
};
