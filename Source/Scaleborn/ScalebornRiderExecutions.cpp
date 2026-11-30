#include "ScalebornRiderActionComponent.h"

#include "Animation/AnimSequence.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Controller.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/PackageName.h"
#include "ScalebornExecutable.h"
#include "ScalebornKillCamComponent.h"
#include "ScalebornRiderAnimationComponent.h"
#include "ScalebornWorldBoss.h"
#include "Sound/SoundBase.h"

namespace
{
	constexpr float PromptRange = 188.f;
	constexpr float CrowdRadius = 600.f;
	constexpr float CrowdedAutoChance = .25f;
	constexpr float AlignmentTime = .18f;

	bool HasValidTiming(const FScalebornExecution& Execution)
	{
		if (!FMath::IsFinite(Execution.Duration) || Execution.Duration <= .1f
			|| !Execution.ImpactTimes.IsValidIndex(Execution.FatalImpactIndex))
			return false;
		float LastTime = 0.f;
		for (const float Time : Execution.ImpactTimes)
		{
			if (!FMath::IsFinite(Time) || Time <= LastTime || Time >= 1.f) return false;
			LastTime = Time;
		}
		return true;
	}
}

void UScalebornRiderActionComponent::LoadExecutions()
{
	if (!ExecutionSet.IsNull() && FPackageName::DoesPackageExist(ExecutionSet.ToSoftObjectPath().GetLongPackageName()))
		LoadedExecutionSet = ExecutionSet.LoadSynchronous();
}

bool UScalebornRiderActionComponent::IsPlayingExecution() const
{
	return TechniqueAction == ETechniqueAction::Execution;
}

FName UScalebornRiderActionComponent::GetActiveExecution() const
{
	return ActiveExecution ? ActiveExecution->Name : NAME_None;
}

TOptional<EScalebornExecutionStyle> UScalebornRiderActionComponent::GetExecutionStyle() const
{
	if (EquippedWeapon != EScalebornRiderWeapon::None) return {};
	if (HasDrawnBlades())
		return BladeStyle == EScalebornBladeStyle::Single ? EScalebornExecutionStyle::BladeSingle : EScalebornExecutionStyle::BladeDual;
	switch (UnarmedStyle)
	{
	case EUnarmedStyle::Boxing: return EScalebornExecutionStyle::Boxing;
	case EUnarmedStyle::Capoeira: return EScalebornExecutionStyle::Capoeira;
	default: return EScalebornExecutionStyle::UnarmedDefault;
	}
}

bool UScalebornRiderActionComponent::CanStartExecution(EScalebornExecutionTrigger Trigger) const
{
	if (!LoadedExecutionSet || !CanUseActions() || !IsOnFoot() || FishingPhase != EScalebornFishingPhase::Idle
		|| Rider->GetCharacterMovement()->IsInWater() || CarriedCrate.IsValid() || IsPushingWheelbarrow() || TechniqueAction != ETechniqueAction::None) return false;
	return Trigger == EScalebornExecutionTrigger::Prompted ? CombatAction == ECombatAction::None : CombatAction == ECombatAction::Attack;
}

