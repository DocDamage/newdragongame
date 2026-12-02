#include "ScalebornRiderActionComponent.h"

#include "Components/PrimitiveComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "ScalebornGroundMotion.h"
#include "ScalebornRiderAnimationComponent.h"

namespace ScalebornGunMotion
{
	enum EGait : uint8 { Walk, Run, Crouch, Sprint };
	const TCHAR* const GaitNames[] = {TEXT("Walk"), TEXT("Run"), TEXT("Crouch"), TEXT("Sprint")};
	const TCHAR* const DirectionNames[] = {TEXT("Forward"), TEXT("ForwardRight"), TEXT("Right"), TEXT("BackRight"),
		TEXT("Back"), TEXT("BackLeft"), TEXT("Left"), TEXT("ForwardLeft")};

	int32 Heading(const FVector& Input, float ViewYaw)
	{
		const FVector Local = FRotator(0, ViewYaw, 0).UnrotateVector(Input);
		return (FMath::RoundToInt(FMath::RadiansToDegrees(FMath::Atan2(Local.Y, Local.X)) / 45.0) + 8) % 8;
	}

	float PredictBrakingDistance(const UCharacterMovementComponent& Movement)
	{
		const float Friction = FMath::Max(0.f, Movement.BrakingFrictionFactor
			* (Movement.bUseSeparateBrakingFriction ? Movement.BrakingFriction : Movement.GroundFriction));
		const float Deceleration = FMath::Max(0.f, Movement.GetMaxBrakingDeceleration());
		const float StopSpeed = Deceleration > 0.f ? UCharacterMovementComponent::BRAKE_TO_STOP_VELOCITY : 0.1f;
		const float Step = FMath::Clamp(Movement.BrakingSubStepTime, 1.f / 75.f, 1.f / 20.f);
		float Speed = Movement.Velocity.Size2D();
		float Distance = 0.f;
		for (float Time = 0.f; Time < .7f && Speed > StopSpeed; Time += Step)
		{
			const float Next = FMath::Max(0.f, Speed - (Friction * Speed + Deceleration) * Step);
			Distance += (Speed + Next) * .5f * Step;
			Speed = Next;
		}
		return Speed <= StopSpeed ? Distance : 0.f;
	}
}

FName UScalebornRiderActionComponent::GetFirearmMotion(const FString& Motion) const
{
	return ResolveGameplayAnimation(FName(FString::Printf(TEXT("Weapons/%s/%s"), GetGameplayEquipment(), *Motion)));
}

FName UScalebornRiderActionComponent::SelectFirearmJump(const FVector& Velocity, bool bLanding, bool bHardLanding) const
{
	using namespace ScalebornGunMotion;
	const float Speed = Velocity.Size2D();
	const TCHAR* Motion = Speed < 95.f ? TEXT("Stand") : Speed < 415.f ? TEXT("Walk") : Speed < 650.f ? TEXT("Run") : TEXT("Sprint");
	if (!bLanding && Speed >= 95.f)
	{
		const int32 Octant = Heading(Velocity, Rider->GetActorRotation().Yaw);
		if (Octant == 4) Motion = TEXT("Back");
		else if (Octant >= 5 && Octant <= 6) Motion = TEXT("Left");
		else if (Octant >= 2 && Octant <= 3) Motion = TEXT("Right");
	}
	const TCHAR* Foot = FirearmLocomotion.bOtherFoot ? TEXT("Alt") : TEXT("");
	const FString Label = bLanding ? FString::Printf(TEXT("Land%s%s%s"), Motion, bHardLanding ? TEXT("Heavy") : TEXT("Light"), Foot)
		: FString::Printf(TEXT("JumpStart%s%s"), Motion, Foot);
	const FName Clip = GetFirearmMotion(Label);
	if (Animation->GetClipLength(Clip) > 0.f) return Clip;
	if (!bLanding) return GetFirearmClip(TEXT("Jump_Start"));
	return EquippedWeapon == EScalebornRiderWeapon::Rifle ? GetFirearmClip(TEXT("Jump_Fall_Land")) : NAME_None;
}

