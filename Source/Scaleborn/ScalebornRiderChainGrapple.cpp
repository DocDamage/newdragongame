#include "ScalebornRiderActionComponent.h"

#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "ScalebornBeachSentry.h"
#include "ScalebornGuardBreakDamage.h"
#include "ScalebornPopulationCharacter.h"
#include "ScalebornRiderAnimationComponent.h"

namespace ScalebornChainGrapple
{
	constexpr double Reach = 480.0;
	constexpr float Latch = .80f;
	const FCollisionObjectQueryParams SolidObjects = [] {
		FCollisionObjectQueryParams Objects(ECC_WorldStatic);
		Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
		return Objects;
	}();

	bool CanGrab(const ACharacter& Target, const USkeleton* SentrySkeleton)
	{
		if (const auto* Sentry = Cast<AScalebornBeachSentry>(&Target))
		{
			const USkeletalMesh* Mesh = Sentry->GetMesh()->GetSkeletalMeshAsset();
			return SentrySkeleton && Mesh && Mesh->GetSkeleton() == SentrySkeleton && Sentry->CanJoinPairedMove();
		}
		if (const auto* Enemy = Cast<AScalebornPopulationCharacter>(&Target)) return Enemy->CanJoinChainGrapple();
		return false;
	}

	bool IsPartner(const ACharacter& Target, const ACharacter& Rider)
	{
		if (const auto* Sentry = Cast<AScalebornBeachSentry>(&Target)) return Sentry->IsPairedWith(Rider);
		if (const auto* Enemy = Cast<AScalebornPopulationCharacter>(&Target)) return Enemy->IsChainGrappledBy(Rider);
		return false;
	}

	FVector GripPoint(const ACharacter& Target)
	{
		return Target.GetActorLocation() + FVector::UpVector * (Target.GetCapsuleComponent()->GetScaledCapsuleHalfHeight() * .34);
	}

	bool GroundCenter(const ACharacter& Target, const ACharacter& Rider, const FVector& Near, FVector& Grounded)
	{
		const double Half = Target.GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		const FVector Feet = Near - FVector::UpVector * Half;
		FCollisionQueryParams Query(SCENE_QUERY_STAT(ChainGrappleGround), false, &Target);
		Query.AddIgnoredActor(&Rider);
		FHitResult Floor;
		if (!Target.GetWorld()->LineTraceSingleByObjectType(Floor, Feet + FVector::UpVector * 52.0,
			Feet - FVector::UpVector * 76.0, SolidObjects, Query) || !Target.GetCharacterMovement()->IsWalkable(Floor)
			|| !Floor.GetActor() || Floor.GetActor()->GetClass()->GetName().Contains(TEXT("Water"))) return false;
		Grounded = FVector(Near.X, Near.Y, Floor.ImpactPoint.Z + Half + 2.15);
		return true;
	}
}

bool UScalebornRiderActionComponent::CanReachChainTarget(const ACharacter& Target) const
{
	using namespace ScalebornChainGrapple;
	const FVector Offset = Target.GetActorLocation() - Rider->GetActorLocation();
	const double FeetDifference = Offset.Z + Rider->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()
		- Target.GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	if (Offset.SizeSquared2D() > FMath::Square(Reach + 15.0) || FMath::Abs(FeetDifference) > 65.0) return false;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(ChainGrappleReach), false, Rider);
	Query.AddIgnoredActor(&Target);
	TArray<AActor*> Attached;
	Rider->GetAttachedActors(Attached);
	Query.AddIgnoredActors(Attached);
	FHitResult Block;
	return !GetWorld()->SweepSingleByObjectType(Block, GripPoint(*Rider), GripPoint(Target),
		FQuat::Identity, SolidObjects, FCollisionShape::MakeSphere(14.f), Query);
}

