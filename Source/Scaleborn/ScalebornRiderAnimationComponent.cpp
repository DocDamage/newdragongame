#include "ScalebornRiderAnimationComponent.h"
#include "ScalebornGroundMotion.h"
#include "ScalebornSandSlide.h"

#include "Misc/PackageName.h"

#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HAL/IConsoleManager.h"
#include "ScalebornDragonActionComponent.h"
#include "ScalebornFabGameplay.h"
#include "ScalebornPlayerController.h"
#include "ScalebornRiderActionComponent.h"

namespace RiderClips
{
	const FName Seated(TEXT("Riding/Rider_Idle_Animations/AS_Relaxed_Sitting"));
	const FName Ready(TEXT("Riding/Rider_Idle_Animations/AS_Leaning_Forward_Ready_Pose"));
	const FName LookAround(TEXT("Riding/Rider_Idle_Animations/AS_Looking_Around"));
	const FName HoverBalance(TEXT("Riding/Rider_Idle_Animations/AS_Hands-free_balance_Loop"));
	const FName BankLeft(TEXT("Riding/Flying_Animations/AS_Banking_Turn_Left"));
	const FName BankRight(TEXT("Riding/Flying_Animations/AS_Banking_Turn_Right"));
	const FName FastFlight(TEXT("Riding/Flying_Animations/AS_Fast_Flight_Loop"));
	const FName FastLeft(TEXT("Riding/Flying_Animations/AS_High-Speed_Turn_Left_Loop"));
	const FName FastRight(TEXT("Riding/Flying_Animations/AS_High-Speed_Turn_Right_Loop"));
	const FName MountLeft(TEXT("Riding/Mount_Dismount_Animations/AS_Mount_Dragon_from_Left"));
	const FName MountRight(TEXT("Riding/Mount_Dismount_Animations/AS_Mount_Dragon_from_Right"));
	const FName RunningMountLeft(TEXT("Riding/Mount_Dismount_Animations/AS_Running_Mount_Left"));
	const FName RunningMountRight(TEXT("Riding/Mount_Dismount_Animations/AS_Running_Mount_Right"));
	const FName DismountLeft(TEXT("Riding/Mount_Dismount_Animations/AS_Dismount_Left"));
	const FName DismountRight(TEXT("Riding/Mount_Dismount_Animations/AS_Dismount_Right"));
	const FName NeckSlide(TEXT("Riding/Mount_Dismount_Animations/AS_Slide_Off_Dragon_Neck"));
	const FName AirDismount(TEXT("Riding/Mount_Dismount_Animations/AS_Jump_Off_Dragon_Mid-Air"));
	const FName FallLoop(TEXT("Fab/Recovery/FallLoop"));
	const FName SoftLanding(TEXT("Mannequin/Unarmed/Jump/MM_Land"));
	// Air dismount styling: Serath's poised hover (arms spread, legs together) and her hero landing.
	// Serath's hover loosened by Scripts/make_rider_descent.py (limbs drift toward the fall loop, the torso sways).
	const FName StylishDescent(TEXT("Riding/Mount_Dismount_Animations/AS_SB_DismountDescent"));
	const TCHAR* StylishDescentAsset = TEXT("/Game/Scaleborn/Rider/Riding/Mount_Dismount_Animations/AS_SB_DismountDescent.AS_SB_DismountDescent");
	const FName StylishLanding(TEXT("Fab/Paragon/HoverLand"));
	const FName HardLanding(TEXT("Fab/Paragon/HardLand"));
	// Release while the authored push-off still carries backwards travel and rotation.
	constexpr float FlightDismountReleasePhase = 0.43f;
	constexpr float DismountBackflipTime = 0.73f;
	constexpr float StylishLandingExitPhase = 0.5f;
	const FName SwimIdle(TEXT("Swimming/anim_SwimIdle"));
	const FName SwimForward(TEXT("Swimming/anim_Swim_Surface_Fwd"));
	const FName SwimLeft(TEXT("Swimming/anim_Swim_Surface_Left"));
	const FName SwimRight(TEXT("Swimming/anim_Swim_Surface_Right"));

	constexpr float BlendInTime = 0.16f;
	constexpr float FallLoopSpeed = 650.f;
	constexpr float SoftLandingMovementExitPhase = 0.26f;
	constexpr float CatchBlendTime = 0.90f;
	const FName FittedSaddleTag(TEXT("ScalebornFittedSaddle"));
	// The mount review's leather seat, transferred from its 0.62-scale dragon to DEF-chest.
	const FTransform FittedSaddleTransform(FQuat(-0.000238, 0.008545, -0.999963, -0.000334).GetNormalized(),
		FVector(-0.0138, 35.6833, 99.8441));

	bool HasLockedAirDismountRoot(FName ClipId, const UAnimSequence& Clip)
	{
		return ClipId == AirDismount && Clip.bForceRootLock && Clip.RootMotionRootLock == ERootMotionRootLock::Zero && !Clip.HasRootMotion();
	}

	// The pack's climb clips were authored against a narrower dragon: their ground spot is 0.7 m to the side and in
	// front of the chest, which puts Scarlett through the torso and under the forelegs. Push the path out past the
	// flank and back beside the shoulder (dragon actor space: +X forward, +Y right).
	constexpr double ClimbOutward = 190.0;
	constexpr double ClimbBack = 110.0;

	bool IsLeftClimb(FName ClipId)
	{
		return ClipId == MountLeft || ClipId == RunningMountLeft || ClipId == DismountLeft;
	}

	bool IsRunningMount(FName ClipId)
	{
		return ClipId == RunningMountLeft || ClipId == RunningMountRight;
	}

	FVector ClimbOutset(const ACharacter& Dragon, FName ClipId, float Weight)
	{
		return ClipId == NeckSlide ? FVector::ZeroVector
			: Dragon.GetActorQuat().RotateVector(FVector(-ClimbBack, IsLeftClimb(ClipId) ? -ClimbOutward : ClimbOutward, 0.0)) * Weight;
	}

	// The pack's mid-air jump-off carries her straight back along the spine and over the hips, which drops her
	// through the tail root. Shift the path out to the dragon's left as she leaps (the tail whips to the right in
	// RiderJumpOff_React) so she clears the hips and tail. Dragon actor space: +X forward, +Y right.
	const FVector AirLeapOutset(-20.0, -200.0, 30.0);

	FVector AirOutset(const ACharacter& Dragon, float Phase)
	{
		return Dragon.GetActorQuat().RotateVector(AirLeapOutset) * FMath::SmoothStep(0.05f, 0.5f, Phase);
	}

	/** Getting off: move out over the flank early, before the clip lowers her past the back. */
	float DismountOutsetWeight(float Phase)
	{
		return FMath::SmoothStep(0.04f, 0.36f, Phase);
	}

	/** Getting on: stay out beside the flank until the clip has lifted her above the back. */
	float MountOutsetWeight(float Phase)
	{
		return 1.f - FMath::SmoothStep(0.5f, 0.85f, Phase);
	}
}

UScalebornRiderAnimationComponent::UScalebornRiderAnimationComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	Library = TSoftObjectPtr<UScalebornRiderAnimationLibrary>(FSoftObjectPath(
		TEXT("/Game/Scaleborn/Rider/DA_ScarlettAnimations.DA_ScarlettAnimations")));
	FabLibrary = TSoftObjectPtr<UScalebornRiderAnimationLibrary>(FSoftObjectPath(
		TEXT("/Game/Scaleborn/Rider/Fab/DA_ScarlettFabAnimations.DA_ScarlettFabAnimations")));
	WeaponLibrary = TSoftObjectPtr<UScalebornRiderAnimationLibrary>(FSoftObjectPath(
		TEXT("/Game/Scaleborn/Rider/Weapons/DA_ScarlettWeaponAnimations.DA_ScarlettWeaponAnimations")));
	DualWieldLibrary = TSoftObjectPtr<UScalebornRiderAnimationLibrary>(FSoftObjectPath(
		TEXT("/Game/Scaleborn/Rider/DualWield/DA_ScarlettDualWieldAnimations.DA_ScarlettDualWieldAnimations")));
	ParagonLibrary = TSoftObjectPtr<UScalebornRiderAnimationLibrary>(FSoftObjectPath(
		TEXT("/Game/Scaleborn/Rider/Fab/DA_ScarlettParagonAnimations.DA_ScarlettParagonAnimations")));
	AcrobaticsLibrary = TSoftObjectPtr<UScalebornRiderAnimationLibrary>(FSoftObjectPath(
		TEXT("/Game/Scaleborn/Rider/Retargeted/LegacyMocap/DA_ScarlettAcrobatics.DA_ScarlettAcrobatics")));
	MixamoLibrary = TSoftObjectPtr<UScalebornRiderAnimationLibrary>(FSoftObjectPath(
		TEXT("/Game/Scaleborn/Rider/Retargeted/Mixamo/DA_ScarlettMixamoAnimations.DA_ScarlettMixamoAnimations")));
	TraversalLibrary = TSoftObjectPtr<UScalebornRiderAnimationLibrary>(FSoftObjectPath(
		TEXT("/Game/Scaleborn/Rider/Retargeted/Traversal/DA_ScarlettTraversalAnimations.DA_ScarlettTraversalAnimations")));
	SaddleMesh = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(
		TEXT("/Game/Maps/Review/ScarlettMount/SM_ScarlettSaddle.SM_ScarlettSaddle")));
}

