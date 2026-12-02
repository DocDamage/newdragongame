#include "ScalebornPopulationCharacter.h"
#include "ScalebornWarCamp.h"

#include "HAL/IConsoleManager.h"
#include "Misc/ScopeExit.h"
#include "ScalebornNpcSmokingComponent.h"

#include "Animation/AnimSequence.h"
#include "Animation/AnimSingleNodeInstance.h"
#include "Engine/DamageEvents.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/PackageName.h"
#include "ScalebornFabGameplay.h"
#include "ScalebornHitReaction.h"
#include "ScalebornPlayerController.h"
#include "ScalebornRiderActionComponent.h"

namespace
{
	using ERole = EScalebornPopulationRole;
	TAutoConsoleVariable<bool> PopulationObservedGait(
		TEXT("scaleborn.Locomotion.PopulationObservedGait"), false,
		TEXT("Use completed synchronous movement for population walk and run poses. Set before entering the map."), ECVF_Default);
	const FName Damageable(TEXT("ScalebornDamageable"));
	const TCHAR* const ChainReactionNames[] = {
		TEXT("A_GatherChainPull"), TEXT("A_GatherChainHold"), TEXT("A_GatherChainSlam"),
		TEXT("A_GatherChainThrow"), TEXT("A_GatherChainRelease")
	};
	static_assert(UE_ARRAY_COUNT(ChainReactionNames) == static_cast<int32>(EScalebornChainReaction::Count));

	UAnimSequence* LoadPopulationClip(const FString& Folder, const TCHAR* Name, const USkeletalMesh& Mesh)
	{
		const FString Package = Folder / Name;
		if (!FPackageName::DoesPackageExist(Package)) return nullptr;
		UAnimSequence* Clip = LoadObject<UAnimSequence>(nullptr, *(Package + TEXT(".") + Name));
		return Clip && Clip->GetSkeleton() == Mesh.GetSkeleton() && Clip->GetPlayLength() > .25f ? Clip : nullptr;
	}
}

AScalebornPopulationCharacter::AScalebornPopulationCharacter()
{
	AmbientSmoking = CreateDefaultSubobject<UScalebornNpcSmokingComponent>(TEXT("AmbientSmoking"));
	PrimaryActorTick.bCanEverTick = true;
	Tags.Add(TEXT("ScalebornPopulation"));
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	SetCanBeDamaged(false);

	VisualPivot = CreateDefaultSubobject<USceneComponent>(TEXT("VisualPivot"));
	VisualPivot->SetupAttachment(RootComponent);
	GetMesh()->SetupAttachment(VisualPivot);
	GetMesh()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
	StaticVisual = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("StaticVisual"));
	StaticVisual->SetupAttachment(VisualPivot);
	StaticVisual->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	auto* Movement = GetCharacterMovement();
	Movement->bRunPhysicsWithNoController = true;
	Movement->bCanWalkOffLedges = false;
	Movement->MaxStepHeight = 45.f;
	Movement->MaxAcceleration = 1300.f;
	Movement->BrakingDecelerationWalking = 1700.f;
}

void AScalebornPopulationCharacter::BeginPlay()
{
	Super::BeginPlay();
	// Async output broadcasts before it applies the teleport and base state for this update.
	const IConsoleVariable* AsyncMovement = IConsoleManager::Get().FindConsoleVariable(TEXT("p.AsyncCharacterMovement"));
	bObserveGroundGait = PopulationObservedGait.GetValueOnGameThread() && (!AsyncMovement || AsyncMovement->GetInt() == 0);
	if (bObserveGroundGait)
		OnCharacterMovementUpdated.AddDynamic(this, &AScalebornPopulationCharacter::ObserveGroundGait);
}

FVector2D AScalebornPopulationCharacter::CapsuleSize(float Height, ERole InRole)
{
	// Heavy regular enemies can tower over Scarlett while keeping their bodies in melee range.
	if (InRole == ERole::Heavy) Height = FMath::Min(Height, 265.f);
	const float Width = InRole == ERole::Animal ? .36f : (InRole == ERole::Heavy ? .24f : .19f);
	return FVector2D(FMath::Clamp(Height * Width, 24.f, 80.f), Height * .5f);
}

bool AScalebornPopulationCharacter::IsFriendly() const
{
	return Role == ERole::Resident || Role == ERole::Animal;
}

bool AScalebornPopulationCharacter::IsStriking() const
{
	return Action == EAction::Strike || Action == EAction::AltStrike || Action == EAction::FollowUp || Action == EAction::PowerStrike;
}

bool AScalebornPopulationCharacter::IsEvading() const
{
	return Action == EAction::EvadeLeft || Action == EAction::EvadeRight;
}

bool AScalebornPopulationCharacter::IsStaggering() const
{
	return Action == EAction::Stagger || Action == EAction::StaggerSide || Action == EAction::StaggerLeft;
}

bool AScalebornPopulationCharacter::IsFallingOnDefeat() const
{
	return Action == EAction::Defeated || Action == EAction::FallBack;
}

const TCHAR* AScalebornPopulationCharacter::AnimationName(EAction State)
{
	const TCHAR* Names[] = {TEXT("A_GatherIdle"), TEXT("A_GatherWalk"), TEXT("A_GatherRun"),
		TEXT("A_GatherObserve"), TEXT("A_GatherRoutine"), TEXT("A_GatherGreet"), TEXT("A_GatherExplain"),
		TEXT("A_GatherListen"), TEXT("A_GatherAlert"), TEXT("A_GatherStrike"), TEXT("A_GatherAltStrike"),
		TEXT("A_GatherFollowUp"), TEXT("A_GatherRecover"), TEXT("A_GatherReact"), TEXT("A_GatherReactSide"), TEXT("A_GatherFall"),
		TEXT("A_GatherNotice"), TEXT("A_GatherSignal"), TEXT("A_GatherFarewell"), TEXT("A_GatherStartled"), TEXT("A_GatherStretch"),
		TEXT("A_GatherGuard"), TEXT("A_GatherThreaten"), TEXT("A_GatherPowerStrike"), TEXT("A_GatherEvadeLeft"),
		TEXT("A_GatherEvadeRight"), TEXT("A_GatherReactLeft"), TEXT("A_GatherFallBack"), TEXT("A_BitpartShift"),
		TEXT("A_BitpartYawn"), TEXT("A_BitpartWipeBrow"), TEXT("A_BitpartScratch"), TEXT("A_BitpartStretch"),
		TEXT("A_BitpartWeed"), TEXT("A_BitpartDance")};
	static_assert(UE_ARRAY_COUNT(Names) == static_cast<int32>(EAction::Count));
	return Names[static_cast<int32>(State)];
}