bool UScalebornRiderActionComponent::FindExecutionAlignment(const ACharacter& Target, const FScalebornExecution& Execution,
	FVector& Destination, FRotator& Facing, bool& bBehind) const
{
	const UCapsuleComponent* Capsule = Rider->GetCapsuleComponent();
	const FVector Start = Rider->GetActorLocation();
	const FVector TargetAt = Target.GetActorLocation();
	const FVector Axis = (TargetAt - Start).GetSafeNormal2D();
	if (Axis.IsNearlyZero()) return false;
	const double Rear = FVector::DotProduct(Target.GetActorForwardVector(), Axis);
	bBehind = Execution.bFromBehind && Rear >= .55;
	if (!bBehind && (!Execution.bFront || Rear > .15)) return false;

	FCollisionQueryParams Query(SCENE_QUERY_STAT(ExecutionClearance), false, Rider);
	Query.AddIgnoredActor(&Target);
	TArray<AActor*> Attached;
	Rider->GetAttachedActors(Attached, true, true);
	Target.GetAttachedActors(Attached, false, true);
	Query.AddIgnoredActors(Attached);
	const float Radius = FMath::Max(Capsule->GetScaledCapsuleRadius(), Execution.ClearanceRadius);
	const float HalfHeight = FMath::Max(Capsule->GetScaledCapsuleHalfHeight(), Radius);
	const float RiderFloor = Start.Z - Capsule->GetScaledCapsuleHalfHeight();
	const float TargetFloor = TargetAt.Z - Target.GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	if (FMath::Abs(RiderFloor - TargetFloor) > Execution.MaxHeightDelta) return false;

	Destination = TargetAt - Axis * Execution.AlignDistance;
	const float Walkable = Rider->GetCharacterMovement()->GetWalkableFloorZ();
	FCollisionObjectQueryParams Surface(ECC_WorldStatic);
	Surface.AddObjectTypesToQuery(ECC_WorldDynamic);
	const FVector Mid = (Start + Destination) * .5;
	for (const FVector& Sample : {Start, Mid, Destination, TargetAt})
	{
		FHitResult Floor;
		const FVector At(Sample.X, Sample.Y, RiderFloor);
		if (!GetWorld()->LineTraceSingleByObjectType(Floor, At + FVector(0, 0, 42), At - FVector(0, 0, 48), Surface, Query)
			|| Floor.ImpactNormal.Z < Walkable || FMath::Abs(Floor.ImpactPoint.Z - TargetFloor) > Execution.MaxHeightDelta)
			return false;
		if (Sample == Destination) Destination.Z = Floor.ImpactPoint.Z + Capsule->GetScaledCapsuleHalfHeight() + 2.f;
	}

	FHitResult Hit;
	FCollisionObjectQueryParams Clearance = Surface;
	Clearance.AddObjectTypesToQuery(ECC_Pawn);
	const FCollisionShape Space = FCollisionShape::MakeCapsule(Radius - 2.f, HalfHeight - 4.f);
	if (GetWorld()->SweepSingleByObjectType(Hit, Start, Destination, FQuat::Identity, Clearance, Space, Query)) return false;
	if (GetWorld()->LineTraceTestByObjectType(Destination + FVector(0, 0, 40), TargetAt + FVector(0, 0, 38), Surface, Query))
		return false;
	Facing = Axis.Rotation();
	return true;
}

const FScalebornExecution* UScalebornRiderActionComponent::ChooseExecution(const ACharacter& Target,
	EScalebornExecutionTrigger Trigger, bool bPick, FName Requested) const
{
	const auto* Victim = Cast<IScalebornExecutable>(&Target);
	const TOptional<EScalebornExecutionStyle> Style = GetExecutionStyle();
	if (!Style || !Victim || !Victim->CanBeExecuted(Trigger == EScalebornExecutionTrigger::Prompted)) return nullptr;
	const FName Skeleton = Victim->GetExecutionSkeletonKey();
	const EScalebornExecutionEnemyRole Role = Victim->GetExecutionRole();
	const double Now = GetWorld()->GetRealTimeSeconds();
	TArray<const FScalebornExecution*, TInlineAllocator<8>> Matches;
	for (const FScalebornExecution& Entry : LoadedExecutionSet->Executions)
	{
		if (Entry.Style != *Style || Entry.Trigger != Trigger || Entry.Name.IsNone() || Entry.AttackerClip.IsNull()
			|| Role < Entry.MinEnemyRole || !FMath::IsFinite(Entry.Weight) || Entry.Weight <= 0.f
			|| (!Requested.IsNone() && Requested != Entry.Name) || !HasValidTiming(Entry)) continue;
		const double* LastTime = ExecutionCooldowns.Find(Entry.Name);
		if (Requested.IsNone() && LastTime && Now - *LastTime < Entry.Cooldown) continue;
		const auto* Clip = Entry.VictimClip.Find(Skeleton);
		if (!Clip || Clip->IsNull()) continue;
		FVector Destination;
		FRotator Facing;
		bool bBehind;
		if (!FindExecutionAlignment(Target, Entry, Destination, Facing, bBehind)) continue;
		if (!bPick) return &Entry;
		Matches.Add(&Entry);
	}
	if (Matches.IsEmpty()) return nullptr;
	if (Matches.ContainsByPredicate([this](const FScalebornExecution* Entry) { return Entry->Name != LastExecution; }))
		Matches.RemoveAll([this](const FScalebornExecution* Entry) { return Entry->Name == LastExecution; });
	float TotalWeight = 0.f;
	for (const auto* Entry : Matches) TotalWeight += Entry->Weight;
	float Roll = FMath::FRandRange(0.f, TotalWeight);
	for (const auto* Entry : Matches)
	{
		Roll -= Entry->Weight;
		if (Roll <= 0.f) return Entry;
	}
	return Matches.Last();
}

