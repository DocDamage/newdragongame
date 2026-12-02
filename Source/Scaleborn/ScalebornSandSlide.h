#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Subsystems/WorldSubsystem.h"
#include "ScalebornSandSlide.generated.h"
class FScalebornSandRenderPatch;
class ALandscapeProxy;
class UAnimMontage;
class UAnimSequence;
class UDecalComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UPhysicalMaterial;
enum class EScalebornGroundSurface : uint8;

namespace ScalebornFootstepBridge
{
	struct FPlantedFootstep;
}

/**
 * Gives a character the DynamicDesertSlide pack's sand slide: adds the pack's Comp_Slide (which does the physics on
 * ground whose physical material is PhyMat_Sand) and plays Scarlett's retargeted slide clips while it slides.
 */
UCLASS(ClassGroup = (Scaleborn), meta = (BlueprintSpawnableComponent))
class SCALEBORN_API UScalebornSandSlideComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UScalebornSandSlideComponent();

	UFUNCTION(BlueprintPure, Category = "Sand Slide")
	bool IsSliding() const { return bSliding; }

	/** The pack's Comp_Slide instance driving the physics. */
	UFUNCTION(BlueprintPure, Category = "Sand Slide")
	UActorComponent* GetSlideLogic() const { return SlideLogic; }

	/** Yaw rate (deg/s) past which the left/right lean clips play. */
	UPROPERTY(EditAnywhere, Category = "Sand Slide")
	float LeanYawRate = 35.f;

	/** Shortest time a lean (or straightening) is held before switching again. */
	UPROPERTY(EditAnywhere, Category = "Sand Slide")
	float MinLeanTime = 0.35f;

	UPROPERTY(EditAnywhere, Category = "Sand Slide")
	float BlendTime = 0.25f;

	/** Walkable floor angle while sliding, so steep dune faces keep her on the sand instead of falling. */
	UPROPERTY(EditAnywhere, Category = "Sand Slide")
	float SlideWalkableAngle = 60.f;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	bool ReadSliding() const;
	void SetGroundListed(UPhysicalMaterial* Material, bool bListed);
	void UpdateSnowGround(ACharacter* Character);
	void UpdateSprayMaterial(UMaterialInterface* Material);
	void InitializeContactMarks();
	void BindFootstepMarks(ACharacter& Character);
	void DisconnectFootstepMarks();
	void ReceiveFootstep(const ScalebornFootstepBridge::FPlantedFootstep& Step);
	void UpdateContactMarks(ACharacter& Character, EScalebornGroundSurface SlideSurface, const FHitResult& Ground);
	void StampContactMark(EScalebornGroundSurface Surface, int32 Kind, const FVector& Position,
		const FVector& Normal, const FVector& Direction);
	void PlayClip(int32 Index);
	void StopClip();

	UPROPERTY(Transient)
	TObjectPtr<UActorComponent> SlideLogic;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UAnimSequence>> Clips; // straight, left, right

	UPROPERTY(Transient)
	TObjectPtr<UAnimMontage> ActiveMontage;

	UPROPERTY(Transient)
	TObjectPtr<UPhysicalMaterial> SnowGround;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInterface> SnowSpray;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInterface> AshSpray;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInterface> VolcanicSandSpray;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInterface>> OriginalSprayMaterials;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> ContactMaterials;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UDecalComponent>> ContactMarks;

	UPROPERTY(Transient)
	TObjectPtr<UObject> FootstepListener;
	TSharedPtr<FScalebornSandRenderPatch> RenderedTrackPatch;
	int32 ActiveClip = INDEX_NONE;
	float LastYaw = 0.f;
	float SmoothedYawRate = 0.f;
	float SinceClipChange = 0.f;
	float SavedWalkableAngle = 0.f;
	bool bSliding = false;
	bool bSnowListed = false;
	bool bHasGroove = false;
	FVector LastGroove = FVector::ZeroVector;
	TWeakObjectPtr<UActorComponent> SprayParticles;
	TWeakObjectPtr<UMaterialInterface> AppliedSpray;
	FArrayProperty* GroundListProp = nullptr;
};

/** Adds UScalebornSandSlideComponent to the player's on-foot character in game worlds. */
UCLASS()
class SCALEBORN_API UScalebornSandSlideSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

private:
	double NextScan = 0.0;
};

/** Editor helpers for making landscape layers slideable (Scripts/setup_beach_sand_slide.py). */
UCLASS()
class SCALEBORN_API UScalebornSandSlideLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** Rebuilds the landscape's collision layer data and physical materials (after a layer info's phys material changed). */
	UFUNCTION(BlueprintCallable, Category = "Scaleborn|Sand Slide")
	static void RefreshLandscapePhysMaterials(ALandscapeProxy* Landscape);

	/** Per-collision-component summary: painted layers, dominant layer data size and cooked physical materials. */
	UFUNCTION(BlueprintCallable, Category = "Scaleborn|Sand Slide")
	static FString DescribeLandscapeCollision(ALandscapeProxy* Landscape, int32 MaxComponents = 8);
};
