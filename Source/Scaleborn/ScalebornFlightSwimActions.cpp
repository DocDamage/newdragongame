#include "ScalebornFlightAnimComponent.h"

#include "Animation/AnimInstance.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PhysicsVolume.h"
#include "GameFramework/PlayerController.h"
#include "ScalebornPlayerController.h"
#include "ScalebornDragonActionComponent.h"
#include "ScalebornFishGroup.h"
#include "ScalebornFishSchool.h"
#include "ScalebornRiderAnimationComponent.h"

const TCHAR* UScalebornFlightAnimComponent::TraversalAnimationName(ETraversalAnimation Animation)
{
	static const TCHAR* const Names[] = {
		TEXT("Swim_Resurface"), TEXT("Swim_ToWade"), TEXT("Wade_ToSwim"), TEXT("Swim_Brake"),
		TEXT("Swim_Pivot_L"), TEXT("Swim_Pivot_R"), TEXT("Swim_CatchFish_L"), TEXT("Swim_CatchFish_R"),
		TEXT("Cliff_Launch"), TEXT("Check_Rider")
	};
	static_assert(UE_ARRAY_COUNT(Names) == int32(ETraversalAnimation::Count) - int32(ETraversalAnimation::Resurface));
	return Names[int32(Animation) - int32(ETraversalAnimation::Resurface)];
}

bool UScalebornFlightAnimComponent::IsTraversalAnimationPlaying() const
{
	if (ActiveClip < int32(ETraversalAnimation::Resurface) || ActiveClip >= int32(ETraversalAnimation::Count) || !ActiveMontage)
	{
		return false;
	}
	const ACharacter* Dragon = Cast<ACharacter>(GetOwner());
	const UAnimInstance* Anim = Dragon && Dragon->GetMesh() ? Dragon->GetMesh()->GetAnimInstance() : nullptr;
	return Anim && Anim->Montage_IsPlaying(ActiveMontage);
}

FName UScalebornFlightAnimComponent::GetActiveTraversalAnimation() const
{
	return IsTraversalAnimationPlaying() ? FName(TraversalAnimationName(ETraversalAnimation(ActiveClip))) : NAME_None;
}

bool UScalebornFlightAnimComponent::PlayTraversalAnimation(ETraversalAnimation Animation, float StartAt)
{
	if (UScalebornDragonActionComponent* Actions = GetOwner()->FindComponentByClass<UScalebornDragonActionComponent>();
		Actions && !Actions->YieldPassiveAction())
	{
		return false;
	}
	const TCHAR* Name = TraversalAnimationName(Animation);
	const FString Path = FString::Printf(TEXT("/Game/Scaleborn/Dragon/Actions/AS_SB_Dragon_%s.AS_SB_Dragon_%s"), Name, Name);
	PlayClip(int32(Animation), TSoftObjectPtr<UAnimSequence>(FSoftObjectPath(Path)), 1, StartAt, 1.f, 0.12f);
	return ActiveClip == int32(Animation) && IsTraversalAnimationPlaying();
}