void UScalebornRiderAnimationComponent::BeginPlay()
{
	Super::BeginPlay();
	LoadedLibrary = Library.LoadSynchronous();
	if (!GetDriver() || !LoadedLibrary)
	{
		SetComponentTickEnabled(false);
		return;
	}
	CatalogClips = LoadedLibrary->Clips;
	const FString ExecutionLibraryPath = TEXT("/Game/Scaleborn/Rider/Executions/DA_ScarlettExecutionAnimations");
	if (FPackageName::DoesPackageExist(ExecutionLibraryPath))
	{
		if (const auto* Executions = LoadObject<UScalebornRiderAnimationLibrary>(nullptr,
			*(ExecutionLibraryPath + TEXT(".DA_ScarlettExecutionAnimations"))))
		{
			CatalogClips.Append(Executions->Clips);
		}
	}
	const TCHAR* PairedPath = TEXT("/Game/Scaleborn/Rider/PairedActions/DA_ScarlettPairedActions");
	if (FPackageName::DoesPackageExist(PairedPath))
	{
		PairedLibrary = LoadObject<UScalebornRiderAnimationLibrary>(nullptr, PairedPath);
		if (PairedLibrary) CatalogClips.Append(PairedLibrary->Clips);
	}
	for (const UScalebornRiderAnimationLibrary* Extra : { ParagonLibrary.LoadSynchronous(), FabLibrary.LoadSynchronous(),
		WeaponLibrary.LoadSynchronous(), AcrobaticsLibrary.LoadSynchronous(), MixamoLibrary.LoadSynchronous(), TraversalLibrary.LoadSynchronous(),
		DualWieldLibrary.LoadSynchronous() })
	{
		if (!Extra)
		{
			continue;
		}
		for (const TPair<FName, TSoftObjectPtr<UAnimSequence>>& Clip : Extra->Clips)
		{
			CatalogClips.FindOrAdd(Clip.Key, Clip.Value);
		}
	}
	CatalogClips.FindOrAdd(RiderClips::StylishDescent, TSoftObjectPtr<UAnimSequence>(FSoftObjectPath(RiderClips::StylishDescentAsset)));
	for (const TCHAR* CrawlClip : { TEXT("anim_Stand_To_Prone"), TEXT("anim_Prone_To_Stand"), TEXT("anim_Prone_Idle"),
		TEXT("anim_Prone_Fwd_Start_L"), TEXT("anim_Prone_Fwd_Start_R"), TEXT("anim_Prone_Fwd_Loop_L"),
		TEXT("anim_Prone_Fwd_Loop_R"), TEXT("anim_Prone_Fwd_Stop_L"), TEXT("anim_Prone_Fwd_Stop_R") })
	{
		const FString Path = FString::Printf(TEXT("/Game/Scaleborn/Rider/Retargeted/Crawl/%s.%s"), CrawlClip, CrawlClip);
		CatalogClips.FindOrAdd(FName(CrawlClip), TSoftObjectPtr<UAnimSequence>(FSoftObjectPath(Path)));
	}
	USkeletalMeshComponent* Driver = GetDriver();
	Driver->AddTickPrerequisiteComponent(this);
	AerialPoseHandle = Driver->RegisterOnBoneTransformsFinalizedDelegate(
		FOnBoneTransformsFinalizedMultiCast::FDelegate::CreateUObject(this, &UScalebornRiderAnimationComponent::ApplyAerialPose));
}

void UScalebornRiderAnimationComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (USkeletalMeshComponent* Driver = GetDriver(); Driver && AerialPoseHandle.IsValid())
	{
		Driver->UnregisterOnBoneTransformsFinalizedDelegate(AerialPoseHandle);
		Driver->RemoveTickPrerequisiteComponent(this);
	}
	EndAerialTrick();
	CapeFlourish.Stop();
	FScalebornRideFinished Completion = MoveTemp(OnRideFinished);
	Completion.ExecuteIfBound(false);
	Super::EndPlay(EndPlayReason);
}

USkeletalMeshComponent* UScalebornRiderAnimationComponent::GetDriver() const
{
	const ACharacter* Character = Cast<ACharacter>(GetOwner());
	return Character ? Character->GetMesh() : nullptr;
}

TArray<FName> UScalebornRiderAnimationComponent::GetRiderAnimationIds() const
{
	TArray<FName> Ids;
	CatalogClips.GenerateKeyArray(Ids);
	Ids.Sort(FNameLexicalLess());
	return Ids;
}

bool UScalebornRiderAnimationComponent::PlayClip(FName ClipId, bool bLoop, float PlayRate, bool bCombatBlend, bool bHoldUntilEnd,
	float BlendInOverride, bool bKeepCycle, bool bDisableRootMotion, float InitialPosition, UAnimSequence* PoseOverride)
{
	USkeletalMeshComponent* Driver = GetDriver();
	UAnimInstance* Anim = Driver ? Driver->GetAnimInstance() : nullptr;
	if (!Anim || !FMath::IsFinite(PlayRate) || PlayRate <= 0.f)
	{
		return false;
	}
	UAnimSequence* Sequence = PoseOverride ? PoseOverride : ResolveClip(ClipId);
	if (!Sequence || !Sequence->GetSkeleton() || ClipId.ToString().StartsWith(TEXT("Weapons/SpearProp/")))
	{
		return false;
	}
	const float DefaultBlendIn = bCombatBlend || ClipId == RiderClips::SoftLanding ? 0.09f : RiderClips::BlendInTime;
	const float BlendIn = BlendInOverride >= 0.f ? BlendInOverride : DefaultBlendIn;
	const float BlendOut = bCombatBlend ? 0.14f : 0.18f;
	const bool bHoldClip = bHoldUntilEnd || (Sequence && RiderClips::HasLockedAirDismountRoot(ClipId, *Sequence));
	const float BlendOutTrigger = bHoldClip ? 0.f : bCombatBlend ? 0.06f : -1.f;
	UAnimMontage* Montage = UAnimMontage::CreateSlotAnimationAsDynamicMontage(
		Sequence, TEXT("DefaultSlot"), BlendIn, BlendOut, PlayRate, bLoop ? 100000 : 1, BlendOutTrigger);
	if (!Montage) return false;
	float StartTime = InitialPosition;
	const FScalebornGroundClip* PreviousGroundClip = nullptr;
	const FScalebornGroundClip* IncomingGroundClip = nullptr;
	if (bKeepCycle && bLoop && ActiveMontage && Anim->Montage_IsActive(ActiveMontage))
	{
		const UAnimSequence* OldSequence = ResolveClip(ActiveClip);
		const float OldLength = OldSequence ? OldSequence->GetPlayLength() : 0.f;
		if (OldLength > UE_SMALL_NUMBER)
		{
			const float PreviousTrack = Anim->Montage_GetPosition(ActiveMontage);
			const float Phase = FMath::Fmod(PreviousTrack, OldLength) / OldLength;
			StartTime = Phase * Sequence->GetPlayLength();
			if (bCanCorrectGroundRate && GroundPoseOwner.Get() == ActiveMontage
				&& !bCombatBlend && (bDisableRootMotion || !Sequence->HasRootMotion())
				&& (UScalebornGroundMotion::IsRiderCorrectionEnabled() || FScalebornGroundFootLock::IsEnabled(false)))
			{
				const auto* Instance = Anim->GetActiveInstanceForMontage(ActiveMontage);
				auto* Ground = GetWorld()->GetSubsystem<UScalebornGroundMotion>();
				const auto* From = Ground ? Ground->FindClip(*OldSequence) : nullptr;
				const auto* To = Ground ? Ground->FindClip(*Sequence) : nullptr;
				if (Instance && From && To)
				{
					const auto MatchedTrack = ScalebornGroundMontagePhase::Transfer(
						{*ActiveMontage, *OldSequence, *From, PreviousTrack, Instance->GetPlayRate()},
						{*Montage, *Sequence, *To, StartTime, PlayRate});
					if (MatchedTrack)
					{
						StartTime = *MatchedTrack;
						PreviousGroundClip = From;
						IncomingGroundClip = To;
					}
				}
			}
		}
	}
	if (Anim->Montage_Play(Montage, PlayRate, EMontagePlayReturnType::MontageLength, StartTime) <= 0.f)
	{
		return false;
	}
	if (PreviousGroundClip && IncomingGroundClip)
		GroundFootLock.RetainFor(*PreviousGroundClip, *IncomingGroundClip, GetWorld()->GetTimeSeconds() + BlendIn + .05f);
	else GroundFootLock.Reset();
	ActiveMontage = Montage;
	ActiveClip = ClipId;
	GroundPoseOwner.Reset();
	GroundStopOwner.Reset();
	RequestedGroundRate = AppliedGroundRate = PlayRate;
	bCanCorrectGroundRate = bLoop && !bCombatBlend && (bDisableRootMotion || !Sequence->HasRootMotion());
	if (bDisableRootMotion)
	{
		if (FAnimMontageInstance* Instance = Anim->GetActiveInstanceForMontage(Montage))
		{
			Instance->PushDisableRootMotion();
		}
	}
	if (bCombatBlend)
	{
		const ACharacter* Rider = CastChecked<ACharacter>(GetOwner());
		if (const AScalebornPlayerController* Controller = Cast<AScalebornPlayerController>(Rider->GetController()))
		{
			Controller->GetFabGameplay()->OnRiderCombatAnimation(*Anim, *Montage);
		}
	}
	return true;
}

