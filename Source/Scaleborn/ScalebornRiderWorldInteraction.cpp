#include "ScalebornRiderActionComponent.h"
#include "ScalebornExpedition.h"

#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "InteractionComponent.h"
#include "ScalebornInventory.h"
#include "ScalebornFabLocationDoor.h"
#include "ScalebornFabGameplay.h"
#include "ScalebornHyperSite.h"
#include "ScalebornPopulationCharacter.h"
#include "ScalebornRiderAnimationComponent.h"
#include "ScalebornRiderInteractable.h"
#include "ScalebornOathShard.h"
#include "ScalebornPlayerController.h"

namespace
{
	constexpr int32 LiftCrate = 3;
	constexpr int32 PlaceCrate = 4;
	const FName CrateLiftClip(TEXT("Mixamo/Field_Work/Crate_Lift"));
	const FName CratePlaceClip(TEXT("Mixamo/Field_Work/Tender_Placement"));
	const FName HarvestClip(TEXT("Mixamo/Field_Work/Pick_Fruit"));
}

bool UScalebornRiderActionComponent::CanUseWorldInteractable(const AScalebornRiderInteractable& Target) const
{
	if (!CanUseActions() || !IsOnFoot() || CombatAction != ECombatAction::None || FishingPhase != EScalebornFishingPhase::Idle)
		return false;
	if (Target.IsCow() || Target.IsWheelbarrow() || Target.IsCrate())
	{
		if (EquippedWeapon != EScalebornRiderWeapon::None || HasDrawnBlades()) return false;
		if (Target.IsCow() ? !Target.CanMilk() : Target.GetOwner() != nullptr) return false;
	}
	return true;
}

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
		if (!CanUseWorldInteractable(**It)) continue;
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
	if (IsSmokingCannabis()) return GetSmokingPrompt();
	if (IsPlayingExecution()) return {};
	if (TechniqueAction == ETechniqueAction::FurnitureRest) return TEXT("E / Y Stand up");
	if (TechniqueAction == ETechniqueAction::ChainGrapple) return GetChainGrapplePrompt();
	if (TechniqueAction == ETechniqueAction::Cover) return TEXT("A / D Slide along cover   W Peek   E / Q Leave cover");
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
	if (CanUseFabEquipment())
	{
		if (const auto* Site = AScalebornExpeditionSite::FindNearby(*Rider)) return Site->GetUsePrompt();
		if (const auto* PC = Cast<AScalebornPlayerController>(Rider->GetController()))
		{
			const auto* Interaction = PC->GetRiderInteraction();
			AActor* Target = Interaction ? Interaction->CurrentInteractableActor.Get() : nullptr;
			if (Target && IInteractableInterface::Execute_CanInteract(Target, Rider))
			{
				FText Prompt;
				IInteractableInterface::Execute_GetInteractionWidgetInfo(Target, Rider, Prompt);
				if (!Prompt.IsEmpty()) return Prompt.ToString();
			}
		}
	}
	const AScalebornRiderInteractable* Target = FindWorldInteraction();
	if (Target) return Target->GetUsePrompt();
	if (CanUseActions() && IsOnFoot() && CombatAction == ECombatAction::None && FishingPhase == EScalebornFishingPhase::Idle)
	{
		if (const auto* Site = AScalebornHyperSite::FindNearby(*Rider)) return Site->GetUsePrompt();
		if (const auto* Door = AScalebornFabLocationDoor::FindNearby(*Rider)) return Door->GetUsePrompt();
		if (const auto* Resident = AScalebornPopulationCharacter::FindResident(*Rider))
			return FString(Resident->GetResidentGreeting().IsEmpty() ? TEXT("E / Y Interact with ")
				: TEXT("E / Y Talk to ")) + Resident->GetPopulationName();
	}
	if (const auto Seat = FindFurnitureSeat())
		return Seat->bBench ? TEXT("E / Y Sit on bench") : TEXT("E / Y Sit on chair");
	if (const FString Paired = GetPairedActionPrompt(); !Paired.IsEmpty()) return Paired;
	if (const FString Chain = GetChainGrapplePrompt(); !Chain.IsEmpty()) return Chain;
	FHitResult Wall;
	return FindCoverSurface(Wall) ? TEXT("E / Y Take cover") : FString();
}

