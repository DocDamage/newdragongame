#include "ScalebornRiderActionComponent.h"

#include "Animation/AnimSequence.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "ScalebornBeachSentry.h"
#include "ScalebornRiderAnimationComponent.h"

namespace
{
	struct FPairedMove
	{
		const TCHAR* ActorClip;
		const TCHAR* PartnerClip;
		const TCHAR* Prompt;
		float Duration;
		float Damage;
		bool bFront;
	};

	constexpr FPairedMove PairedMoveSpecs[] = {
		{TEXT("Mixamo/Paired_Actions/Double_Leg_Takedown_Attacker_1"), TEXT("Mixamo/Paired_Actions/Double_Leg_Takedown_Victim"), TEXT("E / Y Takedown"), 2.85f, 46.f, true},
		{TEXT("Mixamo/Paired_Actions/Shoulder_Throw_Aggressor"), TEXT("Mixamo/Paired_Actions/Shoulder_Throw_Victim"), TEXT("E / Y Throw sentry"), 2.75f, 48.f, true},
		{TEXT("Mixamo/Paired_Actions/Stealth_Assassination"), TEXT("Mixamo/Paired_Actions/Stealth_Assassination_1"), TEXT("E / Y Silent takedown"), 2.95f, 200.f, false},
		{TEXT("Mixamo/Paired_Actions/Brutal_Assassination"), TEXT("Mixamo/Paired_Actions/Brutal_Assassination_1"), TEXT("E / Y Dagger takedown"), 2.45f, 200.f, false},
		{TEXT("Mixamo/Paired_Actions/Strangling"), TEXT("Mixamo/Paired_Actions/Being_Strangled"), TEXT("E / Y Subdue sentry"), 4.2f, 92.f, false},
		{TEXT("Mixamo/Field_Combat/Grab_And_Slam"), TEXT("Mixamo/Hit_Reactions/Sweep_Fall"), TEXT("E / Y Slam sentry"), 2.3f, 57.f, true},
		{TEXT("Mixamo/Paired_Actions/Taken_Hostage_Villain"), TEXT("Mixamo/Paired_Actions/Taken_Hostage_Victim"), TEXT("E / Y Restrain sentry"), 1.65f, 0.f, false},
		{TEXT("Mixamo/Paired_Actions/Flying_Shoulder_Throw"), TEXT("Mixamo/Paired_Actions/Shoulder_Throw_Victim"), TEXT("E / Y Flying throw"), 2.9f, 52.f, true},
	};
	const FName HoldRider(TEXT("Mixamo/Paired_Actions/Hostage_Situation_Idle_Villain"));
	const FName HoldPartner(TEXT("Mixamo/Paired_Actions/Hostage_Situation_Idle_Hostage"));
	const FName ReleaseRider(TEXT("Mixamo/Paired_Actions/Release_Hostage_Villain"));
	const FName ReleasePartner(TEXT("Mixamo/Paired_Actions/Release_Hostage_Hostage"));
}

AScalebornBeachSentry* UScalebornRiderActionComponent::FindPairedTarget(EPairedMove& Move) const
{
	if (!CanUseActions() || !IsOnFoot() || IsCrawling() || !Rider->GetController() || CombatAction != ECombatAction::None
		|| FishingPhase != EScalebornFishingPhase::Idle || HasDrawnBlades()
		|| (EquippedWeapon != EScalebornRiderWeapon::None && EquippedWeapon != EScalebornRiderWeapon::Knife
			&& EquippedWeapon != EScalebornRiderWeapon::Rifle && EquippedWeapon != EScalebornRiderWeapon::Pistol)) return nullptr;

	const FVector At = Rider->GetActorLocation();
	const FVector Facing = FRotator(0.f, Rider->GetController()->GetControlRotation().Yaw, 0.f).Vector();
	AScalebornBeachSentry* Target = nullptr;
	double Nearest = FMath::Square(188.0);
	for (TActorIterator<AScalebornBeachSentry> Sentry(GetWorld()); Sentry; ++Sentry)
	{
		const FVector Offset = Sentry->GetActorLocation() - At;
		const FVector Toward = Offset.GetSafeNormal2D();
		if (!Sentry->CanJoinPairedMove() || FMath::Abs(Offset.Z) > 40.f || Offset.SizeSquared() >= Nearest
			|| FVector::DotProduct(Facing, Toward) < .62) continue;
		const bool bBehind = FVector::DotProduct(Sentry->GetActorForwardVector(), Toward) > .55;
		if ((HasFirearm() || EquippedWeapon == EScalebornRiderWeapon::Knife) && !bBehind) continue;
		EPairedMove Choice = HasFirearm() ? EPairedMove::Restrain
			: EquippedWeapon == EScalebornRiderWeapon::Knife ? (bSneakHeld ? EPairedMove::Stealth : EPairedMove::Brutal)
			: bBehind ? EPairedMove::Subdue : bSneakHeld ? EPairedMove::Throw
			: Sentry->GetBeachRole() == EScalebornBeachRole::Shield ? EPairedMove::Slam : EPairedMove::Takedown;
		if (Choice == EPairedMove::Throw && UnarmedStyle == EUnarmedStyle::Capoeira
			&& !PreferRiderClip(PairedMoveSpecs[static_cast<int32>(EPairedMove::FlyingThrow)].ActorClip).IsNone())
		{
			Choice = EPairedMove::FlyingThrow;
		}
		const FPairedMove& Spec = PairedMoveSpecs[static_cast<int32>(Choice)];
		if (PreferRiderClip(Spec.ActorClip).IsNone() || PreferRiderClip(Spec.PartnerClip).IsNone()) continue;
		FCollisionQueryParams Query(SCENE_QUERY_STAT(ScalebornPairedTarget), false, Rider);
		Query.AddIgnoredActor(*Sentry);
		if (GetWorld()->LineTraceTestByChannel(At + FVector::UpVector * 30.f, Sentry->GetActorLocation() + FVector::UpVector * 25.f,
			ECC_Visibility, Query)) continue;
		Move = Choice;
		Target = *Sentry;
		Nearest = Offset.SizeSquared();
	}
	return Target;
}