void UScalebornRiderAnimationComponent::UpdateGroundLoopRate(FName OwnerClip, float DeltaSeconds)
{
	if (!bCanCorrectGroundRate || OwnerClip != ActiveClip || !ActiveMontage) return;
	const auto* Rider = CastChecked<ACharacter>(GetOwner());
	auto* Anim = GetDriver()->GetAnimInstance();
	if (!Anim || !Anim->Montage_IsPlaying(ActiveMontage)) return;
	GroundPoseOwner = ActiveMontage;

	float Rate = RequestedGroundRate;
	if (UScalebornGroundMotion::IsRiderCorrectionEnabled() && Rider->GetCharacterMovement()->IsMovingOnGround())
	{
		const auto* Sequence = ResolveClip(OwnerClip);
		const auto* Slide = Rider->FindComponentByClass<UScalebornSandSlideComponent>();
		auto* Ground = GetWorld()->GetSubsystem<UScalebornGroundMotion>();
		if (const auto* Clip = Sequence && Ground && (!Slide || !Slide->IsSliding()) ? Ground->FindClip(*Sequence) : nullptr)
			Rate = UScalebornGroundMotion::CorrectRate(RequestedGroundRate, AppliedGroundRate,
				UScalebornGroundMotion::GroundSpeed(*Rider), Clip->AuthoredSpeed * GetDriver()->GetComponentScale().X, DeltaSeconds);
	}
	if (!FMath::IsNearlyEqual(Rate, AppliedGroundRate, .001f))
	{
		Anim->Montage_SetPlayRate(ActiveMontage, Rate);
		AppliedGroundRate = Rate;
	}
}

bool UScalebornRiderAnimationComponent::PlayGroundStop(FName Clip, float BrakingDistance)
{
	const auto* Driver = GetDriver();
	const auto* Sequence = ResolveClip(Clip);
	auto* Ground = GetWorld()->GetSubsystem<UScalebornGroundMotion>();
	const auto* Curve = Sequence && Sequence->Notifies.IsEmpty() && Ground ? Ground->FindGroundStop(*Sequence) : nullptr;
	if (!Driver || !Curve || IsRideTransitionActive() || !FMath::IsFinite(BrakingDistance)) return false;
	auto* InPlace = Curve->InPlaceSequence.LoadSynchronous();
	if (!InPlace || !InPlace->bForceRootLock || InPlace->HasRootMotion() || !InPlace->Notifies.IsEmpty()
		|| InPlace->GetSkeleton() != Sequence->GetSkeleton()
		|| !FMath::IsNearlyEqual(InPlace->GetPlayLength(), Sequence->GetPlayLength(), .002f)) return false;
	const float Scale = FMath::Abs(Driver->GetComponentScale().X);
	if (Scale <= UE_SMALL_NUMBER) return false;
	const float Total = Curve->DistanceSamples.Last();
	const float SourceTravel = BrakingDistance / Scale;
	if (SourceTravel < 2.f || SourceTravel >= Total) return false;

	// Start at the source position with the same distance to go as the capsule.
	// The movement component retains authority, including during the recovery pose.
	const float Position = Curve->TimeAtDistance(Total - SourceTravel);
	if (!PlayClip(Clip, false, 1.f, false, false, .10f, false, true, Position, InPlace)) return false;
	GroundStopOwner = ActiveMontage;
	bManualClip = true;
	return true;
}

void UScalebornRiderAnimationComponent::UpdateGroundStopRate(FName Clip, float RemainingDistance, float GroundSpeed, float DeltaSeconds)
{
	if (Clip != ActiveClip || !ActiveMontage || GroundStopOwner.Get() != ActiveMontage || DeltaSeconds <= UE_SMALL_NUMBER) return;
	auto* Driver = GetDriver();
	auto* Anim = Driver ? Driver->GetAnimInstance() : nullptr;
	const auto* Instance = Anim ? Anim->GetActiveInstanceForMontage(ActiveMontage) : nullptr;
	if (!Instance || !Instance->IsPlaying()) return;
	const auto* Sequence = ResolveClip(Clip);
	auto* Ground = GetWorld()->GetSubsystem<UScalebornGroundMotion>();
	const auto* Curve = Sequence && Sequence->Notifies.IsEmpty() && Ground ? Ground->FindGroundStop(*Sequence) : nullptr;
	if (!Curve || !FMath::IsFinite(RemainingDistance) || !FMath::IsFinite(GroundSpeed)) return;
	const float Scale = FMath::Abs(Driver->GetComponentScale().X);
	if (Scale <= UE_SMALL_NUMBER) return;
	const float Total = Curve->DistanceSamples.Last();
	const float StopTime = Curve->TimeAtDistance(Total);
	const float CurrentTime = Instance->GetPosition();
	float Rate = 1.f;
	if (GroundSpeed > 15.f || CurrentTime < StopTime - .025f)
	{
		const float NextRemaining = FMath::Max(0.f, RemainingDistance - GroundSpeed * DeltaSeconds);
		const float TargetTime = Curve->TimeAtDistance(Total - NextRemaining / Scale);
		// Keep the montage advancing forward when the measured capsule is behind the pose.
		Rate = FMath::Clamp((TargetTime - CurrentTime) / FMath::Max(DeltaSeconds, .008f), .10f, 3.5f);
	}
	Anim->Montage_SetPlayRate(ActiveMontage, Rate);
}

UAnimSequence* UScalebornRiderAnimationComponent::ResolveClip(FName ClipId) const
{
	const TSoftObjectPtr<UAnimSequence>* Clip = CatalogClips.Find(ClipId);
	return Clip ? Clip->LoadSynchronous() : nullptr;
}

UAnimSequence* UScalebornRiderAnimationComponent::GetSpearPropClip(FName ClipId) const
{
	return ClipId.ToString().StartsWith(TEXT("Weapons/SpearProp/")) ? ResolveClip(ClipId) : nullptr;
}

float UScalebornRiderAnimationComponent::GetClipLength(FName ClipId) const
{
	const UAnimSequence* Clip = ResolveClip(ClipId);
	return Clip ? Clip->GetPlayLength() : 0.f;
}

UAnimSequence* UScalebornRiderAnimationComponent::GetPairedAnimation(FName ClipId) const
{
	return ResolveClip(ClipId);
}

const FScalebornPairedScene* UScalebornRiderAnimationComponent::FindPairedScene(FName Id) const
{
	return PairedLibrary ? PairedLibrary->PairedScenes.Find(Id) : nullptr;
}

float UScalebornRiderAnimationComponent::GetActiveMontageLength() const
{
	return ActiveMontage ? ActiveMontage->GetPlayLength() : 0.f;
}

void UScalebornRiderAnimationComponent::RegisterExecutionAnimation(FName Id, TSoftObjectPtr<UAnimSequence> Clip)
{
	CatalogClips.Add(Id, Clip);
}

bool UScalebornRiderAnimationComponent::PlayRiderAnimation(FName ClipId, bool bLoop, float PlayRate, bool bKeepCycle, bool bDisableRootMotion, float BlendIn)
{
	if (IsRideTransitionActive() || !PlayClip(ClipId, bLoop, PlayRate, false, false, BlendIn, bKeepCycle, bDisableRootMotion))
	{
		return false;
	}
	bManualClip = true;
	return true;
}

void UScalebornRiderAnimationComponent::PlayTakeoffBrace(float Duration)
{
	const float Length = GetClipLength(RiderClips::Ready);
	if (IsSeated() && Length > 0.f)
	{
		PlayRiderAnimation(RiderClips::Ready, false, Length / Duration);
	}
}