void UScalebornFlightAnimComponent::TickShoreTransition(UCharacterMovementComponent& Move)
{
	const ACharacter* Dragon = CastChecked<ACharacter>(GetOwner());
	const APhysicsVolume* Volume = Move.GetPhysicsVolume();
	const bool bInWater = Volume && Volume->bWaterVolume;
	if (Phase == EPhase::None && bWading && bInWater && Move.IsFalling())
	{
		// The shallow and deep floor can share one volume. Leaving the bottom then has no volume-change event
		// to put CharacterMovement back into swimming mode.
		const FVector Location = Dragon->GetActorLocation();
		const float BaseZ = Location.Z - Dragon->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		float WaterZ = 0.f;
		float GroundZ = 0.f;
		if (WaterSurfaceBelow(Location, WaterZ) && BaseZ < WaterZ
			&& (!GroundBelow(Location, GroundZ) || BaseZ - GroundZ > WadeDepth + 45.f))
		{
			Move.SetMovementMode(MOVE_Swimming);
		}
	}

	const bool bSwimming = Move.IsSwimming();
	const bool bWalking = Move.IsMovingOnGround();
	const double Now = GetWorld()->GetTimeSeconds();
	if (Phase == EPhase::None)
	{
		if (bSwimming && !bPreviouslySwimming && (bWading || (LastWalkAt >= 0.0 && Now - LastWalkAt <= 0.35)))
		{
			PlayTraversalAnimation(ETraversalAnimation::WadeToSwim);
		}
		else if (bWalking && bPreviouslySwimming)
		{
			bWading = bInWater;
			if (ActiveClip != int32(ETraversalAnimation::SwimToWade))
			{
				PlayTraversalAnimation(ETraversalAnimation::SwimToWade);
			}
		}
	}
	if (!bInWater || bSwimming || Move.IsFlying())
	{
		bWading = false;
	}
	bPreviouslySwimming = bSwimming;
	if (bWalking)
	{
		LastWalkAt = Now;
	}
	else if (Move.IsFlying())
	{
		LastWalkAt = -1.0;
	}
}

bool UScalebornFlightAnimComponent::CanLaunchFromCliff(const ACharacter& Dragon) const
{
	const UScalebornDragonActionComponent* Actions = Dragon.FindComponentByClass<UScalebornDragonActionComponent>();
	if (!Actions || Dragon.GetVelocity().SizeSquared2D() > FMath::Square(100.f) || !Actions->AtDropEdge())
	{
		return false;
	}

	const UCapsuleComponent* Capsule = Dragon.GetCapsuleComponent();
	const FVector Start = Dragon.GetActorLocation() + FVector::UpVector * 10.f;
	const FVector Ahead = Start + Dragon.GetActorForwardVector() * (Capsule->GetScaledCapsuleRadius() + 300.f);
	FCollisionQueryParams Query(SCENE_QUERY_STAT(DragonCliffLaunch), false, &Dragon);
	TArray<AActor*> Attached;
	Dragon.GetAttachedActors(Attached);
	Query.AddIgnoredActors(Attached);
	return !GetWorld()->SweepTestByChannel(Start, Ahead, FQuat::Identity, Capsule->GetCollisionObjectType(),
		Capsule->GetCollisionShape(-4.f), Query, FCollisionResponseParams(Capsule->GetCollisionResponseToChannels()));
}

bool UScalebornFlightAnimComponent::BeginRiderCheck(ACharacter& Dragon)
{
	if (Dragon.GetVelocity().SizeSquared2D() > FMath::Square(100.f))
	{
		return false;
	}
	TArray<AActor*> Attached;
	Dragon.GetAttachedActors(Attached);
	for (AActor* Actor : Attached)
	{
		UScalebornRiderAnimationComponent* Rider = Actor->FindComponentByClass<UScalebornRiderAnimationComponent>();
		if (!Rider || !Rider->IsSeated() || Rider->IsRideTransitionActive())
		{
			continue;
		}
		if (!PlayTraversalAnimation(ETraversalAnimation::CheckRider))
		{
			return false;
		}
		Phase = EPhase::RiderCheck;
		PhaseTime = 0.f;
		Rider->PlayTakeoffBrace(0.85f);
		return true;
	}
	return false;
}

void UScalebornFlightAnimComponent::BeginGroundTakeOff(UCharacterMovementComponent& Move, bool bCliff)
{
	if (bCliff && PlayTraversalAnimation(ETraversalAnimation::CliffLaunch))
	{
		Phase = EPhase::CliffWindup;
		PhaseTime = 0.f;
		Move.StopMovementImmediately();
		return;
	}

	bTakeOffDust = false;
	Phase = EPhase::LandWindup;
	RunTakeOffCarry = Move.Velocity.Size2D();
	bRunTakeOff = RunTakeOffCarry > RunTakeOffSpeed;
	PhaseTime = bRunTakeOff ? RunTakeOffStart : 0.f;
	if (!bRunTakeOff)
	{
		Move.StopMovementImmediately();
	}
	PlayClip(3, LandTakeOffAnim, 1, bRunTakeOff ? RunTakeOffStart : 0.f);
}

