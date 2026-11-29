#include "ScalebornRiderActionComponent.h"

#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "ScalebornRiderAnimationComponent.h"
#include "ScalebornRiderInteractable.h"
#include "ScalebornOathShard.h"
#include "ScalebornPlayerController.h"

AScalebornRiderInteractable* UScalebornRiderActionComponent::FindWorldInteraction() const
{
	if (!CanUseActions() || !IsOnFoot() || CombatAction != ECombatAction::None || FishingPhase != EScalebornFishingPhase::Idle)
	{
		return nullptr;
	}
	const FVector Eyes = Rider->GetActorLocation() + FVector(0.0, 0.0, 42.0);
	const FVector Facing = FRotator(0.0, Rider->GetController()->GetControlRotation().Yaw, 0.0).Vector();
	double Nearest = FMath::Square(173.0);
	AScalebornRiderInteractable* Result = nullptr;
	for (TActorIterator<AScalebornRiderInteractable> It(GetWorld()); It; ++It)
	{
		if (It->IsCow() && (!It->CanMilk() || EquippedWeapon != EScalebornRiderWeapon::None || HasDrawnBlades())) continue;
		if (It->IsWheelbarrow() && (It->GetOwner() || EquippedWeapon != EScalebornRiderWeapon::None || HasDrawnBlades())) continue;
		if (It->IsCrate() && (It->GetOwner() || EquippedWeapon != EScalebornRiderWeapon::None || HasDrawnBlades())) continue;
		const FVector Target = It->GetUsePoint();
		const FVector Offset = Target - Rider->GetActorLocation();
		const double Distance = Offset.SizeSquared();
		if (Distance >= Nearest || FVector::DotProduct(Offset.GetSafeNormal2D(), Facing) < 0.58) continue;
		FCollisionQueryParams Query(SCENE_QUERY_STAT(RiderWorldInteraction), false, Rider);
		Query.AddIgnoredActor(*It);
		if (GetWorld()->LineTraceTestByChannel(Eyes, FVector(Target.X, Target.Y, FMath::Max(Target.Z + 36.0, Eyes.Z - 35.0)), ECC_Visibility, Query)) continue;
		Result = *It;
		Nearest = Distance;
	}
	return Result;
}

FString UScalebornRiderActionComponent::GetWorldInteractionPrompt() const
{
	if (PushedBarrow.IsValid() && CombatAction == ECombatAction::None)
	{
		return PushedBarrow->IsWheelbarrowLoaded() ? TEXT("E / Y Park wheelbarrow   LMB Dump cargo") : TEXT("E / Y Park wheelbarrow");
	}
	if (CarriedCrate.IsValid() && CombatAction == ECombatAction::None)
	{
		const AScalebornRiderInteractable* Target = FindWorldInteraction();
		if (Target && Target->IsWheelbarrow() && !Target->IsWheelbarrowLoaded()) return TEXT("E / Y Load wheelbarrow");
		return TEXT("E / Y Set crate down   LMB Throw");
	}
	if (const AScalebornOathShard* Shard = FindOathShard())
	{
		if (const auto* Controller = Cast<AScalebornPlayerController>(Rider->GetController())) return Shard->GetUsePrompt(*Controller);
	}
	const AScalebornRiderInteractable* Target = FindWorldInteraction();
	return Target ? Target->GetUsePrompt() : FString();
}

