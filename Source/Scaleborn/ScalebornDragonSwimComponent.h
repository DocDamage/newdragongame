#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Subsystems/WorldSubsystem.h"
#include "ScalebornDragonSwimComponent.generated.h"

class ACharacter;
class UScalebornFlightAnimComponent;

/**
 * Feeds the dragon's swim layer (UScalebornDragonSwimAnimInstance): how much it is swimming, its speed as a fraction of
 * the current top swim speed, its turn rate and whether it is underwater. Also sets the underwater swim speed to
 * UnderwaterSpeedShare of the surface swim speed (UScalebornFlightAnimComponent handles the diving itself).
 * Added to every pawn tagged ScalebornDragon by UScalebornDragonSwimSubsystem, so no blueprint or map needs editing.
 */
UCLASS(ClassGroup = (Scaleborn), meta = (BlueprintSpawnableComponent))
class SCALEBORN_API UScalebornDragonSwimComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UScalebornDragonSwimComponent();

	/** Underwater top speed as a share of the surface swim speed. */
	UPROPERTY(EditAnywhere, Category = "Swim") float UnderwaterSpeedShare = 0.7f;
	/** How fast the swim layer fades in and out (per second). */
	UPROPERTY(EditAnywhere, Category = "Swim") float BlendRate = 2.5f;
	/** Underwater, the dive / rise keys glide down or up at these angles below / above level, still moving forward,
	 *  instead of sinking or bobbing straight up and down. */
	UPROPERTY(EditAnywhere, Category = "Swim") float DiveAngleDeg = 35.f;
	UPROPERTY(EditAnywhere, Category = "Swim") float RiseAngleDeg = 40.f;
	/** With only the dive or rise key held (no steering), it still glides forward at this share of full input. */
	UPROPERTY(EditAnywhere, Category = "Swim") float GlideInput = 0.7f;
	/** How much of the swim path's slope the body takes on underwater (1 = nose exactly along the path). */
	UPROPERTY(EditAnywhere, Category = "Swim") float PathPitchShare = 0.85f;
	/** Same when climbing: less, because the swim pose already lifts the head and neck. */
	UPROPERTY(EditAnywhere, Category = "Swim") float ClimbPitchShare = 0.4f;

	UFUNCTION(BlueprintCallable, Category = "Swim") float GetSwimAlpha() const { return Alpha; }
	UFUNCTION(BlueprintCallable, Category = "Swim") float GetSwimSpeed01() const { return Speed01; }
	UFUNCTION(BlueprintCallable, Category = "Swim") float GetSwimTurnRate() const { return TurnRate; }
	UFUNCTION(BlueprintCallable, Category = "Swim") bool HasSwimLayer() const;

protected:
	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	void ShapeDiveInput(ACharacter& Dragon, const UScalebornFlightAnimComponent& Flight);
	void HookTickOrder(ACharacter& Dragon, UScalebornFlightAnimComponent* Flight);

	TWeakObjectPtr<UScalebornFlightAnimComponent> HookedFlight;
	bool bHookedMove = false;
	float SurfaceSpeed = -1.f;
	float Alpha = 0.f;
	float Speed01 = 0.f;
	float TurnRate = 0.f;
	float Underwater = 0.f;
	float Pitch = 0.f;
	float LastYaw = 0.f;
	bool bHaveYaw = false;
};

/** Gives every dragon (pawn tagged ScalebornDragon) a UScalebornDragonSwimComponent when play begins or it spawns. */
UCLASS()
class SCALEBORN_API UScalebornDragonSwimSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;

private:
	void Equip(AActor* Actor);
	FDelegateHandle SpawnHandle;
};