ACharacter* UScalebornRiderActionComponent::FindChainGrappleTarget() const
{
	using namespace ScalebornChainGrapple;
	if (EquippedWeapon != EScalebornRiderWeapon::ChainKnives || !CanUseActions() || !IsOnFoot()
		|| IsCrawling() || CombatAction != ECombatAction::None || FishingPhase != EScalebornFishingPhase::Idle) return nullptr;

	const FVector At = Rider->GetActorLocation();
	const FVector Facing = FRotator(0.f, Rider->GetControlRotation().Yaw, 0.f).Vector();
	const USkeletalMesh* Mesh = Rider->GetMesh()->GetSkeletalMeshAsset();
	const USkeleton* Skeleton = Mesh ? Mesh->GetSkeleton() : nullptr;
	TArray<FOverlapResult> Candidates;
	GetWorld()->OverlapMultiByObjectType(Candidates, At, FQuat::Identity, FCollisionObjectQueryParams(ECC_Pawn),
		FCollisionShape::MakeSphere(Reach), FCollisionQueryParams(SCENE_QUERY_STAT(ChainGrappleTargets), false, Rider));
	ACharacter* Best = nullptr;
	double BestScore = 0.0;
	for (const FOverlapResult& Candidate : Candidates)
	{
		auto* Target = Cast<ACharacter>(Candidate.GetActor());
		if (!Target) continue;
		const FVector Offset = Target->GetActorLocation() - At;
		const double Distance = Offset.Size2D();
		const double Aim = FVector::DotProduct(Facing, Offset.GetSafeNormal2D());
		const double Score = Aim - .18 * Distance / Reach;
		if (Aim < .84 || Distance > Reach || Score <= BestScore || !CanGrab(*Target, Skeleton)
			|| !CanReachChainTarget(*Target)) continue;
		Best = Target;
		BestScore = Score;
	}
	return Best;
}

FString UScalebornRiderActionComponent::GetChainGrapplePrompt() const
{
	if (TechniqueAction != ETechniqueAction::ChainGrapple)
		return FindChainGrappleTarget() ? TEXT("E / Y Chain grab") : FString();
	if (ChainGrappleStage == EChainGrapple::Hold || ChainGrappleStage == EChainGrapple::Pull)
		return TEXT("LMB / X Slam   V / B Throw   E / Y Release");
	return TEXT("Q / LB Cancel");
}

bool UScalebornRiderActionComponent::TryChainGrapple()
{
	if (TechniqueAction == ETechniqueAction::ChainGrapple)
	{
		if ((ChainGrappleStage == EChainGrapple::Pull || ChainGrappleStage == EChainGrapple::Hold)
			&& !StartChainGrappleStage(EChainGrapple::Release)) FinishTechnique();
		return true;
	}
	ACharacter* Target = FindChainGrappleTarget();
	if (!Target || !StartChainGrappleStage(EChainGrapple::Cast)) return false;
	ChainGrappleTarget = Target;
	ChainTravelEnd = ScalebornChainGrapple::GripPoint(*Target);
	TechniqueAction = ETechniqueAction::ChainGrapple;
	Rider->SetActorRotation((Target->GetActorLocation() - Rider->GetActorLocation()).GetSafeNormal2D().Rotation());
	Rider->GetCharacterMovement()->StopMovementImmediately();
	LockMovement();
	return true;
}

bool UScalebornRiderActionComponent::StartChainGrappleStage(EChainGrapple Stage, float ThrowSide)
{
	using EReaction = EScalebornChainReaction;
	const TCHAR* RiderClip = nullptr;
	const TCHAR* SentryClip = nullptr;
	EReaction Reaction = EReaction::Count;
	float Duration = .55f;
	switch (Stage)
	{
	case EChainGrapple::Cast: RiderClip = TEXT("GrappleCast"); break;
	case EChainGrapple::Miss: RiderClip = TEXT("GrappleMiss"); Duration = .39f; break;
	case EChainGrapple::Pull:
		RiderClip = TEXT("GrapplePull"); SentryClip = TEXT("VictimPull"); Reaction = EReaction::Pull; Duration = .76f; break;
	case EChainGrapple::Hold:
		RiderClip = TEXT("GrappleHold"); SentryClip = TEXT("VictimHold"); Reaction = EReaction::Hold; Duration = 1.50f; break;
	case EChainGrapple::Slam:
		RiderClip = TEXT("GrappleSlam"); SentryClip = TEXT("VictimSlam"); Reaction = EReaction::Slam; Duration = 1.05f; break;
	case EChainGrapple::Throw:
		RiderClip = ThrowSide < -.35f ? TEXT("GrappleThrowLeft") : ThrowSide > .35f ? TEXT("GrappleThrowRight") : TEXT("GrappleThrow");
		SentryClip = TEXT("VictimThrow"); Reaction = EReaction::Throw; Duration = 1.12f; break;
	case EChainGrapple::Release:
		RiderClip = TEXT("GrappleRelease"); SentryClip = TEXT("VictimRelease"); Reaction = EReaction::Release; Duration = .52f; break;
	}
	const FName PlayerId(FString(TEXT("DualWield/ChainKnives/")) + RiderClip);
	const float Length = Animation->GetClipLength(PlayerId);
	const bool bLoop = Stage == EChainGrapple::Hold;
	if (Length <= 0.f || !BeginCombat(ECombatAction::Technique, PlayerId, bLoop, Length / Duration, true)) return false;

	if (SentryClip)
	{
		if (auto* Sentry = Cast<AScalebornBeachSentry>(ChainGrappleTarget.Get()))
		{
			const FName VictimId(FString(TEXT("DualWield/ChainKnives/")) + SentryClip);
			UAnimSequence* Clip = Animation->GetPairedAnimation(VictimId);
			if (!Clip || !Sentry->PlayPairedAnimation(*Rider, VictimId, *Clip, Duration, bLoop)) return false;
		}
		else if (auto* Enemy = Cast<AScalebornPopulationCharacter>(ChainGrappleTarget.Get()))
		{
			if (!Enemy->PlayChainReaction(*Rider, Reaction, Duration, bLoop)) return false;
		}
		else return false;
	}
	ChainGrappleStage = Stage;
	return true;
}