ACharacter* UScalebornRiderActionComponent::FindPromptedExecutionTarget() const
{
	if (!CanStartExecution(EScalebornExecutionTrigger::Prompted) || !GetExecutionStyle()) return nullptr;
	const FVector Origin = Rider->GetActorLocation();
	const FVector Facing = FRotator(0, Rider->GetController()->GetControlRotation().Yaw, 0).Vector();
	ACharacter* Best = nullptr;
	double Nearest = FMath::Square(PromptRange);
	for (TActorIterator<ACharacter> It(GetWorld()); It; ++It)
	{
		if (!It->GetClass()->ImplementsInterface(UScalebornExecutable::StaticClass())) continue;
		const FVector Offset = It->GetActorLocation() - Origin;
		const double Distance = Offset.SizeSquared2D();
		if (Distance >= Nearest || FVector::DotProduct(Facing, Offset.GetSafeNormal2D()) < .62
			|| !ChooseExecution(**It, EScalebornExecutionTrigger::Prompted, false)) continue;
		Best = *It;
		Nearest = Distance;
	}
	return Best;
}

bool UScalebornRiderActionComponent::TryPromptedExecution()
{
	ACharacter* Target = FindPromptedExecutionTarget();
	const auto* Entry = Target ? ChooseExecution(*Target, EScalebornExecutionTrigger::Prompted, true) : nullptr;
	return Entry && StartExecution(*Target, *Entry);
}

bool UScalebornRiderActionComponent::TryAutoExecution(AActor& Target, float Damage, bool bBreaksGuard)
{
	const auto* Victim = Cast<IScalebornExecutable>(&Target);
	if (!Victim || !CanStartExecution(EScalebornExecutionTrigger::Auto) || !GetExecutionStyle()
		|| GetWorld()->GetRealTimeSeconds() < NextAutoExecution || !Victim->WouldDieFrom(Damage, *Rider, bBreaksGuard))
		return false;
	auto& Enemy = *CastChecked<ACharacter>(&Target);
	const auto* Entry = ChooseExecution(Enemy, EScalebornExecutionTrigger::Auto, true);
	if (!Entry) return false;

	for (TActorIterator<ACharacter> It(GetWorld()); It; ++It)
	{
		if (*It == &Target || FVector::DistSquared(It->GetActorLocation(), Enemy.GetActorLocation()) > FMath::Square(CrowdRadius))
			continue;
		const auto* Other = Cast<IScalebornExecutable>(*It);
		const auto* Boss = Cast<AScalebornWorldBoss>(*It);
		if ((Other && Other->GetExecutionRole() != EScalebornExecutionEnemyRole::None) || (Boss && Boss->IsEngaged()))
		{
			if (FMath::FRand() >= CrowdedAutoChance) return false;
			break;
		}
	}
	return StartExecution(Enemy, *Entry);
}

