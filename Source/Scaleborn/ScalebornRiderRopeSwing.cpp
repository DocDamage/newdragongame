#include "ScalebornRiderActionComponent.h"

#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "ScalebornPlayerController.h"
#include "ScalebornRiderAnimationComponent.h"
#include "ScalebornSwingRope.h"

namespace
{
	const FName RopeReach(TEXT("Traversal/RopeReach"));
	const FName RopeHang(TEXT("Traversal/RopeHang"));
	const FName RopeJump(TEXT("Traversal/RopeJump"));
	constexpr double HandHeight = 193.0;
	constexpr double HandForward = 28.0;
	constexpr float RopeReachTime = 0.24f;

	FVector SwingPosition(const AScalebornSwingRope& Rope, const FVector& Direction, double Angle, double HalfHeight)
	{
		return Rope.GetActorLocation() + Direction * (FMath::Sin(Angle) * Rope.GetRopeLength() - HandForward)
			- FVector::UpVector * (FMath::Cos(Angle) * Rope.GetRopeLength() + HandHeight - HalfHeight);
	}
}

AScalebornSwingRope* UScalebornRiderActionComponent::FindSwingRope() const
{
	if (GetWorld()->GetTimeSeconds() < SwingRegrabTime)
	{
		return nullptr;
	}
	const FVector ChestLocation = Rider->GetActorLocation() + FVector(0, 0, 63);
	const FVector Forward = FRotator(0, Rider->GetController()->GetControlRotation().Yaw, 0).Vector();
	AScalebornSwingRope* Best = nullptr;
	double BestDistance = FMath::Square(150.0);
	const FCollisionQueryParams Query(SCENE_QUERY_STAT(ScarlettRopeGrab), false, Rider);
	for (TActorIterator<AScalebornSwingRope> Rope(GetWorld()); Rope; ++Rope)
	{
		const FVector FromChest = Rope->GetGrip() - ChestLocation;
		const double Distance = FromChest.SizeSquared();
		if (Rope->IsInUse() || Distance >= BestDistance
			|| (FromChest.SizeSquared2D() > FMath::Square(45.0) && FVector::DotProduct(Forward, FromChest.GetSafeNormal2D()) < 0.2))
		{
			continue;
		}
		FHitResult Hit;
		if (!GetWorld()->LineTraceSingleByObjectType(Hit, ChestLocation, Rope->GetGrip(), FCollisionObjectQueryParams(ECC_WorldStatic), Query))
		{
			Best = *Rope;
			BestDistance = Distance;
		}
	}
	return Best;
}

