#include "ScalebornRiderActionComponent.h"

#include "Components/CapsuleComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "ScalebornRiderAnimationComponent.h"
#include "ScalebornRiderInteractable.h"

void UScalebornRiderActionComponent::PlayCropAnimation(FName Preferred, FName Fallback, const FVector& At, float Duration)
{
	if (!CanUseActions() || !IsOnFoot() || IsCrawling() || CombatAction != ECombatAction::None
		|| FishingPhase != EScalebornFishingPhase::Idle || IsPushingWheelbarrow() || CarriedCrate.IsValid()) return;
	const FName Clip = PreferRiderClip(Preferred, Fallback);
	const float Length = Animation->GetClipLength(ResolveGameplayAnimation(Clip));
	if (Length <= 0.f || !StartTechnique(ETechniqueAction::Emote, *Clip.ToString(), FMath::Max(1.f, Length / Duration), false)) return;
	const FVector Toward = (At - Rider->GetActorLocation()).GetSafeNormal2D();
	if (!Toward.IsNearlyZero()) Rider->SetActorRotation(Toward.Rotation());
}

bool UScalebornRiderActionComponent::BeginWheelbarrow(AScalebornRiderInteractable& Barrow)
{
	const FRotator Facing = Barrow.GetActorRotation();
	const FVector Approach = Rider->GetActorLocation();
	const FVector Behind = Barrow.GetActorLocation() - Facing.Vector() * 111.0;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(ScalebornGrabBarrow), false, Rider);
	Query.AddIgnoredActor(&Barrow);
	FHitResult Ground;
	bool bAligned = false;
	if (GetWorld()->LineTraceSingleByObjectType(Ground, Behind + FVector::UpVector * 110.0, Behind - FVector::UpVector * 110.0,
		FCollisionObjectQueryParams(ECC_WorldStatic), Query))
	{
		const double HalfHeight = Rider->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		const FVector Handle = Ground.ImpactPoint + FVector::UpVector * (HalfHeight + 2.4);
		if (TraversalCapsuleFits(Handle) && TraversalPathClear(Approach, Handle))
		{
			Rider->SetActorLocationAndRotation(Handle, Facing, true);
			bAligned = true;
		}
	}
	if (!bAligned)
	{
		const FVector FromBarrow = Approach - Barrow.GetActorLocation();
		if (FVector::DistSquared2D(Approach, Behind) > FMath::Square(55.0)
			|| FVector::DotProduct(FromBarrow.GetSafeNormal2D(), -Facing.Vector()) < 0.87)
		{
			ShowMessage(TEXT("Approach the wheelbarrow handles"));
			return true;
		}
		Rider->SetActorRotation(Facing);
	}
	BarrowHandleDistance = FMath::Clamp(FVector::Dist2D(Rider->GetActorLocation(), Barrow.GetActorLocation()), 93.0, 150.0);
	Rider->GetCharacterMovement()->StopMovementImmediately();
	PushedBarrow = &Barrow;
	PreviousBarrowPusherSpot = Rider->GetActorLocation();
	Barrow.SetBarrowPusher(Rider);
	return true;
}

void UScalebornRiderActionComponent::ReleaseWheelbarrow()
{
	if (AScalebornRiderInteractable* Barrow = PushedBarrow.Get()) Barrow->SetBarrowPusher(nullptr);
	PushedBarrow.Reset();
	BarrowTurn = 0.f;
	bParkBarrowAfterDump = false;
}

bool UScalebornRiderActionComponent::BeginWheelbarrowDump()
{
	AScalebornRiderInteractable* Barrow = PushedBarrow.Get();
	if (!Barrow || !Barrow->IsWheelbarrowLoaded() || CombatAction != ECombatAction::None || !IsOnFoot()) return false;
	const FName Clip = ResolveGameplayAnimation(TEXT("Mixamo/Farming/Wheelbarrow_Dump"));
	if (!BeginCombat(ECombatAction::Technique, Clip, false, 1.f, true)) return false;
	InteractionTarget = Barrow;
	TechniqueAction = ETechniqueAction::WorldUse;
	TechniqueStage = 0;
	Rider->GetCharacterMovement()->StopMovementImmediately();
	LockMovement();
	return true;
}

FName UScalebornRiderActionComponent::UpdateWheelbarrowPose(float DeltaTime, bool bMoving, const FVector& Input)
{
	AScalebornRiderInteractable* Barrow = PushedBarrow.Get();
	if (!Barrow) return NAME_None;
	if (FVector::DistSquared(Rider->GetActorLocation(), PreviousBarrowPusherSpot) > FMath::Square(250.0))
	{
		ReleaseWheelbarrow();
		return NAME_None;
	}
	const float Before = Barrow->GetActorRotation().Yaw;
	const float Yaw = bMoving ? FMath::FixedTurn(Before, Input.Rotation().Yaw, 160.f * DeltaTime) : Before;
	const FRotator Facing(0, Yaw, 0);
	FVector Desired = Rider->GetActorLocation() + Facing.Vector() * BarrowHandleDistance;
	Desired.Z -= Rider->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	if (!Barrow->MoveBarrow(Desired, Facing, *Rider))
	{
		Rider->SetActorLocation(PreviousBarrowPusherSpot, true);
		Rider->GetCharacterMovement()->StopMovementImmediately();
		bMoving = false;
	}
	else
	{
		Rider->SetActorRotation(Facing);
		PreviousBarrowPusherSpot = Rider->GetActorLocation();
	}
	BarrowTurn = FMath::FInterpTo(BarrowTurn, FMath::FindDeltaAngleDegrees(Before, Yaw) / FMath::Max(DeltaTime, .01f),
		DeltaTime, 9.f);
	const FName Clip(!bMoving ? TEXT("Mixamo/Farming/Wheelbarrow_Idle") : BarrowTurn < -35.f
		? TEXT("Mixamo/Farming/Wheelbarrow_Walk_Turn") : BarrowTurn > 35.f
		? TEXT("Mixamo/Farming/Wheelbarrow_Walk_Turn_2") : TEXT("Mixamo/Farming/Wheelbarrow_Walk"));
	return ResolveGameplayAnimation(Clip);
}