bool UScalebornRiderAnimationComponent::PlayCombatAnimation(FName ClipId, float PlayRate, bool bHoldUntilEnd, bool bDisableRootMotion)
{
	if (IsRideTransitionActive() || !PlayClip(ClipId, false, PlayRate, true, bHoldUntilEnd, -1.f, false, bDisableRootMotion))
	{
		return false;
	}
	bManualClip = true;
	return true;
}

bool UScalebornRiderAnimationComponent::IsPlayingFallLoop() const
{
	const UScalebornRiderActionComponent* Actions = GetOwner()->FindComponentByClass<UScalebornRiderActionComponent>();
	return ActiveClip == RiderClips::FallLoop || (Actions && ActiveClip == Actions->GetRiderFallAnimation());
}

bool UScalebornRiderAnimationComponent::BeginAerialFlourish()
{
	return !TrickMeshTransform.IsSet() && !bManualClip
		&& PlayCombatAnimation(TEXT("Fab/Paragon/AerialFlourish"), 1.55f, true);
}

bool UScalebornRiderAnimationComponent::PlayLandingBrace()
{
	return !TrickMeshTransform.IsSet() && !bManualClip
		&& PlayCombatAnimation(TEXT("Fab/Paragon/HardLandBrace"), 1.f, true);
}

bool UScalebornRiderAnimationComponent::IsRideClipOnLeft() const
{
	return RiderClips::IsLeftClimb(RideClip);
}

bool UScalebornRiderAnimationComponent::IsAirDismount() const
{
	return RideClip == RiderClips::AirDismount;
}

void UScalebornRiderAnimationComponent::PlaySoftLanding(FName Override)
{
	if (bManualClip || IsRideTransitionActive()) return;
	const UScalebornRiderActionComponent* Actions = GetOwner()->FindComponentByClass<UScalebornRiderActionComponent>();
	const FName Chosen = !Override.IsNone() ? Override : Actions ? Actions->GetRiderLandingAnimation(RiderClips::SoftLanding) : RiderClips::SoftLanding;
	if (PlayClip(Chosen, false, 1.4f, false, false, -1.f, false, Chosen != RiderClips::SoftLanding))
	{
		GroundLandingClip = Chosen;
		bHardAerialLanding = false;
	}
}

void UScalebornRiderAnimationComponent::StopRiderAnimation()
{
	if (USkeletalMeshComponent* Driver = GetDriver(); Driver && ActiveMontage)
	{
		if (UAnimInstance* Anim = Driver->GetAnimInstance())
		{
			Anim->Montage_Stop(0.18f, ActiveMontage);
		}
	}
	ActiveMontage = nullptr;
	ActiveClip = NAME_None;
	bManualClip = false;
}

bool UScalebornRiderAnimationComponent::TryBlendToLocomotion(float MinNormalizedTime)
{
	const ACharacter* Rider = CastChecked<ACharacter>(GetOwner());
	const AScalebornPlayerController* Controller = Cast<AScalebornPlayerController>(Rider->GetController());
	if (!Controller || !Controller->HasRiderMovementInput())
	{
		return false;
	}

	USkeletalMeshComponent* Driver = GetDriver();
	UAnimInstance* Anim = Driver ? Driver->GetAnimInstance() : nullptr;
	FAnimMontageInstance* Montage = Anim && ActiveMontage ? Anim->GetActiveInstanceForMontage(ActiveMontage) : nullptr;
	if (!Montage || Montage->GetPosition() < ActiveMontage->GetPlayLength() * MinNormalizedTime)
	{
		return false;
	}
	if (ActiveMontage->HasRootMotion())
	{
		// Let character movement use input while the outgoing montage pose still has weight in the slot.
		Montage->PushDisableRootMotion();
	}
	StopRiderAnimation();
	return true;
}

FTransform UScalebornRiderAnimationComponent::GetSaddleWorldTransform(const ACharacter& Dragon) const
{
	return LoadedLibrary->SaddleTransform * Dragon.GetMesh()->GetSocketTransform(SaddleBone);
}

bool UScalebornRiderAnimationComponent::TryGetSaddleTransform(const ACharacter& Dragon, FTransform& Transform) const
{
	if (!LoadedLibrary || !Dragon.GetMesh() || !Dragon.GetMesh()->DoesSocketExist(SaddleBone))
	{
		return false;
	}
	Transform = GetSaddleWorldTransform(Dragon);
	return true;
}

bool UScalebornRiderAnimationComponent::CatchSaddle(ACharacter& Dragon)
{
	FTransform Saddle;
	if (bSeated || IsRideTransitionActive() || !TryGetSaddleTransform(Dragon, Saddle))
	{
		return false;
	}
	ACharacter* Rider = CastChecked<ACharacter>(GetOwner());
	EndAerialTrick();
	CatchStart = Rider->GetActorTransform().GetRelativeTransform(Saddle);
	if (!SeatOnDragon(Dragon))
	{
		return false;
	}
	CatchSide = CatchStart.GetTranslation().Y < 0.0 ? -1.0 : 1.0;
	Rider->SetActorRelativeTransform(CatchStart * LoadedLibrary->SaddleTransform);
	CatchBlendRemaining = RiderClips::CatchBlendTime;
	CatchPosePhase = 0.f;
	PlayClip(RiderClips::FallLoop, true, 1.f);
	return true;
}

void UScalebornRiderAnimationComponent::TickSaddleCatch(float DeltaTime)
{
	const float PreviousPhase = CatchPosePhase;
	CatchBlendRemaining = FMath::Max(0.f, CatchBlendRemaining - DeltaTime);
	CatchPosePhase = 1.f - CatchBlendRemaining / RiderClips::CatchBlendTime;
	const float Phase = CatchPosePhase;
	const FTransform Hang(FRotator(-10.f, -CatchSide * 43.0, 0.f), FVector(54.0, CatchSide * 46.0, -24.0));
	FTransform Offset;
	if (Phase < 0.30f)
	{
		Offset.Blend(CatchStart, Hang, FMath::SmoothStep(0.f, 0.24f, Phase));
		FVector Position = Offset.GetTranslation();
		Position.Z = FMath::Lerp(CatchStart.GetTranslation().Z, Hang.GetTranslation().Z, FMath::SmoothStep(0.05f, 0.30f, Phase));
		Offset.SetTranslation(Position);
	}
	else
	{
		// Pull up onto the pommel before bringing the hips over the seat.
		const double Across = FMath::SmoothStep(0.39f, 0.86f, Phase);
		const double Rise = FMath::SmoothStep(0.30f, 0.69f, Phase);
		const double SeatBlend = FMath::SmoothStep(0.65f, 0.84f, Phase);
		FVector Position = Hang.GetTranslation();
		Position.X *= 1.0 - SeatBlend;
		Position.Y *= 1.0 - Across;
		Position.Z = FMath::Lerp(-24.0, 33.0, Rise) * (1.0 - SeatBlend);
		Offset = FTransform(FQuat::Slerp(Hang.GetRotation(), FQuat::Identity, FMath::SmoothStep(0.45f, 0.90f, Phase)), Position);
	}
	GetOwner()->SetActorRelativeTransform(Offset * LoadedLibrary->SaddleTransform);
	if (PreviousPhase < 0.65f && Phase >= 0.65f)
	{
		PlayClip(RiderClips::Seated, true, 1.f);
	}
}

bool UScalebornRiderAnimationComponent::ReleaseFromSaddle()
{
	if (!bSeated || RidePhase != ERidePhase::None)
	{
		return false;
	}
	LeaveSaddle();
	return true;
}

bool UScalebornRiderAnimationComponent::BeginAerialTrick(const FVector& Axis, float Duration)
{
	return StartAerialTrick(Axis, Duration, RiderClips::FallLoop);
}

bool UScalebornRiderAnimationComponent::StartAerialTrick(const FVector& Axis, float Duration, FName PoseClip, bool bReplacePose)
{
	USkeletalMeshComponent* Mesh = GetDriver();
	if (TrickMeshTransform.IsSet() || !Mesh || !Mesh->GetAttachParent()
		|| !PlayClip(PoseClip, true, 1.f, false, false, bReplacePose ? 0.f : -1.f))
	{
		return false;
	}
	TrickMeshTransform = Mesh->GetRelativeTransform();
	TrickPivot = Mesh->GetAttachParent()->GetComponentTransform().InverseTransformPosition(Mesh->GetSocketLocation(TEXT("pelvis")));
	TrickAxis = Axis;
	TrickElapsed = 0.f;
	TrickDuration = Duration;
	TrickClip = PoseClip;
	bManualClip = false;
	return true;
}

void UScalebornRiderAnimationComponent::EndAerialTrick()
{
	if (TrickMeshTransform.IsSet())
	{
		if (USkeletalMeshComponent* Mesh = GetDriver())
		{
			Mesh->SetRelativeTransform(TrickMeshTransform.GetValue());
		}
		TrickMeshTransform.Reset();
		DismountEntryPose.Reset();
		DismountSample.Reset();
	}
}

