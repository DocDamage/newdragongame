#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ScalebornArenaTrial.generated.h"

class AScalebornBeachSentry;

UCLASS()
class AScalebornArenaTrial : public AActor
{
	GENERATED_BODY()

public:
	AScalebornArenaTrial();

	UFUNCTION(BlueprintPure, Category = "Scaleborn|Arena")
	int32 GetRound() const { return Round; }

	UFUNCTION(BlueprintPure, Category = "Scaleborn|Arena")
	bool IsCleared() const { return bCleared; }

protected:
	virtual void Tick(float DeltaSeconds) override;

private:
	UPROPERTY(EditInstanceOnly, Category = "Scaleborn|Arena")
	TArray<TObjectPtr<AScalebornBeachSentry>> OpeningGuards;

	UPROPERTY(EditInstanceOnly, Category = "Scaleborn|Arena")
	TArray<TObjectPtr<AActor>> ReinforcementPosts;

	UPROPERTY(EditInstanceOnly, Category = "Scaleborn|Arena")
	TObjectPtr<AActor> RewardPost;

	TArray<TWeakObjectPtr<AScalebornBeachSentry>> SecondRoundGuards;
	int32 NextReinforcement = 0;
	int32 Round = 1;
	bool bCleared = false;
};
