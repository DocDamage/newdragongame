#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "ScalebornPlayerController.generated.h"

class UInputAction;
class UInputMappingContext;
class UScalebornRiderActionComponent;

/**
 * Player controller for Scarlett and her dragon. Mount and dismount animations finish before possession
 * changes. Each possession swaps in that pawn's Enhanced Input mapping contexts.
 */
UCLASS()
class SCALEBORN_API AScalebornPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	AScalebornPlayerController();

	/** Switch between Scarlett and the nearest dragon in range. Bound to E; also a console command. */
	UFUNCTION(BlueprintCallable, Exec, Category = "Scaleborn")
	void ToggleDragon();

	UFUNCTION(BlueprintPure, Category = "Scaleborn")
	bool IsControllingDragon() const;

	UFUNCTION(BlueprintPure, Category = "Scaleborn")
	bool IsRiderAimingBow() const;

	bool HasRiderMovementInput() const;

	/** Controlled dragon takes off from the ground or the water (see UScalebornFlightAnimComponent). Bound to Space. */
	UFUNCTION(BlueprintCallable, Category = "Scaleborn")
	bool TakeOff();

	/** Testing: feed a key press/release through the real input pipeline (Enhanced Input and key bindings). */
	UFUNCTION(BlueprintCallable, Category = "Scaleborn|Testing")
	void SimulateKey(FName KeyName, bool bPressed);

	/** How close Scarlett must be to a dragon (cm, centre to centre) to take control of it. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Scaleborn")
	float DragonRange = 2000.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Scaleborn")
	FName DragonTag = TEXT("ScalebornDragon");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Scaleborn")
	float CameraBlendTime = 0.6f;

	/** Buoyancy given to the possessed character (>1 floats it to the top of the water volume). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Scaleborn")
	float SwimBuoyancy = 1.3f;

	UPROPERTY(EditAnywhere, Category = "Scaleborn|Input")
	TArray<TSoftObjectPtr<UInputMappingContext>> RiderContexts;

	UPROPERTY(EditDefaultsOnly, Category = "Scaleborn|Input")
	TObjectPtr<UInputAction> RiderMoveAction;

	UPROPERTY(EditAnywhere, Category = "Scaleborn|Input")
	TArray<TSoftObjectPtr<UInputMappingContext>> DragonContexts;

protected:
	virtual void BeginPlay() override;
	virtual void SetupInputComponent() override;
	virtual void OnPossess(APawn* InPawn) override;

private:
	void OnJumpPressed();
	void OnRiderAttack();
	void OnRiderKick();
	void OnRiderToggleBlades();
	void OnRiderToggleAxe();
	void OnRiderToggleBow();
	void OnRiderCycleWeaponModel();
	void OnRiderGuardPressed();
	void OnRiderGuardReleased();
	void OnRiderEvade();
	void OnRiderFish();
	FVector2D GetRiderMovementInput() const;
	UScalebornRiderActionComponent* GetRiderActions() const;
	void FinishRideSwitch(APawn* NewPawn, bool bCompleted);
	APawn* FindDragonNear(const APawn* From) const;
	void ApplyContexts(const TArray<TSoftObjectPtr<UInputMappingContext>>& Contexts);
	void SwitchTo(APawn* NewPawn);

	/** The non-dragon pawn this controller returns to (Scarlett). */
	UPROPERTY(Transient)
	TObjectPtr<APawn> Rider;
	bool bSwitchingRide = false;
};