void AScalebornPopulationCharacter::AppendAnimationDependencies(const FString& Folder, TArray<FSoftObjectPath>& Dependencies)
{
	const auto Add = [&](const TCHAR* Name)
	{
		const FString Package = Folder / Name;
		if (FPackageName::DoesPackageExist(Package)) Dependencies.Emplace(Package + TEXT(".") + Name);
	};
	for (int32 Index = 0; Index < static_cast<int32>(EAction::Count); ++Index)
		Add(AnimationName(static_cast<EAction>(Index)));
	Add(TEXT("A_Walking"));
	Add(TEXT("A_GatherTalk"));
	for (const TCHAR* Name : ChainReactionNames) Add(Name);
	for (const TCHAR* Name : ScalebornHitReaction::ClipNames) Add(Name);
}

bool AScalebornPopulationCharacter::CanJoinChainGrapple() const
{
	return !IsFriendly() && CanBeDamaged() && Health > 0.f && !ChainRider.IsValid() && !ExecutionRider.IsValid()
		&& ChainClips.Num() == UE_ARRAY_COUNT(ChainReactionNames)
		&& !ChainClips.ContainsByPredicate([](const auto& Clip) { return !Clip; })
		&& GetCharacterMovement()->IsMovingOnGround();
}

bool AScalebornPopulationCharacter::PlayChainReaction(ACharacter& Rider, EScalebornChainReaction Reaction, float Duration, bool bLoop)
{
	const int32 Index = static_cast<int32>(Reaction);
	if ((!IsChainGrappledBy(Rider) && !CanJoinChainGrapple()) || !ChainClips.IsValidIndex(Index)
		|| !ChainClips[Index] || Duration <= 0.f) return false;
	ChainRider = &Rider;
	if (StrikeMarker) StrikeMarker->SetVisibility(false);
	GetCharacterMovement()->StopMovementImmediately();
	GetCharacterMovement()->DisableMovement();
	VisualPivot->SetRelativeLocationAndRotation(FVector(0, 0, -GetCapsuleComponent()->GetScaledCapsuleHalfHeight()), FRotator::ZeroRotator);
	ActiveClip = ChainClips[Index];
	GetMesh()->PlayAnimation(ActiveClip, bLoop);
	GetMesh()->SetPlayRate(ActiveClip->GetPlayLength() / Duration);
	return true;
}

void AScalebornPopulationCharacter::EndChainReaction()
{
	if (!ChainRider.IsValid() && !ChainRider.IsStale()) return;
	ChainRider.Reset();
	if (Health <= 0.f) return;
	GetCharacterMovement()->SetMovementMode(MOVE_Falling);
	SetAction(EAction::Recover);
}

bool AScalebornPopulationCharacter::CanBeExecuted(bool bPrompted) const
{
	return GetExecutionRole() != EScalebornExecutionEnemyRole::None && !GetExecutionSkeletonKey().IsNone()
		&& !ExecutionRider.IsValid() && !ChainRider.IsValid() && GetCharacterMovement()->IsMovingOnGround()
		&& (!bPrompted || Health <= MaximumHealth * .25f || IsStaggering());
}

EScalebornExecutionEnemyRole AScalebornPopulationCharacter::GetExecutionRole() const
{
	if (IsFriendly() || !CanBeDamaged() || Health <= 0.f) return EScalebornExecutionEnemyRole::None;
	if (Role == ERole::Mystic) return EScalebornExecutionEnemyRole::Mystic;
	return Role == ERole::Heavy ? EScalebornExecutionEnemyRole::Heavy : EScalebornExecutionEnemyRole::Quick;
}

bool AScalebornPopulationCharacter::WouldDieFrom(float Damage, const AActor&, bool) const
{
	return Health > 0.f && Damage >= Health;
}

bool AScalebornPopulationCharacter::BeginExecutionVictim(ACharacter& Attacker, UAnimSequence& Clip, float Duration)
{
	if (!CanBeExecuted(false) || Duration <= 0.f || Clip.GetSkeleton() != GetMesh()->GetSkeletalMeshAsset()->GetSkeleton())
		return false;
	ExecutionRider = &Attacker;
	if (StrikeMarker) StrikeMarker->SetVisibility(false);
	bPowerPrepared = false;
	GetCharacterMovement()->StopMovementImmediately();
	GetCharacterMovement()->DisableMovement();
	VisualPivot->SetRelativeLocationAndRotation(FVector(0, 0, -GetCapsuleComponent()->GetScaledCapsuleHalfHeight()), FRotator::ZeroRotator);
	ExecutionPreviousTickOption = GetMesh()->VisibilityBasedAnimTickOption;
	GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	ActiveClip = &Clip;
	GetMesh()->PlayAnimation(&Clip, false);
	GetMesh()->SetPlayRate(Clip.GetPlayLength() / Duration);
	return true;
}

bool AScalebornPopulationCharacter::IsExecutionVictim(const ACharacter& Attacker) const
{
	return ExecutionRider.Get() == &Attacker;
}

void AScalebornPopulationCharacter::OnExecutionImpact(int32 Index, bool bFatal, const FVector& Point)
{
	if (bFatal && Health <= 0.f) return;
	if (ACharacter* Attacker = ExecutionRider.Get())
	{
		UScalebornFabGameplay::SpawnBlood(*this, Attacker, Point);
		if (bFatal) ApplyFatalExecutionDamage(*this, *Attacker, Health);
	}
}

