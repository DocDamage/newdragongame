#pragma once

#include "CoreMinimal.h"

class ACharacter;
class UChaosClothingInteractor;
class USkeletalMeshComponent;

/**
 * Drives Scarlett's cloth cape through a flourish when she jumps off the dragon in mid-air:
 *   Whip  - the somersault: the cape reacts harder to her spin, so it cracks round with her.
 *   Swirl - the descent: the cape sweeps once round her and then streams out behind and above her.
 *   Flare - the hero landing: the cape billows out behind her, then settles.
 * The cape's painted limits are tight (max distance 0 at the collar to 7 cm at the hem, anim drive 0.45-1; see
 * UScalebornClothTools::DescribeCloth) so it holds its shape in the saddle. While she is airborne the flourish scales
 * those limits up, drops the anim drive and steers the cloth's gravity so the cape can stream and swirl. Stop() puts back the values from the cape's own cloth config.
 */
class FScalebornCapeFlourish
{
public:
	enum class EStage : uint8 { None, Whip, Swirl, Flare };

	void Start(ACharacter& Rider, EStage Stage);
	void Tick(const ACharacter& Rider, float DeltaTime);
	void Stop();
	bool IsActive() const { return Stage != EStage::None; }
	EStage GetStage() const { return Stage; }

private:
	UChaosClothingInteractor* FindInteractor(const ACharacter& Rider);
	void Loosen(UChaosClothingInteractor& Cloth, float Amount) const;
	/** Horizontal direction out of her back, from the posed body. */
	FVector BodyBack(const ACharacter& Rider) const;
	void Restore(UChaosClothingInteractor& Cloth) const;

	TWeakObjectPtr<USkeletalMeshComponent> Cape;
	EStage Stage = EStage::None;
	float Elapsed = 0.f;
	FVector StartForward = FVector::ForwardVector;

	// The cape's own settings, read the first time from its cloth config and the component.
	bool bHaveDefaults = false;
	FVector LinearVelocityScale = FVector(0.75);
	float AngularVelocityScale = 0.75f;
	float FictitiousAngularScale = 1.f;
	float GravityScale = 1.f;
	bool bGravityOverridden = false;
	FVector Gravity = FVector(0.0, 0.0, -980.665);
	FVector2D AnimDriveStiffness = FVector2D(0.0, 1.0);
	FVector2D AnimDriveDamping = FVector2D(0.0, 1.0);
	float MaxDistanceScale = 1.f;
};
