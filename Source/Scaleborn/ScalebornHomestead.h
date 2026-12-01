#pragma once

#include "CoreMinimal.h"
#include "ScalebornHomestead.generated.h"

USTRUCT(BlueprintType)
struct FScalebornHomeSiteSave
{
	GENERATED_BODY()

	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Homestead")
	FName Piece;

	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Homestead")
	int32 QuarterTurns = 0;

	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Homestead")
	FName Crop;

	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Homestead")
	int64 CropReadyAt = 0;

	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Homestead")
	int32 HarvestRemaining = 0;

	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Homestead")
	FName Batch;

	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Homestead")
	int64 BatchReadyAt = 0;

	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Homestead")
	TMap<FName, int32> Stored;
};

namespace ScalebornHomestead
{
	inline constexpr int32 PuffsPerJoint = 10;

	struct FSupply
	{
		FName Id;
		const TCHAR* Name;
		float Weight;
		float Healing = 0.f;
		bool bSmokable = false;
	};

	TConstArrayView<FSupply> Supplies();
	const FSupply* FindSupply(FName Item);
}