FString UScalebornRiderActionComponent::GetPairedActionPrompt() const
{
	if (TechniqueAction == ETechniqueAction::PairedAction)
		return PairedMove == EPairedMove::Restrain ? TEXT("E / Y Release sentry   Q Cancel") : TEXT("Q Cancel");
	EPairedMove Choice;
	return FindPairedTarget(Choice) ? FString(PairedMoveSpecs[static_cast<int32>(Choice)].Prompt) : FString();
}

bool UScalebornRiderActionComponent::StartPairedStage(AScalebornBeachSentry& Target, FName PlayerClip, FName PartnerClip,
	float Duration, bool bLoop)
{
	PlayerClip = ResolveGameplayAnimation(PlayerClip);
	UAnimSequence* Partner = Animation->GetPairedAnimation(PartnerClip);
	const float Length = Animation->GetClipLength(PlayerClip);
	if (!Partner || Length <= 0.f || !BeginCombat(ECombatAction::Technique, PlayerClip, bLoop, Length / Duration, true))
	{
		return false;
	}
	if (!Target.PlayPairedAnimation(*Rider, PartnerClip, *Partner, Duration, bLoop))
	{
		if (TechniqueAction != ETechniqueAction::PairedAction)
		{
			Animation->StopRiderAnimation();
			CombatAction = ECombatAction::None;
		}
		return false;
	}
	return true;
}

bool UScalebornRiderActionComponent::TryPairedAction()
{
	static_assert(UE_ARRAY_COUNT(PairedMoveSpecs) == static_cast<int32>(EPairedMove::Count));
	if (TechniqueAction == ETechniqueAction::PairedAction)
	{
		if (AScalebornBeachSentry* Target = PairedTarget.Get();
			Target && PairedMove == EPairedMove::Restrain && TechniqueStage < 2)
		{
			if (StartPairedStage(*Target, ReleaseRider, ReleasePartner, 1.35f)) TechniqueStage = 2;
			else FinishTechnique();
		}
		return true;
	}

	EPairedMove Move;
	AScalebornBeachSentry* Target = FindPairedTarget(Move);
	if (!Target) return false;
	const FPairedMove& Spec = PairedMoveSpecs[static_cast<int32>(Move)];
	if (!StartPairedStage(*Target, Spec.ActorClip, Spec.PartnerClip, Spec.Duration)) return false;
	PairedTarget = Target;
	PairedMove = Move;
	TechniqueAction = ETechniqueAction::PairedAction;
	TechniqueStage = 0;
	const FVector Facing = (Target->GetActorLocation() - Rider->GetActorLocation()).GetSafeNormal2D();
	Rider->SetActorRotation(Facing.Rotation());
	Target->SetActorRotation((Spec.bFront ? -Facing : Facing).Rotation());
	Rider->GetCharacterMovement()->StopMovementImmediately();
	LockMovement();
	return true;
}

void UScalebornRiderActionComponent::TickPairedAction(float DeltaTime, float Progress)
{
	AScalebornBeachSentry* Target = PairedTarget.Get();
	if (!Target || !Target->IsPairedWith(*Rider) || !IsOnFoot())
	{
		FinishTechnique();
		return;
	}
	if (TechniqueStage == 0 && Progress >= .09f && Progress <= .42f)
	{
		const FVector Offset = Target->GetActorLocation() - Rider->GetActorLocation();
		const double Step = FMath::Clamp(Offset.Size2D() - 92.0, 0.0, 140.0 * FMath::Min(DeltaTime, .05f));
		const FVector Destination = Rider->GetActorLocation() + Offset.GetSafeNormal2D() * Step;
		if (Step > 0.0 && TraversalPathClear(Rider->GetActorLocation(), Destination))
			Rider->SetActorLocation(Destination, true);
	}
	if (Progress < 1.f) return;
	if (PairedMove == EPairedMove::Restrain && TechniqueStage == 0)
	{
		if (StartPairedStage(*Target, HoldRider, HoldPartner, 4.f, true)) TechniqueStage = 1;
		else FinishTechnique();
		return;
	}
	if (PairedMove == EPairedMove::Restrain && TechniqueStage == 1)
	{
		TryPairedAction();
		return;
	}
	const float Damage = PairedMoveSpecs[static_cast<int32>(PairedMove)].Damage;
	FinishTechnique();
	if (Damage > 0.f) UGameplayStatics::ApplyDamage(Target, Damage, Rider->GetController(), Rider, nullptr);
}

void UScalebornRiderActionComponent::ClearPairedAction()
{
	if (AScalebornBeachSentry* Target = PairedTarget.Get(); Target && Rider && Target->IsPairedWith(*Rider))
		Target->EndPairedAnimation();
	PairedTarget.Reset();
}
