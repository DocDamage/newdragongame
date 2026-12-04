#pragma once

#include "CoreMinimal.h"
#include "ScalebornGroundFootLock.h"
#include "Components/ActorComponent.h"
#include "ScalebornDragonActionComponent.generated.h"

class ACharacter;
class APhysicsVolume;
class APlayerController;
class UAnimMontage;
class UAnimSequence;
class UCharacterMovementComponent;
class UPrimitiveComponent;
class UScalebornDragonAnimInstance;
class UScalebornFlightAnimComponent;

/**
 * Everything the FAB dragon does besides flying and walking: attacks, fire on the ground, roars, dodges, idles,
 * sleeping, ledges, reactions to hits, its half of mounting, and personality moments. Clips play one at a time in the
 * anim blueprint's DefaultSlot (UScalebornFlightAnimComponent steps aside while one plays); the layers on top
 * (breathing, flinch, wing fold, head aim) are driven through UScalebornDragonAnimInstance.
 *
 * Keys while controlling the dragon (on the ground unless noted). They avoid the rider's own bindings (X H B T C
 * Left Alt are her techniques); G is shared with the flight fire breath on purpose:
 *   Z bite (tap twice: combo, hold: heavy; flying: swoop bite, hovering: claw)   J claw swipe (alternates; flying: claw)
 *   K tail whip   [ stomp   ] wing buffet   N fireball (also hovering / flying)   G fire breath (hold; Shift+G sweep)
 *   Y roar (hold: rage roar; flying: hover roar)   U taunt   I wing shield (hold)   O dodge with A / D (flying: evade)
 *   P pounce and pin   L leap   Left Shift charge (flying: boost, from slow flight a fast-flight start)
 *   Left Ctrl stalk (hold; Ctrl+S backs away)   Tab (flying) air brake   M lie down / sleep   , bow   . nuzzle
 *   / happy   ' eat (drink at the water's edge)   flying: double-tap A / D snap turn
 *   Underwater: Tab brake, Tab + A / D pivot, Z snap at a nearby fish.
 * Automatic: walk / run starts and stops, turning on the spot toward the camera, strafing while the rider aims her
 * bow, climbing ledges walked into, perching at drops, idle fidgets (scratch, yawn, shake off water...), lying down
 * after a long idle, hit reactions by direction and strength, knockdown and revive, the mount crouch for the rider.
 */