void UScalebornRiderAnimationComponent::TickAerialTrick(float DeltaTime)
{
	if (!TrickMeshTransform.IsSet())
	{
		return;
	}
	const ACharacter* Rider = CastChecked<ACharacter>(GetOwner());
	TrickElapsed += DeltaTime;
	if (TrickElapsed >= TrickDuration || !Rider->GetCharacterMovement()->IsFalling() || ActiveClip != TrickClip)
	{
		EndAerialTrick();
		return;
	}
	// Rotate the visible rig around the hips while the movement capsule stays upright.
	const float Progress = TrickElapsed / TrickDuration;
	FQuat Align = FQuat::Identity;
	double Angle = 360.0 * FMath::SmoothStep(0.f, 1.f, Progress);
	if (!DismountEntryPose.IsEmpty())
	{
		const FDismountPoseSample& Entry = DismountSample.GetValue();
		const double StartTangent = FMath::Clamp(Entry.PitchRate * TrickDuration, 0.0, 2.5 * (360.0 - Entry.Pitch));
		DismountPitch = FMath::CubicInterp(Entry.Pitch, StartTangent, 360.0, 0.0, static_cast<double>(Progress));
		Angle = DismountPitch;
		Align = FQuat::Slerp(DismountReleaseBasis, FQuat::Identity, FMath::SmoothStep(0.f, 0.24f, TrickElapsed));
	}
	const FQuat Spin(TrickAxis, FMath::DegreesToRadians(Angle));
	const FTransform& Base = TrickMeshTransform.GetValue();
	GetDriver()->SetRelativeLocationAndRotation(Align.RotateVector(TrickPivot + Spin.RotateVector(Base.GetLocation() - TrickPivot)),
		Align * Spin * Base.GetRotation());
}

void UScalebornRiderAnimationComponent::PlayAerialLanding(bool bHard)
{
	EndAerialTrick();
	bHardAerialLanding = bHard;
	bManualClip = false;
	const bool bStylish = bStylishDescent || GetWorld()->GetTimeSeconds() <= StylishLandingUntil;
	bStylishDescent = false;
	StylishLandingUntil = -1.0;
	if (bHard && PlayClip(RiderClips::HardLanding, false, 1.55f, true, true))
	{
		if (bStylish)
		{
			CapeFlourish.Start(*CastChecked<ACharacter>(GetOwner()), FScalebornCapeFlourish::EStage::Flare);
		}
		return;
	}
	if (bStylish && PlayClip(RiderClips::StylishLanding, false, 1.f))
	{
		CapeFlourish.Start(*CastChecked<ACharacter>(GetOwner()), FScalebornCapeFlourish::EStage::Flare);
		return;
	}
	PlayClip(RiderClips::SoftLanding, false, bHard ? 0.8f : 1.f);
}

FVector UScalebornRiderAnimationComponent::GetRideClipRoot(const ACharacter& Dragon, const UAnimSequence& Clip, float Time) const
{
	const FTransform Root = Clip.ExtractRootTrackTransform(FAnimExtractContext(static_cast<double>(Time)), nullptr);
	const FTransform MeshBase = TrickMeshTransform.Get(GetDriver()->GetRelativeTransform());
	return (Root * MeshBase * GetSaddleWorldTransform(Dragon)).GetLocation();
}

bool UScalebornRiderAnimationComponent::FindRideGround(const ACharacter& Dragon, FVector Root, FVector& CapsuleLocation, double MaxDrop) const
{
	const ACharacter* Rider = CastChecked<ACharacter>(GetOwner());
	FCollisionQueryParams Query(SCENE_QUERY_STAT(RiderMountGround), false, Rider);
	Query.AddIgnoredActor(&Dragon);
	FHitResult Hit;
	const bool bFoundGround = GetWorld()->LineTraceSingleByObjectType(Hit, Root + FVector(0, 0, 110),
		Root - FVector(0, 0, MaxDrop), FCollisionObjectQueryParams(ECC_WorldStatic), Query);
	if (!bFoundGround || !Rider->GetCharacterMovement()->IsWalkable(Hit))
	{
		return false;
	}
	const UCapsuleComponent* Capsule = Rider->GetCapsuleComponent();
	CapsuleLocation = Hit.ImpactPoint + FVector(0, 0, Capsule->GetScaledCapsuleHalfHeight() + 3.0);
	return !GetWorld()->OverlapBlockingTestByProfile(CapsuleLocation, FQuat::Identity, Capsule->GetCollisionProfileName(),
		Capsule->GetCollisionShape(-2.f), Query);
}

bool UScalebornRiderAnimationComponent::BeginMount(ACharacter& Dragon, FScalebornRideFinished OnFinished)
{
	const ACharacter* Rider = CastChecked<ACharacter>(GetOwner());
	if (const auto* Actions = Dragon.FindComponentByClass<UScalebornDragonActionComponent>(); Actions && !Actions->CanBeMounted())
		return false;
	const UCharacterMovementComponent* DragonMovement = Dragon.GetCharacterMovement();
	const bool bBothSwimming = DragonMovement->IsSwimming() && Rider->GetCharacterMovement()->IsSwimming();
	if (!LoadedLibrary || bSeated || IsRideTransitionActive() || !Dragon.GetMesh() || !Dragon.GetMesh()->DoesSocketExist(SaddleBone)
		|| (!DragonMovement->IsMovingOnGround() && !bBothSwimming) || Dragon.GetVelocity().SizeSquared2D() > FMath::Square(75.0))
	{
		return false;
	}
	FName BestClip;
	double BestDistance = TNumericLimits<double>::Max();
	const FVector Velocity = Rider->GetVelocity();
	const bool bRunning = !bBothSwimming && Rider->GetCharacterMovement()->IsMovingOnGround()
		&& Velocity.SizeSquared2D() >= FMath::Square(235.0);
	for (const FName ClipId : { RiderClips::RunningMountLeft, RiderClips::RunningMountRight, RiderClips::MountLeft, RiderClips::MountRight })
	{
		const bool bRunClip = RiderClips::IsRunningMount(ClipId);
		if ((bRunClip && !bRunning) || (!bRunClip && RiderClips::IsRunningMount(BestClip)))
		{
			continue;
		}
		const UAnimSequence* Clip = ResolveClip(ClipId);
		if (!Clip)
		{
			continue;
		}
		FVector Spot = GetRideClipRoot(Dragon, *Clip, 0.f) + RiderClips::ClimbOutset(Dragon, ClipId, 1.f);
		if (bBothSwimming)
		{
			Spot.Z = Rider->GetActorLocation().Z;
		}
		else if (!FindRideGround(Dragon, Spot, Spot, bRunClip ? 390.0 : 235.0))
		{
			continue;
		}
		const double Distance = FVector::DistSquared(Rider->GetActorLocation(), Spot);
		if (bRunClip && (Distance > FMath::Square(380.0) || (Distance > FMath::Square(95.0)
			&& FVector::DotProduct(Velocity.GetSafeNormal2D(), (Spot - Rider->GetActorLocation()).GetSafeNormal2D()) < 0.45)))
		{
			continue;
		}
		if (Distance < BestDistance)
		{
			BestDistance = Distance;
			BestClip = ClipId;
			RideGroundSpot = Spot;
		}
	}
	if (BestClip.IsNone())
	{
		return false;
	}
	RideClip = BestClip;
	AttachFittedSaddle(Dragon);
	Mount = &Dragon;
	StopRiderAnimation();
	OnRideFinished = MoveTemp(OnFinished);
	RideElapsed = 0.f;
	bWaterMount = bBothSwimming;
	RidePhase = ERidePhase::Approach;
	return true;
}

void UScalebornRiderAnimationComponent::AttachFittedSaddle(ACharacter& Dragon) const
{
	if (Dragon.FindComponentByTag(UStaticMeshComponent::StaticClass(), RiderClips::FittedSaddleTag))
	{
		return;
	}
	UStaticMesh* Mesh = SaddleMesh.LoadSynchronous();
	if (!Mesh)
	{
		return;
	}
	UStaticMeshComponent* Saddle = NewObject<UStaticMeshComponent>(&Dragon);
	Saddle->ComponentTags.Add(RiderClips::FittedSaddleTag);
	Saddle->SetMobility(EComponentMobility::Movable);
	Saddle->SetStaticMesh(Mesh);
	Saddle->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Saddle->SetupAttachment(Dragon.GetMesh(), SaddleBone);
	Saddle->SetRelativeTransform(RiderClips::FittedSaddleTransform);
	Dragon.AddInstanceComponent(Saddle);
	Saddle->RegisterComponent();
}

