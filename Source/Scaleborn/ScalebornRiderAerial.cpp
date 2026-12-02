#include "ScalebornPlayerController.h"

#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "ScalebornDragonActionComponent.h"
#include "ScalebornRiderActionComponent.h"
#include "ScalebornRiderAnimationComponent.h"

namespace
{
	constexpr float LandingRollWindow = 0.30f;
	constexpr float LowHoverHeight = 460.f;
	constexpr float LowHoverSpeed = 350.f;
	constexpr float CatchRange = 6500.f;
}

bool AScalebornPlayerController::IsRiderAerialDismount() const
{
	return AerialLaunch != EAerialLaunch::None && GetPawn() && GetPawn() == Rider;
}

bool AScalebornPlayerController::IsAerialLandingRollBuffered() const
{
	return IsRiderAerialDismount() && GetWorld()->GetTimeSeconds() <= LandingRollUntil;
}

bool AScalebornPlayerController::IsLowHoverDismount() const
{
	return AerialLaunch == EAerialLaunch::LowHover;
}

void AScalebornPlayerController::BeginAerialDismount(ACharacter& RiderCharacter, ACharacter& Dragon, bool bKnockedOff,
	const FScalebornDismountMomentum* Momentum)
{
	UCharacterMovementComponent* Move = RiderCharacter.GetCharacterMovement();
	if (!Move->IsFalling())
	{
		return;
	}

	AerialDragon = &Dragon;
	AerialStart = GetWorld()->GetTimeSeconds();
	bBracedForLanding = false;
	UCapsuleComponent* RiderCapsule = RiderCharacter.GetCapsuleComponent();
	UCapsuleComponent* DragonCapsule = Dragon.GetCapsuleComponent();
	bRiderIgnoredDragon = RiderCapsule->GetMoveIgnoreActors().Contains(&Dragon);
	bDragonIgnoredRider = DragonCapsule->GetMoveIgnoreActors().Contains(&RiderCharacter);
	RiderCapsule->IgnoreActorWhenMoving(&Dragon, true);
	DragonCapsule->IgnoreActorWhenMoving(&RiderCharacter, true);

	const FVector Origin = RiderCharacter.GetActorLocation();
	FCollisionQueryParams Query(SCENE_QUERY_STAT(ScalebornLowDismount), false, &RiderCharacter);
	Query.AddIgnoredActor(&Dragon);
	FHitResult Floor;
	const bool bLowHover = Dragon.GetVelocity().SizeSquared() < FMath::Square(LowHoverSpeed)
		&& GetWorld()->SweepSingleByProfile(Floor, Origin, Origin - FVector::UpVector * LowHoverHeight,
			RiderCapsule->GetComponentQuat(), RiderCapsule->GetCollisionProfileName(), RiderCapsule->GetCollisionShape(-1.f), Query)
		&& Move->IsWalkable(Floor);
	AerialLaunch = bKnockedOff ? EAerialLaunch::KnockedOff : bLowHover ? EAerialLaunch::LowHover : EAerialLaunch::Flight;
	PreviousAirControl = Move->AirControl;
	PreviousAirSpeed = Move->MaxWalkSpeed;
	Move->AirControl = bLowHover ? 0.65f : 0.85f;
	if (Momentum)
	{
		Move->Velocity = Momentum->ReleaseVelocity;
		DismountFallVelocity = Momentum->FallVelocity * FVector(1, 1, 0);
	}
	else if (!bKnockedOff)
	{
		const FVector Outward = (Origin - Dragon.GetActorLocation()).GetSafeNormal2D();
		const FVector Carry = Dragon.GetVelocity() * (bLowHover ? 0.35f : 0.7f);
		Move->Velocity = Carry + Outward * (bLowHover ? 140.f : 260.f);
		Move->Velocity.Z = FMath::Clamp(Move->Velocity.Z, -750.0, 300.0) + (bLowHover ? 0.f : 100.f);
	}
	else
	{
		Move->AirControl = 0.22f;
	}
	Move->MaxWalkSpeed = FMath::Max(PreviousAirSpeed, static_cast<float>(Move->Velocity.Size2D()));
}