bool UScalebornRiderActionComponent::TickFirearmLocomotion(const FVector& Input, float LookYaw, float DeltaTime)
{
	using namespace ScalebornGunMotion;
	if (Animation->IsPlayingGroundLanding()) return true;
	FFirearmLocomotion& Motion = FirearmLocomotion;
	const bool bMoving = !Input.IsNearlyZero();
	const bool bAim = bFirearmAimHeld;
	const bool bCrouched = bSneakHeld;
	const bool bRunning = bMoving && bSprintHeld && !bCrouched && !bAim;
	const int32 Direction = bMoving ? Heading(Input, LookYaw) : Motion.Direction;
	const bool bForward = Direction == 0 || Direction == 1 || Direction == 7;
	Motion.SprintAge = bRunning && bForward ? Motion.SprintAge + DeltaTime : 0.f;
	const EGait Gait = bCrouched ? Crouch : Motion.SprintAge >= .7f ? Sprint : bRunning ? Run : Walk;
	const auto* Movement = Rider->GetCharacterMovement();
	const auto* Base = Rider->GetMovementBaseObject();
	const auto* BaseComponent = Cast<UPrimitiveComponent>(Base);
	const bool bCanMatchStop = UScalebornGroundMotion::IsRifleStopCalibrationEnabled() && EquippedWeapon == EScalebornRiderWeapon::Rifle
		&& Movement->IsMovingOnGround() && (!Base || (BaseComponent && BaseComponent->GetMobility() == EComponentMobility::Static));
	const auto StartTransition = [&](const FString& Label, float Length)
	{
		const FName Clip = GetFirearmMotion(Label);
		if (Animation->GetClipLength(Clip) > 0.f)
		{
			Motion.Transition = Clip;
			Motion.TransitionAge = 0.f;
			Motion.TransitionDuration = Length;
			Motion.StopDistance = 0.f;
			return true;
		}
		return false;
	};
	Motion.TransitionAge += DeltaTime;
	const bool bMatchedStop = Motion.StopDistance > 0.f;
	const float ExtraBraking = bMatchedStop && bCanMatchStop && Motion.TransitionAge < .52f && Movement->Velocity.SizeSquared2D() > 225.f ? .12f : 0.f;
	if (Motion.TransitionAge >= Motion.TransitionDuration + ExtraBraking || Motion.bWasAiming != bAim
		|| (bMatchedStop && (bMoving || !bCanMatchStop)))
	{
		Motion.Transition = NAME_None;
		Motion.StopDistance = 0.f;
	}
	if (!bAim)
	{
		if (bMoving && (!Motion.bWasMoving || (Gait == Sprint && Motion.Gait != Sprint)))
		{
			Motion.bOtherFoot = !Motion.bOtherFoot;
			StartTransition(FString::Printf(TEXT("%sStart%s%s"), GaitNames[Gait], DirectionNames[Direction],
				Motion.bOtherFoot ? TEXT("Alt") : TEXT("")), Gait == Crouch ? .38f : .29f);
		}
		else if (!bMoving && Motion.bWasMoving)
		{
			const bool bStarted = StartTransition(FString::Printf(TEXT("%sStop%s%s"), GaitNames[Motion.Gait], DirectionNames[Motion.Direction],
				Motion.bOtherFoot ? TEXT("") : TEXT("Alt")), .40f);
			if (bStarted && bCanMatchStop && Motion.Gait == Walk && Motion.Direction == 0)
			{
				Motion.StopOrigin = Rider->GetActorLocation();
				Motion.StopDirection = Movement->Velocity.GetSafeNormal2D();
				Motion.StopDistance = PredictBrakingDistance(*Movement);
				Motion.BrakingTravel = 0.f;
			}
		}
		else if (bMoving && Motion.bWasMoving && Motion.Transition.IsNone())
		{
			const float DeltaHeading = FMath::FindDeltaAngleDegrees(Motion.Direction * 45.f, Direction * 45.f);
			if (FMath::Abs(DeltaHeading) >= 85.f)
			{
				StartTransition(FString::Printf(TEXT("%sPivot%d%s"), GaitNames[Gait], FMath::Abs(DeltaHeading) >= 151.f ? 180 : 90,
					DeltaHeading < 0.f ? TEXT("Left") : TEXT("Right")), .47f);
			}
		}
	}

	if (bMoving || bAim || !Motion.bHasFacing)
	{
		Motion.IdleAge = 0.f;
		Motion.IdleLookYaw = LookYaw;
		Motion.bHasFacing = true;
	}
	else if (Motion.Transition.IsNone())
	{
		Motion.IdleAge += DeltaTime;
		const float Turn = FMath::FindDeltaAngleDegrees(Motion.IdleLookYaw, LookYaw);
		const TCHAR* Stance = bCrouched ? TEXT("Crouch") : TEXT("Stand");
		if (FMath::Abs(Turn) > 42.f)
		{
			const int32 Step = FMath::Clamp(FMath::RoundToInt(FMath::Abs(Turn) / 45.f), 1, 4);
			StartTransition(FString::Printf(TEXT("%sTurn%d%s"), Stance, Step * 45, Turn < 0.f ? TEXT("Left") : TEXT("Right")), .26f + Step * .11f);
			Motion.IdleLookYaw = LookYaw;
			Motion.IdleAge = 0.f;
		}
		else if (Motion.IdleAge >= 7.5f)
		{
			Motion.IdleVariant = Motion.IdleVariant % (bCrouched ? 5 : 6) + 1;
			const FString IdleBreak = FString::Printf(TEXT("%sIdleBreak%d"), Stance, Motion.IdleVariant);
			const float SourceLength = Animation->GetClipLength(GetFirearmMotion(IdleBreak));
			StartTransition(IdleBreak, FMath::Clamp(SourceLength, 1.f, 5.f));
			Motion.IdleAge = 0.f;
		}
	}

	const bool bTransition = !Motion.Transition.IsNone();
	FName Clip = Motion.Transition;
	if (!bTransition)
	{
		Clip = bMoving && Gait == Sprint ? GetFirearmMotion(FString(TEXT("Sprint")) + DirectionNames[Direction])
			: GetFirearmGait(Direction, bMoving, bRunning, bCrouched);
		if (Animation->GetClipLength(Clip) <= 0.f) Clip = GetFirearmGait(Direction, bMoving, bRunning, bCrouched);
		if (!bAim) Clip = ResolveGameplayAnimation(Clip);
	}
	if (Animation->GetActiveRiderAnimation() != Clip)
	{
		const float Rate = bTransition ? FMath::Clamp(Animation->GetClipLength(Clip) / Motion.TransitionDuration, .8f, 3.5f) : 1.f;
		if (Motion.StopDistance <= 0.f || !Animation->PlayGroundStop(Clip, Motion.StopDistance))
		{
			Motion.StopDistance = 0.f;
			if (!Animation->PlayRiderAnimation(Clip, !bTransition, Rate, !bTransition, true)) return false;
		}
	}
	if (bTransition && Motion.StopDistance > 2.f)
	{
		const float Travel = FVector::DotProduct(Rider->GetActorLocation() - Motion.StopOrigin, Motion.StopDirection);
		Motion.BrakingTravel = FMath::Max(Motion.BrakingTravel, Travel);
		const float SpeedAlong = FMath::Max(0.f, static_cast<float>(FVector::DotProduct(Movement->Velocity, Motion.StopDirection)));
		const float Remaining = SpeedAlong <= 15.f ? 0.f : FMath::Max(0.f, Motion.StopDistance - Motion.BrakingTravel);
		Animation->UpdateGroundStopRate(Clip, Remaining, SpeedAlong, DeltaTime);
	}
	const float Speed = bAim ? (bCrouched ? 128.f : 165.f) : bCrouched ? 145.f : Gait == Sprint ? 710.f : Gait == Run ? 485.f : 275.f;
	SetParagonMovement(Speed, bMoving || bAim || bTransition, LookYaw, DeltaTime);
	LocomotionClip = Clip;
	if (!bTransition && bMoving) Animation->UpdateGroundLoopRate(Clip, DeltaTime);
	Motion.bWasMoving = bMoving;
	Motion.bWasAiming = bAim;
	Motion.Direction = Direction;
	if (bMoving) Motion.Gait = Gait;
	return true;
}