bool UScalebornRiderAnimationComponent::SeatOnDragon(ACharacter& Dragon)
{
	ACharacter* Rider = CastChecked<ACharacter>(GetOwner());
	if (const auto* Actions = Dragon.FindComponentByClass<UScalebornDragonActionComponent>(); Actions && !Actions->CanBeMounted())
		return false;
	if (!Rider->AttachToComponent(Dragon.GetMesh(), FAttachmentTransformRules::KeepWorldTransform, SaddleBone))
	{
		return false;
	}
	Mount = &Dragon;
	bSeated = true;
	bStylishDescent = false;
	CapeFlourish.Stop();
	bWasCollisionEnabled = Rider->GetActorEnableCollision();
	LastHeading = Dragon.GetActorRotation().Yaw;
	TurnRate = 0.f;
	MountedIdleTime = 0.f;
	MountedPoseTime = 0.f;
	MountedPoseLoop = NAME_None;
	bWasOnGround = false;
	PendingGroundJumpTime = 0.f;
	Rider->SetActorEnableCollision(false);
	Rider->GetCharacterMovement()->StopMovementImmediately();
	Rider->GetCharacterMovement()->DisableMovement();
	Rider->SetActorRelativeTransform(LoadedLibrary->SaddleTransform);
	return true;
}

bool UScalebornRiderAnimationComponent::BeginDismount(FScalebornRideFinished OnFinished, bool bNeckSlide)
{
	ACharacter* Dragon = Mount.Get();
	if (!bSeated || IsRideTransitionActive() || !Dragon)
	{
		return false;
	}
	RideClip = RiderClips::AirDismount;
	DismountSample.Reset();
	DismountMomentum.Reset();
	bGroundDismount = false;
	if (Dragon->GetCharacterMovement()->IsMovingOnGround())
	{
		for (const FName ClipId : { RiderClips::NeckSlide, RiderClips::DismountRight, RiderClips::DismountLeft })
		{
			if (ClipId == RiderClips::NeckSlide && !bNeckSlide)
			{
				continue;
			}
			const UAnimSequence* Clip = ResolveClip(ClipId);
			if (Clip && FindRideGround(*Dragon, GetRideClipRoot(*Dragon, *Clip, Clip->GetPlayLength())
				+ RiderClips::ClimbOutset(*Dragon, ClipId, 1.f), RideGroundSpot, ClipId == RiderClips::NeckSlide ? 390.0 : 235.0))
			{
				RideClip = ClipId;
				bGroundDismount = true;
				break;
			}
		}
		if (!bGroundDismount)
		{
			return false;
		}
		Dragon->GetCharacterMovement()->StopMovementImmediately();
	}
	if (!PlayClip(RideClip, false, 1.f))
	{
		return false;
	}
	OnRideFinished = MoveTemp(OnFinished);
	RideElapsed = 0.f;
	RidePhase = ERidePhase::Dismounting;
	return true;
}

void UScalebornRiderAnimationComponent::LeaveSaddle(bool bKeepAnimation)
{
	if (!bSeated)
	{
		return;
	}
	ACharacter* Rider = CastChecked<ACharacter>(GetOwner());
	bSeated = false;
	CatchBlendRemaining = 0.f;
	CatchPosePhase = 0.f;
	Mount.Reset();
	if (!bKeepAnimation)
	{
		StopRiderAnimation();
	}
	Rider->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	Rider->SetActorEnableCollision(bWasCollisionEnabled);
	Rider->GetCharacterMovement()->SetDefaultMovementMode();
}

void UScalebornRiderAnimationComponent::TickRideTransition(float DeltaTime)
{
	ACharacter* Dragon = Mount.Get();
	const UAnimSequence* Clip = ResolveClip(RideClip);
	if (!Dragon || !Clip)
	{
		FinishRideTransition(false);
		return;
	}
	if (RidePhase != ERidePhase::Dismounting)
	{
		if (const auto* Actions = Dragon->FindComponentByClass<UScalebornDragonActionComponent>(); Actions && !Actions->CanBeMounted())
		{
			FinishRideTransition(false);
			return;
		}
	}
	ACharacter* Rider = CastChecked<ACharacter>(GetOwner());
	const double HalfHeight = Rider->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	RideElapsed += DeltaTime;
	if (RidePhase == ERidePhase::Approach)
	{
		const FVector StartRoot = GetRideClipRoot(*Dragon, *Clip, 0.f) + RiderClips::ClimbOutset(*Dragon, RideClip, 1.f);
		bool bCanApproach;
		if (bWaterMount)
		{
			RideGroundSpot = FVector(StartRoot.X, StartRoot.Y, Rider->GetActorLocation().Z);
			bCanApproach = Dragon->GetCharacterMovement()->IsSwimming() && Rider->GetCharacterMovement()->IsSwimming();
		}
		else
		{
			bCanApproach = Dragon->GetCharacterMovement()->IsMovingOnGround() && FindRideGround(*Dragon, StartRoot, RideGroundSpot,
				RiderClips::IsRunningMount(RideClip) ? 390.0 : 235.0);
		}
		if (RideElapsed > 6.f || !bCanApproach)
		{
			FinishRideTransition(false);
			return;
		}
		const FVector Direction = RideGroundSpot - Rider->GetActorLocation();
		if (Direction.SizeSquared2D() > FMath::Square(30.0) || FMath::Abs(Direction.Z) > 65.0)
		{
			Rider->AddMovementInput(Direction.GetSafeNormal2D(), FMath::Clamp(Direction.Size2D() / 115.0, 0.28, 1.0), true);
			return;
		}
		RideHeightCorrection = RideGroundSpot.Z - HalfHeight - StartRoot.Z;
		if (!PlayClip(RideClip, false, 1.f) || !SeatOnDragon(*Dragon))
		{
			FinishRideTransition(false);
			return;
		}
		RideElapsed = 0.f;
		RidePhase = ERidePhase::Mounting;
		// The approach is placed against the standing saddle. Start the crouch once Scarlett begins climbing.
		if (UScalebornDragonActionComponent* DragonActions = Dragon->FindComponentByClass<UScalebornDragonActionComponent>())
		{
			DragonActions->OnRiderMounting(IsRideClipOnLeft());
		}
	}

	const float Length = Clip->GetPlayLength();
	const bool bUsesDismountRoot = RiderClips::HasLockedAirDismountRoot(RideClip, *Clip);
	const UCharacterMovementComponent* DragonMove = Dragon->GetCharacterMovement();
	const bool bFlightRelease = bUsesDismountRoot && (DragonMove->IsFlying() || DragonMove->IsFalling());
	const float EndTime = bFlightRelease ? Length * RiderClips::FlightDismountReleasePhase : Length;
	const float SampleTime = FMath::Min(RideElapsed, EndTime);
	const float Phase = SampleTime / Length;
	FTransform Anchor = GetSaddleWorldTransform(*Dragon);
	if (RidePhase == ERidePhase::Mounting)
	{
		Anchor.AddToTranslation(FVector(0, 0, RideHeightCorrection * (1.f - Phase))
			+ RiderClips::ClimbOutset(*Dragon, RideClip, RiderClips::MountOutsetWeight(Phase)));
	}
	else if (bGroundDismount)
	{
		const double Offset = RideGroundSpot.Z - HalfHeight - GetRideClipRoot(*Dragon, *Clip, Length).Z;
		Anchor.AddToTranslation(FVector(0, 0, Offset * Phase)
			+ RiderClips::ClimbOutset(*Dragon, RideClip, RiderClips::DismountOutsetWeight(Phase)));
	}
	else if (bUsesDismountRoot)
	{
		// The montage keeps its root in place. Move the capsule along the authored path so both poses share it during the blend.
		const FVector RootOffset = GetRideClipRoot(*Dragon, *Clip, SampleTime) - Anchor.TransformPosition(GetDriver()->GetRelativeLocation());
		Anchor.AddToTranslation(RootOffset * FMath::Min(RideElapsed / RiderClips::BlendInTime, 1.f) + RiderClips::AirOutset(*Dragon, Phase));
		if (bFlightRelease)
		{
			SampleDismountPose(DeltaTime);
		}
		else if (ActiveClip == RideClip && RideElapsed >= Length - RiderClips::BlendInTime)
		{
			PlayClip(RiderClips::FallLoop, true, 1.f);
		}
	}
	Rider->SetActorTransform(Anchor);
	if (RideElapsed >= EndTime)
	{
		FinishRideTransition(true);
	}
	else if ((RideClip != ActiveClip && !(bUsesDismountRoot && ActiveClip == RiderClips::FallLoop)) || !GetDriver()->GetAnimInstance())
	{
		FinishRideTransition(false);
	}
}