void AScalebornPlayerController::EndAerialDismount()
{
	if (AerialLaunch == EAerialLaunch::None)
	{
		return;
	}
	ACharacter* Dragon = AerialDragon.Get();
	if (ACharacter* RiderCharacter = Cast<ACharacter>(Rider))
	{
		UCharacterMovementComponent* Move = RiderCharacter->GetCharacterMovement();
		Move->AirControl = PreviousAirControl;
		Move->MaxWalkSpeed = PreviousAirSpeed;
		if (Dragon)
		{
			RiderCharacter->GetCapsuleComponent()->IgnoreActorWhenMoving(Dragon, bRiderIgnoredDragon);
			Dragon->GetCapsuleComponent()->IgnoreActorWhenMoving(RiderCharacter, bDragonIgnoredRider);
		}
		if (UScalebornRiderAnimationComponent* Animation = GetRiderAnimation())
		{
			Animation->EndAerialTrick();
		}
	}
	if (Dragon && bCatchRequested)
	{
		Dragon->GetCharacterMovement()->bRunPhysicsWithNoController = bPreviousDragonAirPhysics;
		if (GetPawn() != Dragon && !bPreviousDragonAirPhysics)
		{
			Dragon->GetCharacterMovement()->StopMovementImmediately();
		}
	}
	AerialDragon.Reset();
	AerialLaunch = EAerialLaunch::None;
	DismountFallVelocity.Reset();
	bCatchRequested = false;
	bLandingRollWindow = false;
	LandingRollUntil = -1.0;
}

void AScalebornPlayerController::KnockRiderOff(ACharacter& Dragon, const FVector& AwayFromHit)
{
	UScalebornRiderAnimationComponent* Animation = GetRiderAnimation();
	ACharacter* RiderCharacter = Cast<ACharacter>(Rider);
	const UScalebornRiderActionComponent* RiderActions = GetRiderActions();
	if (GetPawn() == &Dragon && bSwitchingRide && Animation)
	{
		const auto* DragonActions = Dragon.FindComponentByClass<UScalebornDragonActionComponent>();
		if (DragonActions && DragonActions->IsDowned()) Animation->InterruptRideForDefeat();
	}
	if (GetPawn() != &Dragon || bSwitchingRide || !RiderCharacter || (RiderActions && RiderActions->IsDefeated())
		|| !Animation || !Animation->ReleaseFromSaddle())
	{
		return;
	}
	if (UScalebornRiderActionComponent* Actions = GetRiderActions())
	{
		Actions->ResetActions();
	}
	const FVector Away = AwayFromHit.GetSafeNormal2D();
	const FVector Facing = Dragon.GetActorForwardVector().GetSafeNormal2D();
	const double Direction = FVector::DotProduct(Facing, Away);
	const FName Reaction = Direction >= 0.55 ? FName(TEXT("Fab/Paragon/KnockOffFront"))
		: Direction <= -0.55 ? FName(TEXT("Fab/Paragon/KnockOffBack")) : FName(TEXT("Fab/Paragon/KnockOffUp"));
	const float Lift = FMath::Abs(Direction) < 0.55 ? 230.f : 115.f;
	const FVector LaunchVelocity = Dragon.GetVelocity() * 0.5f + Away * 570.f + FVector::UpVector * Lift;
	RiderCharacter->SetActorRotation(Facing.Rotation());
	SwitchTo(RiderCharacter);
	UCharacterMovementComponent* Move = RiderCharacter->GetCharacterMovement();
	Move->SetMovementMode(MOVE_Falling);
	Move->Velocity = LaunchVelocity;
	BeginAerialDismount(*RiderCharacter, Dragon, true);
	const float Length = Animation->GetClipLength(Reaction);
	if (Length <= 0.f || !Animation->PlayCombatAnimation(Reaction, Length / 0.42f, true))
	{
		Animation->BeginAerialTrick(FVector::ForwardVector, 0.46f);
	}
}