void AScalebornPopulationCharacter::EndExecutionVictim(bool bRagdoll, FVector StrikeDirection)
{
	if (!ExecutionRider.IsValid() && !ExecutionRider.IsStale()) return;
	ExecutionRider.Reset();
	if (Health > 0.f)
	{
		GetCharacterMovement()->SetMovementMode(MOVE_Falling);
		SetAction(EAction::Recover);
	}
	else if (bRagdoll)
	{
		if (!RagdollExecutionVictim(*this, StrikeDirection))
		{
			SetAction(EAction::Defeated);
			SetActorTickEnabled(true);
		}
	}
	else if (GetMesh()->GetSingleNodeInstance())
	{
		GetMesh()->SetPosition(GetMesh()->GetSingleNodeInstance()->GetLength(), false);
		GetMesh()->Stop();
	}
	GetMesh()->VisibilityBasedAnimTickOption = ExecutionPreviousTickOption;
}

UAnimSequence* AScalebornPopulationCharacter::GetClip(EAction State) const
{
	const int32 Index = static_cast<int32>(State);
	return Clips.IsValidIndex(Index) ? Clips[Index].Get() : nullptr;
}

float AScalebornPopulationCharacter::ClipDuration(EAction State, float Fallback) const
{
	const UAnimSequence* Clip = GetClip(State);
	return Clip ? Clip->GetPlayLength() : Fallback;
}

bool AScalebornPopulationCharacter::Configure(FName Id, FName Region, ERole NewRole, float Height, float VisualYaw,
	const FString& Dialogue, const FString& Name, UObject& VisualAsset)
{
	Role = NewRole;
	const FVector2D Capsule = CapsuleSize(Height, Role);
	Height = Capsule.Y * 2.0;
	GetCapsuleComponent()->SetCapsuleSize(Capsule.X, Capsule.Y);
	VisualPivot->SetRelativeLocation(FVector(0, 0, -Capsule.Y));
	Home = GetActorLocation();
	PopulationId = Id;
	PopulationRegion = Region;
	DisplayName = Name.IsEmpty() ? Id.ToString().Replace(TEXT("_Rigged"), TEXT("")).Replace(TEXT("_"), TEXT(" ")) : Name;
	Greeting = Dialogue;
	Tags.AddUnique(IsFriendly() ? TEXT("ScalebornResident") : TEXT("ScalebornRegionalEnemy"));
	if (!IsFriendly())
	{
		Tags.AddUnique(Damageable);
		SetCanBeDamaged(true);
		const bool bHeavy = Role == ERole::Heavy;
		const bool bMystic = Role == ERole::Mystic;
		MaximumHealth = Health = bHeavy ? 215.f : (bMystic ? 145.f : 88.f);
		Power = bHeavy ? 30.f : (bMystic ? 19.f : 12.f);
		Radius = bHeavy ? 145.f : (bMystic ? 128.f : 86.f);
		Reach = bHeavy ? 205.f : (bMystic ? 580.f : 148.f);
	}

	FBox Bounds(ForceInit);
	UPrimitiveComponent* Visual = nullptr;
	if (auto* SkeletalAsset = Cast<USkeletalMesh>(&VisualAsset))
	{
		GetMesh()->SetSkeletalMeshAsset(SkeletalAsset);
		Visual = GetMesh();
		Bounds = SkeletalAsset->GetBounds().GetBox();
		const FString Folder = FPackageName::GetLongPackagePath(SkeletalAsset->GetOutermost()->GetName());
		Clips.SetNum(static_cast<int32>(EAction::Count));
		for (int32 Index = 0; Index < Clips.Num(); ++Index)
			Clips[Index] = LoadPopulationClip(Folder, AnimationName(static_cast<EAction>(Index)), *SkeletalAsset);
		ChainClips.Reset();
		HitReactions.Reset();
		if (!IsFriendly())
			for (const TCHAR* ClipName : ScalebornHitReaction::ClipNames) HitReactions.Add(LoadPopulationClip(Folder, ClipName, *SkeletalAsset));
		if (!IsFriendly() && Height <= 245.f)
			for (const TCHAR* ClipName : ChainReactionNames) ChainClips.Add(LoadPopulationClip(Folder, ClipName, *SkeletalAsset));
		if (UAnimSequence* VendorWalk = LoadPopulationClip(Folder, TEXT("A_Walking"), *SkeletalAsset))
			Clips[static_cast<int32>(EAction::Walk)] = VendorWalk;
		if (!GetClip(EAction::Talk))
			Clips[static_cast<int32>(EAction::Talk)] = LoadPopulationClip(Folder, TEXT("A_GatherTalk"), *SkeletalAsset);
	}
	else if (auto* StaticAsset = Cast<UStaticMesh>(&VisualAsset))
	{
		StaticVisual->SetStaticMesh(StaticAsset);
		Visual = StaticVisual;
		Bounds = StaticAsset->GetBoundingBox();
	}
	if (!Visual || !Bounds.IsValid || Bounds.GetSize().Z < 1.f) return false;
	if (IsFriendly())
	{
		for (EAction Choice : {EAction::Observe, EAction::BitpartShift, EAction::Routine, EAction::BitpartYawn,
			EAction::BitpartWipeBrow, EAction::Stretch, EAction::BitpartScratch, EAction::BitpartStretch,
			EAction::BitpartWeed, EAction::BitpartDance})
		{
			if (GetClip(Choice)) AmbientActions.Add(Choice);
		}
	}

	const float Scale = Height / Bounds.GetSize().Z;
	const FRotator Rotation(0, VisualYaw, 0);
	const FVector Pivot(Bounds.GetCenter().X, Bounds.GetCenter().Y, Bounds.Min.Z);
	Visual->SetRelativeScale3D(FVector(Scale));
	Visual->SetRelativeLocationAndRotation(-Rotation.RotateVector(Pivot * Scale), Rotation);
	SetAction(EAction::Idle);
	if (auto* Animation = GetMesh()->GetSingleNodeInstance(); Animation && ActiveClip)
	{
		Animation->SetPosition(FMath::FRandRange(0.f, ActiveClip->GetPlayLength()), false);
	}
	Phase = FMath::FRandRange(0.f, 6.f);
	AmbientDelay = FMath::FRandRange(3.5f, 6.5f);
	return true;
}

