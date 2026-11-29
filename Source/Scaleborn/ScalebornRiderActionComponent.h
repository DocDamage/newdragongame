#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "ScalebornRiderActionComponent.generated.h"

class ACharacter;
class AController;
class APlayerController;
class AScalebornSwingRope;
class UMaterialInterface;
class UMaterialInstanceDynamic;
class UDamageType;
class USkeleton;
class USkeletalMesh;
class USkeletalMeshComponent;
class UStaticMesh;
class UStaticMeshComponent;
class UScalebornRiderAnimationComponent;
class UScalebornDragonActionComponent;
struct FScalebornCombatMove
{
	FName Clip;
	float PlayRate;
	float Impact;
	float Link;
	float Reach;
	float Damage;
	bool bBreaksGuard = false;
	bool bKeepsMovement = false;
};

UENUM(BlueprintType)
enum class EScalebornBladeStyle : uint8
{
	None, Single, Dual
};

UENUM(BlueprintType)
enum class EScalebornRiderWeapon : uint8
{
	None, Axe, Bow, Polearm, Hammer, Knife
};

UENUM(BlueprintType)
enum class EScalebornFishingPhase : uint8
{
	Idle, Equipping, Casting, Waiting, Bite, Reeling, Landing, Lost, Stowing
};

UENUM(BlueprintType)
enum class EScalebornRiderTechnique : uint8
{
	HeavyAttack, DiveAttack, GroundCast, HoverCast, SwordThrow, Grapple, Recall, Meditate, Wait, QuietSignal,
	ShieldDive, DaggerFlourish, BowBalance, Salute, Celebrate,
	Portal, Ward, Distraction, PlantSword, Shadowstrike, CrewGesture, Camp, AirBrake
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
	void CycleWeaponModel(bool bReverse = false);
	void CycleWeaponPackAnimation(bool bGroup, bool bReverse);
	FString GetWeaponPackPrompt() const;
	void CycleMixamoAnimation(bool bGroup, bool bReverse);
	void PlayMixamoAnimation();
	FString GetMixamoPrompt() const;

	UFUNCTION(BlueprintPure, Category = "Scarlett|Animations")
	FName GetSelectedMixamoAnimation() const { return MixamoSelection; }

	UFUNCTION(BlueprintPure, Category = "Scarlett|Animations")
	FName GetSelectedWeaponPackAnimation() const;
	void SetGuarding(bool bHeld);
	bool TryParry(const AActor& Attacker);
	void EvadeOrCancel(const FVector2D& Stick, bool bAcrobatics = false, bool bSideSkip = false);

	UFUNCTION(BlueprintCallable, Category = "Scarlett|Actions")
	void UseTechnique(EScalebornRiderTechnique Technique, bool bPressed);

	UFUNCTION(BlueprintCallable, Category = "Scarlett|Traversal")
	void SetSneaking(bool bHeld);
	void ToggleCrawl();
	bool IsCrawling() const { return CrawlPhase != ECrawlPhase::None; }

	UFUNCTION(BlueprintCallable, Category = "Scarlett|Traversal")
	void SetSprinting(bool bHeld);
	void SetSkipping(bool bHeld) { bSkipHeld = bHeld; }

	UFUNCTION(BlueprintCallable, Category = "Scarlett|Traversal")
	bool TryTraversal();
	bool TryTraversalJump();
	bool TryTraversalDrop();
	FString GetTraversalPrompt() const;

	UFUNCTION(BlueprintPure, Category = "Scarlett|Traversal")
	bool IsSneaking() const { return bSneakHeld && LocomotionSpeed.IsSet(); }

