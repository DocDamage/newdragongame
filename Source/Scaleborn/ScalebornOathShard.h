#pragma once

#include "CoreMinimal.h"
#include "CometforgeMemorySaveGame.h"
#include "GameFramework/Actor.h"
#include "GameFramework/SaveGame.h"
#include "ScalebornInventory.h"
#include "ScalebornHomestead.h"
#include "ScalebornPlayerSnapshot.h"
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
	static constexpr int32 CurrentVersion = 2;

	// Tagged properties absent from older saves retain the class default of zero.
	UPROPERTY(SaveGame, EditAnywhere, Category = "Scaleborn|Save")
	int32 ProgressVersion = 0;

	UPROPERTY(SaveGame)
	FScalebornPlayerSnapshot PlayerState;

	UPROPERTY(SaveGame, EditAnywhere, Category = "Scaleborn|Save")
	FCometforgeMemorySnapshot ResidentMemory;

	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Scaleborn|Save")
	int32 CollectedMask = 0;

	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Scaleborn|Save")
	TSet<FName> DefeatedGates;

	UPROPERTY(SaveGame)
	TSet<FName> DefeatedOptionalBosses;

	UPROPERTY(SaveGame)
	FScalebornInventorySave Inventory;

	UPROPERTY(SaveGame)
	TMap<FName, FVector> Discoveries;

	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Scaleborn|Save")
	TMap<FName, int32> ExpeditionSteps;

	UPROPERTY(SaveGame)
	int32 TradeCredits = 2;

	UPROPERTY(SaveGame)
	TMap<FName, FScalebornHomeSiteSave> Homestead;

	UPROPERTY(SaveGame)
	int32 CannabisPuffsRemaining = 0;

	UPROPERTY(SaveGame)
	bool bCannabisJointLit = false;

	UPROPERTY(SaveGame)
	bool bUseMannequinForNextJoint = false;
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