void AScalebornPopulationCharacter::MakeCampLeader()
{
	MaximumHealth *= 1.45f;
	Health = MaximumHealth;
	Power *= 1.12f;
}

FName AScalebornPopulationCharacter::GetPopulationAction() const
{
	const FName Names[] = {TEXT("Idle"), TEXT("Walk"), TEXT("Run"), TEXT("Observe"), TEXT("Routine"), TEXT("Talk"),
		TEXT("Explain"), TEXT("Listen"), TEXT("Alert"), TEXT("Strike"), TEXT("AltStrike"), TEXT("FollowUp"),
		TEXT("Recover"), TEXT("Stagger"), TEXT("StaggerSide"), TEXT("Defeated"), TEXT("Notice"), TEXT("Signal"),
		TEXT("Farewell"), TEXT("Startled"), TEXT("Stretch"), TEXT("Guard"), TEXT("Threaten"), TEXT("PowerStrike"),
		TEXT("EvadeLeft"), TEXT("EvadeRight"), TEXT("StaggerLeft"), TEXT("Defeated"), TEXT("BitpartShift"),
		TEXT("BitpartYawn"), TEXT("BitpartWipeBrow"), TEXT("BitpartScratch"), TEXT("BitpartStretch"),
		TEXT("BitpartWeed"), TEXT("BitpartDance")};
	static_assert(UE_ARRAY_COUNT(Names) == static_cast<int32>(EAction::Count));
	return Names[static_cast<int32>(Action)];
}

FName AScalebornPopulationCharacter::GetPopulationClip() const
{
	return ActiveClip ? ActiveClip->GetFName() : NAME_None;
}

void AScalebornPopulationCharacter::SetAction(EAction Next, UAnimSequence* OverrideClip)
{
	if (Next != EAction::Idle) AmbientSmoking->Stop();
	Action = Next;
	Elapsed = 0.f;
	const bool bLocomotion = Next == EAction::Walk || Next == EAction::Run;
	if (!bLocomotion)
	{
		bGroundGaitMoving = false;
		GroundGaitStillTime = 0.f;
		if (!IsEvading()) GetCharacterMovement()->StopMovementImmediately();
	}
	else if (bObserveGroundGait && !OverrideClip)
	{
		RefreshGroundGaitPose();
		return;
	}
	UAnimSequence* Clip = OverrideClip ? OverrideClip : GetClip(Next);
	if (!Clip)
	{
		if (Next == EAction::Run) Clip = GetClip(EAction::Walk);
		if (IsStriking()) Clip = GetClip(EAction::Strike);
		if (Next == EAction::StaggerSide || Next == EAction::StaggerLeft) Clip = GetClip(EAction::Stagger);
		if (Next == EAction::Stagger) Clip = GetClip(EAction::StaggerSide);
		if (Next == EAction::Explain || Next == EAction::Signal) Clip = GetClip(EAction::Talk);
		if (Next == EAction::FallBack) Clip = GetClip(EAction::Defeated);
		if (!Clip && !IsFallingOnDefeat()) Clip = GetClip(EAction::Idle);
	}
	float Rate = 1.f;
	if (IsStriking() && Clip && Clip != GetClip(EAction::Idle))
		Rate = Clip->GetPlayLength() * (Next == EAction::Strike ? .68f : .72f) / Windup;
	const bool bLoop = Next == EAction::Idle || bLocomotion || Clip == GetClip(EAction::Idle);
	PlayVisualClip(Clip, bLoop, Rate);
}

void AScalebornPopulationCharacter::PlayVisualClip(UAnimSequence* Clip, bool bLoop, float Rate)
{
	if (Clip != ActiveClip || (Clip && !bLoop))
	{
		ActiveClip = Clip;
		if (Clip)
		{
			GetMesh()->PlayAnimation(Clip, bLoop);
			GetMesh()->SetPlayRate(Rate);
		}
		else GetMesh()->Stop();
	}
}

void AScalebornPopulationCharacter::RefreshGroundGaitPose()
{
	UAnimSequence* Clip = bGroundGaitMoving ? GetClip(Action) : nullptr;
	if (bGroundGaitMoving && !Clip && Action == EAction::Run) Clip = GetClip(EAction::Walk);
	PlayVisualClip(Clip ? Clip : GetClip(EAction::Idle), true, 1.f);
}

void AScalebornPopulationCharacter::ObserveGroundGait(float DeltaSeconds, FVector OldLocation, FVector)
{
	if ((Action != EAction::Walk && Action != EAction::Run) || ExecutionRider.IsValid() || ChainRider.IsValid()
		|| DeltaSeconds <= 0.f)
	{
		return;
	}

	const UCharacterMovementComponent* Move = GetCharacterMovement();
	const bool bGrounded = Move->IsMovingOnGround();
	const double SpeedThreshold = bGroundGaitMoving ? 8.0 : 18.0;
	// CMC snapshots OldLocation after kinematic based motion. Physics-base motion is deferred
	// outside this callback, so only the completed character move counts toward the gait.
	const bool bAdvanced = bGrounded && !Move->bJustTeleported
		&& FVector::DistSquared2D(OldLocation, GetActorLocation()) >= FMath::Square(SpeedThreshold * DeltaSeconds);
	constexpr float StopDwellSeconds = .12f;
	GroundGaitStillTime = bAdvanced ? 0.f : FMath::Min(GroundGaitStillTime + DeltaSeconds, StopDwellSeconds);
	const bool bMoving = bAdvanced || (bGrounded && bGroundGaitMoving && GroundGaitStillTime < StopDwellSeconds);
	if (bGroundGaitMoving != bMoving)
	{
		bGroundGaitMoving = bMoving;
		RefreshGroundGaitPose();
	}
}

