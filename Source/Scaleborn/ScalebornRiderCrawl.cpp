#include "ScalebornRiderActionComponent.h"

#include "Components/CapsuleComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "ScalebornRiderAnimationComponent.h"

namespace
{
	const FName EnterCrawlClip(TEXT("anim_Stand_To_Prone"));
	const FName Exit(TEXT("anim_Prone_To_Stand"));
	const FName Idle(TEXT("anim_Prone_Idle"));
	const FName CrawlStarts[] = { TEXT("anim_Prone_Fwd_Start_L"), TEXT("anim_Prone_Fwd_Start_R") };
	const FName CrawlLoops[] = { TEXT("anim_Prone_Fwd_Loop_L"), TEXT("anim_Prone_Fwd_Loop_R") };
	const FName CrawlStops[] = { TEXT("anim_Prone_Fwd_Stop_L"), TEXT("anim_Prone_Fwd_Stop_R") };
}

bool UScalebornRiderActionComponent::PlayCrawl(ECrawlPhase Phase, FName Clip, bool bLoop)
{
	if (!Animation->PlayRiderAnimation(Clip, bLoop))
	{
		ResetCrawl();
		return false;
	}
	CrawlPhase = Phase;
	CrawlClip = Clip;
	return true;
}

void UScalebornRiderActionComponent::ToggleCrawl()
{
	if (!Animation || !IsOnFoot() || Animation->IsRideTransitionActive())
		return;

	UCharacterMovementComponent* Move = Rider->GetCharacterMovement();
	if (IsCrawling())
	{
		if (CrawlPhase == ECrawlPhase::Exiting || CrawlPhase == ECrawlPhase::Entering)
			return;
		Rider->UnCrouch();
		Move->UnCrouch(false);
		if (Rider->bIsCrouched)
		{
			Rider->Crouch();
			return;
		}
		Move->StopMovementImmediately();
		SetParagonMovement(1.f, false, 0.f, 0.f);
		if (!PlayCrawl(ECrawlPhase::Exiting, Exit))
			ResetCrawl();
		return;
	}

	if (CombatAction != ECombatAction::None || FishingPhase != EScalebornFishingPhase::Idle || Rider->bIsCrouched)
		return;
	StopParagonLocomotion();
	if (!PlayCrawl(ECrawlPhase::Entering, EnterCrawlClip))
		return;
	PriorCrouchHeight = Move->GetCrouchedHalfHeight();
	PriorCrouchSpeed = Move->MaxWalkSpeedCrouched;
	bPriorCanCrouch = Move->GetNavAgentPropertiesRef().bCanCrouch;
	bPriorCrawlOrientation = Move->bOrientRotationToMovement;
	Move->SetCrouchedHalfHeight(Rider->GetCapsuleComponent()->GetUnscaledCapsuleRadius());
	Move->MaxWalkSpeedCrouched = 1.f;
	Move->GetNavAgentPropertiesRef().bCanCrouch = true;
	Move->bOrientRotationToMovement = true;
	Move->StopMovementImmediately();
	Rider->Crouch();
	Move->Crouch(false);
	if (!Rider->bIsCrouched)
		ResetCrawl();
}

bool UScalebornRiderActionComponent::TickCrawl()
{
	if (!IsOnFoot() || Animation->IsRideTransitionActive())
	{
		ResetCrawl();
		return false;
	}
	UCharacterMovementComponent* Move = Rider->GetCharacterMovement();
	const bool bClipPlaying = Animation->GetActiveRiderAnimation() == CrawlClip;
	const bool bMoving = Move->GetCurrentAcceleration().SizeSquared2D() > FMath::Square(10.f);
	if (CrawlPhase == ECrawlPhase::Exiting)
	{
		if (bClipPlaying)
			return true;
		ResetCrawl();
		return false;
	}
	if (CrawlPhase == ECrawlPhase::Entering && !bClipPlaying)
	{
		Move->MaxWalkSpeedCrouched = 90.f;
		return PlayCrawl(ECrawlPhase::Idle, Idle, true);
	}
	if ((CrawlPhase == ECrawlPhase::Idle || (CrawlPhase == ECrawlPhase::Stop && !bClipPlaying)) && bMoving)
	{
		bCrawlRight = !bCrawlRight;
		return PlayCrawl(ECrawlPhase::Start, CrawlStarts[bCrawlRight]);
	}
	if (CrawlPhase == ECrawlPhase::Start && !bClipPlaying && bMoving)
		return PlayCrawl(ECrawlPhase::Loop, CrawlLoops[bCrawlRight], true);
	if ((CrawlPhase == ECrawlPhase::Loop || (CrawlPhase == ECrawlPhase::Start && !bClipPlaying)) && !bMoving)
		return PlayCrawl(ECrawlPhase::Stop, CrawlStops[bCrawlRight]);
	if (CrawlPhase == ECrawlPhase::Stop && !bClipPlaying)
		return PlayCrawl(ECrawlPhase::Idle, Idle, true);
	return true;
}

void UScalebornRiderActionComponent::ResetCrawl()
{
	if (!IsCrawling())
		return;
	Rider->UnCrouch();
	UCharacterMovementComponent* Move = Rider->GetCharacterMovement();
	Move->UnCrouch(false);
	Move->SetCrouchedHalfHeight(PriorCrouchHeight);
	Move->MaxWalkSpeedCrouched = PriorCrouchSpeed;
	Move->GetNavAgentPropertiesRef().bCanCrouch = bPriorCanCrouch;
	Move->bOrientRotationToMovement = bPriorCrawlOrientation;
	SetParagonMovement(0.f, false, 0.f, 0.f);
	if (Animation && Animation->GetActiveRiderAnimation() == CrawlClip)
		Animation->StopRiderAnimation();
	CrawlClip = NAME_None;
	CrawlPhase = ECrawlPhase::None;
}