bool UScalebornRiderActionComponent::TryWorldInteraction()
{
	if (IsSmokingCannabis())
	{
		if (SmokingStage == ESmokingStage::HoldIdle) SetSmokingStage(ESmokingStage::Inhale);
		return true;
	}
	if (IsPlayingExecution() || TryStandFromFurniture()) return true;
	if (TechniqueAction == ETechniqueAction::Cover) return TryCover();
	if (TechniqueAction == ETechniqueAction::PairedAction) return TryPairedAction();
	if (TechniqueAction == ETechniqueAction::ChainGrapple) return TryChainGrapple();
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
			if (!BeginWorldUse(*CarriedCrate.Get(), ResolveGameplayAnimation(CratePlaceClip), 4.5f, PlaceCrate))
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
			}
			else
			{
				ShowMessage(Shard->GetUsePrompt(*Controller));
			}
			return true;
		}
	}
	if (CanUseFabEquipment())
	{
		if (auto* Site = AScalebornExpeditionSite::FindNearby(*Rider)) return Site->Use(*Rider);
		if (auto* PC = Cast<AScalebornPlayerController>(Rider->GetController()))
		{
			if (auto* Interaction = PC->GetRiderInteraction())
			{
				Interaction->TraceForInteractable();
				if (AActor* Scanned = Interaction->CurrentInteractableActor.Get();
					Scanned && IInteractableInterface::Execute_CanInteract(Scanned, Rider))
				{
					Interaction->PrimaryInteract();
					return true;
				}
			}
		}
	}
	AScalebornRiderInteractable* Target = FindWorldInteraction();
	if (!Target)
	{
		if (CanUseActions() && IsOnFoot() && CombatAction == ECombatAction::None && FishingPhase == EScalebornFishingPhase::Idle)
		{
			if (auto* Site = AScalebornHyperSite::FindNearby(*Rider))
			{
				if (!Site->Use(*Rider)) ShowMessage(TEXT("This station is unavailable"));
				return true;
			}
			if (auto* Door = AScalebornFabLocationDoor::FindNearby(*Rider)) return Door->Use(*Rider);
			if (auto* Resident = AScalebornPopulationCharacter::FindResident(*Rider))
			{
				const FString Greeting = Resident->Talk(*Rider);
				auto* PC = Cast<AScalebornPlayerController>(Rider->GetController());
				if (!PC || !PC->OpenResidentDialogue(*Resident)) ShowMessage(Greeting);
				return true;
			}
		}
		if (const auto Seat = FindFurnitureSeat())
		{
			if (!BeginFurnitureRest(*Seat)) ShowMessage(TEXT("There is not enough room to sit here"));
			return true;
		}
		return TechniqueAction == ETechniqueAction::WorldUse || TryPromptedExecution() || TryPairedAction() || TryChainGrapple() || TryCover();
	}
	return UseWorldInteractable(*Target);
}

bool UScalebornRiderActionComponent::UseWorldInteractable(AScalebornRiderInteractable& Interactable)
{
	if (!CanUseWorldInteractable(Interactable)) return false;
	AScalebornRiderInteractable* Target = &Interactable;
	if (Target->IsWheelbarrow()) return BeginWheelbarrow(*Target);
	if (Target->IsCrate())
	{
		if (!BeginWorldUse(*Target, ResolveGameplayAnimation(CrateLiftClip), 3.2f, LiftCrate))
		{
			Target->AttachCrate(*Rider, *Rider->GetMesh());
			CarriedCrate = Target;
		}
		return true;
	}
	const FName Default = Target->GetUseClip();
	const FName Selected = ResolveGameplayAnimation(Default);
	if (Target->IsHearth())
	{
		if (auto* Controller = Cast<AScalebornPlayerController>(Rider->GetController()))
		{
			Controller->GetFabGameplay()->RestoreAtCamp();
			BeginWorldUse(*Target, Selected, 1.f);
			ShowMessage(TEXT("Rested and resupplied"));
			return true;
		}
		return false;
	}
	const FName PullPlant(TEXT("Mixamo/Field_Work/Pull_Plant"));
	const FName Clip = Selected == Default && Target->IsHarvestReady() ? PreferRiderClip(PullPlant, Selected) : Selected;
	const float Rate = Clip == PullPlant || Clip == HarvestClip
		? FMath::Max(1.f, Animation->GetClipLength(Clip) / 2.f) : 1.1f;
	return BeginWorldUse(*Target, Clip, Rate);
}

bool UScalebornRiderActionComponent::BeginWorldUse(AScalebornRiderInteractable& Target, FName Clip, float Rate, int32 Stage)
{
	if (!BeginCombat(ECombatAction::Technique, Clip, false, Rate, true))
	{
		return false;
	}
	InteractionTarget = &Target;
	TechniqueAction = ETechniqueAction::WorldUse;
	TechniqueStage = Stage;
	if (Stage != PlaceCrate)
	{
		const FVector Toward = (Target.GetUsePoint() - Rider->GetActorLocation()).GetSafeNormal2D();
		if (!Toward.IsNearlyZero()) Rider->SetActorRotation(Toward.Rotation());
	}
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
	if (Target->IsCrate() && Progress >= (TechniqueStage == PlaceCrate ? .64f : .46f) && !bImpactApplied)
	{
		bImpactApplied = true;
		if (TechniqueStage == LiftCrate && !Target->GetOwner())
		{
			Target->AttachCrate(*Rider, *Rider->GetMesh());
			CarriedCrate = Target;
		}
		else if (TechniqueStage == PlaceCrate) ReleaseCarriedCrate();
		else if (TechniqueStage != LiftCrate) ReleaseCarriedCrate(Rider->GetActorForwardVector() * 470.0 + FVector::UpVector * 275.0);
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
			if (!Target->IsCow()) Target->ApplyUse();
			else if (StoreMilk())
			{
				Target->ApplyUse();
				ShowMessage(FString::Printf(TEXT("Collected milk (%d)"), GetMilkCollected()));
			}
			else ShowMessage(TEXT("Inventory full"));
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

bool UScalebornRiderActionComponent::StoreMilk()
{
	auto* Inventory = Rider ? Rider->FindComponentByClass<UScalebornInventoryComponent>() : nullptr;
	return Inventory && Inventory->CollectMilk();
}

int32 UScalebornRiderActionComponent::GetMilkCollected() const
{
	const auto* Inventory = Rider ? Rider->FindComponentByClass<UScalebornInventoryComponent>() : nullptr;
	return Inventory ? Inventory->CountMilk() : 0;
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