AScalebornPopulationCharacter* AScalebornPopulationCharacter::FindResident(const ACharacter& Rider)
{
	AScalebornPopulationCharacter* Best = nullptr;
	double BestDistance = FMath::Square(248.f);
	const AController* Controller = Rider.GetController();
	if (!Controller) return nullptr;
	const FVector Facing = FRotator(0, Controller->GetControlRotation().Yaw, 0).Vector();
	const FVector Eye = Rider.GetActorLocation() + FVector::UpVector * 38.f;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(ScalebornResidentPrompt), false, &Rider);
	for (TActorIterator<AScalebornPopulationCharacter> It(Rider.GetWorld()); It; ++It)
	{
		if (!It->IsFriendly() || It->Greeting.IsEmpty()) continue;
		const FVector Offset = It->GetActorLocation() - Rider.GetActorLocation();
		const double Distance = Offset.SizeSquared();
		if (Distance >= BestDistance || FVector::DotProduct(Offset.GetSafeNormal2D(), Facing) < .46f) continue;
		Query.AddIgnoredActor(*It);
		if (Rider.GetWorld()->LineTraceTestByChannel(Eye, It->GetActorLocation(), ECC_Visibility, Query)) continue;
		BestDistance = Distance;
		Best = *It;
	}
	return Best;
}

FString AScalebornPopulationCharacter::Talk(const ACharacter& Rider)
{
	SetActorRotation((Rider.GetActorLocation() - GetActorLocation()).GetSafeNormal2D().Rotation());
	const EAction Gestures[] = {EAction::Talk, EAction::Explain, EAction::Signal};
	SetAction(Gestures[ConversationStep]);
	ConversationStep = (ConversationStep + 1) % (GetClip(EAction::Signal) ? UE_ARRAY_COUNT(Gestures) : 2);
	bResidentNoticed = true;
	return Role == ERole::Animal ? Greeting : DisplayName + TEXT("  |  ") + Greeting;
}

bool AScalebornPopulationCharacter::CanSee(const ACharacter& Target) const
{
	FCollisionQueryParams Query(SCENE_QUERY_STAT(ScalebornPopulationSight), false, this);
	Query.AddIgnoredActor(&Target);
	const FVector At = GetActorLocation();
	const FVector Eye = At + FVector::UpVector * (GetCapsuleComponent()->GetScaledCapsuleHalfHeight() * .34f);
	return !GetWorld()->LineTraceTestByObjectType(Eye, Target.GetActorLocation(),
		FCollisionObjectQueryParams(ECC_WorldStatic), Query);
}

void AScalebornPopulationCharacter::Face(const FVector& Point, float DeltaSeconds)
{
	const FVector Direction = (Point - GetActorLocation()).GetSafeNormal2D();
	if (!Direction.IsNearlyZero())
		SetActorRotation(FMath::RInterpConstantTo(GetActorRotation(), Direction.Rotation(), DeltaSeconds, 420.f));
}

bool AScalebornPopulationCharacter::CanStep(const FVector& Direction) const
{
	const float Half = GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const FVector Ahead = GetActorLocation() + Direction * (GetCapsuleComponent()->GetScaledCapsuleRadius() + 25.f);
	FHitResult Floor;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(ScalebornPopulationStep), false, this);
	return GetWorld()->LineTraceSingleByObjectType(Floor, Ahead + FVector(0, 0, 55 - Half),
		Ahead - FVector(0, 0, Half + 75), FCollisionObjectQueryParams(ECC_WorldStatic), Query)
		&& Floor.ImpactNormal.Z >= .68f;
}

void AScalebornPopulationCharacter::StepToward(const FVector& Point, float Speed, bool bRun)
{
	const FVector Direction = (Point - GetActorLocation()).GetSafeNormal2D();
	if (!CanStep(Direction))
	{
		if (Action != EAction::Idle) SetAction(EAction::Idle);
		return;
	}
	const EAction Movement = bRun ? EAction::Run : EAction::Walk;
	if (Action != Movement) SetAction(Movement);
	GetCharacterMovement()->MaxWalkSpeed = Speed;
	AddMovementInput(Direction, 1.f, true);
}

bool AScalebornPopulationCharacter::StartEvade()
{
	for (bool bRight : {bEvadeNextRight, !bEvadeNextRight})
	{
		const EAction Side = bRight ? EAction::EvadeRight : EAction::EvadeLeft;
		const FVector Direction = GetActorRightVector() * (bRight ? 1.f : -1.f);
		if (!GetClip(Side) || !CanStep(Direction)) continue;
		EvadeDirection = Direction;
		bEvadeNextRight = !bRight;
		SetAction(Side);
		GetCharacterMovement()->MaxWalkSpeed = 205.f;
		return true;
	}
	return false;
}

void AScalebornPopulationCharacter::ShowStrikeMarker()
{
	if (!StrikeMarker)
	{
		UStaticMesh* Plane = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));
		auto* Warning = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Scaleborn/Bosses/M_BossWarning.M_BossWarning"),
			nullptr, LOAD_Quiet | LOAD_NoWarn);
		if (!Plane || !Warning) return;
		StrikeMarker = NewObject<UStaticMeshComponent>(this);
		StrikeMarker->SetStaticMesh(Plane);
		StrikeMarker->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		StrikeMarker->SetCastShadow(false);
		StrikeMarker->RegisterComponent();
		StrikeMarker->CreateDynamicMaterialInstance(0, Warning);
	}
	if (auto* Material = Cast<UMaterialInstanceDynamic>(StrikeMarker->GetMaterial(0)))
	{
		const FLinearColor Standard = Role == ERole::Mystic ? FLinearColor(.8f, .19f, 3.f) : FLinearColor(2.8f, .40f, .12f);
		Material->SetVectorParameterValue(TEXT("Tint"), Action == EAction::PowerStrike ? FLinearColor(3.5f, .14f, .38f) : Standard);
	}
	StrikeMarker->SetWorldLocation(StrikePoint + FVector(0, 0, 5));
	StrikeMarker->SetWorldScale3D(FVector(2.f * StrikeRadius / 100.f, 2.f * StrikeRadius / 100.f, 1.f));
	StrikeMarker->SetVisibility(true);
}

void AScalebornPopulationCharacter::ResolveStrike(ACharacter* Target)
{
	bStrikeResolved = true;
	if (StrikeMarker) StrikeMarker->SetVisibility(false);
	if (!Target || !CanSee(*Target)) return;
	const FVector Feet = Target->GetActorLocation() - FVector::UpVector * Target->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	if (FMath::Abs(Feet.Z - StrikePoint.Z) < 100.f && FVector::DistSquared2D(Feet, StrikePoint) <= FMath::Square(StrikeRadius))
		bStrikeLanded = UGameplayStatics::ApplyDamage(Target, StrikePower, nullptr, this, UDamageType::StaticClass()) > 0.f;
}

