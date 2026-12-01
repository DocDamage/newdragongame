#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ScalebornHomestead.h"
#include "ScalebornHyperSite.generated.h"

class ACharacter;
class APlayerController;
class AScalebornPlayerController;
class ULevel;

UENUM(BlueprintType)
enum class EScalebornHyperSiteType : uint8
{
	Building, Farming, Lock, Woodpile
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
	bool IsBuildingSite() const { return SiteKind == EScalebornHyperSiteType::Building; }
	bool UseBuildingShortcut(bool bDismantle);
	static void PrepareHomestead(ULevel& Level, ACharacter& Rider, const FTransform& HomePlacement);
	static void RestoreHomestead(AScalebornPlayerController& Player);
	bool MoveHomeSupply(AScalebornPlayerController& Player, FName Item, bool bDeposit);
	bool IsHomeStorage() const;
	void SetTempleSeal(AActor& InSeal) { Seal = &InSeal; }
	void EnableTempleLock() { bLockEnabled = true; }

	UFUNCTION(BlueprintPure, Category = "Scaleborn|Hyper")
	AActor* GetVendorActor() const { return CropActor.IsValid() && SiteKind == EScalebornHyperSiteType::Farming ? CropActor.Get() : VendorActor.Get(); }

	UFUNCTION(BlueprintPure, Category = "Scaleborn|Homestead")
	FScalebornHomeSiteSave GetHomeState() const { return HomeState; }

protected:
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	bool UseBuilding(ACharacter& Rider, APlayerController& Player);
	bool UseFarming(ACharacter& Rider, APlayerController& Player);
	AActor* SpawnVendorBuild(ACharacter& Rider, FName Row, const FTransform& Transform);
	static bool RotateHomeBuild(AActor& Build);
	static void DestroyHomeBuild(AActor& Build);
	AActor* SpawnVendorCrop(ACharacter& Rider, FName Plant, const FTransform& Transform);
	bool WaterVendorCrop(AActor& Plant, APlayerController& Player);
	FString GetHomesteadPrompt() const;
	bool UseHomestead(ACharacter& Rider, AScalebornPlayerController& Player);
	bool UseHomeShortcut(AScalebornPlayerController& Player, bool bDismantle);
	bool UseHomeCrop(ACharacter& Rider, AScalebornPlayerController& Player);
	bool UseHomeProcessor(ACharacter& Rider, AScalebornPlayerController& Player);
	bool WaterHomeCrop(AScalebornPlayerController& Player);
	int32 WaterNearbyHomeCrops(AScalebornPlayerController& Player);
	bool IsHomeBed() const;
	bool HasNearbyBarrel() const;
	void ApplyHomeState(AScalebornPlayerController& Player, ACharacter& Rider);
	void PersistHomeState(AScalebornPlayerController& Player);
	AActor* SpawnHomePiece(ACharacter& Rider, FName Piece, int32 Turns);
	void SpawnHomeCrop(ACharacter& Rider, AScalebornPlayerController& Player);
	void UpdateHomeCropVisual();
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
	TWeakObjectPtr<AActor> CropActor;
	TWeakObjectPtr<AActor> Seal;
	TWeakObjectPtr<APlayerController> PickingPlayer;
	int32 PieceIndex = 0;
	bool bLockEnabled = false;
	FName HomeId;
	FScalebornHomeSiteSave HomeState;
	FTimerHandle HomeCropVisualTimer;
	int32 CropIndex = 0;
	bool bWorkshop = false;
	int32 RecipeIndex = 0;
};
