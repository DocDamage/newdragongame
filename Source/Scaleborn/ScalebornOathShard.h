#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameFramework/SaveGame.h"
#include "ScalebornInventory.h"
#include "ScalebornOathShard.generated.h"

class AScalebornPlayerController;
class UPointLightComponent;
class USceneComponent;
class UStaticMeshComponent;

namespace ScalebornOath
{
	inline constexpr int32 ShardCount = 5;

	struct FShardTask
	{
		FName Gate;
		FText Name;
		FText Clue;
	};

	TConstArrayView<FShardTask> Tasks();
	FName GateForShard(int32 Index);
}

UCLASS()
class UScalebornOathProgress : public USaveGame
{
	GENERATED_BODY()

public:
	UPROPERTY(SaveGame)
	int32 CollectedMask = 0;

	UPROPERTY(SaveGame)
	TSet<FName> DefeatedGates;

	UPROPERTY(SaveGame)
	TSet<FName> DefeatedOptionalBosses;

	UPROPERTY(SaveGame)
	FScalebornInventorySave Inventory;
};

UCLASS()
class SCALEBORN_API AScalebornOathShard : public AActor
{
	GENERATED_BODY()

public:
	AScalebornOathShard();
	void Configure(int32 Index);
	FString GetUsePrompt(const AScalebornPlayerController& Controller) const;
	bool TryClaim(AScalebornPlayerController& Controller);
	virtual void BeginPlay() override;
	virtual void OnConstruction(const FTransform& Transform) override;

	UFUNCTION(BlueprintPure, Category = "Scaleborn|Shattered Oath")
	FName GetGateId() const { return ScalebornOath::GateForShard(ShardIndex); }

	UFUNCTION(BlueprintPure, Category = "Scaleborn|Shattered Oath")
	int32 GetShardIndex() const { return ShardIndex; }

	UFUNCTION(BlueprintCallable, Category = "Scaleborn|Shattered Oath")
	void RefreshGate();

private:
	void UpdateMesh();

	UPROPERTY(EditInstanceOnly, Category = "Scaleborn|Shattered Oath", meta = (ClampMin = 0, ClampMax = 4))
	int32 ShardIndex = 0;

	UPROPERTY(VisibleAnywhere, Category = "Scaleborn|Shattered Oath")
	TObjectPtr<UStaticMeshComponent> ShardMesh;

	UPROPERTY(VisibleAnywhere, Category = "Scaleborn|Shattered Oath")
	TObjectPtr<UStaticMeshComponent> Pedestal;

	UPROPERTY(VisibleAnywhere, Category = "Scaleborn|Shattered Oath")
	TObjectPtr<UPointLightComponent> Glow;
};