void AScalebornPopulationCharacter::StartStrike(EAction Strike, const ACharacter& Target)
{
	const FVector TargetFeet = Target.GetActorLocation() - FVector::UpVector * Target.GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const FVector Feet = GetActorLocation() - FVector::UpVector * GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	StrikePoint = Role == ERole::Mystic ? TargetFeet : FVector(TargetFeet.X, TargetFeet.Y, Feet.Z);
	FHitResult Floor;
	if (GetWorld()->LineTraceSingleByObjectType(Floor, StrikePoint + FVector(0, 0, 45), StrikePoint - FVector(0, 0, 95),
		FCollisionObjectQueryParams(ECC_WorldStatic)))
		StrikePoint.Z = Floor.ImpactPoint.Z;
	const float BaseWindup = Role == ERole::Heavy ? .82f : (Role == ERole::Mystic ? .95f : .5f);
	Windup = BaseWindup;
	StrikePower = Power;
	StrikeRadius = Radius;
	if (Strike == EAction::AltStrike)
	{
		Windup *= 1.18f;
		StrikeRadius *= Role == ERole::Heavy ? 1.18f : 1.05f;
	}
	else if (Strike == EAction::FollowUp)
	{
		Windup = FMath::Max(.44f, BaseWindup * .69f);
		StrikePower *= .72f;
		StrikeRadius *= .9f;
	}
	else if (Strike == EAction::PowerStrike)
	{
		Windup = FMath::Max(.85f, BaseWindup * 1.32f);
		StrikePower *= 1.27f;
		StrikeRadius *= 1.30f;
	}
	bRepositionAfterRecovery = Strike == EAction::PowerStrike;
	bStrikeLanded = false;
	bStrikeResolved = false;
	SetAction(Strike);
	ShowStrikeMarker();
}

void AScalebornPopulationCharacter::TickResident(ACharacter& Target, float DeltaSeconds)
{
	const double DistanceSq = FVector::DistSquared(Target.GetActorLocation(), GetActorLocation());
	const bool bNearby = DistanceSq < FMath::Square(340.f);
	if (DistanceSq > FMath::Square(620.f)) bResidentNoticed = false;
	switch (Action)
	{
	case EAction::Talk:
	case EAction::Explain:
	case EAction::Signal:
		if (Elapsed >= ClipDuration(Action, 1.8f))
		{
			const EAction Reply = bNearby ? EAction::Listen : EAction::Farewell;
			SetAction(GetClip(Reply) ? Reply : EAction::Idle);
		}
		return;
	case EAction::Listen:
		if (!bNearby && GetClip(EAction::Farewell)) SetAction(EAction::Farewell);
		else if (Elapsed >= ClipDuration(Action, 1.5f)) SetAction(EAction::Idle);
		return;
	default:
		break;
	}
	if (StartleCooldown <= 0.f && Action != EAction::Farewell && DistanceSq < FMath::Square(205.f)
		&& Target.GetVelocity().SizeSquared2D() > FMath::Square(440.f) && GetClip(EAction::Startled) && CanSee(Target))
	{
		StartleCooldown = 8.f;
		SetAction(EAction::Startled);
		return;
	}
	if (Action == EAction::Idle)
	{
		if (!bResidentNoticed && DistanceSq < FMath::Square(450.f) && GetClip(EAction::Notice) && CanSee(Target))
		{
			bResidentNoticed = true;
			SetAction(EAction::Notice);
			return;
		}
		if (Elapsed >= AmbientDelay && !AmbientActions.IsEmpty() && !AmbientSmoking->IsSmoking())
		{
			SetAction(AmbientActions[AmbientIndex]);
			AmbientIndex = (AmbientIndex + 1) % AmbientActions.Num();
		}
		return;
	}
	if (Action == EAction::Notice) Face(Target.GetActorLocation(), DeltaSeconds);
	if (Elapsed >= ClipDuration(Action, 2.f))
	{
		AmbientDelay = FMath::FRandRange(3.2f, 5.5f);
		SetAction(EAction::Idle);
	}
}

