#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "ScalebornRiderActionComponent.generated.h"

class ACharacter;
class AController;
class APlayerController;
class UMaterialInterface;
class UMaterialInstanceDynamic;
class UDamageType;
class USkeleton;
class UStaticMesh;
class UStaticMeshComponent;
class UScalebornRiderAnimationComponent;
struct FScalebornCombatMove;

UENUM(BlueprintType)
enum class EScalebornBladeStyle : uint8
{
	None, Single, Dual
};

UENUM(BlueprintType)
enum class EScalebornRiderWeapon : uint8
{
	None, Axe, Bow
};

UENUM(BlueprintType)
enum class EScalebornFishingPhase : uint8
{
	Idle, Equipping, Casting, Waiting, Bite, Reeling, Landing, Lost, Stowing
};

UCLASS(ClassGroup = (Scaleborn), meta = (BlueprintSpawnableComponent))
class SCALEBORN_API UScalebornRiderActionComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UScalebornRiderActionComponent();

	void Attack(bool bKick, const FVector2D& Stick);
	void ToggleBlades();
	void ToggleWeapon(EScalebornRiderWeapon Weapon);
	void CycleWeaponModel();
	void SetGuarding(bool bHeld);
	void EvadeOrCancel();
	void Fish();
	void ResetActions();

	UFUNCTION(BlueprintPure, Category = "Scarlett|Combat")
	bool HasDrawnBlades() const { return BladeStyle != EScalebornBladeStyle::None; }

	UFUNCTION(BlueprintPure, Category = "Scarlett|Combat")
	EScalebornBladeStyle GetBladeStyle() const { return BladeStyle; }

	UFUNCTION(BlueprintPure, Category = "Scarlett|Combat")
	EScalebornRiderWeapon GetEquippedWeapon() const { return EquippedWeapon; }

	UFUNCTION(BlueprintPure, Category = "Scarlett|Combat")
	bool IsAimingBow() const;

	UFUNCTION(BlueprintPure, Category = "Scarlett|Traversal")
	bool IsLandingRollActive() const { return CombatAction == ECombatAction::LandingRoll; }

	UFUNCTION(BlueprintPure, Category = "Scarlett|Fishing")
	EScalebornFishingPhase GetFishingPhase() const { return FishingPhase; }

	UFUNCTION(BlueprintPure, Category = "Scarlett|Fishing")
	int32 GetFishCaught() const { return FishCaught; }

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction) override;

