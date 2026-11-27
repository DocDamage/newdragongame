#pragma once

#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "GameFramework/DamageType.h"
#include "ScalebornBurningComponent.generated.h"

class UInstancedStaticMeshComponent;
class UMaterialInterface;
class UPointLightComponent;
class UStaticMesh;

/** Damage type for dragon fire (the breath itself and anything left burning), so game code can tell it apart. */
UCLASS()
class SCALEBORN_API UScalebornFireDamage : public UDamageType
{
	GENERATED_BODY()
};

/**
 * Something on fire: flames licking up over the actor (or over a patch of ground), a flickering glow, and damage
 * over time through Unreal's damage events (UScalebornFireDamage). Burns for a while, then dies down and removes itself.
 * Use UScalebornBurningComponent::Ignite / IgnitePatch rather than adding it by hand.
 */
UCLASS(ClassGroup = (Scaleborn), meta = (BlueprintSpawnableComponent))
class SCALEBORN_API UScalebornBurningComponent : public USceneComponent
{
	GENERATED_BODY()

public:
	UScalebornBurningComponent();

	/** Set a whole actor on fire, or keep it burning if it already is. */
	static UScalebornBurningComponent* Ignite(AActor* Target, AActor* Source, AController* Instigator, float Duration);

	/** Start a fire on a patch of a big surface (ground, a wall, a building) at Location, or feed one already close by. */
	static UScalebornBurningComponent* IgnitePatch(UWorld* World, const FVector& Location, AActor* Source, AController* Instigator, float Duration);

	/** Keep burning for at least Duration more seconds. */
	void Feed(float Duration);

	UFUNCTION(BlueprintPure, Category = "Fire")
	bool IsBurning() const { return TimeLeft > 0.f; }

	UFUNCTION(BlueprintPure, Category = "Fire")
	float GetTimeLeft() const { return TimeLeft; }

	/** Damage per second dealt to the burning actor (and, for a ground patch, to anything standing in it). */
	UPROPERTY(EditAnywhere, Category = "Fire") float BurnDamagePerSecond = 8.f;
	UPROPERTY(EditAnywhere, Category = "Fire") float PatchRadius = 170.f;
	UPROPERTY(EditAnywhere, Category = "Fire") TSoftObjectPtr<UStaticMesh> FlameMesh;
	UPROPERTY(EditAnywhere, Category = "Fire") TSoftObjectPtr<UMaterialInterface> FlameMaterial;
	UPROPERTY(EditAnywhere, Category = "Fire") FLinearColor GlowColor = FLinearColor(0.75f, 0.3f, 1.f);

protected:
	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	struct FFlame
	{
		FVector Pos;
		FVector Vel;
		float Age = 0.f;
		float Life = 0.8f;
		float Size = 0.5f;
	};
	FBox BurnArea() const;
	void DealDamage();

	TArray<FFlame> Flames;
	float TimeLeft = 0.f;
	float EmitCarry = 0.f;
	float DamageClock = 0.f;
	float FlickerClock = 0.f;
	bool bPatch = false;
	FVector PatchCentre = FVector::ZeroVector;

	UPROPERTY(Transient) TObjectPtr<UInstancedStaticMeshComponent> FlameInstances;
	UPROPERTY(Transient) TObjectPtr<UPointLightComponent> Glow;
	UPROPERTY(Transient) TObjectPtr<AActor> DamageSource;
	UPROPERTY(Transient) TObjectPtr<AController> DamageInstigator;
};