void UScalebornRiderAnimationComponent::FinishRideTransition(bool bSuccess)
{
	ACharacter* Rider = CastChecked<ACharacter>(GetOwner());
	ACharacter* Dragon = Mount.Get();
	const ERidePhase FinishedPhase = RidePhase;
	RidePhase = ERidePhase::None;
	if (FinishedPhase == ERidePhase::Dismounting && (bSuccess || !Dragon))
	{
		FVector Exit = Rider->GetActorLocation();
		FVector InheritedVelocity = FVector::ZeroVector;
		const bool bAirRelease = Dragon && RideClip == RiderClips::AirDismount
			&& (Dragon->GetCharacterMovement()->IsFlying() || Dragon->GetCharacterMovement()->IsFalling());
		const UAnimSequence* DismountClip = ResolveClip(RideClip);
		const bool bContinueAuthored = bAirRelease && DismountClip
			&& RiderClips::HasLockedAirDismountRoot(RideClip, *DismountClip);
		if (Dragon && bGroundDismount)
		{
			Exit = RideGroundSpot;
		}
		else if (Dragon)
		{
			InheritedVelocity = Dragon->GetVelocity() * 0.5;
			if (bContinueAuthored)
			{
				const float ReleaseTime = DismountClip->GetPlayLength() * RiderClips::FlightDismountReleasePhase;
				const float BeforeTime = FMath::Max(0.f, ReleaseTime - 1.f / 30.f);
				const float Length = DismountClip->GetPlayLength();
				const FVector AtRelease = GetRideClipRoot(*Dragon, *DismountClip, ReleaseTime) + RiderClips::AirOutset(*Dragon, ReleaseTime / Length);
				const FVector BeforeRelease = GetRideClipRoot(*Dragon, *DismountClip, BeforeTime) + RiderClips::AirOutset(*Dragon, BeforeTime / Length);
				InheritedVelocity = Dragon->GetVelocity() + (AtRelease - BeforeRelease) / FMath::Max(ReleaseTime - BeforeTime, UE_SMALL_NUMBER);
				const FVector AuthoredExit = GetRideClipRoot(*Dragon, *DismountClip, Length) + RiderClips::AirOutset(*Dragon, 1.f);
				const FVector DriftDirection = (AuthoredExit - Dragon->GetActorLocation()).GetSafeNormal2D();
				DismountMomentum = FScalebornDismountMomentum{InheritedVelocity, Dragon->GetVelocity() * 0.7 + DriftDirection * 260.0};
			}
			else if (DismountClip)
			{
				Exit = GetRideClipRoot(*Dragon, *DismountClip, DismountClip->GetPlayLength());
				Exit.Z += Rider->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
			}
			FVector Ground;
			if (bAirRelease && FindRideGround(*Dragon, Exit, Ground))
			{
				Exit.Z = FMath::Max(Exit.Z, Ground.Z);
			}
		}
		const bool bFallBlendStarted = ActiveClip == RiderClips::FallLoop;
		const FRotator Facing = bAirRelease || bFallBlendStarted ? FRotator(0.f, Rider->GetActorRotation().Yaw, 0.f)
			: (Exit - (Dragon ? Dragon->GetActorLocation() : Rider->GetActorLocation())).GetSafeNormal2D().Rotation();
		const FQuat ReleaseBasis = Facing.Quaternion().Inverse() * Rider->GetActorQuat();
		Rider->SetActorLocationAndRotation(Exit, Facing, false, nullptr, ETeleportType::TeleportPhysics);
		LeaveSaddle(bFallBlendStarted || bContinueAuthored);
		UCharacterMovementComponent* Movement = Rider->GetCharacterMovement();
		if (bAirRelease && !Movement->IsSwimming())
		{
			Movement->SetMovementMode(MOVE_Falling);
		}
		Movement->Velocity = InheritedVelocity;
		if (bAirRelease && Movement->IsFalling())
		{
			bStylishDescent = ResolveClip(RiderClips::StylishDescent) != nullptr;
			const FName RecoveryClip = bStylishDescent ? RiderClips::StylishDescent : RiderClips::FallLoop;
			if (!bContinueAuthored || !ContinueDismountBackflip(RiderClips::DismountBackflipTime, ReleaseBasis, RecoveryClip))
			{
				BeginAerialTrick(-FVector::RightVector, RiderClips::DismountBackflipTime);
			}
			CapeFlourish.Start(*Rider, FScalebornCapeFlourish::EStage::Whip);
		}
		else if (RideClip == RiderClips::AirDismount && Movement->IsFalling() && !bFallBlendStarted)
		{
			PlayClip(RiderClips::FallLoop, true, 1.f);
		}
		bSuccess = true;
	}
	else if (!bSuccess && FinishedPhase != ERidePhase::Dismounting)
	{
		if (bSeated)
		{
			Rider->SetActorLocation(RideGroundSpot, false, nullptr, ETeleportType::TeleportPhysics);
			LeaveSaddle();
		}
		Mount.Reset();
		StopRiderAnimation();
	}
	FScalebornRideFinished Completion = MoveTemp(OnRideFinished);
	Completion.ExecuteIfBound(bSuccess);
}

TOptional<FScalebornDismountMomentum> UScalebornRiderAnimationComponent::ConsumeDismountMomentum()
{
	TOptional<FScalebornDismountMomentum> Momentum = DismountMomentum;
	DismountMomentum.Reset();
	return Momentum;
}

FName UScalebornRiderAnimationComponent::GetMountedPose(FName Loop, FName Start, float DeltaTime)
{
	if (MountedPoseLoop != Loop)
	{
		MountedPoseLoop = Loop;
		MountedPoseTime = 0.f;
	}
	if (!Start.IsNone() && MountedPoseTime < GetClipLength(Start))
	{
		if (!bManualClip) MountedPoseTime += DeltaTime;
		AutomaticEntryClip = Start;
		return Start;
	}
	return Loop;
}

