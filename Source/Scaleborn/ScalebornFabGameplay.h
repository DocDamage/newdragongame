#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "ScalebornPlayerSnapshot.h"
#include "ScalebornFabGameplay.generated.h"

class APlayerController;
class AScalebornHUD;
class UAnimInstance;
class UAnimMontage;
class UPrimitiveComponent;
class UUserWidget;

enum class EScalebornRiderDamage : uint8 { Melee, Ranged, Magic };

/** Connects the installed Fab Blueprint components to Scarlett's existing pawn and controller. */
UCLASS()
class SCALEBORN_API UScalebornFabGameplay : public UActorComponent
{
	GENERATED_BODY()

public:
	UScalebornFabGameplay();
	void SetRider(APawn* Pawn);
	void BindInput(UInputComponent& Input);
	void DrawStats(AScalebornHUD& HUD);
	void RestoreAtCamp();
	bool ConsumeHealing(float Amount, TFunctionRef<bool()> Spend);
	void CapturePlayerStats(FScalebornPlayerSnapshot& Out) const;
	void RestorePlayerStats(const FScalebornPlayerSnapshot* Saved);
	static float ScaleRiderDamage(const AController* Controller, EScalebornRiderDamage Channel, float Damage);
	void AwardDefeat();
	void OnRiderCombatAnimation(UAnimInstance& Animation, UAnimMontage& Montage);
	static void SpawnBlood(AActor& Victim, const AActor* Source, TOptional<FVector> Point = {});

	UFUNCTION(BlueprintPure, Category = "Scaleborn|Combat")
	AActor* GetLockedTarget() const { return LockedTarget.Get(); }
	void ToggleLock();
	void CycleLockTarget(int32 Direction);
	void BeginForce();
	void EndForce(bool bReleaseImpulse = true);

	UFUNCTION(BlueprintPure, Category = "Scaleborn|Stats")
	float GetHealth() const { return Health; }

	UFUNCTION(BlueprintPure, Category = "Scaleborn|Stats")
	float GetMaxHealth() const { return MaxHealth; }

	UFUNCTION(BlueprintPure, Category = "Scaleborn|Combat")
	bool HasDamageIndicator() const;

	UFUNCTION(BlueprintPure, Category = "Scaleborn|Stats")
	int32 GetAttributeCount() const { return Attributes.Num(); }

	UFUNCTION(BlueprintPure, Category = "Scaleborn|Combat")
	bool HasForceProp() const { return ForceProp.IsValid(); }

protected:
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction) override;

private:
	friend struct FScalebornResidentStateObserver;
	APlayerController* Player() const;
	bool RiderIsControlled() const;
	void RespawnRider();
	void EnsurePackComponents();
	void ChooseTarget(int32 Direction);
	void SetLockedTarget(AActor* Target);
	bool CanSeeTarget(const AActor& Target) const;
	void ToggleStats();
	void NextAttribute();
	void PreviousAttribute();
	void UpgradeAttribute();
	void RefreshStats(bool bFill);

	UFUNCTION()
	void OnRiderDamage(AActor* Damaged, float Damage, const UDamageType* Type, AController* Instigator, AActor* Source);

	UFUNCTION()
	void OnHandyMontageEnded(UAnimMontage* Montage, bool bInterrupted);

	UPROPERTY(Transient)
	TObjectPtr<UActorComponent> HandyActionManager;

	UPROPERTY(Transient)
	TObjectPtr<UActorComponent> Stats;

	UPROPERTY(Transient)
	TObjectPtr<UActorComponent> Leveling;

	UPROPERTY(Transient)
	TObjectPtr<UActorComponent> TargetSystem;

	UPROPERTY(Transient)
	TObjectPtr<UActorComponent> Psychokinesis;

	UPROPERTY(Transient)
	TObjectPtr<UUserWidget> TargetMarker;

	UPROPERTY(Transient)
	TObjectPtr<UUserWidget> DamageIndicator;

	TWeakObjectPtr<APawn> Rider;
	TWeakObjectPtr<UAnimInstance> HandyAnimation;
	TWeakObjectPtr<UAnimMontage> HandyMontage;
	TWeakObjectPtr<AActor> LockedTarget;
	TWeakObjectPtr<AActor> InstalledForceActor;
	TWeakObjectPtr<AActor> ForceActor;
	TWeakObjectPtr<UPrimitiveComponent> ForceProp;
	TWeakObjectPtr<class UPhysicsHandleComponent> ForceHandle;
	struct FAttributeRow
	{
		int64 Key;
		FString Text;
		bool bCanUpgrade;
	};
	TArray<FAttributeRow> Attributes;
	FScalebornPlayerSnapshot InitialPlayerStats;
	float MeleeDamageScale = 1.f;
	float RangedDamageScale = 1.f;
	float MagicDamageScale = 1.f;
	FTimerHandle RiderRespawnTimer;
	float Health = 250.f;
	float MaxHealth = 250.f;
	float LastDamageTimer = 0.f;
	float OccludedSeconds = 0.f;
	bool bShowStats = false;
	bool bPackComponentsInitialized = false;
	int32 SelectedAttribute = 0;
};
