#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "InteractableInterface.h"
#include "ScalebornRiderInteractable.generated.h"

class USceneComponent;
class UStaticMeshComponent;

UENUM(BlueprintType)
enum class EScalebornInteraction : uint8
{
	Door, Lever, Crop, Crate, Cow, Wheelbarrow, Hearth
};

UCLASS()
class SCALEBORN_API AScalebornRiderInteractable : public AActor, public IInteractableInterface
{
	GENERATED_BODY()

public:
	AScalebornRiderInteractable();
	virtual void Tick(float DeltaTime) override;
	virtual void OnConstruction(const FTransform& Transform) override;

	void Configure(EScalebornInteraction Type, AScalebornRiderInteractable* Target = nullptr);
	FVector GetUsePoint() const;
	FString GetUsePrompt() const;
	bool CanInteract_Implementation(APawn* InteractorPawn) const override;
	void OnInteract_Implementation(APawn* InteractorPawn) override;
	void GetInteractionWidgetInfo_Implementation(APawn* InteractorPawn, FText& OutActionText) const override;
	FName GetUseClip() const;
	void ApplyUse();
	bool IsCow() const { return Interaction == EScalebornInteraction::Cow; }
	bool IsWheelbarrow() const { return Interaction == EScalebornInteraction::Wheelbarrow; }
	bool CanMilk() const;
	void SetBarrowPusher(AActor* Pusher);
	bool MoveBarrow(FVector Location, FRotator Facing, const AActor& Pusher);
	bool LoadBarrow(AScalebornRiderInteractable& Crate);
	bool DumpBarrow();
	UFUNCTION(BlueprintPure, Category = "Interaction")
	bool IsWheelbarrowLoaded() const { return BarrowCargo.IsValid(); }

	UFUNCTION(BlueprintPure, Category = "Interaction")
	bool IsActivated() const { return bActivated; }

	bool IsCrate() const { return Interaction == EScalebornInteraction::Crate; }
	bool IsHearth() const { return Interaction == EScalebornInteraction::Hearth; }
	bool IsHarvestReady() const { return Interaction == EScalebornInteraction::Crop && CropStage == 2; }
	void AttachCrate(AActor& Carrier, USceneComponent& Mesh);
	void ReleaseCrate(const FVector& Velocity);
	bool IsLever() const { return Interaction == EScalebornInteraction::Lever; }

private:
	UPROPERTY(VisibleAnywhere, Category = "Interaction")
	TObjectPtr<USceneComponent> Pivot;

	UPROPERTY(VisibleAnywhere, Category = "Interaction")
	TObjectPtr<UStaticMeshComponent> Visual;

	UPROPERTY(VisibleAnywhere, Category = "Interaction")
	TObjectPtr<UStaticMeshComponent> Base;

	UPROPERTY(EditAnywhere, Category = "Interaction")
	EScalebornInteraction Interaction = EScalebornInteraction::Door;

	UPROPERTY(EditInstanceOnly, Category = "Interaction")
	TObjectPtr<AScalebornRiderInteractable> LinkedDoor;

	bool bActivated = false;
	uint8 CropStage = 0;
	void RefreshVisual();
	void UpdateCrop();
	void RefreshFarmVisual();
	void TickBarrow(float DeltaTime);
	TWeakObjectPtr<AScalebornRiderInteractable> BarrowCargo;
	double MilkReadyTime = 0.0;
	float BarrowDumpTime = 0.f;
};