void AScalebornPlayerController::OnRiderAerialFlourish()
{
	UScalebornRiderActionComponent* Actions = GetRiderActions();
	UScalebornRiderAnimationComponent* Animation = GetRiderAnimation();
	if (IsRiderAerialDismount() && Actions && Animation && Actions->CanStartAerialTrick()
		&& !WillLandWithin(*CastChecked<ACharacter>(GetPawn()), 0.95f))
	{
		Animation->BeginAerialFlourish();
	}
}

bool AScalebornPlayerController::WillLandWithin(const ACharacter& RiderCharacter, float Seconds) const
{
	const UCharacterMovementComponent* Move = RiderCharacter.GetCharacterMovement();
	if (Move->Velocity.Z >= 0.f)
	{
		return false;
	}
	const UCapsuleComponent* Capsule = RiderCharacter.GetCapsuleComponent();
	const FVector Origin = RiderCharacter.GetActorLocation();
	const FVector End = Origin + Move->Velocity * Seconds + FVector::UpVector * (0.5f * Move->GetGravityZ() * FMath::Square(Seconds));
	FCollisionQueryParams Query(SCENE_QUERY_STAT(ScalebornAerialLanding), false, &RiderCharacter);
	Query.AddIgnoredActor(AerialDragon.Get());
	FHitResult Hit;
	return GetWorld()->SweepSingleByProfile(Hit, Origin, End, Capsule->GetComponentQuat(),
		Capsule->GetCollisionProfileName(), Capsule->GetCollisionShape(-1.f), Query) && Move->IsWalkable(Hit);
}

bool AScalebornPlayerController::TryAerialRoll()
{
	if (!IsRiderAerialDismount())
	{
		return false;
	}
	ACharacter& RiderCharacter = *CastChecked<ACharacter>(GetPawn());
	UScalebornRiderActionComponent* Actions = GetRiderActions();
	if (!Actions || Actions->IsDiveAttacking())
	{
		return true;
	}
	if (WillLandWithin(RiderCharacter, LandingRollWindow))
	{
		LandingRollUntil = GetWorld()->GetTimeSeconds() + LandingRollWindow + 0.07f;
		return true;
	}
	UScalebornRiderAnimationComponent* Animation = GetRiderAnimation();
	const double Side = GetRiderMovementInput().X < -0.2 ? -1.0 : 1.0;
	if (Animation && Actions->CanStartAerialTrick()
		&& Animation->BeginAerialTrick(FVector::ForwardVector * Side, AerialLaunch == EAerialLaunch::LowHover ? 0.40f : 0.54f))
	{
		const FVector Right = FRotationMatrix(FRotator(0.f, GetControlRotation().Yaw, 0.f)).GetUnitAxis(EAxis::Y);
		UCharacterMovementComponent* Move = RiderCharacter.GetCharacterMovement();
		const double MaxSpeed = FMath::Max(static_cast<double>(Move->MaxWalkSpeed), Move->Velocity.Size2D());
		const FVector Horizontal = (Move->Velocity * FVector(1, 1, 0) + Right * Side * 220.f).GetClampedToMaxSize(MaxSpeed);
		Move->Velocity = FVector(Horizontal.X, Horizontal.Y, Move->Velocity.Z);
	}
	return true;
}

