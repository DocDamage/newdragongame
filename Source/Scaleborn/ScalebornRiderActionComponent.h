#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "ScalebornExecutionTypes.h"
#include "ScalebornSmoking.h"
#include "ScalebornRiderActionComponent.generated.h"

class ACharacter;
class AController;
class APlayerController;
class AScalebornBeachSentry;
class AScalebornSwingRope;
class UAnimSequence;
class UMaterialInterface;
class UMaterialInstanceDynamic;
class UDamageType;
class USkeleton;
class USkeletalMesh;
class USkeletalMeshComponent;
class UStaticMesh;
class UStaticMeshComponent;
class UInstancedStaticMeshComponent;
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
	float HitArcDegrees = 0.f;
	float DashDistance = 0.f;
};

class AScalebornRiderInteractable;
class AScalebornOathShard;
class UAnimSequence;
struct FScalebornPairedScene;
struct FScalebornEquipmentSave;
class UPointLightComponent;
class USoundBase;

UENUM(BlueprintType)
enum class EScalebornBladeStyle : uint8
{
	None, Single, Dual
};

UENUM(BlueprintType)
enum class EScalebornRiderWeapon : uint8
{
	None, Axe, Bow, Polearm, Hammer, Knife, GreatSword, SwordShield, Torch, Pistol, Rifle, ShatteredOath, DualPistols, DualDaggers, Shuriken, ChainKnives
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

enum class EScalebornGameplayAnimation : uint8
{
	None, Punch, Kick, SingleBlade, DualBlades, Axe, Spear, Staff, Hammer,
	DodgeForward, DodgeBack, DodgeLeft, DodgeRight,
	BowDraw, BowAim, BowFire,
	FishEquip, FishCast, FishWait, FishBite, FishReel, FishLand, FishLost, FishStow,
	SwimIdle, SwimForward, SwimLeft, SwimRight
};

UCLASS(ClassGroup = (Scaleborn), meta = (BlueprintSpawnableComponent))
class SCALEBORN_API UScalebornRiderActionComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UScalebornRiderActionComponent();

	void Attack(bool bKick, const FVector2D& Stick);
	void ToggleBlades();
	bool CanUseFabEquipment() const;
	bool StartSmokingCannabis(bool bMannequin, bool bLight);
	bool StowCannabis(bool bImmediate = false);
	bool IsSmokingCannabis() const;
	UFUNCTION(BlueprintPure, Category = "Scarlett|Homestead")
	FName GetSmokingAnimation() const;
	FScalebornEquipmentSave CaptureEquipment() const;
	void RestoreEquipment(const FScalebornEquipmentSave& Saved);
	FSimpleMulticastDelegate OnEquipmentChanged;
	bool SelectFabEquipment(EScalebornRiderWeapon Weapon, bool bDrawKatana, bool bStaff);
	bool EquipLoadout(FName Loadout, bool bManualEquip = false);
	void QuickSwapLoadout(FName Primary, FName Secondary);
	bool CanUseSaddleEquipment() const;
	APlayerController* GetRiderCombatController() const;
	UFUNCTION(BlueprintPure, Category = "Scarlett|Combat")
	FName GetCurrentLoadout() const;
	UFUNCTION(BlueprintPure, Category = "Scarlett|Combat")
	bool CanComboToQuickSwap(FName Next) const;
	bool IsStaffEquipped() const { return EquippedWeapon == EScalebornRiderWeapon::Polearm && PolearmModel >= 2; }
	bool CanUseWorldInteractable(const AScalebornRiderInteractable& Target) const;
	bool UseWorldInteractable(AScalebornRiderInteractable& Target);
	void ToggleWeapon(EScalebornRiderWeapon Weapon);
	bool ReloadFirearm();
	bool IsAimingFirearm() const { return bFirearmAimHeld; }
	void ResupplyFirearms();
	void CaptureFirearms(struct FScalebornFirearmSnapshot& Out) const;
	void RestoreFirearms(const struct FScalebornFirearmSnapshot& Saved);
	FString GetFirearmAmmoPrompt() const;