	bool IsAimingTechnique() const;
	bool CanStartAerialTrick() const;
	bool IsDiveAttacking() const { return TechniqueAction == ETechniqueAction::Dive || TechniqueAction == ETechniqueAction::ShieldDive; }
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
		BowDraw, BowAim, BowFire, MountedBowEquip, MountedBowStow, Technique, HeavyRecovery, WeaponPackMotion, MixamoMotion
	};
	enum class ETechniqueAction : uint8
	{
		None, BackEvade, Stagger, Dive, GroundCast, HoverCast, Sword, Grapple, Recall, Emote, ShieldDive, Traversal,
		Portal, Ward, Distraction, PlantSword, Shadowstrike, AirBrake, Knockdown, RopeSwing
	};
	enum class EAttackDirection : uint8 { Neutral, Forward, Side, Back };
	enum class EComboWeapon : uint8 { Unarmed, Blades, Axe, Bow, Polearm, Hammer, Knife };
	enum class EBackJogPhase : uint8 { None, Start, Loop, Stop, Pivot, ToForward, FromForward };
	enum class ECrawlPhase : uint8 { None, Entering, Idle, Start, Loop, Stop, Exiting };

	struct FAttackRequest
	{
		bool bKick = false;
		bool bHeavy = false;
		EAttackDirection Direction = EAttackDirection::Neutral;
		FVector Facing = FVector::ZeroVector;
	};

	bool IsOnFoot() const;
	bool TickCrawl();
	void ResetCrawl();
	bool PlayCrawl(ECrawlPhase Phase, FName Clip, bool bLoop = false);
	bool IsAirborne() const;
	bool CanUseActions() const;
	bool BeginAttack(const FAttackRequest& Request, bool bContinue);
	bool BeginStrike(const FScalebornCombatMove& Move, int32 Index, const FVector& Facing);
	bool IsMovingBladeStrike() const;
	bool BeginCombat(ECombatAction Action, FName Clip, bool bLoop = false, float PlayRate = 1.f);
	bool QueueWeaponCombo(EComboWeapon Weapon);
	bool UseBufferedCombatInput(bool bContinue);
	bool BeginWeaponCombo(EComboWeapon Weapon);
	bool BeginEvade(const FVector& Input);
	bool BeginAcrobaticEvade(const FVector2D& Stick, bool bAcrobatics, bool bSideSkip);
	void ClearCombo();
	void TickCombat(float DeltaTime);
	void HeavyAttack(bool bPressed);
	void SetChargedBow(bool bPressed);
	bool StartTechnique(ETechniqueAction Action, const TCHAR* Clip, float PlayRate = 1.f, bool bLock = true);
	void NextTechniqueClip(const TCHAR* Clip, bool bLoop = false, float PlayRate = 1.f);
	void TickTechnique(float DeltaTime);
	bool BeginAdvancedTechnique(EScalebornRiderTechnique Technique);
	void TickAdvancedTechnique(float DeltaTime, float Progress);
	bool CancelAdvancedTechnique();
	void ClearAdvancedTechnique();
	void ClearPlantedSword();
	void KickOffGrapple();
	void DamageAlongTechniquePath(const FVector& From, const FVector& To, float Radius, float Damage);
	void TickTraversal(float DeltaTime, float Progress);
	bool BeginLedgeClimb();
	bool TryShimmy(double Distance);
	void UpdateLedgeGrip(float DeltaTime, bool bHolding);
	void RestoreLedgeMesh();
	bool TraversalCapsuleFits(const FVector& Center) const;
	bool TraversalPathClear(const FVector& From, const FVector& To) const;
	AScalebornSwingRope* FindSwingRope() const;
	bool BeginRopeSwing(AScalebornSwingRope& Rope);
	void TickRopeSwing(float DeltaTime);
	void ReleaseRopeSwing(bool bJump, bool bBlocked = false);
	void ClearSwingRope();
	void FinishTechnique(bool bStopAnimation = true, bool bUseBufferedInput = false);
	void ReattachTechniqueBlade();
	bool FindTechniqueTarget(FHitResult& Hit, float Range) const;
	bool FindGrappleAnchor(FVector& Point) const;
	void CaptureRoost();
	void ApplyAreaImpact(const FVector& Center, float Radius, float Damage);
	bool TickParagonLocomotion(float DeltaTime);
	bool SelectBackwardJog(const FVector& Input, float LookYaw, FName& Clip, bool& bLoop, float& Rate);
	void SetParagonMovement(float Speed, bool bFaceCamera, float LookYaw, float DeltaTime);
	void StopParagonLocomotion(bool bRestoreMovement = true);
	bool BeginDiveLanding(const FHitResult& Hit);
	bool ApplyAttackImpact(bool bMounted);
	void SetBladeStyle(EScalebornBladeStyle Style);
	void LoadWeaponMeshes();
	void SetEquippedWeapon(EScalebornRiderWeapon Weapon);
	void TickWeaponLocomotion();
	void CycleHammerAnimation(bool bReverse);
	FName GetWeaponPackGroup(FName Clip) const;
	bool PlaySelectedWeaponPackAnimation(const FVector& Facing);
	bool PlaySpearPropAnimation(FName Clip, float PlayRate);
	void UpdateWeaponPackPreview();
	bool CanBrowseMixamo() const;
	void ShowMixamoProps();
	void ClearMixamoProps();
	bool BeginHammerDash(const FVector& Input);
	void UpdateTwoHandedWeaponGrip();
	bool IsStaffEquipped() const { return EquippedWeapon == EScalebornRiderWeapon::Polearm && PolearmModel >= 2; }
	APlayerController* GetMountedBowController() const;
	void ToggleMountedBow();
	void TickMountedBowEquipment(float Progress);
	void TickMountedBow(float Progress, const APlayerController& Controller);
	void SetUpBowstring();
	void TickBowstring(float DeltaTime);
	FVector GetBowNockPosition() const;
	void SetBowAiming(bool bHeld);
	void RequestBowShot();
	void BeginBowDraw(bool bFireWhenReady, bool bRapidFollowUp = false);
	void EndBowAction(bool bStopAnimation = true);
	void TickBow(float Progress);
	void UpdateNockedArrow();
	void FireBow();
	UFUNCTION()
	void OnOwnerDamaged(AActor* DamagedActor, float Damage, const UDamageType* DamageType, AController* Instigator, AActor* Causer);
	UFUNCTION()
	void OnOwnerLanded(const FHitResult& Hit);
	void StartLandingRecovery(const FVector& ImpactVelocity, bool bFromDragon, bool bTimedRoll, bool bFromLowHover);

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
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> TechniqueLine;
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> DiveShield;
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> TechniqueMarker;
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> PlantedBlade;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMesh>> PolearmMeshes;
	UPROPERTY()
	TObjectPtr<UStaticMesh> HammerMesh;
	UPROPERTY()
	TObjectPtr<UStaticMesh> KnifeMesh;
	UPROPERTY()
	TObjectPtr<USkeletalMesh> SpearAnimationMesh;
	UPROPERTY(Transient)
	TObjectPtr<USkeletalMeshComponent> SpearAnimationPreview;
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> MixamoRightProp;
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> MixamoLeftProp;
	TArray<TWeakObjectPtr<UStaticMeshComponent>, TInlineAllocator<3>> HiddenMixamoWeapons;

	TWeakObjectPtr<UScalebornDragonActionComponent> WardDragon;
	TWeakObjectPtr<AActor> MarkedTarget;
	FTransform PlantedBladeTransform;
	FVector PlantedBladeFlightStart = FVector::ZeroVector;
	int32 CrewGestureIndex = 0;
	float PortalPulseTime = 0.f;
	bool bAerialGrapple = false;
	bool bAirBrakeSpent = false;
	bool bSwordPlanted = false;
	TWeakObjectPtr<AController> MovementLockController;
	TOptional<FVector> PendingLandingVelocity;
	bool bPendingAerialLanding = false;
	bool bPendingTimedRoll = false;
	bool bPendingLowHoverLanding = false;
	TOptional<FVector> Roost;
	TOptional<float> LocomotionSpeed;
	TOptional<bool> LocomotionOrientation;
	FName LocomotionClip;
	EBackJogPhase BackJogPhase = EBackJogPhase::None;
	ECrawlPhase CrawlPhase = ECrawlPhase::None;
	FName CrawlClip;
	float PriorCrouchHeight = 0.f;
	float PriorCrouchSpeed = 0.f;
	bool bPriorCanCrouch = false;
	bool bPriorCrawlOrientation = false;
	bool bCrawlRight = false;
	FName BackJogTransition;
	float LocomotionTime = 0.f;
	float IdleTurnYaw = 0.f;
	bool bIdleTurnInitialized = false;
	bool bSneakHeld = false;
	bool bSprintHeld = false;
	bool bSkipHeld = false;
	bool bRunLikeHellHeld = false;
	double LastSprintPressTime = -10.0;
	ETechniqueAction TechniqueAction = ETechniqueAction::None;
	EScalebornRiderTechnique TechniqueInput = EScalebornRiderTechnique::HeavyAttack;
	int32 TechniqueStage = 0;
	bool bTechniqueReleased = false;
	bool bTechniqueFlying = false;
	bool bChargedBow = false;
	FVector TechniqueTarget = FVector::ZeroVector;
	FVector TechniqueOrigin = FVector::ZeroVector;
	FVector TechniqueAnchor = FVector::ZeroVector;
	FVector LedgeHangLocation = FVector::ZeroVector;
	FVector LedgeApproachLocation = FVector::ZeroVector;
	FVector LedgeLip = FVector::ZeroVector;
	FVector LedgeForward = FVector::ForwardVector;
	TWeakObjectPtr<UPrimitiveComponent> LedgeWall;
	TOptional<FVector> LedgeMeshOrigin;
	double LedgeGripOffset = 0.0;
	bool bMixamoLedge = false;
	bool bLedgeForwardReleased = false;
	TWeakObjectPtr<AScalebornSwingRope> SwingRope;
	FVector SwingDirection = FVector::ForwardVector;
	double SwingAngle = 0.0;
	double SwingAngularSpeed = 0.0;
	double SwingRegrabTime = 0.0;
	FTransform BladeGrip;
	FName BladeSocket;
	bool bBladeDetached = false;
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
	int32 PolearmModel = 0;
	FName SelectedHammerAnimation;
	FName WeaponPackGroup;
	FName WeaponPackSelection;
	FName MixamoGroup;
	FName MixamoSelection;
	FScalebornCombatMove WeaponPackStrike{};
	bool bMixamoBrowserVisible = false;
	bool bPackSingleBlade = false;
	bool bPackOneHandedSpear = false;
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
	bool bQueuedGuardBreakFinisher = false;
	bool bAirEvadeUsed = false;
	bool bImpactApplied = false;
	bool bBowAimHeld = false;
	bool bBowShotQueued = false;
	bool bBowFollowUpQueued = false;
	bool bRapidBowShot = false;
};