void UScalebornRiderActionComponent::QueueChainGrappleFinisher(bool bThrow, float ThrowSide)
{
	if (ChainGrappleStage != EChainGrapple::Pull && ChainGrappleStage != EChainGrapple::Hold) return;
	QueuedChainFinisher = bThrow ? EChainGrapple::Throw : EChainGrapple::Slam;
	ChainThrowSide = ThrowSide;
}

void UScalebornRiderActionComponent::TickChainGrapple(float Progress)
{
	using namespace ScalebornChainGrapple;
	ACharacter* Target = ChainGrappleTarget.Get();
	if (!IsOnFoot() || Rider->GetController() != MovementLockController.Get())
	{
		FinishTechnique();
		return;
	}
	if (ChainGrappleStage == EChainGrapple::Cast)
	{
		if (Progress < Latch) return;
		const USkeletalMesh* Mesh = Rider->GetMesh()->GetSkeletalMeshAsset();
		const FVector Offset = Target ? Target->GetActorLocation() - Rider->GetActorLocation() : FVector::ZeroVector;
		const FVector Direction = Offset.GetSafeNormal2D();
		FVector Landing;
		const double Gap = Rider->GetCapsuleComponent()->GetScaledCapsuleRadius() + 30.0
			+ (Target ? Target->GetCapsuleComponent()->GetScaledCapsuleRadius() : 0.0);
		if (Target && CanGrab(*Target, Mesh ? Mesh->GetSkeleton() : nullptr) && CanReachChainTarget(*Target)
			&& FVector::DotProduct(Direction, Rider->GetActorForwardVector()) > .80
			&& GroundCenter(*Target, *Rider, Target->GetActorLocation() - Direction * FMath::Max(0.0, Offset.Size2D() - Gap), Landing)
			&& StartChainGrappleStage(EChainGrapple::Pull))
		{
			Target->SetActorRotation((-Direction).Rotation());
			ChainTravelOrigin = Target->GetActorLocation();
			ChainTravelEnd = Landing;
			return;
		}
		ChainGrappleTarget.Reset();
		if (!StartChainGrappleStage(EChainGrapple::Miss)) FinishTechnique();
		return;
	}
	if (ChainGrappleStage == EChainGrapple::Miss)
	{
		if (Progress >= 1.f) FinishTechnique();
		return;
	}
	if (!Target || !IsPartner(*Target, *Rider))
	{
		FinishTechnique();
		return;
	}
	if (ChainGrappleStage == EChainGrapple::Pull)
	{
		FVector Next = FMath::Lerp(ChainTravelOrigin, ChainTravelEnd, FMath::SmoothStep(.09f, .93f, Progress));
		FHitResult Block;
		if (!GroundCenter(*Target, *Rider, Next, Next))
		{
			FinishTechnique();
			return;
		}
		Target->SetActorLocation(Next, true, &Block);
		if (Block.bBlockingHit) FinishTechnique();
		else if (Progress >= 1.f && !StartChainGrappleStage(EChainGrapple::Hold)) FinishTechnique();
		return;
	}
	if (ChainGrappleStage == EChainGrapple::Hold)
	{
		if (QueuedChainFinisher.IsSet())
		{
			const EChainGrapple Next = QueuedChainFinisher.GetValue();
			const bool bThrow = Next == EChainGrapple::Throw;
			const FVector Forward = Rider->GetActorForwardVector();
			const FVector Side = Rider->GetActorRightVector();
			ChainTravelOrigin = ChainTravelEnd = Target->GetActorLocation();
			const FVector Offset = !bThrow ? Forward * 32.0 : FMath::Abs(ChainThrowSide) > .35f
				? Forward * 100.0 + Side * (275.0 * FMath::Sign(ChainThrowSide)) : Forward * 335.0;
			for (double Fraction : {1.0, .65, .30})
				if (GroundCenter(*Target, *Rider, ChainTravelOrigin + Offset * Fraction, ChainTravelEnd)) break;
			QueuedChainFinisher.Reset();
			if (!StartChainGrappleStage(Next, ChainThrowSide)) FinishTechnique();
		}
		else if (Progress >= 1.f && !StartChainGrappleStage(EChainGrapple::Release)) FinishTechnique();
		return;
	}
	if (ChainGrappleStage == EChainGrapple::Release)
	{
		if (Progress >= 1.f) FinishTechnique();
		return;
	}

	const bool bThrow = ChainGrappleStage == EChainGrapple::Throw;
	const float Flight = FMath::SmoothStep(bThrow ? .32f : .22f, .84f, Progress);
	const FVector Next = FMath::Lerp(ChainTravelOrigin, ChainTravelEnd, Flight)
		+ FVector::UpVector * (FMath::Sin(PI * Flight) * (bThrow ? 94.0 : 71.0));
	FHitResult Block;
	Target->SetActorLocation(Next, true, &Block);
	if (Progress >= 1.f || Block.bBlockingHit) FinishChainGrapple(bThrow ? 41.f : 54.f);
}

