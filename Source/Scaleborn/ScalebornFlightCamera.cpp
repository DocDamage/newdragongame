// Flight camera for UScalebornFlightAnimComponent: drives the dragon's own camera boom and camera so flight reads as
// fast and weighty. The boom pulls back and the lens widens with speed (more in a stoop), the follow lags a little so
// turns swing, the view leans with the dragon's bank, a stoop shakes it, and under the sea it tints blue.

#include "ScalebornFlightAnimComponent.h"
#include "ScalebornWater.h"

#include "Camera/CameraComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"

void UScalebornFlightAnimComponent::TickCamera(float DeltaTime)
{
	ACharacter* Dragon = Cast<ACharacter>(GetOwner());
	const UCharacterMovementComponent* Move = IsValid(Dragon) ? Dragon->GetCharacterMovement() : nullptr;
	if (!IsValid(Move))
	{
		return;
	}

	if (!bCameraReady || !IsValid(Boom.Get()) || !IsValid(Cam.Get()))
	{
		USpringArmComponent* DragonBoom = Dragon->FindComponentByClass<USpringArmComponent>();
		UCameraComponent* DragonCamera = Dragon->FindComponentByClass<UCameraComponent>();
		if (!IsValid(DragonBoom) || !IsValid(DragonCamera))
		{
			return;
		}
		if (!bCameraReady || Boom.Get() != DragonBoom)
		{
			Boom = DragonBoom;
			BaseArmLength = Boom->TargetArmLength;
			bBaseLag = Boom->bEnableCameraLag;
			BaseLagSpeed = Boom->CameraLagSpeed;
			BaseSocketOffset = Boom->SocketOffset;
		}
		if (!bCameraReady || Cam.Get() != DragonCamera)
		{
			Cam = DragonCamera;
			BaseFov = Cam->FieldOfView;
			BaseCamLocation = Cam->GetRelativeLocation();
			BaseCamRotation = Cam->GetRelativeRotation();
		}
		bCameraReady = true;
	}

	const bool bAir = Move->IsFlying() || Phase == EPhase::Trick;
	const float Speed = Move->Velocity.Size();
	const float SpeedK = bAir ? FMath::Clamp((Speed - 600.f) / FMath::Max(FlyMaxSpeedBase - 600.f, 1.f), 0.f, 1.f) : 0.f;
	const float DiveK = (bDiving || bPullingOut)
		? FMath::Clamp((Speed - FlyMaxSpeedBase) / FMath::Max(DiveMaxSpeed - FlyMaxSpeedBase, 1.f), 0.f, 1.f) : 0.f;

	// Pull back and widen with speed.
	CamPull = FMath::FInterpTo(CamPull, SpeedK * CameraPullBackAtSpeed + DiveK * CameraPullBackInDive, DeltaTime, 1.5f);
	CamFov = FMath::FInterpTo(CamFov, SpeedK * CameraFovAtSpeed + DiveK * CameraFovInDive, DeltaTime, 2.f);
	Boom->TargetArmLength = BaseArmLength * (1.f + CamPull);
	Cam->SetFieldOfView(BaseFov + CamFov);

	// A softer follow in the air, so turns and climbs swing the view rather than snap it.
	Boom->bEnableCameraLag = bAir || bBaseLag;
	Boom->CameraLagSpeed = bAir ? 6.f : BaseLagSpeed;
	Boom->bEnableCameraRotationLag = bAir;
	Boom->CameraRotationLagSpeed = 5.f;

	// Lean with the bank (not during tricks, where the dragon goes right over), and shake in a stoop.
	CamLeanNow = FMath::FInterpTo(CamLeanNow, (bAir && Phase != EPhase::Trick) ? BankAngle * CameraLean : 0.f, DeltaTime, 3.f);
	CamShakeTime += DeltaTime;
	const float Shake = DiveK * CameraDiveShake;
	const FVector ShakeOffset(0.f, FMath::PerlinNoise1D(CamShakeTime * 9.f) * Shake, FMath::PerlinNoise1D(CamShakeTime * 11.f + 5.3f) * Shake);
	Cam->SetRelativeLocation(BaseCamLocation + ShakeOffset);
	Cam->SetRelativeRotation(BaseCamRotation + FRotator(0.f, 0.f, CamLeanNow));

	// Under the sea: a blue tint and a darker edge.
	float WaterZ = 0.f;
	const FVector CamLoc = Cam->GetComponentLocation();
	const bool bUnder = ScalebornWater::Immersion(*GetWorld(), CamLoc, WaterZ, SurfaceBelowVolumeTop);
	const float Before = CamUnderwater;
	CamUnderwater = FMath::FInterpTo(CamUnderwater, bUnder ? 1.f : 0.f, DeltaTime, 6.f);
	if (CamUnderwater > 0.001f || Before > 0.001f)
	{
		FPostProcessSettings& PP = Cam->PostProcessSettings;
		PP.bOverride_SceneColorTint = CamUnderwater > 0.001f;
		PP.SceneColorTint = FMath::Lerp(FLinearColor::White, UnderwaterTint, CamUnderwater);
		PP.bOverride_VignetteIntensity = CamUnderwater > 0.001f;
		PP.VignetteIntensity = FMath::Lerp(0.4f, 0.9f, CamUnderwater);
		Cam->PostProcessBlendWeight = 1.f;
	}
}