bool UScalebornRiderActionComponent::StartExecution(ACharacter& Target, const FScalebornExecution& Entry)
{
	auto* Victim = CastChecked<IScalebornExecutable>(&Target);
	const auto* VictimAsset = Entry.VictimClip.Find(Victim->GetExecutionSkeletonKey());
	UAnimSequence* PartnerClip = VictimAsset ? VictimAsset->LoadSynchronous() : nullptr;
	UAnimSequence* AttackClip = Entry.AttackerClip.LoadSynchronous();
	FVector Destination;
	FRotator Facing;
	bool bBehind;
	if (!PartnerClip || !AttackClip || PartnerClip->GetPlayLength() <= 0.f || AttackClip->GetPlayLength() <= 0.f
		|| !Rider->GetMesh()->GetSkeletalMeshAsset()
		|| AttackClip->GetSkeleton() != Rider->GetMesh()->GetSkeletalMeshAsset()->GetSkeleton()
		|| !FindExecutionAlignment(Target, Entry, Destination, Facing, bBehind)) return false;

	if (!Victim->BeginExecutionVictim(*Rider, *PartnerClip, Entry.Duration)) return false;
	const FName ClipId(FString::Printf(TEXT("Executions/%s"), *Entry.Name.ToString()));
	Animation->RegisterExecutionAnimation(ClipId, Entry.AttackerClip);
	if (!BeginCombat(ECombatAction::Technique, ClipId, false, AttackClip->GetPlayLength() / Entry.Duration, true, .1f))
	{
		Victim->EndExecutionVictim();
		return false;
	}

	StopParagonLocomotion();
	UpdateWeaponPackPreview();
	TechniqueAction = ETechniqueAction::Execution;
	ExecutionTarget = &Target;
	ActiveExecution = Entry;
	ExecutionImpact = 0;
	ExecutionStart = Rider->GetActorLocation();
	ExecutionDestination = Destination;
	Rider->SetActorRotation(Facing);
	Target.SetActorRotation(FRotator(0, Facing.Yaw + (bBehind ? 0.f : 180.f) + Entry.AlignYawOffset, 0));
	Rider->StopJumping();
	Rider->GetCharacterMovement()->StopMovementImmediately();
	Rider->GetCharacterMovement()->DisableMovement();
	LockMovement();
	bExecutionRiderDamageable = Rider->CanBeDamaged();
	Rider->SetCanBeDamaged(false);

	bExecutionIgnoreTarget = !Rider->GetCapsuleComponent()->CopyArrayOfMoveIgnoreActors().Contains(&Target);
	bExecutionIgnoreRider = !Target.GetCapsuleComponent()->CopyArrayOfMoveIgnoreActors().Contains(Rider);
	if (bExecutionIgnoreTarget) Rider->GetCapsuleComponent()->IgnoreActorWhenMoving(&Target, true);
	if (bExecutionIgnoreRider) Target.GetCapsuleComponent()->IgnoreActorWhenMoving(Rider, true);

	// Take the first alignment step before the montage and camera are evaluated again.
	Rider->SetActorLocation(FMath::Lerp(ExecutionStart, ExecutionDestination, .12), true);
	if (auto* Cam = Rider->FindComponentByClass<UScalebornKillCamComponent>())
	{
		UStaticMeshComponent* Blade = nullptr;
		if (BladeStyle == EScalebornBladeStyle::Single) Blade = LeftBlade.Get();
		if (BladeStyle == EScalebornBladeStyle::Dual) Blade = RightBlade.Get();
		Cam->StartExecutionShot(Target, Entry, Blade);
	}
	LastExecution = Entry.Name;
	const double Now = GetWorld()->GetRealTimeSeconds();
	ExecutionCooldowns.Add(Entry.Name, Now);
	NextAutoExecution = Now + 20.0;
	return true;
}

