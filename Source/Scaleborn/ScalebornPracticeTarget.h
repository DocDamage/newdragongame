#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ScalebornPracticeTarget.generated.h"

class UStaticMeshComponent;

/** A reusable damageable target for the Pirate Beach training area. */
UCLASS()
class SCALEBORN_API AScalebornPracticeTarget : public AActor
{
	GENERATED_BODY()

public:
	AScalebornPracticeTarget();
	virtual float TakeDamage(float Damage, const FDamageEvent& Event, AController* EventInstigator, AActor* Causer) override;
	virtual void Tick(float DeltaTime) override;

	UPROPERTY(BlueprintReadOnly, Category = "Training")
	float Health = 100.f;

	UPROPERTY(BlueprintReadOnly, Category = "Training")
	int32 Hits = 0;

#if UE_BUILD_DEVELOPMENT && PLATFORM_WINDOWS
	TWeakObjectPtr<AController> LastDamageInstigator;
	TWeakObjectPtr<AActor> LastDamageCauser;
#endif

private:
	UPROPERTY(VisibleAnywhere, Category = "Training")
	TObjectPtr<UStaticMeshComponent> TargetMesh;
	float ReactionTime = 0.f;
};
