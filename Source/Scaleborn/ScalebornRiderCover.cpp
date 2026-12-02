#include "ScalebornRiderActionComponent.h"

#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "ScalebornPlayerController.h"
#include "ScalebornRiderAnimationComponent.h"

namespace
{
	const FName StandingIdle(TEXT("Mixamo/Cover/Cover_Idle"));
	const FName WallLean(TEXT("Mixamo/Posture/Leaning_On_A_Wall"));
	const FName Duck(TEXT("Mixamo/Cover/Ducking"));
	const FName DuckHold(TEXT("Mixamo/Cover/Duck_Hold"));
	constexpr int32 CoverLoop = 0;
	constexpr int32 CoverDuck = 1;
	constexpr int32 CoverCross = 2;
	constexpr int32 CoverExit = 3;
}

bool UScalebornRiderActionComponent::FindCoverSurface(FHitResult& Hit) const
{
	if (!CanUseActions() || !Rider->GetController() || !IsOnFoot() || IsCrawling()
		|| CombatAction != ECombatAction::None || FishingPhase != EScalebornFishingPhase::Idle
		|| PreferRiderClip(StandingIdle).IsNone()) return false;

	const FVector Focus = FRotator(0, Rider->GetController()->GetControlRotation().Yaw, 0).Vector();
	const FVector Start = Rider->GetActorLocation() + FVector::UpVector * (bSneakHeld ? -28.0 : 25.0);
	const FCollisionQueryParams Query(SCENE_QUERY_STAT(ScalebornCover), false, Rider);
	return GetWorld()->LineTraceSingleByObjectType(Hit, Start, Start + Focus * 152.f,
		FCollisionObjectQueryParams(ECC_WorldStatic), Query)
		&& FMath::Abs(Hit.ImpactNormal.Z) < .27 && FVector::DotProduct(Focus, Hit.ImpactNormal) < -.55;
}

bool UScalebornRiderActionComponent::TryCover()
{
	if (TechniqueAction == ETechniqueAction::Cover)
	{
		if (TechniqueStage == CoverExit) return true;
		const FName Leave = ResolveGameplayAnimation(TEXT("Mixamo/Cover/Cover_To_Stand"));
		if (BeginCombat(ECombatAction::Technique, Leave, false, 1.6f, true)) TechniqueStage = CoverExit;
		else FinishTechnique();
		return true;
	}

	FHitResult Wall;
	if (!FindCoverSurface(Wall)) return false;
	const FVector Away = Wall.ImpactNormal.GetSafeNormal2D();
	const FVector At = Rider->GetActorLocation();
	FVector Anchor = Wall.ImpactPoint + Away * (Rider->GetCapsuleComponent()->GetScaledCapsuleRadius() + 12.f);
	Anchor.Z = At.Z;
	if (!TraversalCapsuleFits(Anchor) || !TraversalPathClear(At, Anchor)) return false;
	const FName Clip = bSneakHeld ? PreferRiderClip(Duck, StandingIdle) : StandingIdle;
	if (!BeginCombat(ECombatAction::Technique, Clip, Clip == StandingIdle, Clip == Duck ? 2.f : 1.f, true)) return false;
	TechniqueAction = ETechniqueAction::Cover;
	TechniqueStage = Clip == Duck ? CoverDuck : CoverLoop;
	CoverNormal = Away;
	CoverWall = Wall.GetComponent();
	Rider->GetCharacterMovement()->StopMovementImmediately();
	Rider->SetActorLocationAndRotation(Anchor, Away.Rotation(), true);
	LockMovement();
	return true;
}

