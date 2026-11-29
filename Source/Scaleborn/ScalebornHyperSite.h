#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ScalebornHyperSite.generated.h"

class ACharacter;
class APlayerController;

UENUM(BlueprintType)
enum class EScalebornHyperSiteType : uint8
{
	Building, Farming, Lock
};

UCLASS()
class AScalebornHyperSite : public AActor
{
	GENERATED_BODY()

public:
	AScalebornHyperSite();
	static AScalebornHyperSite* FindNearby(const ACharacter& Rider);
	static bool IsPicking(const APlayerController& Controller);
	FString GetUsePrompt() const;
	bool Use(ACharacter& Rider);
	void SetTempleSeal(AActor& InSeal) { Seal = &InSeal; }
	void EnableTempleLock() { bLockEnabled = true; }

	UFUNCTION(BlueprintPure, Category = "Scaleborn|Hyper")
	AActor* GetVendorActor() const { return VendorActor.Get(); }

protected:
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	bool UseBuilding(ACharacter& Rider, APlayerController& Player);
	bool UseFarming(ACharacter& Rider, APlayerController& Player);
	bool StartLockpick(APlayerController& Player);
	void CancelLockpick();
	void ReleaseLockInput();

	UFUNCTION()
	void OnLockpickFinished(bool Success);
	UFUNCTION()
	void OnLockpickCanceled();

	UPROPERTY(EditInstanceOnly, Category = "Scaleborn|Hyper")
	EScalebornHyperSiteType SiteKind = EScalebornHyperSiteType::Building;

	UPROPERTY(EditInstanceOnly, Category = "Scaleborn|Hyper")
	FVector PlacementOffset = FVector::ZeroVector;

	UPROPERTY(EditInstanceOnly, Category = "Scaleborn|Hyper")
	FName Crop = TEXT("Strawberry");

	TWeakObjectPtr<AActor> VendorActor;
	TWeakObjectPtr<AActor> Seal;
	TWeakObjectPtr<APlayerController> PickingPlayer;
	int32 PieceIndex = 0;
	bool bLockEnabled = false;
};