UCLASS(ClassGroup = (Scaleborn), meta = (BlueprintSpawnableComponent))
class SCALEBORN_API UScalebornDragonActionComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UScalebornDragonActionComponent();

	/** Play one of Clips (by id) in the slot. Higher priority interrupts lower; returns false if it can't now. */
	UFUNCTION(BlueprintCallable, Category = "Dragon|Actions")
	bool PlayAction(FName ClipId, float Rate = 1.f, int32 Priority = 1);

	UFUNCTION(BlueprintCallable, Category = "Dragon|Actions")
	void StopAction(float BlendOut = 0.25f);

	/** The clip id playing now (None when the slot is free). */
	UFUNCTION(BlueprintPure, Category = "Dragon|Actions")
	FName GetCurrentAction() const { return Current.Clip; }

	/** Read the last evaluated native ground blend for a development capture. */
	UFUNCTION(BlueprintPure, Category = "Dragon|Locomotion")
	FString GetGroundBlendEvidence() const;

	/** True while an action's clip holds the DefaultSlot (the flight component leaves it alone then). */
	UFUNCTION(BlueprintPure, Category = "Dragon|Actions")
	bool OwnsSlot() const;

	UFUNCTION(BlueprintPure, Category = "Dragon|Actions")
	TArray<FName> GetClipIds() const;

	UFUNCTION(BlueprintPure, Category = "Dragon|Health")
	float GetHealth() const { return Health; }
	bool RestAtWateringTrough();

	void ApplyRiderWard(float Duration);

	UFUNCTION(BlueprintPure, Category = "Dragon|Health")
	bool HasRiderWard() const;

	UFUNCTION(BlueprintPure, Category = "Dragon|Health")
	bool IsDowned() const { return bDowned; }
	UFUNCTION(BlueprintPure, Category = "Dragon|Health")
	bool CanBeMounted() const { return !bDowned && RecoveryRemaining <= 0.f; }

	/** Hurt the dragon from a world position (the reaction picks its side from it). Also fed by Unreal damage events. */
	UFUNCTION(BlueprintCallable, Category = "Dragon|Health")
	void ApplyDragonDamage(float Amount, FVector FromWorld);

	// --- called by the controller / flight code
	void OnRiderMounting(bool bFromLeft);
	void OnRiderMounted();
	void OnRiderDismounting(bool bLeftSide, bool bInAir);
	void OnTalonsReleased(bool bThrow);
	bool AtDropEdge() const;
	bool YieldPassiveAction();

	/** Clip id -> clip. Filled with the pack's clips, the tucked copies and the AS_SB_Dragon_* action clips. */
	UPROPERTY(EditAnywhere, Category = "Dragon|Clips")
	TMap<FName, TSoftObjectPtr<UAnimSequence>> Clips;

	UPROPERTY(EditAnywhere, Category = "Dragon|Health") float MaxHealth = 1000.f;
	/** Below this a hit only flinches; at or above StaggerDamage it staggers (tumbles in the air); KnockdownDamage knocks it down. */
	UPROPERTY(EditAnywhere, Category = "Dragon|Health") float FlinchOnlyDamage = 40.f;
	UPROPERTY(EditAnywhere, Category = "Dragon|Health") float StaggerDamage = 150.f;
	UPROPERTY(EditAnywhere, Category = "Dragon|Health") float KnockdownDamage = 300.f;
	/** Seconds down after the health runs out before it gets up again (healed). */
	UPROPERTY(EditAnywhere, Category = "Dragon|Health") float ReviveTime = 6.f;

	/** Seconds standing idle before a fidget, and before lying down to sleep. */
	UPROPERTY(EditAnywhere, Category = "Dragon|Idle") FVector2D FidgetDelay = FVector2D(6.f, 11.f);
	UPROPERTY(EditAnywhere, Category = "Dragon|Idle") float SleepDelay = 75.f;
	/** Seconds after a fight (attacking or being hit) that it stays in its aggressive stance. */
	UPROPERTY(EditAnywhere, Category = "Dragon|Idle") float CombatStanceTime = 10.f;

	/** Ledges it climbs when walked into (height above its feet, cm). */
	UPROPERTY(EditAnywhere, Category = "Dragon|Ledges") float ClimbMinHeight = 110.f;
	UPROPERTY(EditAnywhere, Category = "Dragon|Ledges") float ClimbMaxHeight = 460.f;
	/** A drop deeper than this just ahead makes it perch at the edge when it stops there. */
	UPROPERTY(EditAnywhere, Category = "Dragon|Ledges") float PerchDropDepth = 450.f;

	UPROPERTY(EditAnywhere, Category = "Dragon|Movement") float ChargeSpeedScale = 2.2f;
	UPROPERTY(EditAnywhere, Category = "Dragon|Movement") float StalkSpeedScale = 0.35f;
	UPROPERTY(EditAnywhere, Category = "Dragon|Movement") float BackUpSpeedScale = 0.4f;
	UPROPERTY(EditAnywhere, Category = "Dragon|Movement") float DodgeDistance = 450.f;
	UPROPERTY(EditAnywhere, Category = "Dragon|Movement") float LeapSpeed = 1500.f;
	/** How far the body turns into a strafe (the clip turns the neck back so the head stays forward). */
	UPROPERTY(EditAnywhere, Category = "Dragon|Movement") float StrafeBodyYaw = 36.f;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	/** What an action does while it plays, besides its clip. */
	enum class EKind : uint8
	{
		Plain, Idle, Locomotion, Fire, FireSweep, Fireball, Melee, Charge, Stalk, BackUp, Strafe, Shield, Dodge, Leap,
		Pounce, Turn, Climb, Sleep, Hit, Knockdown, Dead, Mount, SnapTurn, Evade, FastStart, Flight
	};

	struct FHit
	{
		float Time = 0.f;          // fraction of the clip
		float Damage = 0.f;
		float Reach = 0.f;         // centre of the hit sphere, along the body (negative: behind)
		float Radius = 0.f;
		float Push = 0.f;
		bool bDone = false;
	};

	struct FAction
	{
		FName Clip;
		EKind Kind = EKind::Plain;
		int32 Priority = 0;
		float Time = 0.f;
		float Length = 0.f;
		float Rate = 1.f;
		float AppliedGroundRate = 1.f;
		float MaxTime = -1.f;      // stop (blending out) this long in, if set
		float MoveScale = 0.f;     // ground speed while it plays (1 = free)
		bool bLoop = false;
		float Param = 0.f;         // per kind: turn degrees, dodge side, ...
		FName Then;                // clip to chain into when this one finishes
		EKind ThenKind = EKind::Plain;
		bool bThenLoop = false;
		TArray<FHit> Hits;
		float FlameFrom = -1.f;    // flame on between these clip times (seconds)
		float FlameTo = -1.f;
		FVector From = FVector::ZeroVector;   // climb / leap path
		FVector To = FVector::ZeroVector;
		float StartYaw = 0.f;
		TWeakObjectPtr<UAnimMontage> Montage;
	};

	// --- playing
	bool Start(FName ClipId, EKind Kind, int32 Priority, float Rate = 1.f, bool bLoop = false, float StartAt = 0.f, float BlendIn = 0.25f);
	void Finish(bool bCompleted);
	void TickAction(float DeltaTime);
	void TickHits();
	void ApplyLayers(float DeltaTime);
	UAnimSequence* Get(FName ClipId) const;
	bool CanAct(int32 Priority) const;

	// --- inputs and automatic behaviour
	void TickInput(float DeltaTime);
	void TickGroundInput(const APlayerController& PC, float DeltaTime);
	void TickAirInput(const APlayerController& PC, float DeltaTime);
	void TickAutomatic(float DeltaTime);
	void TickLocomotionClips(float DeltaTime);
	bool TryClimb();
	bool WaterAhead() const;
	void SetStrafe(bool bOn);
	float InputSide(const APlayerController& PC) const;
	bool HasMoveInput() const;

	// --- health
	UFUNCTION()
	void OnDamaged(AActor* DamagedActor, float Damage, const class UDamageType* DamageType, AController* InstigatedBy, AActor* DamageCauser);
	void React(float Amount, const FVector& FromWorld);
	void Revive();
	bool WaitForDownedSupport(UCharacterMovementComponent& Movement);
	void ApplyGroundFootLock();
	FScalebornGroundFootLock GroundFootLock;
	FDelegateHandle GroundFootLockHandle;

	ACharacter* Dragon() const;
	UCharacterMovementComponent* Move() const;
	UScalebornFlightAnimComponent* Flight() const;
	UScalebornDragonAnimInstance* Layers() const;
	APlayerController* ControllingPlayer() const;

	FAction Current;
	float Health = 1000.f;
	double RiderWardUntil = -1.0;
	bool bDowned = false;
	float RecoveryRemaining = 0.f;
	bool bKeepFallingWithoutController = false;
	TOptional<TWeakObjectPtr<UPrimitiveComponent>> DownedStreamedSupport;
	FVector DownedSupportPosition = FVector::ZeroVector;
	bool bWaitingForDownedSupport = false;
	float DownTime = 0.f;
	float IdleTime = 0.f;
	float NextFidget = 8.f;
	float CombatTime = 0.f;
	float WetTime = 0.f;
	float TurnWantTime = 0.f;
	float PrevSpeed = 0.f;
	bool bHadInput = false;
	bool bClawLeft = true;
	float BiteTapTime = -10.f;
	float BiteHeld = 0.f;
	float RoarHeld = 0.f;
	bool bRoarPending = false;
	bool bBitePending = false;
	float LastTapA = -10.f;
	float LastTapD = -10.f;
	float FlightCooldown = 0.f;
	bool bWasFast = false;
	bool bStrafing = false;
	bool bSavedOrient = true;
	bool bSavedDesired = false;
	float StrafeYawNow = 0.f;
	float BaseWalkSpeed = -1.f;
	FQuat MeshBaseRotation = FQuat::Identity;
	float LookYaw = 0.f;
	float LookPitch = 0.f;
	float LookAlpha = 0.f;
	float Clock = 0.f;
};
