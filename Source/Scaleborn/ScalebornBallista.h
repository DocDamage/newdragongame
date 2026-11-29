#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ScalebornBallista.generated.h"

class ACharacter;
class AScalebornBeachSentry;
class UBoxComponent;
class UPointLightComponent;
class USceneComponent;
class UStaticMesh;
class UStaticMeshComponent;

UCLASS()
class SCALEBORN_API AScalebornBallista : public AActor
{
	GENERATED_BODY()

public:
	AScalebornBallista();
	void SetGunner(AScalebornBeachSentry* NewGunner);
	bool UpdateAim(ACharacter* Target, float DeltaTime);
	FRotator GetLauncherFacing() const;
	bool HasValidMeshes() const;

	UFUNCTION(BlueprintPure, Category = "Scaleborn|Siege")
	AScalebornBeachSentry* GetGunner() const { return Gunner.Get(); }

	UFUNCTION(BlueprintPure, Category = "Scaleborn|Siege")
	bool IsOperational() const { return Health > 0.f; }

	UFUNCTION(BlueprintPure, Category = "Scaleborn|Siege")
	int32 GetShotsFired() const { return ShotsFired; }

	virtual float TakeDamage(float Damage, const FDamageEvent& DamageEvent, AController* DamageInstigator, AActor* Causer) override;

private:
	FVector GetMuzzle() const;
	void ResetAim();
	void LaunchBolt(const FVector& Direction);

	UPROPERTY(VisibleAnywhere, Category = "Siege")
	TObjectPtr<UBoxComponent> Footprint;

	UPROPERTY(VisibleAnywhere, Category = "Siege")
	TObjectPtr<UStaticMeshComponent> BaseMesh;

	UPROPERTY(VisibleAnywhere, Category = "Siege")
	TObjectPtr<USceneComponent> AimPivot;

	UPROPERTY(VisibleAnywhere, Category = "Siege")
	TObjectPtr<UStaticMeshComponent> LauncherMesh;

	UPROPERTY(VisibleAnywhere, Category = "Siege")
	TObjectPtr<UPointLightComponent> WarningLight;

	UPROPERTY()
	TObjectPtr<UStaticMesh> BoltMesh;

	TWeakObjectPtr<AScalebornBeachSentry> Gunner;
	TWeakObjectPtr<ACharacter> TrackedTarget;
	float Health = 125.f;
	float Windup = 0.f;
	float Cooldown = 0.f;
	int32 ShotsFired = 0;
};