void AScalebornPopulationCharacter::TickEnemy(ACharacter* Target, float DeltaSeconds)
{
	if (IsStriking())
	{
		if (!bStrikeResolved)
		{
			Face(StrikePoint, DeltaSeconds);
			if (Elapsed >= Windup) ResolveStrike(Target);
		}
		if (Elapsed >= Windup + .28f)
		{
			const FVector Offset = Target ? Target->GetActorLocation() - GetActorLocation() : FVector::ZeroVector;
			if (Action == EAction::AltStrike && GetClip(EAction::FollowUp) && Target
				&& Target->FindComponentByClass<UScalebornRiderActionComponent>()
				&& FMath::Abs(Offset.Z) < 220.f && Offset.SizeSquared2D() < FMath::Square(Reach * 1.12f)
				&& CanSee(*Target))
				StartStrike(EAction::FollowUp, *Target);
			else SetAction(EAction::Recover);
		}
		return;
	}
	if (IsEvading())
	{
		if (Elapsed >= ClipDuration(Action, .6f) || !CanStep(EvadeDirection)) SetAction(EAction::Idle);
		else AddMovementInput(EvadeDirection, 1.f, true);
		return;
	}
	if (Action == EAction::Guard || Action == EAction::Threaten || Action == EAction::Alert
		|| Action == EAction::Recover || IsStaggering())
	{
		const float Fallback = Action == EAction::Recover ? .65f : .35f;
		const float Duration = IsStaggering() && ActiveClip && ActiveClip != GetClip(EAction::Idle)
			? ActiveClip->GetPlayLength() : ClipDuration(Action, Fallback);
		if (Elapsed < Duration) return;
		if (Action == EAction::Guard) bPowerPrepared = true;
		if (Action == EAction::Recover && Target)
		{
			const bool bClose = FVector::DistSquared(Target->GetActorLocation(), GetActorLocation()) < FMath::Square(Reach + 180.f);
			if (bRepositionAfterRecovery && bClose && StartEvade()) return;
			if (!bStrikeLanded && AttackCount > 1 && TauntCooldown <= 0.f && bClose && GetClip(EAction::Threaten) && CanSee(*Target))
			{
				TauntCooldown = 10.f;
				SetAction(EAction::Threaten);
				return;
			}
		}
		SetAction(EAction::Idle);
		return;
	}
	const auto* Rider = Target ? Target->FindComponentByClass<UScalebornRiderActionComponent>() : nullptr;
	const FVector At = GetActorLocation();
	const FVector ToTarget = Rider ? Target->GetActorLocation() - At : FVector::ZeroVector;
	auto* Camp = Cast<AScalebornWarCamp>(GetOwner());
	FVector Duty = Home;
	bool bRetreat = false, bRush = false;
	if (Camp) Camp->Orders(*this, Duty, bRetreat, bRush);
	else
	{
		const double Hour = ScalebornCamps::DayHour(*GetWorld());
		const bool bNight = Hour < 6. || Hour >= 18.;
		const bool bNocturnal = PopulationRegion == TEXT("DragonCave") || PopulationRegion == TEXT("VolcanoLand")
			|| PopulationRegion == TEXT("PostApocalypticDesert");
		const int32 Stop = FMath::FloorToInt((GetWorld()->GetTimeSeconds()+GetTypeHash(PopulationId)%29) / 15.) % 4;
		if (Stop && bNight == bNocturnal)
			Duty += FRotator(0, GetTypeHash(PopulationId)%360 + (Stop-1)*80.,0).Vector() * (Role==ERole::Quick ? 360. : 190.);
	}
	const bool bEngaged = Rider && !bRetreat && FMath::Abs(ToTarget.Z) < 230.f
		&& ToTarget.SizeSquared2D() < FMath::Square(AggroTime > 0.f ? 1500.f : (Rider->IsSneaking() ? 430.f : (bRush ? 1750.f : 960.f)))
		&& FVector::DistSquared2D(Home, At) < FMath::Square(Camp ? 2200.f : 970.f) && CanSee(*Target);
	if (!bEngaged)
	{
		bPowerPrepared = false;
		if (FVector::DistSquared2D(Duty, At) > FMath::Square(65.f))
		{
			Face(Duty, DeltaSeconds);
			StepToward(Duty, bRetreat || bRush ? 295.f : 150.f, bRetreat || bRush);
		}
		else if (Camp && bRetreat && Camp->IsDispersing())
		{
			Camp->MemberLost(*this);
			Destroy();
			return;
		}
		else if (Action != EAction::Idle) SetAction(EAction::Idle);
		return;
	}
	const bool bNewContact = AggroTime <= 0.f;
	AggroTime = 2.75f;
	Face(Target->GetActorLocation(), DeltaSeconds);
	if (bNewContact && GetClip(EAction::Alert))
	{
		SetAction(EAction::Alert);
		return;
	}
	if (ToTarget.SizeSquared2D() > FMath::Square(Reach))
	{
		const bool bSprint = ToTarget.SizeSquared2D() > FMath::Square(FMath::Max(Reach + 80.f, 336.f));
		const float Speed = bSprint ? (Role == ERole::Quick ? 390.f : 280.f) : (Role == ERole::Quick ? 210.f : 180.f);
		StepToward(Target->GetActorLocation(), Speed, bSprint);
		return;
	}
	const int32 NextAttack = AttackCount + 1;
	const bool bPower = NextAttack % 3 == 0 && GetClip(EAction::Guard) && GetClip(EAction::PowerStrike);
	if (bPower && !bPowerPrepared)
	{
		SetAction(EAction::Guard);
		return;
	}
	AttackCount = NextAttack;
	bPowerPrepared = false;
	const bool bAlternate = AttackCount % 2 == 0 && GetClip(EAction::AltStrike);
	StartStrike(bPower ? EAction::PowerStrike : (bAlternate ? EAction::AltStrike : EAction::Strike), *Target);
}

