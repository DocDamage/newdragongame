#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "ScalebornWorldBoss.generated.h"

class UAnimSequence;
class UMaterialInstanceDynamic;
class UPointLightComponent;
class UStaticMeshComponent;
class UScalebornNpcSmokingComponent;

UENUM(BlueprintType)
enum class EScalebornBoss : uint8
{
	Empress, Reaper, Pharaoh, Vaelith, Revenant, Spider, Infernal, Briarbreaker, Tollkeeper, Marksman, Ironhide, Tideback,
	Count UMETA(Hidden)
};

UENUM(BlueprintType)
enum class EScalebornBossAction : uint8
{
	Idle, Move, Attack, Special, Hit, Phase, Death,
	Intro, Backstep, StrafeLeft, StrafeRight, FollowUp, Stagger, Recover, HitRear,
	Rush, Guard, GuardImpact, Counter, Feint, FeintStrike, Desperation, HitLeft, HitRight, DeathForward,
	PursuitStart, PursuitRun, PursuitStop, PivotLeft, PivotRight,
	SignatureWindup, SignatureRelease, SignatureRecover, GuardBreak, EnragedIdle,
	Challenge, Taunt, PhaseThreat,
	ComboOpen, ComboCross, ComboBreak, ComboFinish, ComboRecover,
	PhaseStrike, PhaseRecover, SuperCharge, SuperFirst, SuperFinal, SuperRecover,
	AerialRise, AerialDive, AerialLand, Bite,
	Count UMETA(Hidden)
};

UCLASS()
class SCALEBORN_API AScalebornWorldBoss : public ACharacter
{
	GENERATED_BODY()

public:
	AScalebornWorldBoss();
	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual float TakeDamage(float Damage, const FDamageEvent& Event, AController* DamageInstigator, AActor* Causer) override;

	bool Configure(EScalebornBoss Kind, FName DefeatId, int32 ShardIndex);
	static FVector2D GetCapsuleSize(EScalebornBoss Kind);
	static FName GetDefeatId(EScalebornBoss Kind);

	UFUNCTION(BlueprintPure, Category = "Scaleborn|Boss")
	EScalebornBoss GetBossKind() const { return Kind; }

	UFUNCTION(BlueprintPure, Category = "Scaleborn|Boss")
	EScalebornBossAction GetBossAction() const { return Action; }

	UFUNCTION(BlueprintPure, Category = "Scaleborn|Boss")
	FName GetEncounterId() const { return DefeatId; }

	UFUNCTION(BlueprintPure, Category = "Scaleborn|Boss")
	float GetHealth() const { return Health; }

	UFUNCTION(BlueprintPure, Category = "Scaleborn|Boss")
	FName GetActiveBossClip() const;

	UFUNCTION(BlueprintPure, Category = "Scaleborn|Boss")
	float GetMaximumHealth() const { return MaximumHealth; }

	UFUNCTION(BlueprintPure, Category = "Scaleborn|Boss")
	bool IsEngaged() const { return bEngaged && Health > 0.f; }

	UFUNCTION(BlueprintPure, Category = "Scaleborn|Boss")
	FVector GetStrikeCenter() const { return StrikeCenter; }

	UFUNCTION(BlueprintPure, Category = "Scaleborn|Boss")
	FText GetEncounterLine() const;

	FString GetBossName() const;
	void SetBossDisplayName(const FString& Name) { DisplayName = Name; }
	FString GetAttackName() const;
	static bool IsSkeletalHitTargetPilotEnabled();
	bool UsesSkeletalHitTargets() const;
	bool AcceptsHitComponent(const UPrimitiveComponent* Component) const;

private:
	UPROPERTY(VisibleAnywhere, Category = "Scaleborn|Ambient")
	TObjectPtr<UScalebornNpcSmokingComponent> AmbientSmoking;

	void Play(EScalebornBossAction Next);
	bool HasClip(EScalebornBossAction Clip) const;
	void StartStrike(ACharacter& Target, EScalebornBossAction Strike);
	void ResolveStrike(ACharacter* Target);
	void ClearStrike();
	void ShowStrikeZone(FVector Center, const FVector2D& Extent, float Yaw = 0.f);
	void StartSignature(const ACharacter& Target);
	void ShowSignatureZone(int32 Index);
	void TickSignature(ACharacter* Target);
	bool HasFullSequence(EScalebornBossAction First) const;
	void StartSequence(const ACharacter& Target, EScalebornBossAction First);
	void PlaySequenceStep(EScalebornBossAction Next);
	void TickSequence(ACharacter* Target);
	bool TryStartAerial(const ACharacter& Target);
	bool UpdateAerial(const ACharacter& Target);
	void ResolveZone(ACharacter* Target, const FVector2D& Extent, float Yaw, float Damage);
	bool TryCombatFootwork(const ACharacter& Target);
	bool CanStep(const FVector& Direction, double Distance) const;
	void FinishDefeat(class AScalebornPlayerController& Player, bool bFromRear);
	void ConfigureHitTargets();
	void UpdateHitTargets();
	void DisableHitTargets();
#if !UE_BUILD_SHIPPING
	void DrawEncounterBounds() const;
#endif
	bool CanSee(const ACharacter& Target) const;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> StrikeMarker;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UPointLightComponent> ChargeLight;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> MarkerMaterial;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UAnimSequence>> Clips;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UCapsuleComponent>> HitTargets;
	FDelegateHandle HitTargetPoseHandle;

	FVector Home = FVector::ZeroVector;
	FString DisplayName;
	bool bRouteDormant = false;
	FVector StrikeCenter = FVector::ZeroVector;
	FVector StepDirection = FVector::ZeroVector;
	FVector SignatureOrigin = FVector::ZeroVector;
	FVector SequenceOrigin = FVector::ZeroVector;
	FVector AerialApex = FVector::ZeroVector;
	FVector AerialLanding = FVector::ZeroVector;
	float SignatureYaw = 0.f;
	float SequenceYaw = 0.f;
	float PivotStartYaw = 0.f;
	float PivotDeltaYaw = 0.f;
	FName DefeatId;
	EScalebornBoss Kind = EScalebornBoss::Empress;
	EScalebornBossAction Action = EScalebornBossAction::Idle;
	int32 ShardIndex = INDEX_NONE;
	float Health = 0.f;
	float MaximumHealth = 0.f;
	float Age = 0.f;
	float Duration = 0.f;
	float AttackDelay = 0.f;
	float StaggerDelay = 0.f;
	float FootworkDelay = 0.f;
	float RushDelay = 0.f;
	float GuardDelay = 0.f;
	double WingRushBaseZ = 0.0;
	float StrikeRadius = 0.f;
	float SignatureCooldown = 0.f;
	float SecondSignatureWarningAge = 0.f;
	float AerialCooldown = 0.f;
	float TauntCooldown = 0.f;
	int32 NextComboStrike = 3;
	int32 MissedStrikes = 0;
	uint8 SignatureBeat = 0;
	bool bEngaged = false;
	bool bIntroduced = false;
	bool bNextStrafeLeft = true;
	bool bPhaseTwo = false;
	bool bUsedDesperation = false;
	bool bUsedPhaseStrike = false;
	bool bUsedSuper = false;
	bool bImpact = false;
	bool bStrikeConnected = false;
	int32 Strikes = 0;
};