void UScalebornFlightAnimComponent::TickUnderwaterActions(ACharacter& Dragon, UCharacterMovementComponent& Move, float DeltaTime)
{
	const APlayerController* PC = Cast<APlayerController>(Dragon.GetController());
	if (!bSubmerged || !PC || !Move.IsSwimming() || ActionOwnsSlot())
	{
		bSwimBrakeHeld = false;
		bSwimPivotUsed = false;
		bFishStrikePending = false;
		return;
	}

	const auto* Player = Cast<AScalebornPlayerController>(PC);
	const bool bBraking = PC->IsInputKeyDown(EKeys::Tab) || (Player && Player->IsGamepadActionDown(EKeys::Gamepad_LeftTrigger));
	const bool bNewBrake = bBraking && !bSwimBrakeHeld;
	bSwimBrakeHeld = bBraking;
	if (!bBraking)
	{
		bSwimPivotUsed = false;
	}
	const float Direction = float(PC->IsInputKeyDown(EKeys::D)) - float(PC->IsInputKeyDown(EKeys::A))
		+ PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftX);
	const bool bCanPivot = !IsTraversalAnimationPlaying() || ActiveClip == int32(ETraversalAnimation::SwimBrake);
	if (bBraking && !bSwimPivotUsed && bCanPivot && FMath::Abs(Direction) > 0.35f)
	{
		bSwimPivotUsed = PlayTraversalAnimation(Direction > 0.f ? ETraversalAnimation::SwimPivotRight : ETraversalAnimation::SwimPivotLeft);
	}
	else if (bNewBrake && !IsTraversalAnimationPlaying())
	{
		PlayTraversalAnimation(ETraversalAnimation::SwimBrake);
	}
	const bool bPivot = ActiveClip == int32(ETraversalAnimation::SwimPivotLeft) || ActiveClip == int32(ETraversalAnimation::SwimPivotRight);
	const bool bPitchInput = FMath::Abs(Dragon.GetPendingMovementInputVector().Z) > 0.2f;
	if (!bPitchInput && (bBraking || (bPivot && IsTraversalAnimationPlaying())))
	{
		Dragon.ConsumeMovementInputVector();
		const float Drag = FMath::Max(0.f, 1.f - 7.f * DeltaTime);
		Move.Velocity.X *= Drag;
		Move.Velocity.Y *= Drag;
		if (bPivot && IsTraversalAnimationPlaying())
		{
			const float Sign = ActiveClip == int32(ETraversalAnimation::SwimPivotRight) ? 1.f : -1.f;
			Dragon.SetActorRotation(FRotator(0.f, Dragon.GetActorRotation().Yaw + 98.f * Sign * DeltaTime, 0.f));
		}
	}
	if (!IsTraversalAnimationPlaying() && (PC->WasInputKeyJustPressed(EKeys::Z) || (Player && Player->ConsumeDragonControl(EKeys::Z))))
	{
		BeginFishCatch(Dragon);
	}
	if (IsTraversalAnimationPlaying()
		&& (ActiveClip == int32(ETraversalAnimation::CatchFishLeft) || ActiveClip == int32(ETraversalAnimation::CatchFishRight)))
	{
		TickFishCatch(Dragon, Move, DeltaTime);
	}
}

