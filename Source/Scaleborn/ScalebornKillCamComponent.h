#pragma once

#include "Components/ActorComponent.h"
#include "ScalebornExecutionTypes.h"
#include "ScalebornKillCamComponent.generated.h"

class ACameraActor;
class ACharacter;
class APlayerController;
class USceneComponent;

UCLASS()
class SCALEBORN_API UScalebornKillCamComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UScalebornKillCamComponent();

	void StartExecutionShot(ACharacter& Victim, const FScalebornExecution& Execution, USceneComponent* Weapon);
	void StartBossShot(APlayerController& Player, ACharacter& Boss, FName ImpactBone);
	void UpdateExecutionProgress(float Progress);
	void PlayImpact(bool bFatal);
	void EndShot(bool bBlendBack = false);

	UFUNCTION(BlueprintPure, Category = "Scaleborn|Executions")
	bool IsShotActive() const { return Phase != EPhase::Idle; }
	UFUNCTION(BlueprintPure, Category = "Scaleborn|Executions")
	bool IsUsingExecutionView() const;

protected:
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	enum class EPhase : uint8 { Idle, Tracking, Release, BlendBack };

	bool StartShot(APlayerController& Player, ACharacter& Victim, const FScalebornExecutionCameraShot& Shot);
	bool UpdateCamera(float RealDelta, bool bInitial = false);
	void ApplyDilation(float Scale);
	void RestoreDilation();
	void RestoreView(float BlendTime);
	void ResetShot();

	UPROPERTY(Transient)
	TObjectPtr<ACameraActor> Camera;
	UPROPERTY(Transient)
	FScalebornExecutionCameraShot Shot;

	TWeakObjectPtr<APlayerController> Controller;
	TWeakObjectPtr<APawn> ControlledPawn;
	TWeakObjectPtr<AActor> PreviousView;
	TWeakObjectPtr<ACharacter> Victim;
	TWeakObjectPtr<USceneComponent> Weapon;
	FName TrackSocket;
	FName ImpactBone;
	FVector SmoothedAim = FVector::ZeroVector;
	FVector CameraVelocity = FVector::ZeroVector;
	FVector AimVelocity = FVector::ZeroVector;
	double LastRealTime = 0.0;
	float PhaseTime = 0.f;
	float Duration = 0.f;
	float FirstImpact = 0.f;
	float Progress = 0.f;
	float HitStop = 0.f;
	float Flash = 0.f;
	float FlashStrength = 0.f;
	float StartingDilation = 1.f;
	float DilationApplied = 1.f;
	float ReleaseDilation = 1.f;
	EPhase Phase = EPhase::Idle;
	bool bBoss = false;
};