bool UScalebornRiderActionComponent::TryWorldInteraction()
{
	if (PushedBarrow.IsValid())
	{
		if (CombatAction == ECombatAction::None) ReleaseWheelbarrow();
		else if (TechniqueAction == ETechniqueAction::WorldUse && InteractionTarget == PushedBarrow)
		{
			bParkBarrowAfterDump = true;
		}
		return true;
	}
	if (CarriedCrate.IsValid())
	{
		if (CombatAction == ECombatAction::None)
		{
			AScalebornRiderInteractable* Target = FindWorldInteraction();
			if (Target && Target->IsWheelbarrow() && Target->LoadBarrow(*CarriedCrate.Get()))
			{
				CarriedCrate.Reset();
				return true;
			}
			ReleaseCarriedCrate();
		}
		return true;
	}
	if (AScalebornOathShard* Shard = FindOathShard())
	{
		if (auto* Controller = Cast<AScalebornPlayerController>(Rider->GetController()))
		{
			if (Shard->TryClaim(*Controller))
			{
				RefreshShatteredOath();
				ShowMessage(Controller->GetOathShardCount() == ScalebornOath::ShardCount ? TEXT("Shattered Oath restored")
					: FString::Printf(TEXT("Shattered Oath shard %d / %d"), Controller->GetOathShardCount(), ScalebornOath::ShardCount));
			}
			else
			{
				ShowMessage(Shard->GetUsePrompt(*Controller));
			}
			return true;
		}
	}
	AScalebornRiderInteractable* Target = FindWorldInteraction();
	if (!Target) return TechniqueAction == ETechniqueAction::WorldUse;
	if (Target->IsWheelbarrow()) return BeginWheelbarrow(*Target);
	if (Target->IsCrate())
	{
		Target->AttachCrate(*Rider, *Rider->GetMesh());
		CarriedCrate = Target;
		return true;
	}
	const FName Clip = ResolveGameplayAnimation(Target->GetUseClip());
	if (!BeginCombat(ECombatAction::Technique, Clip, false, 1.1f, true))
	{
		return false;
	}
	InteractionTarget = Target;
	TechniqueAction = ETechniqueAction::WorldUse;
	TechniqueStage = 0;
	Rider->SetActorRotation((Target->GetUsePoint() - Rider->GetActorLocation()).GetSafeNormal2D().Rotation());
	Rider->GetCharacterMovement()->StopMovementImmediately();
	LockMovement();
	return true;
}

void UScalebornRiderActionComponent::TickWorldInteraction(float Progress)
{
	AScalebornRiderInteractable* Target = InteractionTarget.Get();
	if (!Target || !IsOnFoot())
	{
		FinishTechnique();
		return;
	}
	const bool bLever = Target->IsLever();
	if (Target->IsCrate() && Progress >= 0.46f && !bImpactApplied)
	{
		bImpactApplied = true;
		ReleaseCarriedCrate(Rider->GetActorForwardVector() * 470.0 + FVector::UpVector * 275.0);
	}
	else if (!Target->IsCrate() && (!bLever || TechniqueStage == 1) && Progress >= (Target->IsCow() ? 0.82f : 0.52f) && !bImpactApplied)
	{
		bImpactApplied = true;
		if (Target->IsWheelbarrow())
		{
			Target->DumpBarrow();
		}
		else
		{
			Target->ApplyUse();
			if (Target->IsCow()) ShowMessage(FString::Printf(TEXT("Collected milk (%d)"), ++MilkCollected));
		}
	}
	if (Progress < 1.f) return;

	if (bLever && TechniqueStage < 2)
	{
		const FName Next = ResolveGameplayAnimation(TechniqueStage == 0 ? TEXT("Fab/Interaction/PullLever") : TEXT("Fab/Interaction/ReleaseLever"));
		if (BeginCombat(ECombatAction::Technique, Next, false, 1.1f, true))
		{
			++TechniqueStage;
			return;
		}
	}
	InteractionTarget.Reset();
	FinishTechnique();
	if (bParkBarrowAfterDump) ReleaseWheelbarrow();
}

bool UScalebornRiderActionComponent::TryThrowCarriedCrate()
{
	if (!IsOnFoot() || CombatAction != ECombatAction::None || !CanUseActions()) return false;
	const FName Clip = ResolveGameplayAnimation(TEXT("Mixamo/Actions/Throw_Object"));
	if (!BeginCombat(ECombatAction::Technique, Clip, false, 1.f, true)) return false;
	InteractionTarget = CarriedCrate;
	TechniqueAction = ETechniqueAction::WorldUse;
	TechniqueStage = 0;
	Rider->GetCharacterMovement()->StopMovementImmediately();
	LockMovement();
	return true;
}

void UScalebornRiderActionComponent::ReleaseCarriedCrate(const FVector& Velocity)
{
	if (AScalebornRiderInteractable* Crate = CarriedCrate.Get()) Crate->ReleaseCrate(Velocity);
	CarriedCrate.Reset();
}