	UFUNCTION(BlueprintPure, Category = "Scarlett|Firearms")
	int32 GetLoadedRounds() const;

	UFUNCTION(BlueprintPure, Category = "Scarlett|Combat")
	int32 GetOffHandLoadedRounds() const { return EquippedWeapon == EScalebornRiderWeapon::DualPistols ? OffHandRounds : 0; }
	void CycleWeaponModel(bool bReverse = false);
	void ChangeSpearGrip(bool bReverse);
	void ToggleStaff();
	void RefreshShatteredOath();
	void RefreshWearableWeaponFit();
	void CycleWeaponPackAnimation(bool bGroup, bool bReverse);
	FString GetWeaponPackPrompt() const;
	void CycleMixamoAnimation(bool bGroup, bool bReverse);
	void PlayMixamoAnimation();
	FString GetMixamoPrompt() const;

	UFUNCTION(BlueprintCallable, Category = "Scarlett|Animations")
	bool PlayCatalogAnimation(FName Clip);

	UFUNCTION(BlueprintCallable, Category = "Scarlett|Animations")
	bool StopCatalogAnimation();

	UFUNCTION(BlueprintPure, Category = "Scarlett|Animations")
	FName GetActiveCatalogAnimation() const;

	FString GetGameplayAnimationHint(FName Clip) const;
	bool CanAssignGameplayAnimation(FName Clip) const;
	bool HasGameplayAnimationBinding(FName Clip) const;
	bool SetGameplayAnimationBinding(FName Clip);
	bool ClearGameplayAnimationBinding(FName Clip);
	FName ResolveGameplayAnimation(FName DefaultClip) const;
	FName GetAssignedGameplayAnimation(FName GameplayRole, FName DefaultClip = NAME_None) const;
	bool HasFirearm() const;
	bool IsDualWielding() const;
	FName GetRiderJumpAnimation() const;
	FName GetRiderFallAnimation() const;
	FName GetRiderLandingAnimation(FName DefaultClip = NAME_None, const FVector* ImpactVelocity = nullptr, bool bHardLanding = false) const;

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

	void PlayCropAnimation(FName Preferred, FName Fallback, const FVector& At, float Duration);
	void ToggleCrawl();
	bool IsCrawling() const { return CrawlPhase != ECrawlPhase::None; }

	UFUNCTION(BlueprintCallable, Category = "Scarlett|Traversal")
	void SetSprinting(bool bHeld);
	void SetSkipping(bool bHeld) { bSkipHeld = bHeld; }
	void CycleUnarmedStyle();

	UFUNCTION(BlueprintCallable, Category = "Scarlett|Traversal")
	bool TryTraversal();
	bool TryClimbDown();
	bool TryTraversalJump();
	bool TryTraversalDrop();
	FString GetTraversalPrompt() const;
	UFUNCTION(BlueprintCallable, Category = "Scarlett|Interaction")
	bool TryWorldInteraction();
	bool TryAuthoredPairedAction(bool bShove);

	UPROPERTY(EditAnywhere, Category = "Scarlett|Executions")
	TSoftObjectPtr<UScalebornExecutionSet> ExecutionSet;
	UFUNCTION(BlueprintPure, Category = "Scarlett|Executions")
	bool IsPlayingExecution() const;
	UFUNCTION(BlueprintPure, Category = "Scarlett|Executions")
	FName GetActiveExecution() const;
	UFUNCTION(BlueprintCallable, Category = "Scarlett|Executions")
	bool PlayExecutionForTest(ACharacter* Target, FName Name);
	FString GetWorldInteractionPrompt() const;

	UFUNCTION(BlueprintPure, Category = "Scarlett|Traversal")
	bool IsSneaking() const { return bSneakHeld && LocomotionSpeed.IsSet(); }

	bool IsAimingTechnique() const;
	bool CanStartAerialTrick() const;
	bool IsDiveAttacking() const { return TechniqueAction == ETechniqueAction::Dive || TechniqueAction == ETechniqueAction::ShieldDive; }
	void Fish();
	void ResetActions();
	float BeginDefeat(const AActor* Source);
	void EndDefeat();
	UFUNCTION(BlueprintPure, Category = "Scarlett|Combat")
	bool IsDefeated() const { return bDefeated; }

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
	float ModifyIncomingDamage(float Damage, const AActor* Source) const;
	void ReactToIncomingDamage(float Damage, const UDamageType* DamageType, const AActor* Source, const AActor* Causer, bool bBlocked);

