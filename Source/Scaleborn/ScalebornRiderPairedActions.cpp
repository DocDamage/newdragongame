#include "ScalebornRiderActionComponent.h"

#include "Animation/AnimSequence.h"
#include "Components/CapsuleComponent.h"
#include "ScalebornGuardBreakDamage.h"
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
		return !ActivePairedScene && PairedMove == EPairedMove::Restrain ? TEXT("E / Y Release sentry   Q Cancel") : TEXT("Q Cancel");
	if (FindPromptedExecutionTarget()) return TEXT("E / Y Execute");
	const FScalebornPairedScene* Scene = nullptr;
	FTransform Staging;
	float Damage;
	if (FindAuthoredPairedTarget(false, Scene, Staging, Damage))
		return Scene->AttackerClip.ToString().StartsWith(TEXT("Paired/Tackle_"))
			? TEXT("E / Y Tackle") : TEXT("E / Y Takedown");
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
			!ActivePairedScene && Target && PairedMove == EPairedMove::Restrain && TechniqueStage < 2)
		{
			if (StartPairedStage(*Target, ReleaseRider, ReleasePartner, 1.35f)) TechniqueStage = 2;
			else FinishTechnique();
		}
		return true;
	}

	if (TryAuthoredPairedAction(false)) return true;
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
	if (ActivePairedScene)
	{
		TickAuthoredPair(*Target, Progress);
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
	AScalebornBeachSentry* Target = PairedTarget.Get();
	if (ActivePairedScene && Rider && Target)
	{
		Rider->GetCapsuleComponent()->IgnoreActorWhenMoving(Target, false);
		Target->GetCapsuleComponent()->IgnoreActorWhenMoving(Rider, false);
	}
	if (Target && Rider && Target->IsPairedWith(*Rider)) Target->EndPairedAnimation();
	ActivePairedScene = nullptr;
	PairedTarget.Reset();
}

AScalebornBeachSentry* UScalebornRiderActionComponent::FindAuthoredPairedTarget(bool bShove,
	const FScalebornPairedScene*& Scene, FTransform& Staging, float& Damage) const
{
	if (!CanUseActions() || !IsOnFoot() || HasDrawnBlades() || EquippedWeapon != EScalebornRiderWeapon::None
		|| FishingPhase != EScalebornFishingPhase::Idle || CarriedCrate.IsValid() || IsPushingWheelbarrow()
		|| (CombatAction != ECombatAction::None && !(bShove && (CombatAction == ECombatAction::Guard
			|| CombatAction == ECombatAction::GuardIntro))) || (!bShove && bSneakHeld)) return nullptr;

	const FVector Origin = Rider->GetActorLocation();
	const FVector Facing = FRotator(0.f, Rider->GetController()->GetControlRotation().Yaw, 0.f).Vector();
	const double Speed = Rider->GetVelocity().Size2D();
	const bool bTackle = !bShove && bSprintHeld && Speed >= 245.0;
	const TCHAR* Gait = Speed >= 295.0 ? TEXT("Run") : Speed >= 90.0 ? TEXT("Walk") : TEXT("Stand");
	AScalebornBeachSentry* Best = nullptr;
	double BestDistance = FMath::Square(bShove ? 165.0 : bTackle ? 340.0 : 270.0);
	for (TActorIterator<AScalebornBeachSentry> It(GetWorld()); It; ++It)
	{
		AScalebornBeachSentry* Target = *It;
		const FVector Offset = Target->GetActorLocation() - Origin;
		const double Distance = Offset.SizeSquared2D();
		if (Distance > BestDistance || FMath::Abs(Offset.Z) > 45.0 || !Target->CanJoinPairedMove()
			|| FVector::DotProduct(Facing, Offset.GetSafeNormal2D()) < .67) continue;

		const FVector Approach = Target->GetActorTransform().InverseTransformVectorNoScale(-Offset);
		const TCHAR* Side = FMath::Abs(Approach.X) >= FMath::Abs(Approach.Y)
			? (Approach.X >= 0.0 ? TEXT("F") : TEXT("B")) : (Approach.Y >= 0.0 ? TEXT("R") : TEXT("L"));
		const FString Key = bShove ? FString::Printf(TEXT("Shove_%s"), Side)
			: bTackle ? FString::Printf(TEXT("Tackle_%s_%s"), Side, bUseLeftTackle ? TEXT("Lfoot") : TEXT("Rfoot"))
			: FString::Printf(TEXT("Takedown_%s_%s"), Gait, Side);
		const FScalebornPairedScene* Candidate = Animation->FindPairedScene(FName(*Key));
		if (!Candidate || Candidate->VictimOffset.IsNearlyZero() || Candidate->AttackerTravel.Num() < 2
			|| Candidate->VictimTravel.Num() != Candidate->AttackerTravel.Num()) continue;

		const FRotator StartFacing(0.f, Offset.Rotation().Yaw - Candidate->VictimOffset.Rotation().Yaw, 0.f);
		FVector Start = Target->GetActorLocation() - StartFacing.RotateVector(Candidate->VictimOffset);
		Start.Z = Origin.Z;
		if (FVector::DistSquared2D(Start, Origin) > FMath::Square(110.0)) continue;
		FCollisionQueryParams Query(SCENE_QUERY_STAT(ScarlettAuthoredPair), false, Rider);
		Query.AddIgnoredActor(Target);
		if (GetWorld()->LineTraceTestByChannel(Origin, Target->GetActorLocation(), ECC_Visibility, Query)
			|| !TraversalPathClear(Origin, Start)) continue;
		Best = Target;
		BestDistance = Distance;
		Scene = Candidate;
		Staging = FTransform(StartFacing, Start);
		Damage = bShove ? 12.f : bTackle ? 36.f : 46.f;
	}
	return Best;
}

