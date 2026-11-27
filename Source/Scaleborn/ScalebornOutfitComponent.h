#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "ScalebornOutfitComponent.generated.h"

class USkeletalMesh;
class USkeletalMeshComponent;

/**
 * Dresses a mannequin-skeleton character as Scarlett the same way the mount/flight review levels do:
 * the owner's Mesh becomes a hidden "driver" that the anim blueprint animates, the FAB Warrior B outfit
 * actor is attached to it and copies its pose (leader pose), and the crimson cape is attached at spine_05.
 */
UCLASS(ClassGroup = (Scaleborn), meta = (BlueprintSpawnableComponent))
class SCALEBORN_API UScalebornOutfitComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UScalebornOutfitComponent();

	/** Skeletal mesh the owner's Mesh is switched to before the outfit follows it (UE5 mannequin skeleton). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Outfit")
	TSoftObjectPtr<USkeletalMesh> DriverMesh;

	/** Outfit actor (e.g. BP_Scarlett_Warrior_B); every skeletal mesh on it follows the driver's pose. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Outfit")
	TSoftClassPtr<AActor> OutfitClass;

	/** Where the outfit actor's root sits relative to the driver mesh, so its body mesh lines up with the driver. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Outfit")
	FTransform OutfitOffset;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Outfit|Cape")
	TSoftObjectPtr<USkeletalMesh> CapeMesh;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Outfit|Cape")
	FName CapeSocket = TEXT("spine_05");

	/** Cape transform relative to CapeSocket. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Outfit|Cape")
	FTransform CapeOffset;

	UFUNCTION(BlueprintPure, Category = "Outfit")
	AActor* GetOutfitActor() const { return OutfitActor; }

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	UPROPERTY(Transient)
	TObjectPtr<AActor> OutfitActor;

	UPROPERTY(Transient)
	TObjectPtr<USkeletalMeshComponent> Cape;
};