	UFUNCTION(BlueprintPure, Category = "Scarlett|Fishing")
	EScalebornFishingPhase GetFishingPhase() const { return FishingPhase; }
	bool CanStartFishing() const;

	UFUNCTION(BlueprintPure, Category = "Scarlett|Fishing")
	int32 GetFishCaught() const { return FishCaught; }

	UFUNCTION(BlueprintPure, Category = "Scarlett|Farming")
	int32 GetMilkCollected() const;
	bool IsPushingWheelbarrow() const { return PushedBarrow.IsValid(); }

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction) override;

private:
	enum class ECombatAction : uint8
	{
		None, Draw, Stow, DrawSlash, Attack, MountedAttack, GuardIntro, Guard, GuardHit, Evade, React, LandingRoll, LandingDraw,
		BowDraw, BowAim, BowFire, MountedBowEquip, MountedBowStow, Technique, HeavyRecovery, WeaponPackMotion, MixamoMotion, CatalogMotion, EquipmentDraw, EquipmentStow, SpearGripChange, GunFire, GunDryFire, GunReload, ShurikenThrow
	};
	enum class ETechniqueAction : uint8
	{
		None, BackEvade, Stagger, Dive, GroundCast, HoverCast, Sword, Grapple, Recall, Emote, ShieldDive, Traversal,
		Portal, Ward, Distraction, PlantSword, Shadowstrike, AirBrake, Knockdown, RopeSwing, WorldUse,
		Cover, PairedAction, ChainGrapple, Execution, GroundRest, FurnitureRest
	};
	enum class EAttackDirection : uint8 { Neutral, Forward, Side, Back };
	enum class EComboWeapon : uint8 { Unarmed, Blades, Axe, Bow, Polearm, Hammer, Knife, GreatSword, SwordShield, ShatteredOath };
	enum class EBackJogPhase : uint8 { None, Start, Loop, Stop, Pivot, ToForward, FromForward };
	enum class ECrawlPhase : uint8 { None, Entering, Idle, Start, Loop, Stop, Exiting };
	using ESmokingStage = ScalebornSmoking::EStage;

	void SetSmokingStage(ESmokingStage Stage);
	void TickSmoking(float DeltaTime);
	void ApplySmokingPose();
	void SpawnCannabisSmoke();
	FString GetSmokingPrompt() const;
	struct FSmokingBone
	{
		int32 MeshIndex;
		int32 SkeletonIndex;
	};
	TArray<FSmokingBone> SmokingBones;
	FDelegateHandle SmokingPoseHandle;
	ESmokingStage SmokingStage = ESmokingStage::None;
	ESmokingStage PriorSmokingStage = ESmokingStage::None;
	float SmokingElapsed = 0.f;
	float PriorSmokingTime = 0.f;
	bool bSmokingNeedsLight = false;
	bool bSmokingCuePlayed = false;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UAnimSequence>> SmokingClips;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> SmokingJoint;

	struct FAttackRequest
	{
		bool bKick = false;
		bool bHeavy = false;
		EAttackDirection Direction = EAttackDirection::Neutral;
		FVector Facing = FVector::ZeroVector;
		bool bLeft = false;
	};

	bool IsOnFoot() const;
	bool TickCrawl();
	void ResetCrawl();
	bool PlayCrawl(ECrawlPhase Phase, FName Clip, bool bLoop = false);
	bool IsAirborne() const;
	bool IsSingleKatanaEquipped() const { return EquippedWeapon == EScalebornRiderWeapon::None && BladeStyle == EScalebornBladeStyle::Single; }
	bool CanUseActions() const;
	bool BeginAttack(const FAttackRequest& Request, bool bContinue);
	bool UsesDaggerMoveset() const;
	bool CanDaggerRiposte() const;
	void RequestShurikenThrow();
	void TickShurikenThrow(float Progress);
	void UpdateThrownWeaponProps();
	FTransform GetChainKnifeTransform(bool bLeft, float Progress) const;
	bool BeginChainKnifeStrike(const FAttackRequest& Request, int32 Index, const FVector& Facing);
	enum class EChainGrapple : uint8 { Cast, Miss, Pull, Hold, Slam, Throw, Release };
	ACharacter* FindChainGrappleTarget() const;
	bool CanReachChainTarget(const ACharacter& Target) const;
	bool TryChainGrapple();
	FString GetChainGrapplePrompt() const;
	bool StartChainGrappleStage(EChainGrapple Stage, float ThrowSide = 0.f);
	void QueueChainGrappleFinisher(bool bThrow, float ThrowSide);
	void TickChainGrapple(float Progress);
	void FinishChainGrapple(float Damage);
	void ClearChainGrapple();
	TOptional<FVector> GetChainGrappleBladeGoal(float Progress) const;
	bool BeginDualDaggerStrike(const FAttackRequest& Request, int32 Index);
	void TickDualDaggerStrike(float Progress);
	bool TickDualWieldLocomotion(const FVector& Input, float LookYaw, float DeltaTime);
	FName GetDualWieldClip(const TCHAR* Name) const;
	void UpdateOffHandWeapon();
	bool BeginStrike(const FScalebornCombatMove& Move, int32 Index, const FVector& Facing, bool bDisableRootMotion = false);
	bool BeginAssignedStrike(bool bKick, const FVector& Facing);
	bool IsMovingBladeStrike() const;
	bool BeginCombat(ECombatAction Action, FName Clip, bool bLoop = false, float PlayRate = 1.f, bool bDisableRootMotion = false, float BlendIn = -1.f);
	bool QueueWeaponCombo(EComboWeapon Weapon);
	bool UseBufferedCombatInput(bool bContinue);
	bool BeginWeaponCombo(EComboWeapon Weapon);
	bool UsePendingQuickSwap();
	bool BeginEvade(const FVector& Input);
	bool BeginAcrobaticEvade(const FVector2D& Stick, bool bAcrobatics, bool bSideSkip);
	bool BeginUnarmedStyleEvade(const FVector2D& Stick, bool bAcrobatics, bool bSideSkip);
	bool BeginCapoeiraStrike(const FAttackRequest& Request, int32 Index);
	bool PlayCapoeiraRoutine();
	bool TickUnarmedStyleLocomotion(const FVector& Input, float LookYaw, float DeltaTime);
	bool HasUnarmedStyle() const;
	FName PreferRiderClip(FName Preferred, FName Fallback = NAME_None) const;
	void ClearCombo();
	void TickCombat(float DeltaTime);
	void HeavyAttack(bool bPressed);
	void SetChargedBow(bool bPressed);
	bool StartTechnique(ETechniqueAction Action, const TCHAR* Clip, float PlayRate = 1.f, bool bLock = true, bool bLoop = false);
	void NextTechniqueClip(const TCHAR* Clip, bool bLoop = false, float PlayRate = 1.f);
	void TickTechnique(float DeltaTime);
	void StandFromGroundRest();
	struct FFurnitureSeat
	{
		TWeakObjectPtr<UStaticMeshComponent> Mesh;
		FVector Surface = FVector::ZeroVector;
		FVector Facing = FVector::ForwardVector;
		bool bBench = false;
	};
	TOptional<FFurnitureSeat> FindFurnitureSeat() const;
	bool BeginFurnitureRest(const FFurnitureSeat& Seat);
	bool TryStandFromFurniture();
	void TickFurnitureRest(float Progress, bool bMoveRequested);
	void ClearFurnitureRest();
	TWeakObjectPtr<UStaticMeshComponent> SeatedFurniture;
	FVector FurnitureMeshOrigin = FVector::ZeroVector;
	FVector FurniturePoseOffset = FVector::ZeroVector;
	FVector FurnitureStandingSpot = FVector::ZeroVector;
	bool bFurnitureMeshOffset = false;
	bool bFurnitureStandRequested = false;
	bool TickSneakPosture(bool bMoving, float LookYaw, float DeltaTime);
	bool BeginAdvancedTechnique(EScalebornRiderTechnique Technique);
	void TickAdvancedTechnique(float DeltaTime, float Progress);
	bool CancelAdvancedTechnique();
	void ClearAdvancedTechnique();
	void ClearPlantedSword();
	void KickOffGrapple();
	void DamageAlongTechniquePath(const FVector& From, const FVector& To, float Radius, float Damage);
	void TickTraversal(float DeltaTime, float Progress);
	bool BeginLedgeClimb();
	AScalebornRiderInteractable* FindWorldInteraction() const;
	void TickWorldInteraction(float Progress);
	bool BeginWorldUse(AScalebornRiderInteractable& Target, FName Clip, float Rate, int32 Stage = 0);
	bool FindCoverSurface(FHitResult& Hit) const;
	bool TryCover();
	void TickFieldCover(float DeltaTime, float Progress);
	enum class EPairedMove : uint8 { Takedown, Throw, Stealth, Brutal, Subdue, Slam, Restrain, FlyingThrow, Count };
	AScalebornBeachSentry* FindPairedTarget(EPairedMove& Move) const;
	FString GetPairedActionPrompt() const;
	bool TryPairedAction();
	void LoadExecutions();
	TOptional<EScalebornExecutionStyle> GetExecutionStyle() const;
	bool CanStartExecution(EScalebornExecutionTrigger Trigger) const;
	bool FindExecutionAlignment(const ACharacter& Target, const FScalebornExecution& Execution,
		FVector& Destination, FRotator& Facing, bool& bBehind) const;
	const FScalebornExecution* ChooseExecution(const ACharacter& Target, EScalebornExecutionTrigger Trigger,
		bool bPick, FName Requested = NAME_None) const;
	ACharacter* FindPromptedExecutionTarget() const;
	bool TryPromptedExecution();
	bool TryAutoExecution(AActor& Target, float Damage, bool bBreaksGuard);
	bool StartExecution(ACharacter& Target, const FScalebornExecution& Entry);
	void TickExecution(float DeltaTime);
	void ClearExecution();
	bool StartPairedStage(AScalebornBeachSentry& Target, FName PlayerClip, FName PartnerClip, float Duration, bool bLoop = false);
	void TickPairedAction(float DeltaTime, float Progress);
	void ClearPairedAction();
	AScalebornBeachSentry* FindAuthoredPairedTarget(bool bShove, const FScalebornPairedScene*& Scene, FTransform& Staging,
		float& Damage) const;
	void TickAuthoredPair(AScalebornBeachSentry& Target, float Progress);

	const FScalebornPairedScene* ActivePairedScene = nullptr;
	FTransform PairedSceneBasis;
	FVector PairedVictimOrigin = FVector::ZeroVector;
	float PairedSceneDamage = 0.f;
	bool bUseLeftTackle = true;
	bool TryThrowCarriedCrate();
	void ReleaseCarriedCrate(const FVector& Velocity = FVector::ZeroVector);
	bool BeginWheelbarrow(AScalebornRiderInteractable& Barrow);
	void ReleaseWheelbarrow();
	bool BeginWheelbarrowDump();
	FName UpdateWheelbarrowPose(float DeltaTime, bool bMoving, const FVector& Input);
	bool BeginLedgeHop(double Direction);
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
	bool TickStairLocomotion(const FVector& Input, float LookYaw, float DeltaTime);
	TOptional<FVector> PreviousStairPosition;
	FVector PreviousStairInput = FVector::ZeroVector;
	int32 StairDirection = 0;
	bool TickGameplayLocomotion(const FVector& Input, float LookYaw, float DeltaTime);
	FName GetGameplayBowAim() const;
	bool IsPlayingNonLocomotion() const;
	static FName GetContextualGameplayRole(FName Clip);
	static FString GetContextualGameplayHint(FName Clip, FName GameplayRole);
	const TCHAR* GetGameplayEquipment() const;
	FName GetGameplayDodge(double Side, bool bBack) const;
	FName GetGameplayGuard(const TCHAR* Phase, FName DefaultClip, double Forward = 1.0, double Side = 0.0) const;
	FName GetGameplayHitReact(double Forward, double Side, FName DefaultClip) const;
	bool HasGameplayGuard() const;
	struct FGuardProfile
	{
		float DamageMultiplier = 1.f;
		bool bCanParry = false;
	};
	FGuardProfile GetGuardProfile() const;
	void BeginGuardPhase(ECombatAction Phase, FName Clip, float Rate = 1.f);
	bool BeginLoadoutStrike(const FAttackRequest& Request, int32 Index);
	bool SelectBackwardJog(const FVector& Input, float LookYaw, FName& Clip, bool& bLoop, float& Rate);
	void SetParagonMovement(float Speed, bool bFaceCamera, float LookYaw, float DeltaTime);
	void StopParagonLocomotion(bool bRestoreMovement = true);
	bool BeginDiveLanding(const FHitResult& Hit);
	bool BeginKatanaGroundPound(const FVector& Facing);
	bool ApplySweepingImpact();
	bool ApplyAttackImpact(bool bMounted, const UStaticMeshComponent* Blade = nullptr, bool bDownward = false, float Progress = 0.f);
	bool TraceWeaponContact(float Progress, float PreviousProgress, bool& bHasWeaponSpan);
	bool ApplyMeleeContact(const FHitResult& Hit, const FVector& Direction, AController* Instigator, bool bMounted);
	void SetBladeStyle(EScalebornBladeStyle Style);
	void LoadWeaponMeshes();
	void LoadAdditionalLoadoutMeshes();
	void UpdateFirearmGrip();
	FName GetFirearmClip(const TCHAR* Action) const;
	FName GetFirearmGait(int32 Octant, bool bMoving, bool bRunning, bool bCrouched) const;
	FName GetFirearmMotion(const FString& Motion) const;
	FName SelectFirearmJump(const FVector& Velocity, bool bLanding = false, bool bHardLanding = false) const;
	bool TickFirearmLocomotion(const FVector& Input, float LookYaw, float DeltaTime);
	void RequestFirearmShot(bool bVolley = false);
	void TickDualPistolAction(float Progress, float DeltaTime);
	void TickFirearmAction(float Progress, float DeltaTime);
	void FireRound(bool bLeft = false);
	void SetEquippedWeapon(EScalebornRiderWeapon Weapon);
	void TickWeaponLocomotion();
	void CycleHammerAnimation(bool bReverse);
	FName GetWeaponPackGroup(FName Clip) const;
	bool PlaySelectedWeaponPackAnimation(const FVector& Facing);
	bool PlaySpearPropAnimation(FName Clip, float PlayRate, ECombatAction Action = ECombatAction::WeaponPackMotion);
	void UpdateWeaponPackPreview();
	void UseRightHandKatana();
	void PlaySpearCompanion(FName BodyClip, float PlayRate);
	FName GetSpearGait(bool bMoving, bool bRunning, bool bSneaking) const;
	bool BeginSpearGripStrike(const FAttackRequest& Request, int32 Index);
	bool IsOneHandedSpearGrip() const;
	void ShowSpearAnimation(UAnimSequence& Sequence, float PlayRate);
	bool CanBrowseMixamo() const;
	void ShowMixamoProps();
	void SetSwordLoadoutProps(UStaticMesh* Sword);
	void UpdateGreatswordGrip();
	FDelegateHandle GreatswordPoseHandle;
	TWeakObjectPtr<USkeletalMesh> GreatswordPoseMesh;
	TMap<int32, uint8> GreatswordFingerIndices;
	void SetTorchProp(UStaticMesh* Torch);
	void SetOathWeaponProp();
	bool HasRestoredOath() const;
	bool BeginOathStrike(const FAttackRequest& Request, int32 Index);
	void UpdateStowedOath();
	AScalebornOathShard* FindOathShard() const;
	void InspectWithTorch();
	void SetTorchLit(bool bLit);
	bool UsesSwordLoadout() const;
	void ShowCatalogEquipment(FName Clip);
	void ShowAnimationProp(bool bLeftSlot, UStaticMesh* Mesh, FName Socket, const FTransform& Grip);
	void HideWeaponsForAnimation();
	void TickCatalogAnimation();
	void ClearMixamoProps();
	bool BeginHammerDash(const FVector& Input);
	void UpdateTwoHandedWeaponGrip();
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
	void TickBow(float Progress, float DeltaTime);
	void UpdateNockedArrow();
	void FireBow();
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
	TObjectPtr<UStaticMeshComponent> OffHandWeapon;
	UPROPERTY(Transient)
	TObjectPtr<UInstancedStaticMeshComponent> ChainLinks;
	UPROPERTY(Transient)
	TObjectPtr<UStaticMesh> ChainLinkMesh;
	UPROPERTY(Transient)
	TObjectPtr<UStaticMesh> ChainKnifeMesh;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMesh>> ShurikenMeshes;
	int32 ShurikenModel = 0;
	FTransform RightChainGrip;
	FTransform LeftChainGrip;
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> UpperBowstring;
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> LowerBowstring;
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> Quiver;
	FVector QuiverRestOffset = FVector::ZeroVector;
	FVector QuiverOutward = FVector::ZeroVector;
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

	UPROPERTY(Transient)
	TObjectPtr<UStaticMesh> SwordLoadoutMesh;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMesh>> LongswordMeshes;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMesh>> GreatswordMeshes;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMesh>> ShieldMeshes;
	UPROPERTY(Transient)
	TObjectPtr<UStaticMesh> PistolMesh;
	UPROPERTY(Transient)
	TObjectPtr<UStaticMesh> RifleMesh;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMesh>> HammerModels;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMesh>> KnifeModels;
	UPROPERTY(Transient)
	TObjectPtr<UStaticMesh> RestoredOathMesh;
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> StowedOath;
	UPROPERTY(Transient)
	TObjectPtr<UStaticMesh> RecoveredWeaponMesh;
	EScalebornRiderWeapon RecoveredWeaponType = EScalebornRiderWeapon::None;
	int32 HammerModelIndex = 0;
	int32 KnifeModelIndex = 0;
	int32 LastStaffIndex = 2;

	UPROPERTY(Transient)
	TObjectPtr<USoundBase> FirearmShotSound;

	int32 LongswordModel = 0;
	int32 GreatswordModel = 0;
	int32 ShieldModel = 0;
	int32 PistolRounds = 6;
	int32 OffHandRounds = 6;
	uint8 PendingPistolHands = 0;
	bool bUseLeftPistol = false;
	TOptional<bool> QueuedPistolVolley;
	uint8 DaggerHands = 0;
	uint8 DaggerHits = 0;
	float DaggerFollowImpact = .58f;
	struct FChainKnifeTrajectory
	{
		float WindupYaw = -68.f;
		float FollowYaw = 64.f;
		float Pitch = -4.f;
		float PitchTravel = 0.f;
	};
	FChainKnifeTrajectory ChainKnifeTrajectory;
	bool bDaggerLeadLeft = false;
	bool bDaggerDownward = false;
	FVector EvadeTravel = FVector::ZeroVector;
	int32 RifleRounds = 5;
	int32 PistolReserve = 30;
	int32 RifleReserve = 25;
	bool bFirearmAimHeld = false;

	struct FFirearmLocomotion
	{
		FName Transition;
		float TransitionAge = 0.f;
		float TransitionDuration = 0.f;
		FVector StopOrigin = FVector::ZeroVector;
		FVector StopDirection = FVector::ZeroVector;
		float StopDistance = 0.f;
		float BrakingTravel = 0.f;
		float IdleAge = 0.f;
		float SprintAge = 0.f;
		float IdleLookYaw = 0.f;
		int32 Direction = 0;
		int32 IdleVariant = 0;
		uint8 Gait = 0;
		bool bWasMoving = false;
		bool bWasAiming = false;
		bool bHasFacing = false;
		bool bOtherFoot = false;
	};
	FFirearmLocomotion FirearmLocomotion;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMesh> TorchMesh;

	UPROPERTY(Transient)
	TObjectPtr<UPointLightComponent> TorchLight;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> EquippedShield;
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
	enum class EUnarmedStyle : uint8 { Default, Boxing, Capoeira };
	EUnarmedStyle UnarmedStyle = EUnarmedStyle::Default;
	int32 CapoeiraRoutine = 0;
	bool bRunLikeHellHeld = false;
	double LastSprintPressTime = -10.0;
	ETechniqueAction TechniqueAction = ETechniqueAction::None;
	EScalebornRiderTechnique TechniqueInput = EScalebornRiderTechnique::HeavyAttack;
	int32 TechniqueStage = 0;
	bool bTechniqueReleased = false;
	bool bTechniqueFlying = false;
	bool bKnockedDownForward = false;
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
	double LedgeHopDirection = 0.0;
	TWeakObjectPtr<AScalebornRiderInteractable> InteractionTarget;
	TWeakObjectPtr<AScalebornRiderInteractable> CarriedCrate;
	TWeakObjectPtr<UPrimitiveComponent> CoverWall;
	FVector CoverNormal = FVector::ZeroVector;
	TWeakObjectPtr<AScalebornBeachSentry> PairedTarget;
	UPROPERTY(Transient)
	TObjectPtr<UScalebornExecutionSet> LoadedExecutionSet;
	TWeakObjectPtr<ACharacter> ExecutionTarget;
	TOptional<FScalebornExecution> ActiveExecution;
	TMap<FName, double> ExecutionCooldowns;
	FName LastExecution;
	FVector ExecutionStart = FVector::ZeroVector;
	FVector ExecutionDestination = FVector::ZeroVector;
	double NextAutoExecution = 0.0;
	int32 ExecutionImpact = 0;
	bool bExecutionRiderDamageable = false;
	bool bExecutionIgnoreRider = false;
	bool bExecutionIgnoreTarget = false;
	TWeakObjectPtr<ACharacter> ChainGrappleTarget;
	EChainGrapple ChainGrappleStage = EChainGrapple::Cast;
	TOptional<EChainGrapple> QueuedChainFinisher;
	FVector ChainTravelOrigin = FVector::ZeroVector;
	FVector ChainTravelEnd = FVector::ZeroVector;
	float ChainThrowSide = 0.f;
	EPairedMove PairedMove = EPairedMove::Takedown;
	TWeakObjectPtr<AScalebornRiderInteractable> PushedBarrow;
	FVector PreviousBarrowPusherSpot = FVector::ZeroVector;
	float BarrowTurn = 0.f;
	double BarrowHandleDistance = 111.0;
	bool bParkBarrowAfterDump = false;
	bool StoreMilk();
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
	FName PendingQuickSwap;
	bool bQuickSwapFollowUp = false;
	TOptional<FVector> QueuedEvade;
	const FScalebornCombatMove* ActiveMove = nullptr;
	FVector StrikeDirection = FVector::ForwardVector;
	TMap<TWeakObjectPtr<UStaticMeshComponent>, TPair<FVector, FVector>> PreviousWeaponSpans;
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
	FName CatalogAnimation;
	TMap<EScalebornGameplayAnimation, FName> GameplayAnimations;
	TMap<FName, FName> ContextualGameplayAnimations;
	bool bCatalogStartedSeated = false;
	FScalebornCombatMove WeaponPackStrike{};
	bool bMixamoBrowserVisible = false;
	FName RightHandKatanaClip;
	bool bPackOneHandedSpear = false;
	FVector BowstringOffset = FVector::ZeroVector;
	FVector BowstringReleaseOffset = FVector::ZeroVector;
	float BowstringReleaseRemaining = 0.f;
	int32 MountedAimPose = INDEX_NONE;
	EScalebornRiderWeapon EquippedWeapon = EScalebornRiderWeapon::None;
	int32 SpearGrip = 4;
	int32 PendingSpearGrip = 4;
	EScalebornBladeStyle BladeStyle = EScalebornBladeStyle::None;
	EScalebornBladeStyle DrawStyle = EScalebornBladeStyle::Dual;
	bool bGuardHeld = false;
	bool bDefeated = false;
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