void UScalebornRiderActionComponent::TickFieldCover(float DeltaTime, float Progress)
{
	auto* Controller = Cast<AScalebornPlayerController>(Rider->GetController());
	if (!CoverWall.IsValid() || !Controller || !IsOnFoot())
	{
		FinishTechnique();
		return;
	}
	if (TechniqueStage == CoverExit)
	{
		if (Progress >= 1.f) FinishTechnique();
		return;
	}
	if (TechniqueStage == CoverDuck && Progress < 1.f) return;
	if (TechniqueStage == CoverCross)
	{
		FHitResult Hit;
		Rider->SetActorLocation(FMath::Lerp(TechniqueOrigin, TechniqueTarget, FMath::SmoothStep(0.f, 1.f, Progress)), true, &Hit);
		if (!Hit.bBlockingHit && Progress < 1.f) return;
		if (Hit.bBlockingHit)
		{
			FinishTechnique();
			return;
		}
	}
	TechniqueStage = CoverLoop;

	const FVector2D Input = Controller->GetRiderMovementInput();
	const FVector At = Rider->GetActorLocation();
	const FVector Side = FVector::CrossProduct(FVector::UpVector, CoverNormal);
	const FRotator CameraYaw(0.f, Controller->GetControlRotation().Yaw, 0.f);
	const double Lateral = Input.X * (FVector::DotProduct(Side, FRotationMatrix(CameraYaw).GetUnitAxis(EAxis::Y)) < 0.0 ? -1.0 : 1.0);
	const FCollisionObjectQueryParams Static(ECC_WorldStatic);
	const FCollisionQueryParams Query(SCENE_QUERY_STAT(ScalebornAdvanceAlongCover), false, Rider);
	const auto HasWall = [&](const FVector& Point)
	{
		FHitResult Wall;
		const FVector Eye = Point + FVector::UpVector * (bSneakHeld ? -28.f : 25.f);
		return GetWorld()->LineTraceSingleByObjectType(Wall, Eye, Eye - CoverNormal * 85.f, Static, Query)
			&& FVector::DotProduct(Wall.ImpactNormal, CoverNormal) > .90;
	};
	const auto HasFloor = [&](const FVector& Point)
	{
		const double HalfHeight = Rider->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		FHitResult Floor;
		return GetWorld()->LineTraceSingleByObjectType(Floor, Point, Point - FVector::UpVector * (HalfHeight + 24.0), Static, Query)
			&& Rider->GetCharacterMovement()->IsWalkable(Floor);
	};

	FName Clip = bSneakHeld ? PreferRiderClip(DuckHold, StandingIdle) : StandingIdle;
	if (!bSneakHeld && !bFirearmAimHeld && EquippedWeapon == EScalebornRiderWeapon::None && !HasDrawnBlades())
	{
		Clip = PreferRiderClip(WallLean, Clip);
	}
	bool bLoop = true;
	if (Input.Y < -.55)
	{
		TryCover();
		return;
	}
	if (FMath::Abs(Lateral) > .24)
	{
		const FVector Step = Side * Lateral * (bSneakHeld ? 100.f : 130.f) * FMath::Min(DeltaTime, .04f);
		const bool bCanSlide = HasWall(At + Step) && HasFloor(At + Step);
		FHitResult Blocked;
		if (bCanSlide) Rider->AddActorWorldOffset(Step, true, &Blocked);
		if (bCanSlide && !Blocked.bBlockingHit)
		{
			const bool bLeft = Lateral < 0.0;
			Clip = bSneakHeld ? FName(bLeft ? TEXT("Mixamo/Cover/Crouched_Sneaking_Left") : TEXT("Mixamo/Cover/Crouched_Sneaking_Right"))
				: FName(bLeft ? TEXT("Mixamo/Cover/Left_Cover_Sneak_1") : TEXT("Mixamo/Cover/Right_Cover_Sneak"));
		}
		else if (Lateral < -.55)
		{
			const FVector Across = At - Side * 205.f;
			const FName Crossing(bSneakHeld ? TEXT("Mixamo/Cover/Crouch_Cover_To_Cover") : TEXT("Mixamo/Cover/Standing_Cover_To_Cover"));
			if (HasWall(Across) && HasFloor(Across) && HasFloor((At + Across) * .5)
				&& TraversalPathClear(At, Across) && BeginCombat(ECombatAction::Technique, Crossing, false, 1.25f, true))
			{
				TechniqueStage = CoverCross;
				TechniqueOrigin = At;
				TechniqueTarget = Across;
				return;
			}
		}
	}
	else if (bFirearmAimHeld || Input.Y > .35)
	{
		Clip = bFirearmAimHeld ? FName(TEXT("Mixamo/Cover/Female_Peek_And_Aim")) : FName(TEXT("Mixamo/Cover/Stand_Cover_To_Look"));
		bLoop = false;
	}
	Clip = PreferRiderClip(ResolveGameplayAnimation(Clip), StandingIdle);
	if (ActionClip != Clip && !BeginCombat(ECombatAction::Technique, Clip, bLoop, 1.2f, true)) FinishTechnique();
}
