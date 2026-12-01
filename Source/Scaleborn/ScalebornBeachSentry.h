#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "ScalebornExecutable.h"
#include "ScalebornBeachSentry.generated.h"

class AScalebornBallista;
class UAnimSequence;
class UStaticMeshComponent;
class UScalebornRiderAnimationLibrary;
class UScalebornNpcSmokingComponent;

UENUM(BlueprintType)
enum class EScalebornBeachRole : uint8 { Sentry, Shield, Archer, Charger, Lookout, Drummer };

UCLASS()
class AScalebornBeachSentry : public ACharacter, public IScalebornExecutable
{
	GENERATED_BODY()

public:
	AScalebornBeachSentry();
	void SetShield(bool bEnabled);
	void SetRole(EScalebornBeachRole NewRole);
	void AssignBallista(AScalebornBallista& Weapon);
	void HearDistraction(const FVector& Point);
	void Greet(const ACharacter& Rider);
	bool CanJoinPairedMove() const;
	bool PlayPairedAnimation(ACharacter& Rider, FName Id, UAnimSequence& Clip, float Duration, bool bLoop);
	void EndPairedAnimation();

	bool CanBeExecuted(bool bPrompted) const override;
	bool WouldDieFrom(float Damage, const AActor& Attacker, bool bBreaksGuard) const override;
	FName GetExecutionSkeletonKey() const override { return ExecutionSkeletonKey(*this); }
	EScalebornExecutionEnemyRole GetExecutionRole() const override;
	bool BeginExecutionVictim(ACharacter& Attacker, UAnimSequence& Clip, float Duration) override;
	bool IsExecutionVictim(const ACharacter& Attacker) const override;
	void OnExecutionImpact(int32 Index, bool bFatal, const FVector& Point) override;
	void EndExecutionVictim(bool bRagdoll = false, FVector StrikeDirection = FVector::ZeroVector) override;

	bool IsPairedWith(const ACharacter& Rider) const { return PairedRider.Get() == &Rider; }

	UFUNCTION(BlueprintPure, Category = "Scaleborn|Encounter")
	EScalebornBeachRole GetBeachRole() const { return Role; }

	bool IsCrew() const { return Role == EScalebornBeachRole::Lookout || Role == EScalebornBeachRole::Drummer; }
	virtual float TakeDamage(float Damage, const FDamageEvent& Event, AController* DamageInstigator, AActor* Causer) override;

	UFUNCTION(BlueprintPure, Category = "Scaleborn|Encounter")
	FName GetActiveAnimation() const { return ActiveClip; }

	UFUNCTION(BlueprintPure, Category = "Scaleborn|Encounter")
	float GetHealth() const { return Health; }

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

private:
	UPROPERTY(VisibleAnywhere, Category = "Scaleborn|Ambient")
	TObjectPtr<UScalebornNpcSmokingComponent> AmbientSmoking;

	enum class EState : uint8 { Patrol, Alert, Signal, Chase, Attack, React, Guard, Dead, Investigate,
		Entrance, BowDraw, BowAim, BowFire, ChargeReady, ChargeRun, ChargeRecover, Overhead };

	bool BlocksDamageFrom(const AActor* Source, bool bBreaksGuard) const;
	void Play(const TCHAR* Clip, bool bLoop, float Rate = 1.f);
	void ChangeState(EState NewState);
	void Patrol();
	void BeginAttack();
	void SignalAllies(const ACharacter& Target);
	void Fight(ACharacter& Target);
	void Guard(const ACharacter& Target, const FVector& Direction, double Distance);
	void Move(const FVector& Direction, float Speed);
	void FireDeckArrow(ACharacter& Target);
	bool TickBallista(ACharacter* Target, float DeltaSeconds);
	void FightAsSpecialist(ACharacter& Target, const FVector& Direction);
	bool CanSee(const ACharacter& Target) const;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Shield;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> DeckBow;

	UPROPERTY()
	TObjectPtr<UStaticMesh> DeckArrowMesh;

	UPROPERTY(Transient)
	TObjectPtr<UScalebornRiderAnimationLibrary> Library;

	UPROPERTY(Transient)
	TObjectPtr<UScalebornRiderAnimationLibrary> ParagonLibrary;

	TWeakObjectPtr<AScalebornBallista> Ballista;
	TWeakObjectPtr<ACharacter> PairedRider;
	int32 LastBallistaShot = 0;
	EState State = EState::Patrol;
	EScalebornBeachRole Role = EScalebornBeachRole::Sentry;
	FName ActiveClip;
	FVector Home = FVector::ZeroVector;
	FVector PatrolOffset = FVector::ZeroVector;
	FVector InvestigationPoint = FVector::ZeroVector;
	float Elapsed = 0.f;
	float ClipTime = 0.f;
	float Health = 115.f;
	float MaximumHealth = 115.f;
	bool bExecutionVictim = false;
	EVisibilityBasedAnimTickOption ExecutionPreviousTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
	float GuardCooldown = 0.f;
	float GuardTimeInReach = 0.f;
	float ChargeCooldown = 0.f;
	double CalledAlertUntil = -1.0;
	int32 AttackVariant = 0;
	bool bCanSignal = false;
	bool bEntrancePlayed = false;
	bool bShield = false;
	bool bHit = false;
	bool bPatrolReturn = false;
};