private:
	enum class ECombatAction : uint8
	{
		None, Draw, Stow, DrawSlash, Attack, MountedAttack, GuardIntro, Guard, Evade, React, LandingRoll, LandingDraw,
		BowDraw, BowAim, BowFire, MountedBowEquip, MountedBowStow
	};
	enum class EAttackDirection : uint8 { Neutral, Forward, Side, Back };
	enum class EComboWeapon : uint8 { Unarmed, Blades, Axe, Bow };

	struct FAttackRequest
	{
		bool bKick = false;
		EAttackDirection Direction = EAttackDirection::Neutral;
		FVector Facing = FVector::ZeroVector;
	};

	bool IsOnFoot() const;
	bool IsAirborne() const;
	bool CanUseActions() const;
	bool BeginAttack(const FAttackRequest& Request, bool bContinue);
	bool BeginStrike(const FScalebornCombatMove& Move, int32 Index, const FVector& Facing);
	bool BeginCombat(ECombatAction Action, FName Clip, bool bLoop = false, float PlayRate = 1.f);
	bool QueueWeaponCombo(EComboWeapon Weapon);
	bool UseBufferedCombatInput(bool bContinue);
	bool BeginWeaponCombo(EComboWeapon Weapon);
	bool BeginEvade(const FVector& Input);
	void ClearCombo();
	void TickCombat();
	bool ApplyAttackImpact(bool bMounted);
	void SetBladeStyle(EScalebornBladeStyle Style);
	void LoadWeaponMeshes();
	void SetEquippedWeapon(EScalebornRiderWeapon Weapon);
	void TickWeaponLocomotion();
	APlayerController* GetMountedBowController() const;
	void ToggleMountedBow();
	void TickMountedBowEquipment(float Progress);
	void TickMountedBow(float Progress, const APlayerController& Controller);
	void SetUpBowstring();
	void TickBowstring(float DeltaTime);
	FVector GetBowNockPosition() const;
	void SetBowAiming(bool bHeld);
	void RequestBowShot();
	void BeginBowDraw(bool bFireWhenReady);
	void EndBowAction(bool bStopAnimation = true);
	void TickBow(float Progress);
	void UpdateNockedArrow();
	void FireBow();
	UFUNCTION()
	void OnOwnerDamaged(AActor* DamagedActor, float Damage, const UDamageType* DamageType, AController* Instigator, AActor* Causer);
	UFUNCTION()
	void OnOwnerLanded(const FHitResult& Hit);
	void StartLandingRecovery(const FVector& ImpactVelocity);

	bool FindFishingSpot(FVector& Spot, FVector& Bank) const;
	void SetFishingPhase(EScalebornFishingPhase Phase, FName Clip, bool bLoop = false, float Time = 0.f);
	void TickFishing();
	void UpdateFishingProps();
	void ClearFishing();
	void LockMovement();
	void UnlockMovement();
	void ShowMessage(const FString& Message) const;
	UStaticMeshComponent* MakeProp(FName Name, UStaticMesh* Mesh);

	UPROPERTY(EditDefaultsOnly, Category = "Scarlett|Traversal", meta = (ClampMin = "0", ForceUnits = "cm/s"))
	float HardLandingSpeed = 850.f;

	UPROPERTY(Transient)
	TObjectPtr<ACharacter> Rider;
	UPROPERTY(Transient)
	TObjectPtr<UScalebornRiderAnimationComponent> Animation;
	UPROPERTY()
	TObjectPtr<UStaticMesh> BladeMesh;
	UPROPERTY()
	TObjectPtr<USkeleton> BladeSocketSkeleton;
	UPROPERTY()
	TObjectPtr<UStaticMesh> RodMesh;
	UPROPERTY()
	TObjectPtr<UStaticMesh> BobberMesh;
	UPROPERTY()
	TObjectPtr<UStaticMesh> FishingLineMesh;
	UPROPERTY()
	TObjectPtr<UStaticMesh> CatchMesh;
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> RightBlade;
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> LeftBlade;
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> Rod;
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> Bobber;
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> FishingLine;
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> CatchProp;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMesh>> AxeMeshes;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMesh>> BowMeshes;
	UPROPERTY()
	TObjectPtr<UMaterialInterface> BowstringBaseMaterial;
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> BowstringMaterial;
	UPROPERTY()
	TObjectPtr<UStaticMesh> QuiverMesh;
	UPROPERTY()
	TObjectPtr<UStaticMesh> ArrowMesh;
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> HeldWeapon;
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> UpperBowstring;
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> LowerBowstring;
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> Quiver;
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> NockedArrow;

	TWeakObjectPtr<AController> MovementLockController;
	TOptional<FVector> PendingLandingVelocity;
	TOptional<FAttackRequest> QueuedAttack;
	TOptional<EComboWeapon> QueuedWeapon;
	TOptional<FVector> QueuedEvade;
	const FScalebornCombatMove* ActiveMove = nullptr;
	FVector FishingSpot = FVector::ZeroVector;
	FVector RodTip = FVector::ZeroVector;
	EScalebornFishingPhase FishingPhase = EScalebornFishingPhase::Idle;
	ECombatAction CombatAction = ECombatAction::None;
	float Elapsed = 0.f;
	float PhaseLength = 0.f;
	FName ActionClip;
	int32 ComboIndex = 0;
	int32 MountedAttackIndex = 0;
	int32 FishCaught = 0;
	int32 AxeModel = 0;
	int32 BowModel = 0;
	FVector BowstringOffset = FVector::ZeroVector;
	FVector BowstringReleaseOffset = FVector::ZeroVector;
	float BowstringReleaseRemaining = 0.f;
	int32 MountedAimPose = INDEX_NONE;
	EScalebornRiderWeapon EquippedWeapon = EScalebornRiderWeapon::None;
	EScalebornBladeStyle BladeStyle = EScalebornBladeStyle::None;
	EScalebornBladeStyle DrawStyle = EScalebornBladeStyle::Dual;
	bool bGuardHeld = false;
	bool bComboHasKick = false;
	bool bQueuedLandingBladeDraw = false;
	bool bAirEvadeUsed = false;
	bool bImpactApplied = false;
	bool bBowAimHeld = false;
	bool bBowShotQueued = false;
	bool bBowFollowUpQueued = false;
};