void UScalebornRiderActionComponent::FinishChainGrapple(float Damage)
{
	const auto Target = ChainGrappleTarget;
	FinishTechnique();
	if (Target.IsValid())
		UGameplayStatics::ApplyDamage(Target.Get(), Damage, Rider->GetController(), Rider, UScalebornGuardBreakDamage::StaticClass());
}

void UScalebornRiderActionComponent::ClearChainGrapple()
{
	if (ACharacter* Target = ChainGrappleTarget.Get(); Target && Rider && ScalebornChainGrapple::IsPartner(*Target, *Rider))
	{
		if (auto* Sentry = Cast<AScalebornBeachSentry>(Target))
		{
			Sentry->EndPairedAnimation();
			if (Sentry->CanBeDamaged()) Sentry->GetCharacterMovement()->SetMovementMode(MOVE_Falling);
		}
		else if (auto* Enemy = Cast<AScalebornPopulationCharacter>(Target)) Enemy->EndChainReaction();
	}
	ChainGrappleTarget.Reset();
	QueuedChainFinisher.Reset();
	ChainThrowSide = 0.f;
}

TOptional<FVector> UScalebornRiderActionComponent::GetChainGrappleBladeGoal(float Progress) const
{
	using namespace ScalebornChainGrapple;
	if (TechniqueAction != ETechniqueAction::ChainGrapple) return {};
	const FVector Hand = Rider->GetMesh()->GetSocketLocation(TEXT("hand_r"));
	const ACharacter* Target = ChainGrappleTarget.Get();
	const FVector Goal = Target ? GripPoint(*Target) : ChainTravelEnd;
	float Extend = 1.f;
	switch (ChainGrappleStage)
	{
	case EChainGrapple::Cast: Extend = FMath::SmoothStep(.18f, Latch, Progress); break;
	case EChainGrapple::Miss:
	case EChainGrapple::Release: Extend = 1.f - FMath::SmoothStep(0.f, .84f, Progress); break;
	case EChainGrapple::Slam: Extend = 1.f - FMath::SmoothStep(.69f, .96f, Progress); break;
	case EChainGrapple::Throw: Extend = 1.f - FMath::SmoothStep(.32f, .62f, Progress); break;
	default: break;
	}
	if (Extend <= KINDA_SMALL_NUMBER) return {};
	return FMath::Lerp(Hand, Goal, Extend);
}