FName UScalebornRiderAnimationComponent::GetAutomaticClip(float DeltaTime)
{
	AutomaticEntryClip = NAME_None;
	const ACharacter* Rider = CastChecked<ACharacter>(GetOwner());
	const UScalebornRiderActionComponent* Actions = Rider->FindComponentByClass<UScalebornRiderActionComponent>();
	if (const ACharacter* Dragon = Mount.Get())
	{
		const float Heading = Dragon->GetActorRotation().Yaw;
		const float Sample = FMath::FindDeltaAngleDegrees(LastHeading, Heading) / FMath::Max(DeltaTime, UE_SMALL_NUMBER);
		LastHeading = Heading;
		TurnRate = FMath::FInterpTo(TurnRate, Sample, DeltaTime, 6.f);
		const bool bFlying = Dragon->GetCharacterMovement()->IsFlying();
		const double SpeedSquared = Dragon->GetVelocity().SizeSquared();
		const auto Select = [&](FName Loop, FName Start = NAME_None)
		{
			return GetMountedPose(Actions ? Actions->ResolveGameplayAnimation(Loop) : Loop,
				Actions ? Actions->ResolveGameplayAnimation(Start) : Start, DeltaTime);
		};
		const UScalebornDragonActionComponent* DragonActions = Dragon->FindComponentByClass<UScalebornDragonActionComponent>();
		if (DragonActions && DragonActions->GetCurrentAction() == FName(TEXT("Rest_WithRider")))
		{
			return Select(TEXT("Riding/Rider_Idle_Animations/AS_Sleeping_on_Dragon_Loop"), TEXT("Riding/Rider_Idle_Animations/AS_Sleeping_on_Dragon"));
		}
		if (bFlying && Dragon->GetVelocity().SizeSquared2D() >= FMath::Square(1200.0))
		{
			MountedIdleTime = 0.f;
			if (FMath::Abs(TurnRate) > (MountedPoseLoop == RiderClips::FastLeft || MountedPoseLoop == RiderClips::FastRight ? 20.f : 35.f))
			{
				return TurnRate > 0.f ? Select(RiderClips::FastRight, TEXT("Riding/Flying_Animations/AS_High-Speed_Turn_Right"))
					: Select(RiderClips::FastLeft, TEXT("Riding/Flying_Animations/AS_High-Speed_Turn_Left"));
			}
			return Select(RiderClips::FastFlight, TEXT("Riding/Flying_Animations/AS_Start_Fast_Flight"));
		}
		if (bFlying && SpeedSquared > FMath::Square(250.0) && FMath::Abs(TurnRate) > 28.f)
		{
			MountedIdleTime = 0.f;
			const bool bSnap = FMath::Abs(TurnRate) > 95.f;
			if (bSnap)
			{
				return TurnRate > 0.f ? Select(TEXT("Riding/Flying_Animations/AS_Snap_Turn_Right_Loop"), TEXT("Riding/Flying_Animations/AS_Snap_Turn_Right"))
					: Select(TEXT("Riding/Flying_Animations/AS_Snap_Turn_Left_Loop"), TEXT("Riding/Flying_Animations/AS_Snap_Turn_Left"));
			}
			return Select(TurnRate > 0.f ? RiderClips::BankRight : RiderClips::BankLeft);
		}
		if (SpeedSquared > FMath::Square(70.0) || FMath::Abs(TurnRate) > 12.f)
		{
			MountedIdleTime = 0.f;
			return Select(RiderClips::Ready);
		}
		MountedIdleTime = bFlying ? FMath::Fmod(MountedIdleTime + DeltaTime, 16.f) : 0.f;
		if (MountedIdleTime >= 7.f && MountedIdleTime < 10.f) return Select(RiderClips::LookAround);
		if (MountedIdleTime >= 11.f && MountedIdleTime < 15.f)
		{
			return Select(RiderClips::HoverBalance, TEXT("Riding/Rider_Idle_Animations/AS_Hands-free_balance"));
		}
		return Select(RiderClips::Seated);
	}

	const UCharacterMovementComponent* Movement = Rider->GetCharacterMovement();
	const bool bJumping = Movement->IsFalling() && Movement->GetGravitySpaceZ(Movement->Velocity) > 0.f;
	PendingGroundJumpTime = !bJumping ? 0.f : bWasOnGround ? 0.17f : FMath::Max(0.f, PendingGroundJumpTime - DeltaTime);
	bWasOnGround = Movement->IsMovingOnGround();
	if (bStylishDescent && !Movement->IsFalling())
	{
		// Touched down (or splashed in): the landing recovery that follows a tick later still gets the hero landing.
		bStylishDescent = false;
		StylishLandingUntil = Movement->IsMovingOnGround() ? GetWorld()->GetTimeSeconds() + 0.5 : -1.0;
	}
	if (Movement->IsSwimming())
	{
		const FVector Velocity = Rider->GetVelocity();
		const double LateralDirection = FVector::DotProduct(Velocity.GetSafeNormal2D(), Rider->GetActorRightVector());
		const FName DefaultSwim = Velocity.SizeSquared2D() < FMath::Square(15.0) ? RiderClips::SwimIdle
			: LateralDirection > 0.65 ? RiderClips::SwimRight : LateralDirection < -0.65 ? RiderClips::SwimLeft : RiderClips::SwimForward;
		return Actions ? Actions->ResolveGameplayAnimation(DefaultSwim) : DefaultSwim;
	}
	if (Movement->IsFalling() && bStylishDescent && !TrickMeshTransform.IsSet())
	{
		// Air tricks borrow the fall loop while they spin; between them she holds the poised descent.
		return RiderClips::StylishDescent;
	}
	if (PendingGroundJumpTime > 0.f && Actions && !bManualClip)
	{
		const FName Jump = Actions->GetRiderJumpAnimation();
		if (!Jump.IsNone() && (Actions->HasFirearm()
			? PlayClip(Jump, false, 1.15f, false, false, -1.f, false, true)
			: PlayRiderAnimation(Jump, false, 1.15f, false, true)))
		{
			GroundJumpClip = Jump;
			PendingGroundJumpTime = 0.f;
			return Jump;
		}
	}
	if (bJumping && !GroundJumpClip.IsNone() && ActiveClip == GroundJumpClip) return GroundJumpClip;
	if (!Movement->IsFalling()) GroundJumpClip = NAME_None;
	if (Movement->IsFalling() && (IsPlayingFallLoop() || -Movement->GetGravitySpaceZ(Movement->Velocity) >= RiderClips::FallLoopSpeed
		|| (!bJumping && Actions && (Actions->HasFirearm() || Actions->IsDualWielding()))))
	{
		return Actions ? Actions->GetRiderFallAnimation() : RiderClips::FallLoop;
	}
	if ((ActiveClip == GroundLandingClip || ActiveClip == RiderClips::SoftLanding || ActiveClip == RiderClips::StylishLanding || ActiveClip == RiderClips::HardLanding)
		&& Movement->IsMovingOnGround())
	{
		return ActiveClip;
	}
	return NAME_None;
}

void UScalebornRiderAnimationComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction)
{
	Super::TickComponent(DeltaTime, TickType, TickFunction);
	if (RidePhase != ERidePhase::None)
	{
		TickRideTransition(DeltaTime);
		return;
	}
	if (bSeated && !Mount.IsValid())
	{
		LeaveSaddle();
	}
	if (bSeated && CatchBlendRemaining > 0.f)
	{
		TickSaddleCatch(DeltaTime);
		return;
	}
	UAnimInstance* Anim = GetDriver()->GetAnimInstance();
	if (ActiveMontage && (!Anim || !Anim->Montage_IsActive(ActiveMontage)))
	{
		ActiveMontage = nullptr;
		ActiveClip = NAME_None;
		bManualClip = false;
	}
	TickAerialTrick(DeltaTime);
	const FName DesiredClip = GetAutomaticClip(DeltaTime);
	if (CapeFlourish.IsActive())
	{
		const ACharacter* Owner = CastChecked<ACharacter>(GetOwner());
		const bool bAirborne = Owner->GetCharacterMovement()->IsFalling();
		// Caught by the dragon, splashed down, or rolled out of the landing: no flare, just settle the cape.
		if (bSeated || (CapeFlourish.GetStage() != FScalebornCapeFlourish::EStage::Flare && !bAirborne
			&& GetWorld()->GetTimeSeconds() > StylishLandingUntil))
		{
			CapeFlourish.Stop();
		}
		else
		{
			CapeFlourish.Tick(*Owner, DeltaTime);
		}
	}
	if (bManualClip || TrickMeshTransform.IsSet())
	{
		return;
	}
	if (ActiveClip == DesiredClip)
	{
		if (DesiredClip == GroundLandingClip || DesiredClip == RiderClips::SoftLanding)
		{
			TryBlendToLocomotion(bHardAerialLanding ? 0.62f : RiderClips::SoftLandingMovementExitPhase);
		}
		else if (DesiredClip == RiderClips::StylishLanding)
		{
			TryBlendToLocomotion(RiderClips::StylishLandingExitPhase);
		}
		else if (DesiredClip == RiderClips::HardLanding)
		{
			TryBlendToLocomotion(0.60f);
		}
		return;
	}
	if (DesiredClip.IsNone())
	{
		StopRiderAnimation();
		return;
	}
	const ACharacter* Owner = CastChecked<ACharacter>(GetOwner());
	const UScalebornRiderActionComponent* Actions = Owner->FindComponentByClass<UScalebornRiderActionComponent>();
	const bool bPhysicsOwnedPose = bSeated || Owner->GetCharacterMovement()->IsFalling()
		|| (Owner->GetCharacterMovement()->IsSwimming() && Actions && Actions->HasGameplayAnimationBinding(DesiredClip));
	PlayClip(DesiredClip, DesiredClip != AutomaticEntryClip, 1.f, false, false, -1.f, false, bPhysicsOwnedPose);
}

#if !UE_BUILD_SHIPPING
static FAutoConsoleCommandWithWorldAndArgs RiderAnimationCommand(
	TEXT("RiderAnimation"),
	TEXT("RiderAnimation list [filter] | RiderAnimation play <clip id> [loop] | RiderAnimation stop"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		const APlayerController* Controller = World ? World->GetFirstPlayerController() : nullptr;
		const APawn* Pawn = Controller ? Controller->GetPawn() : nullptr;
		if (!Pawn)
		{
			return;
		}
		for (TActorIterator<ACharacter> It(World); It; ++It)
		{
			UScalebornRiderAnimationComponent* Rider = It->FindComponentByClass<UScalebornRiderAnimationComponent>();
			if (!Rider || (*It != Pawn && It->GetAttachParentActor() != Pawn))
			{
				continue;
			}
			if (Args.Num() >= 2 && Args[0].Equals(TEXT("play"), ESearchCase::IgnoreCase))
			{
				const bool bLoop = Args.Num() > 2 && Args[2].Equals(TEXT("loop"), ESearchCase::IgnoreCase);
				if (!Rider->PlayRiderAnimation(FName(Args[1]), bLoop))
				{
					UE_LOG(LogTemp, Warning, TEXT("RiderAnimation could not play %s"), *Args[1]);
				}
			}
			else if (Args.Num() && Args[0].Equals(TEXT("stop"), ESearchCase::IgnoreCase))
			{
				Rider->StopRiderAnimation();
			}
			else
			{
				const FString Filter = Args.Num() > 1 ? Args[1] : FString();
				for (const FName ClipId : Rider->GetRiderAnimationIds())
				{
					const FString Name = ClipId.ToString();
					if (Filter.IsEmpty() || Name.Contains(Filter))
					{
						UE_LOG(LogTemp, Display, TEXT("%s"), *Name);
					}
				}
			}
			return;
		}
	}));
#endif

void UScalebornRiderAnimationComponent::InterruptRideForDefeat()
{
	if (IsRideTransitionActive()) FinishRideTransition(false);
	EndAerialTrick();
	CapeFlourish.Stop();
	bStylishDescent = false;
}

void UScalebornRiderAnimationComponent::ResetAfterDefeat()
{
	InterruptRideForDefeat();
	if (IsSeated()) LeaveSaddle();
	StopRiderAnimation();
}