void AScalebornPopulationCharacter::TickPose()
{
	FVector Offset(0, 0, -GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	FRotator Rotation = FRotator::ZeroRotator;
	if (IsFallingOnDefeat() && !ActiveClip)
	{
		const float Alpha = FMath::SmoothStep(0.f, 1.f, FMath::Min(Elapsed / .54f, 1.f));
		Rotation.Roll = 89.f * Alpha;
		Offset.Z += GetCapsuleComponent()->GetScaledCapsuleRadius() * .63f * Alpha;
	}
	else if (IsStaggering() && ActiveClip == GetClip(EAction::Idle))
		Rotation.Pitch = 15.f * FMath::Sin(PI * FMath::Clamp(Elapsed / .32f, 0.f, 1.f));
	else if (IsStriking() && ActiveClip == GetClip(EAction::Idle))
	{
		const float Time = bStrikeResolved ? FMath::Clamp((Elapsed - Windup) / .28f, 0.f, 1.f)
			: FMath::Clamp(Elapsed / Windup, 0.f, 1.f);
		Rotation.Pitch = bStrikeResolved ? -11.f * (1.f - Time) : 9.f * Time;
		if (Role != ERole::Mystic)
			Offset += FVector(!bStrikeResolved ? -23.f * Time : 34.f * (1.f - Time), 0, 0);
	}
	else if ((bObserveGroundGait ? bGroundGaitMoving : (Action == EAction::Walk || Action == EAction::Run))
		&& !GetClip(EAction::Walk))
		Rotation.Roll = 4.f * FMath::Sin(Phase * 8.f);
	else if ((Action == EAction::Talk || Action == EAction::Explain) && !GetClip(EAction::Talk))
		Rotation.Pitch = -3.f * FMath::Sin(Elapsed * 3.6f);
	VisualPivot->SetRelativeLocationAndRotation(Offset, Rotation);
}

void AScalebornPopulationCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	ON_SCOPE_EXIT
	{
		AmbientSmoking->Update(DeltaSeconds, Role != ERole::Animal && Action == EAction::Idle
			&& !ExecutionRider.IsValid() && !ChainRider.IsValid() && (IsFriendly() || AggroTime <= 0.f));
	};
	if (const auto* Camp = Cast<AScalebornWarCamp>(GetOwner()))
	{
		const bool bCarry = Health>0 && AggroTime<=0.f && (Action==EAction::Walk || Action==EAction::Idle)
			&& !ExecutionRider.IsValid() && !ChainRider.IsValid() && Camp->IsCarryingCargo(*this);
		if (bCarry && !CarriedSupplies)
		{
			CarriedSupplies = NewObject<UStaticMeshComponent>(this);
			auto* Sack = LoadObject<UStaticMesh>(nullptr,TEXT("/Game/Viking_Village/Meshes/Props/FoodBag_01a/SM_FoodBag_01a"));
			CarriedSupplies->SetStaticMesh(Sack);
			CarriedSupplies->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			CarriedSupplies->SetupAttachment(GetRootComponent());
			CarriedSupplies->SetRelativeLocation(FVector(24,0,5));
			if (Sack) CarriedSupplies->SetRelativeScale3D(FVector(36./FMath::Max(1.,Sack->GetBoundingBox().GetSize().GetMax())));
			AddInstanceComponent(CarriedSupplies);
			CarriedSupplies->RegisterComponent();
		}
		if (CarriedSupplies) CarriedSupplies->SetVisibility(bCarry);
	}
	if (ExecutionRider.IsValid()) return;
	if (ExecutionRider.IsStale()) EndExecutionVictim();
	if (ChainRider.IsValid()) return;
	if (ChainRider.IsStale()) EndChainReaction();
	Elapsed += DeltaSeconds;
	Phase += DeltaSeconds;
	AggroTime = FMath::Max(0.f, AggroTime - DeltaSeconds);
	StartleCooldown = FMath::Max(0.f, StartleCooldown - DeltaSeconds);
	TauntCooldown = FMath::Max(0.f, TauntCooldown - DeltaSeconds);
	if (IsFallingOnDefeat())
	{
		TickPose();
		if (Elapsed >= (ActiveClip ? ActiveClip->GetPlayLength() : .56f)) SetActorTickEnabled(false);
		return;
	}
	ACharacter* Target = UGameplayStatics::GetPlayerCharacter(this, 0);
	if (!Cast<AScalebornWarCamp>(GetOwner()) && (!Target || FVector::DistSquared(Home, Target->GetActorLocation()) > FMath::Square(3500.f)))
	{
		if (IsStaggering())
		{
			TickEnemy(nullptr, DeltaSeconds);
			TickPose();
			return;
		}
		if (Action != EAction::Idle) SetAction(EAction::Idle);
		if (StrikeMarker) StrikeMarker->SetVisibility(false);
		return;
	}
	if (IsFriendly()) TickResident(*Target, DeltaSeconds);
	else TickEnemy(Target, DeltaSeconds);
	TickPose();
}

float AScalebornPopulationCharacter::TakeDamage(float Damage, const FDamageEvent& Event, AController* InstigatorController, AActor* Causer)
{
	if (IsFriendly() || Health <= 0.f || Damage <= 0.f) return 0.f;
	const bool bExecutionDamage = IsFatalExecutionDamage(ExecutionRider, Event, Causer);
	const float Taken = Super::TakeDamage(Damage, Event, InstigatorController, Causer);
	if (Taken <= 0.f) return 0.f;
	EndChainReaction();
	Health = FMath::Max(0.f, Health - Taken);
	AggroTime = 3.5f;
	bPowerPrepared = false;
	if (StrikeMarker) StrikeMarker->SetVisibility(false);
	const AActor* DamageSource = InstigatorController && InstigatorController->GetPawn() ? InstigatorController->GetPawn() : Causer;
	const FVector From = ScalebornHitReaction::Incoming(*this, DamageSource, Event);
	const FHitResult* ImpactHit = Event.IsOfType(FPointDamageEvent::ClassID)
		? &static_cast<const FPointDamageEvent&>(Event).HitInfo : nullptr;
	if (!bExecutionDamage)
	{
		TOptional<FVector> Impact;
		if (ImpactHit && !ImpactHit->bStartPenetrating && ImpactHit->GetActor() == this) Impact = ImpactHit->ImpactPoint;
		UScalebornFabGameplay::SpawnBlood(*this, DamageSource, Impact);
	}
	if (Health == 0.f)
	{
		if (auto* Camp = Cast<AScalebornWarCamp>(GetOwner())) Camp->MemberLost(*this);
		Tags.Remove(Damageable);
		SetCanBeDamaged(false);
		GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		GetCharacterMovement()->DisableMovement();
		const bool bFromBehind = FVector::DotProduct(GetActorForwardVector(), From) < -.48f;
		if (bExecutionDamage)
		{
			Action = EAction::Defeated;
			SetActorTickEnabled(false);
		}
		else
		{
			EndExecutionVictim();
			SetAction(bFromBehind && GetClip(EAction::FallBack) ? EAction::FallBack : EAction::Defeated);
		}
		SetLifeSpan(18.f);
		if (auto* Player = Cast<AScalebornPlayerController>(InstigatorController)) Player->GetFabGameplay()->AwardDefeat();
	}
	else if (!ExecutionRider.IsValid())
	{
		const double Side = FVector::DotProduct(GetActorRightVector(), From);
		const double Forward = FVector::DotProduct(GetActorForwardVector(), From);
		using namespace ScalebornHitReaction;
		const EKind Direction = Directional(Forward, Side);
		const auto Reaction = [this](EKind Kind) -> UAnimSequence*
		{
			const int32 Index = static_cast<int32>(Kind);
			return HitReactions.IsValidIndex(Index) ? HitReactions[Index].Get() : nullptr;
		};
		UAnimSequence* Clip = Reaction(Select(Direction, Taken, Event));
		if (!Clip) Clip = Reaction(Direction);
		const EAction Next = Direction == EKind::Left && (Clip || GetClip(EAction::StaggerLeft)) ? EAction::StaggerLeft
			: Direction != EKind::Front && (Clip || GetClip(EAction::StaggerSide)) ? EAction::StaggerSide : EAction::Stagger;
		SetAction(Next, Clip);
	}
	return Taken;
}