bool AScalebornPlayerController::TryAerialFlip()
{
	if (!IsRiderAerialDismount())
	{
		return false;
	}
	UScalebornRiderAnimationComponent* Animation = GetRiderAnimation();
	UScalebornRiderActionComponent* Actions = GetRiderActions();
	const float Duration = AerialLaunch == EAerialLaunch::LowHover ? 0.48f : 0.64f;
	if (Animation && Actions && Actions->CanStartAerialTrick() && !WillLandWithin(*CastChecked<ACharacter>(GetPawn()), Duration * 0.8f))
	{
		const double Direction = GetRiderMovementInput().Y < -0.25 ? -1.0 : 1.0;
		Animation->BeginAerialTrick(FVector::RightVector * Direction, Duration);
	}
	return true;
}

void AScalebornPlayerController::UpdateDragonCatch(ACharacter& RiderCharacter, float DeltaTime)
{
	ACharacter* Dragon = AerialDragon.Get();
	UScalebornRiderAnimationComponent* Animation = GetRiderAnimation();
	FTransform Saddle;
	if (!Dragon || Dragon->GetController() || !Dragon->GetCharacterMovement()->IsFlying()
		|| !Animation || !Animation->TryGetSaddleTransform(*Dragon, Saddle))
	{
		return;
	}
	const UScalebornDragonActionComponent* DragonActions = Dragon->FindComponentByClass<UScalebornDragonActionComponent>();
	const FVector Offset = RiderCharacter.GetActorLocation() - Saddle.GetLocation();
	if ((DragonActions && DragonActions->IsDowned()) || Offset.SizeSquared() > FMath::Square(CatchRange))
	{
		return;
	}
	const float SinceLaunch = GetWorld()->GetTimeSeconds() - AerialStart;
	const FVector RiderVelocity = RiderCharacter.GetVelocity();
	UCharacterMovementComponent* DragonMove = Dragon->GetCharacterMovement();
	const FVector RelativeVelocity = RiderVelocity - DragonMove->Velocity;
	const FVector NextOffset = Offset + RelativeVelocity * DeltaTime;
	const float CatchHeight = bCatchRequested ? 125.f : 55.f;
	const float Reach = bCatchRequested ? 150.f : 92.f;
	if (SinceLaunch >= 0.42f && RelativeVelocity.Z < 30.f && Offset.Z >= -32.f && NextOffset.Z <= CatchHeight
		&& FMath::Min(Offset.SizeSquared2D(), NextOffset.SizeSquared2D()) < FMath::Square(Reach))
	{
		FCollisionQueryParams Query(SCENE_QUERY_STAT(ScalebornDragonCatch), false, &RiderCharacter);
		Query.AddIgnoredActor(Dragon);
		FHitResult Obstacle;
		if (!GetWorld()->LineTraceSingleByObjectType(Obstacle, RiderCharacter.GetActorLocation(), Saddle.GetLocation(),
			FCollisionObjectQueryParams(ECC_WorldStatic), Query) && Animation->CatchSaddle(*Dragon))
		{
			if (UScalebornRiderActionComponent* Actions = GetRiderActions())
			{
				Actions->ResetActions();
			}
			DragonMove->Velocity.Z = FMath::Max(DragonMove->Velocity.Z, -180.0);
			SetControlRotation(Dragon->GetActorRotation());
			SwitchTo(Dragon);
			EndAerialDismount();
			return;
		}
	}
	if (bCatchRequested)
	{
		// Intercept below the predicted path so Scarlett comes down onto the saddle.
		const double Lead = FMath::Clamp(Offset.Size2D() / 2200.0, 0.16, 0.65);
		const FVector Intercept = Offset + RiderVelocity * Lead - FVector::UpVector * (80.0 + 350.0 * Lead * Lead);
		FVector Desired = (Intercept * FVector(1, 1, 0) * 3.5 + RiderVelocity * FVector(0.60, 0.60, 0)).GetClampedToMaxSize2D(2400.f);
		const double DescentSpeed = FMath::Min(RiderVelocity.Z, 0.0) * 0.65;
		Desired.Z = FMath::Clamp(Intercept.Z * 2.8 + DescentSpeed, -1650.0, 1050.0);
		DragonMove->Velocity = FMath::VInterpTo(DragonMove->Velocity, Desired, DeltaTime, 5.5f);
	}
}