bool UScalebornRiderActionComponent::BeginRopeSwing(AScalebornSwingRope& Rope)
{
	const double Length = Rope.GetRopeLength();
	const FVector Origin = Rider->GetActorLocation();
	const FVector Forward = FRotator(0, Rider->GetController()->GetControlRotation().Yaw, 0).Vector();
	const FVector Axis = Rope.GetActorForwardVector().GetSafeNormal2D();
	const FVector Direction = FVector::DotProduct(Axis, Forward) < 0.0 ? -Axis : Axis;
	const double Along = FVector::DotProduct(Origin - Rope.GetActorLocation(), Direction) + HandForward;
	const double Angle = FMath::Asin(FMath::Clamp(Along / Length, -0.55, 0.55));
	const FVector Target = SwingPosition(Rope, Direction, Angle, Rider->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	const FName Clip = ResolveGameplayAnimation(RopeReach);
	const float Rate = Animation->GetClipLength(Clip) / RopeReachTime;
	if (Axis.IsNearlyZero() || !TraversalCapsuleFits(Target) || !TraversalPathClear(Origin, Target) || Rate <= 0.f || !Rope.Claim(*Rider))
	{
		return false;
	}
	if (!BeginCombat(ECombatAction::Technique, Clip, false, Rate, Clip != RopeReach))
	{
		Rope.Release(*Rider);
		return false;
	}
	if (AScalebornPlayerController* Controller = Cast<AScalebornPlayerController>(Rider->GetController()))
	{
		Controller->EndAerialDismount();
	}
	UCharacterMovementComponent* Movement = Rider->GetCharacterMovement();
	const FVector Tangent = Direction * FMath::Cos(Angle) + FVector::UpVector * FMath::Sin(Angle);
	SwingRope = &Rope;
	SwingDirection = Direction;
	SwingAngle = Angle;
	SwingAngularSpeed = FMath::Clamp(FVector::DotProduct(Movement->Velocity, Tangent) / Length, -2.4, 2.4);
	TechniqueAction = ETechniqueAction::RopeSwing;
	TechniqueStage = 0;
	TechniqueOrigin = Origin;
	bTechniqueFlying = true;
	Movement->StopMovementImmediately();
	Movement->SetMovementMode(MOVE_Flying);
	Rider->SetActorRotation(Direction.Rotation());
	LockMovement();
	return true;
}

void UScalebornRiderActionComponent::TickRopeSwing(float DeltaTime)
{
	AScalebornSwingRope* Rope = SwingRope.Get();
	if (!Rope)
	{
		FinishTechnique();
		return;
	}
	const double HalfHeight = Rider->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	if (TechniqueStage == 0)
	{
		const FVector Target = SwingPosition(*Rope, SwingDirection, SwingAngle, HalfHeight);
		FHitResult Block;
		Rider->SetActorLocation(FMath::Lerp(TechniqueOrigin, Target, FMath::SmoothStep(0.f, RopeReachTime, Elapsed)), true, &Block);
		if (Block.IsValidBlockingHit() || Block.bStartPenetrating)
		{
			ReleaseRopeSwing(false, true);
		}
		else if (Elapsed >= RopeReachTime)
		{
			const FName Clip = ResolveGameplayAnimation(RopeHang);
			if (BeginCombat(ECombatAction::Technique, Clip, true, 0.85f, Clip != RopeHang))
			{
				TechniqueStage = 1;
			}
			else
			{
				FinishTechnique();
			}
		}
		return;
	}

	const AScalebornPlayerController* Controller = Cast<AScalebornPlayerController>(Rider->GetController());
	const double Pump = Controller ? FMath::Clamp(Controller->GetRiderMovementInput().Y, -1.0, 1.0) : 0.0;
	const double Gravity = FMath::Abs(GetWorld()->GetGravityZ());
	const double Length = Rope->GetRopeLength();
	constexpr double MaxArc = 1.22;
	for (double Remaining = FMath::Min(static_cast<double>(DeltaTime), 0.08); Remaining > UE_SMALL_NUMBER;)
	{
		const double Step = FMath::Min(Remaining, 1.0 / 120.0);
		Remaining -= Step;
		// Gravity and player input only accelerate along the circle's tangent.
		const double Acceleration = (Pump * 1250.0 - Gravity * FMath::Sin(SwingAngle)) / Length - 0.19 * SwingAngularSpeed;
		SwingAngularSpeed = FMath::Clamp(SwingAngularSpeed + Acceleration * Step, -3.0, 3.0);
		SwingAngle += SwingAngularSpeed * Step;
		if (FMath::Abs(SwingAngle) > MaxArc)
		{
			SwingAngle = FMath::Clamp(SwingAngle, -MaxArc, MaxArc);
			SwingAngularSpeed *= -0.38;
		}
	}
	FHitResult Block;
	Rider->SetActorLocation(SwingPosition(*Rope, SwingDirection, SwingAngle, HalfHeight), true, &Block);
	if (Block.IsValidBlockingHit() || Block.bStartPenetrating)
	{
		ReleaseRopeSwing(false, true);
	}
}

void UScalebornRiderActionComponent::ReleaseRopeSwing(bool bJump, bool bBlocked)
{
	FVector Velocity = FVector::ZeroVector;
	if (const AScalebornSwingRope* Rope = SwingRope.Get(); Rope && !bBlocked)
	{
		const FVector Tangent = SwingDirection * FMath::Cos(SwingAngle) + FVector::UpVector * FMath::Sin(SwingAngle);
		Velocity = Tangent * (SwingAngularSpeed * Rope->GetRopeLength());
	}
	if (bJump)
	{
		const FVector Forward = Velocity.SizeSquared2D() > FMath::Square(100.0) ? Velocity.GetSafeNormal2D() : SwingDirection;
		Velocity += Forward * 175.0;
		Velocity.Z = FMath::Max(270.0, Velocity.Z + 350.0);
		Rider->SetActorRotation(Forward.Rotation());
	}
	SwingRegrabTime = GetWorld()->GetTimeSeconds() + 0.35;
	FinishTechnique();
	const FName ExitClip = bBlocked ? GetAssignedGameplayAnimation(TEXT("Rope collision"))
		: bJump ? ResolveGameplayAnimation(RopeJump) : NAME_None;
	if (!ExitClip.IsNone())
	{
		Animation->PlayRiderAnimation(ExitClip, false, 1.5f, false, ExitClip != RopeJump);
	}
	Rider->LaunchCharacter(Velocity, true, true);
}

void UScalebornRiderActionComponent::ClearSwingRope()
{
	if (AScalebornSwingRope* Rope = SwingRope.Get())
	{
		Rope->Release(*Rider);
	}
	SwingRope.Reset();
}
