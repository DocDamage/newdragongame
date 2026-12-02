#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "ScalebornExecutable.h"
#include "ScalebornPopulationCharacter.generated.h"

class UAnimSequence;
class UStaticMeshComponent;
class UScalebornNpcSmokingComponent;

enum class EScalebornPopulationRole : uint8 { Resident, Animal, Quick, Heavy, Mystic };
enum class EScalebornChainReaction : uint8 { Pull, Hold, Slam, Throw, Release, Count };

UCLASS()
class AScalebornPopulationCharacter : public ACharacter, public IScalebornExecutable
{
	GENERATED_BODY()

public:
	AScalebornPopulationCharacter();
	bool Configure(FName Id, FName Region, EScalebornPopulationRole Role, float Height, float VisualYaw,
		const FString& Dialogue, const FString& Name, UObject& VisualAsset);
	static FVector2D CapsuleSize(float Height, EScalebornPopulationRole Role);
	static void AppendAnimationDependencies(const FString& Folder, TArray<FSoftObjectPath>& Dependencies);
	static AScalebornPopulationCharacter* FindResident(const ACharacter& Rider);
	FString Talk(const ACharacter& Rider);
	void MakeCampLeader();
	bool CanJoinChainGrapple() const;
	bool IsChainGrappledBy(const ACharacter& Rider) const { return ChainRider.Get() == &Rider; }
	bool PlayChainReaction(ACharacter& Rider, EScalebornChainReaction Reaction, float Duration, bool bLoop);
	void EndChainReaction();

	bool CanBeExecuted(bool bPrompted) const override;
	bool WouldDieFrom(float Damage, const AActor& Attacker, bool bBreaksGuard) const override;
	FName GetExecutionSkeletonKey() const override { return ExecutionSkeletonKey(*this); }
	EScalebornExecutionEnemyRole GetExecutionRole() const override;
	bool BeginExecutionVictim(ACharacter& Attacker, UAnimSequence& Clip, float Duration) override;
	bool IsExecutionVictim(const ACharacter& Attacker) const override;
	void OnExecutionImpact(int32 Index, bool bFatal, const FVector& Point) override;
	void EndExecutionVictim(bool bRagdoll = false, FVector StrikeDirection = FVector::ZeroVector) override;


	UFUNCTION(BlueprintPure, Category = "Scaleborn|Population")
	FName GetPopulationId() const { return PopulationId; }

	UFUNCTION(BlueprintPure, Category = "Scaleborn|Population")
	FName GetPopulationRegion() const { return PopulationRegion; }

	UFUNCTION(BlueprintPure, Category = "Scaleborn|Population")
	FString GetPopulationName() const { return DisplayName; }

	UFUNCTION(BlueprintPure, Category = "Scaleborn|Population")
	FString GetResidentGreeting() const { return Role == EScalebornPopulationRole::Resident ? Greeting : FString(); }
	void SetResidentGreeting(const FString& Text) { Greeting = Text; }

	UFUNCTION(BlueprintPure, Category = "Scaleborn|Population")
	float GetPopulationHealth() const { return Health; }
	bool IsFriendly() const;

	UFUNCTION(BlueprintPure, Category = "Scaleborn|Population")
	FName GetPopulationAction() const;

	UFUNCTION(BlueprintPure, Category = "Scaleborn|Population")
	FName GetPopulationClip() const;

	virtual float TakeDamage(float Damage, const FDamageEvent& Event, AController* InstigatorController, AActor* Causer) override;

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

private:
	UPROPERTY(VisibleAnywhere, Category = "Scaleborn|Ambient")
	TObjectPtr<UScalebornNpcSmokingComponent> AmbientSmoking;

	enum class EAction : uint8
	{
		Idle, Walk, Run, Observe, Routine, Talk, Explain, Listen, Alert, Strike, AltStrike, FollowUp,
		Recover, Stagger, StaggerSide, Defeated, Notice, Signal, Farewell, Startled, Stretch,
		Guard, Threaten, PowerStrike, EvadeLeft, EvadeRight, StaggerLeft, FallBack,
		BitpartShift, BitpartYawn, BitpartWipeBrow, BitpartScratch, BitpartStretch, BitpartWeed, BitpartDance, Count
	};

	bool IsStriking() const;
	bool IsEvading() const;
	bool IsStaggering() const;
	bool IsFallingOnDefeat() const;
	bool CanSee(const ACharacter& Target) const;
	static const TCHAR* AnimationName(EAction State);
	UAnimSequence* GetClip(EAction State) const;
	float ClipDuration(EAction State, float Fallback) const;
	void SetAction(EAction Next, UAnimSequence* OverrideClip = nullptr);
	void PlayVisualClip(UAnimSequence* Clip, bool bLoop, float Rate);
	void RefreshGroundGaitPose();
	UFUNCTION()
	void ObserveGroundGait(float DeltaSeconds, FVector OldLocation, FVector OldVelocity);
	bool CanStep(const FVector& Direction) const;
	void StepToward(const FVector& Point, float Speed, bool bRun = false);
	bool StartEvade();
	void Face(const FVector& Point, float DeltaSeconds);
	void TickResident(ACharacter& Target, float DeltaSeconds);
	void TickEnemy(ACharacter* Target, float DeltaSeconds);
	void TickPose();
	void StartStrike(EAction Strike, const ACharacter& Target);
	void ShowStrikeMarker();
	void ResolveStrike(ACharacter* Target);

	UPROPERTY()
	TObjectPtr<USceneComponent> VisualPivot;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> StaticVisual;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> StrikeMarker;
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> CarriedSupplies;
	UPROPERTY()
	TArray<TObjectPtr<UAnimSequence>> Clips;
	UPROPERTY()
	TArray<TObjectPtr<UAnimSequence>> ChainClips;
	UPROPERTY()
	TArray<TObjectPtr<UAnimSequence>> HitReactions;
	UPROPERTY()
	TObjectPtr<UAnimSequence> ActiveClip;
	TWeakObjectPtr<ACharacter> ChainRider;
	TWeakObjectPtr<ACharacter> ExecutionRider;
	EVisibilityBasedAnimTickOption ExecutionPreviousTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;

	FName PopulationId;
	FName PopulationRegion;
	FString DisplayName;
	FString Greeting;
	FVector Home = FVector::ZeroVector;
	FVector StrikePoint = FVector::ZeroVector;
	FVector EvadeDirection = FVector::ZeroVector;
	TArray<EAction> AmbientActions;
	EScalebornPopulationRole Role = EScalebornPopulationRole::Resident;
	EAction Action = EAction::Idle;
	bool bObserveGroundGait = false;
	bool bGroundGaitMoving = false;
	float GroundGaitStillTime = 0.f;
	float Elapsed = 0.f;
	float Phase = 0.f;
	float Health = 0.f;
	float MaximumHealth = 0.f;
	float AggroTime = 0.f;
	float Radius = 0.f;
	float Reach = 0.f;
	float Windup = 0.f;
	float Power = 0.f;
	float StrikeRadius = 0.f;
	float StrikePower = 0.f;
	float AmbientDelay = 0.f;
	float StartleCooldown = 0.f;
	float TauntCooldown = 0.f;
	int32 AttackCount = 0;
	int32 AmbientIndex = 0;
	uint8 ConversationStep = 0;
	bool bResidentNoticed = false;
	bool bPowerPrepared = false;
	bool bEvadeNextRight = false;
	bool bRepositionAfterRecovery = false;
	bool bStrikeLanded = false;
	bool bStrikeResolved = false;
};