void AScalebornPlayerController::PlayerTick(float DeltaTime)
{
	Super::PlayerTick(DeltaTime);
	InitializeInventoryProgress();
	TickGamepad(DeltaTime);
	if (!IsRiderAerialDismount())
	{
		EndAerialDismount();
		return;
	}
	ACharacter& RiderCharacter = *CastChecked<ACharacter>(GetPawn());
	if (!RiderCharacter.GetCharacterMovement()->IsFalling())
	{
		EndAerialDismount();
		return;
	}
	if (DismountFallVelocity)
	{
		// Ease the authored push into its outboard fall direction without changing gravity or taking over the stick.
		const float Elapsed = GetWorld()->GetTimeSeconds() - AerialStart;
		if (Elapsed >= 0.58f)
		{
			DismountFallVelocity.Reset();
		}
		else
		{
			const float Weight = FMath::SmoothStep(0.f, 0.14f, Elapsed) * (1.f - FMath::SmoothStep(0.38f, 0.58f, Elapsed));
			const double Steering = FMath::Clamp(GetRiderMovementInput().Size(), 0.0, 1.0);
			const double Alpha = FMath::Clamp(6.0 * DeltaTime * Weight * (1.0 - Steering), 0.0, 1.0);
			FVector& Velocity = RiderCharacter.GetCharacterMovement()->Velocity;
			Velocity += (DismountFallVelocity.GetValue() - Velocity * FVector(1, 1, 0)) * Alpha;
		}
	}
	if (AerialLaunch == EAerialLaunch::KnockedOff && GetWorld()->GetTimeSeconds() - AerialStart >= 0.46f)
	{
		RiderCharacter.GetCharacterMovement()->AirControl = 0.78f;
	}
	const UScalebornRiderActionComponent* Actions = GetRiderActions();
	bLandingRollWindow = Actions && !Actions->IsDiveAttacking() && WillLandWithin(RiderCharacter, LandingRollWindow);
	if (bLandingRollWindow && !IsLowHoverDismount() && !bBracedForLanding && !IsAerialLandingRollBuffered()
		&& RiderCharacter.GetVelocity().Z < -750.0 && WillLandWithin(RiderCharacter, 0.16f))
	{
		if (UScalebornRiderAnimationComponent* Animation = GetRiderAnimation(); Animation && Actions->CanStartAerialTrick())
		{
			bBracedForLanding = Animation->PlayLandingBrace();
		}
	}
	UpdateDragonCatch(RiderCharacter, DeltaTime);
}

void AScalebornPlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (bProgressDirty) SaveOathProgress();
	ClosePauseMenu();
	CloseRiderAnimationBrowser();
	ClearFabRiderInput();
	ClearStorm();
	EndAerialDismount();
	Super::EndPlay(EndPlayReason);
}

FString AScalebornPlayerController::GetAerialPrompt() const
{
	if (!IsRiderAerialDismount())
	{
		return {};
	}
	if (IsAerialLandingRollBuffered())
	{
		return TEXT("Landing roll ready");
	}
	if (bLandingRollWindow)
	{
		return TEXT("Roll on landing   Q / B");
	}
	if (bCatchRequested)
	{
		return TEXT("Dragon incoming");
	}
	const ACharacter* Dragon = AerialDragon.Get();
	const UScalebornDragonActionComponent* Actions = Dragon ? Dragon->FindComponentByClass<UScalebornDragonActionComponent>() : nullptr;
	return Dragon && Dragon->GetCharacterMovement()->IsFlying() && (!Actions || !Actions->IsDowned())
		? TEXT("Air roll   Q / B     Flip   Space / A     Dive   C     Call dragon   E / Y")
		: TEXT("Air roll   Q / B     Flip   Space / A     Dive   C");
}