bool UScalebornRiderActionComponent::TryAuthoredPairedAction(bool bShove)
{
	const FScalebornPairedScene* Scene = nullptr;
	FTransform Staging;
	float Damage;
	AScalebornBeachSentry* Target = FindAuthoredPairedTarget(bShove, Scene, Staging, Damage);
	if (!Target) return false;

	const float Duration = Animation->GetClipLength(Scene->AttackerClip);
	const FTransform Original = Rider->GetActorTransform();
	FHitResult Hit;
	Rider->SetActorLocationAndRotation(Staging.GetLocation(), Staging.GetRotation(), true, &Hit);
	if (Hit.bBlockingHit || !StartPairedStage(*Target, Scene->AttackerClip, Scene->VictimClip, Duration))
	{
		Rider->SetActorTransform(Original);
		return false;
	}
	ActivePairedScene = Scene;
	PairedSceneBasis = Staging;
	PairedVictimOrigin = Target->GetActorLocation();
	PairedSceneDamage = Damage;
	PairedTarget = Target;
	TechniqueAction = ETechniqueAction::PairedAction;
	TechniqueStage = 0;
	Target->SetActorRotation(FRotator(0.f, Staging.Rotator().Yaw + Scene->VictimYaw, 0.f));
	Rider->GetCapsuleComponent()->IgnoreActorWhenMoving(Target, true);
	Target->GetCapsuleComponent()->IgnoreActorWhenMoving(Rider, true);
	Rider->GetCharacterMovement()->StopMovementImmediately();
	LockMovement();
	if (Scene->AttackerClip.ToString().StartsWith(TEXT("Paired/Tackle_"))) bUseLeftTackle = !bUseLeftTackle;
	return true;
}

void UScalebornRiderActionComponent::TickAuthoredPair(AScalebornBeachSentry& Target, float Progress)
{
	const float Frame = FMath::Clamp(Progress, 0.f, 1.f) * (ActivePairedScene->AttackerTravel.Num() - 1);
	const int32 Index = FMath::FloorToInt(Frame);
	const float Alpha = Frame - Index;
	const auto Position = [&](const TArray<FVector>& Travel, FVector Origin)
	{
		const FVector Offset = FMath::Lerp(Travel[Index], Travel[FMath::Min(Index + 1, Travel.Num() - 1)], Alpha);
		return Origin + PairedSceneBasis.TransformVectorNoScale(Offset);
	};
	FHitResult RiderHit;
	FHitResult VictimHit;
	Rider->SetActorLocation(Position(ActivePairedScene->AttackerTravel, PairedSceneBasis.GetLocation()), true, &RiderHit);
	Target.SetActorLocation(Position(ActivePairedScene->VictimTravel, PairedVictimOrigin), true, &VictimHit);
	if (RiderHit.bBlockingHit || VictimHit.bBlockingHit)
	{
		FinishTechnique();
		return;
	}
	if (Progress >= 1.f)
	{
		// Apply damage after releasing the animation, since a normal hit interrupts sentry playback.
		const float Damage = PairedSceneDamage;
		FinishTechnique();
		UGameplayStatics::ApplyDamage(&Target, Damage, Rider->GetController(), Rider, UScalebornGuardBreakDamage::StaticClass());
	}
}
