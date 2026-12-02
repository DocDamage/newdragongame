#pragma once

#include "CoreMinimal.h"
#include "ScalebornPlayerSnapshot.generated.h"

USTRUCT()
struct FScalebornFirearmSnapshot
{
	GENERATED_BODY()

	UPROPERTY(SaveGame)
	int32 RightHand = 6;

	UPROPERTY(SaveGame)
	int32 LeftHand = 6;

	UPROPERTY(SaveGame)
	int32 Rifle = 5;

	UPROPERTY(SaveGame)
	int32 PistolReserve = 30;

	UPROPERTY(SaveGame)
	int32 RifleReserve = 25;

	UPROPERTY(SaveGame)
	bool bNextShotLeft = false;
};

USTRUCT()
struct FScalebornPlayerSnapshot
{
	GENERATED_BODY()

	UPROPERTY(SaveGame)
	float Health = 250.f;

	UPROPERTY(SaveGame)
	FScalebornFirearmSnapshot Firearms;

	UPROPERTY(SaveGame)
	TMap<FName, double> BaseAttributes;

	UPROPERTY(SaveGame)
	double Level = 0.0;

	UPROPERTY(SaveGame)
	double UpgradeCurrency = 0.0;

	UPROPERTY(SaveGame)
	double UpgradeCost = 0.0;

	UPROPERTY(SaveGame)
	bool bHasLeveling = false;

	bool IsValid() const
	{
		if (!FMath::IsFinite(Health) || Health < 0.f || !FMath::IsFinite(Level) || Level < 0.0
			|| !FMath::IsFinite(UpgradeCurrency) || UpgradeCurrency < 0.0
			|| !FMath::IsFinite(UpgradeCost) || UpgradeCost < 0.0 || BaseAttributes.Num() > 128)
		{
			return false;
		}
		for (const auto& Pair : BaseAttributes)
		{
			if (Pair.Key.IsNone() || !FMath::IsFinite(Pair.Value) || Pair.Value < 0.0 || Pair.Value > 1000000.0)
				return false;
		}
		constexpr double MaxLevelingValue = TNumericLimits<int32>::Max();
		return Level <= MaxLevelingValue && UpgradeCurrency <= MaxLevelingValue && UpgradeCost <= MaxLevelingValue;
	}
};
