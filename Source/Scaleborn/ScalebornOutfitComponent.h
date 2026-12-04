#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "ScalebornRiderAppearance.h"
#include "ScalebornOutfitComponent.generated.h"

class UMaterialInterface;
class UPhysicsAsset;
class USkeletalMesh;
class USkeletalMeshComponent;

struct FScalebornAppearanceParts
{
	USkeletalMeshComponent* Torso = nullptr;
	USkeletalMeshComponent* Hair = nullptr;
	USkeletalMeshComponent* Shoulders = nullptr;
	USkeletalMeshComponent* Cape = nullptr;
	USkeletalMeshComponent* Headwear = nullptr;
	USkeletalMeshComponent* Boots = nullptr;
	USkeletalMeshComponent* Belt = nullptr;
	USkeletalMeshComponent* Hands = nullptr;
	USkeletalMeshComponent* Face = nullptr;
	USkeletalMeshComponent* Legs = nullptr;

	bool IsComplete() const;
	TArray<USkeletalMeshComponent*, TInlineAllocator<8>> ShapeMeshes() const;
};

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

	bool CanCustomizeAppearance() const { return GetAppearanceParts().IsComplete(); }
	FScalebornAppearanceParts GetAppearanceParts() const { return {Torso, Hair, Shoulders, Cape, Headwear, Boots, Belt, Hands, Face, Legs}; }
	TOptional<FVector2f> GetShapeRange(const FScalebornShapeControl& Shape) const;
	float GetOriginalShape(const FScalebornShapeControl& Shape) const;
	FVector2f GetWeaponCarryClearance() const;
	const FScalebornAppearance& GetAppearance() const { return Appearance; }
	UScalebornRiderLook* GetAppliedLook() const { return AppliedLook; }
	void BuildAppearance(UScalebornRiderLook& Look, const FScalebornAppearance& Choices, TFunction<void(bool)> OnFinished) const;
	void PaintAppearance(const FScalebornAppearanceParts& Parts, const UScalebornRiderLook& Look,
		const FScalebornAppearance& Choices, const FScalebornAppearance* Previous = nullptr) const;
	bool WearRecoveredPiece(bool bHeadwear, int32 Choice);
	UPROPERTY(Transient)
	TObjectPtr<UScalebornRiderLook> PendingRecoveredLook;
	bool CommitAppearance(UScalebornRiderLook& Look, const FScalebornAppearance& Choices);

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	void InitializeAppearance();
	void RefreshPonchoPoseDriver();
	void FitPonchoToPose();
	void ReadCreatorDefaults(const FScalebornAppearanceParts& Parts);
	void PaintCreator(const FScalebornAppearanceParts& Parts, const FScalebornAppearance& Choices,
		const FScalebornAppearance* Previous) const;

	UPROPERTY(Transient)
	TObjectPtr<AActor> OutfitActor;

	UPROPERTY(Transient)
	TObjectPtr<USkeletalMeshComponent> Cape;
	UPROPERTY(Transient)
	TObjectPtr<UPhysicsAsset> CapePelvisCollision;
	UPROPERTY(Transient)
	TObjectPtr<USkeletalMeshComponent> Torso;
	UPROPERTY(Transient)
	TObjectPtr<USkeletalMeshComponent> Hair;
	UPROPERTY(Transient)
	TObjectPtr<USkeletalMeshComponent> Shoulders;
	UPROPERTY(Transient)
	TObjectPtr<USkeletalMeshComponent> Headwear;
	UPROPERTY(Transient)
	TObjectPtr<USkeletalMeshComponent> Boots;
	UPROPERTY(Transient)
	TObjectPtr<USkeletalMeshComponent> Belt;
	UPROPERTY(Transient)
	TObjectPtr<USkeletalMeshComponent> Hands;
	UPROPERTY(Transient)
	TObjectPtr<USkeletalMeshComponent> Face;
	UPROPERTY(Transient)
	TObjectPtr<USkeletalMeshComponent> Legs;
	UPROPERTY(Transient)
	TObjectPtr<USkeletalMesh> BaseTorso;
	UPROPERTY(Transient)
	TObjectPtr<USkeletalMesh> BaseHair;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInterface>> BaseTorsoMaterials;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInterface>> BaseHairMaterials;
	UPROPERTY(Transient)
	TObjectPtr<UScalebornRiderLook> RestoringLook;
	UPROPERTY(Transient)
	TObjectPtr<UScalebornRiderLook> AppliedLook;
	FScalebornAppearance Appearance;
	TMap<FName, float> OriginalMorphs;
	TMap<FName, float> OriginalDetails;
	TMap<EScalebornAppearanceField, FLinearColor> OriginalColors;
	FDelegateHandle PonchoPoseHandle;
};