bool UScalebornFlightAnimComponent::BeginFishCatch(ACharacter& Dragon)
{
	const FVector Head = Dragon.GetMesh()->GetSocketLocation(TEXT("DEF-head"));
	float BestDistanceSquared = FMath::Square(650.f);
	HuntGroup.Reset();
	HuntSchool.Reset();
	HuntFishIndex = INDEX_NONE;
	FVector Target = Head;
	for (TActorIterator<AScalebornFishGroup> It(GetWorld()); It; ++It)
	{
		const int32 Index = It->FindCatchableFish(Head, BestDistanceSquared);
		if (Index != INDEX_NONE)
		{
			HuntGroup = *It;
			HuntFishIndex = Index;
			Target = It->GetFishLocation(Index);
		}
	}
	for (TActorIterator<AScalebornFishSchool> It(GetWorld()); It; ++It)
	{
		const int32 Index = It->FindCatchableFish(Head, BestDistanceSquared);
		if (Index != INDEX_NONE)
		{
			HuntGroup.Reset();
			HuntSchool = *It;
			HuntFishIndex = Index;
			Target = It->GetFishLocation(Index);
		}
	}
	if (HuntFishIndex == INDEX_NONE)
	{
		return false;
	}
	const bool bRight = FVector::DotProduct(Dragon.GetActorRightVector(), Target - Head) >= 0.f;
	bFishStrikePending = PlayTraversalAnimation(bRight ? ETraversalAnimation::CatchFishRight : ETraversalAnimation::CatchFishLeft);
	return bFishStrikePending;
}

void UScalebornFlightAnimComponent::TickFishCatch(ACharacter& Dragon, UCharacterMovementComponent& Move, float DeltaTime)
{
	if (!bFishStrikePending)
	{
		return;
	}
	AScalebornFishGroup* Group = HuntGroup.Get();
	AScalebornFishSchool* School = HuntSchool.Get();
	if (!Group && !School)
	{
		bFishStrikePending = false;
		return;
	}
	const FVector Target = Group ? Group->GetFishLocation(HuntFishIndex) : School->GetFishLocation(HuntFishIndex);
	const FVector Head = Dragon.GetMesh()->GetSocketLocation(TEXT("DEF-head"));
	const UAnimInstance* Anim = Dragon.GetMesh()->GetAnimInstance();
	const float Time = Anim->Montage_GetPosition(ActiveMontage);
	if (Time < 0.59f)
	{
		const FVector OffsetToFish = Target - Head;
		const FVector TowardFish = OffsetToFish.GetSafeNormal2D();
		if (!TowardFish.IsNearlyZero())
		{
			const float Angle = ActiveClip == int32(ETraversalAnimation::CatchFishRight) ? -22.f : 22.f;
			const float Yaw = FMath::FixedTurn(Dragon.GetActorRotation().Yaw, TowardFish.Rotation().Yaw + Angle, 185.f * DeltaTime);
			Dragon.SetActorRotation(FRotator(0.f, Yaw, 0.f));
			const float Lunge = FMath::SmoothStep(0.25f, 0.44f, Time);
			const float Speed = FMath::Min(FMath::Lerp(110.f, 610.f, Lunge), OffsetToFish.Size2D() * 4.f);
			Move.MaxSwimSpeed = FMath::Max(Move.MaxSwimSpeed, Speed);
			Move.Velocity.X = TowardFish.X * Speed;
			Move.Velocity.Y = TowardFish.Y * Speed;
			Move.Velocity.Z = FMath::Clamp(OffsetToFish.Z * 2.f, -180.f, 180.f);
		}
		return;
	}
	bFishStrikePending = false;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(DragonFishCatch), false, &Dragon);
	for (const TWeakObjectPtr<APhysicsVolume>& Volume : WaterVolumes)
	{
		if (Volume.IsValid())
		{
			Query.AddIgnoredActor(Volume.Get());
		}
	}
	const bool bInReach = FVector::DistSquared(Head, Target) <= FMath::Square(420.f)
		&& !GetWorld()->LineTraceTestByChannel(Head, Target, ECC_Visibility, Query);
	const bool bCaught = bInReach && (Group ? Group->CatchFishForDragon(HuntFishIndex) : School->CatchFishForDragon(HuntFishIndex));
	if (!bCaught)
	{
		StopClip();
	}
}
