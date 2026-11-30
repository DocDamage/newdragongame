#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ScalebornArrow.generated.h"

class UProjectileMovementComponent;
class USphereComponent;
class UStaticMesh;
class UStaticMeshComponent;

UCLASS()
class SCALEBORN_API AScalebornArrow : public AActor
{
	GENERATED_BODY()

public:
	AScalebornArrow();
	virtual void Tick(float DeltaTime) override;
	void Launch(UStaticMesh* Model, const FVector& Direction, AActor* Mount, float InDamage, float SpeedScale = 1.f, float SizeScale = 1.f);
	void LaunchShuriken(UStaticMesh* Model, const FVector& Direction);
	void IgnoreActor(AActor* Actor);
	static constexpr float Speed = 7200.f;
	static constexpr float GravityScale = 0.45f;
	static constexpr float HalfLength = 38.5f;
	static constexpr float MeshHeight = 3.2f;

private:
	float Damage = 32.f;
	bool bSpinning = false;

	UFUNCTION()
	void OnArrowStopped(const FHitResult& Hit);

	UPROPERTY()
	TObjectPtr<USphereComponent> Collision;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> ArrowMesh;
	UPROPERTY()
	TObjectPtr<UProjectileMovementComponent> Movement;
};