void UScalebornRiderActionComponent::TickExecution(float DeltaTime)
{
	ACharacter* Target = ExecutionTarget.Get();
	auto* Victim = Cast<IScalebornExecutable>(Target);
	const bool bFatalApplied = ActiveExecution && ExecutionImpact > ActiveExecution->FatalImpactIndex;
	if (!ActiveExecution || !Victim || (!bFatalApplied && !Target->CanBeDamaged()) || !Victim->IsExecutionVictim(*Rider)
		|| !Rider->GetController() || Animation->IsSeated() || Animation->IsRideTransitionActive()
		|| Rider->GetCharacterMovement()->IsInWater() || Rider->GetCharacterMovement()->MovementMode != MOVE_None)
	{
		FinishTechnique();
		return;
	}

	const auto& Entry = *ActiveExecution;
	const float PriorTime = Elapsed;
	Elapsed += DeltaTime;
	if (PriorTime < AlignmentTime)
	{
		const double Alpha = FMath::SmoothStep(0., 1., FMath::Clamp(static_cast<double>(Elapsed / AlignmentTime), 0., 1.));
		const FVector Next = FMath::Lerp(ExecutionStart, ExecutionDestination, FMath::Max(.12, Alpha));
		FHitResult Hit;
		Rider->SetActorLocation(Next, true, &Hit);
		if (Hit.IsValidBlockingHit() || Hit.bStartPenetrating)
		{
			FinishTechnique();
			return;
		}
	}

	const float Progress = FMath::Clamp(Elapsed / Entry.Duration, 0.f, 1.f);
	auto* Cam = Rider->FindComponentByClass<UScalebornKillCamComponent>();
	if (Cam) Cam->UpdateExecutionProgress(Progress);
	while (Entry.ImpactTimes.IsValidIndex(ExecutionImpact) && Progress >= Entry.ImpactTimes[ExecutionImpact])
	{
		const int32 Index = ExecutionImpact++;
		const bool bFatal = Index == Entry.FatalImpactIndex;
		const FVector Point = IScalebornExecutable::GetExecutionImpactPoint(*Target, Entry.VictimImpactBone);
		if (USoundBase* Sound = Entry.ImpactSound.LoadSynchronous())
			UGameplayStatics::PlaySoundAtLocation(this, Sound, Point, bFatal ? 1.f : .65f);
		Victim->OnExecutionImpact(Index, bFatal, Point);
		if (!IsPlayingExecution()) return;
		if (!IsValid(Target))
		{
			FinishTechnique();
			return;
		}
		if (Cam) Cam->PlayImpact(bFatal);
	}
	if (Progress >= 1.f)
	{
		if (Cam) Cam->EndShot(true);
		FinishTechnique();
	}
}

void UScalebornRiderActionComponent::ClearExecution()
{
	if (!ActiveExecution) return;
	if (ACharacter* Target = ExecutionTarget.Get())
	{
		if (bExecutionIgnoreTarget) Rider->GetCapsuleComponent()->IgnoreActorWhenMoving(Target, false);
		if (bExecutionIgnoreRider) Target->GetCapsuleComponent()->IgnoreActorWhenMoving(Rider, false);
		if (auto* Victim = Cast<IScalebornExecutable>(Target); Victim && Victim->IsExecutionVictim(*Rider))
			Victim->EndExecutionVictim(ActiveExecution->bRagdollOnRelease, Target->GetActorLocation() - Rider->GetActorLocation());
	}
	if (auto* Cam = Rider->FindComponentByClass<UScalebornKillCamComponent>())
	{
		if (Elapsed < ActiveExecution->Duration) Cam->EndShot();
	}
	Rider->SetCanBeDamaged(bExecutionRiderDamageable);
	if (Rider->GetCharacterMovement()->MovementMode == MOVE_None && !Animation->IsSeated())
		Rider->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	ExecutionTarget.Reset();
	ActiveExecution.Reset();
}

bool UScalebornRiderActionComponent::PlayExecutionForTest(ACharacter* Target, FName Name)
{
#if WITH_EDITOR
	if (!Target || Name.IsNone() || !GetWorld()->IsPlayInEditor()) return false;
	// Exercise the same start and alignment path while picking a specific entry in PIE.
	for (const auto Trigger : { EScalebornExecutionTrigger::Prompted, EScalebornExecutionTrigger::Auto })
	{
		if (!CanStartExecution(EScalebornExecutionTrigger::Prompted)) return false;
		if (const auto* Entry = ChooseExecution(*Target, Trigger, true, Name)) return StartExecution(*Target, *Entry);
	}
#endif
	return false;
}
