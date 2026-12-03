#include "ScalebornGroundFootLock.h"
#include "ScalebornMountedPilotGuard.h"

#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Components/PrimitiveComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HAL/IConsoleManager.h"
#include "ScalebornGroundMotion.h"
#include "ScalebornSandSlide.h"
#include "TwoBoneIK.h"
#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "GameFramework/PlayerController.h"
#include "HAL/PlatformProcess.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#endif

DEFINE_LOG_CATEGORY_STATIC(LogScalebornGroundPhase, Log, All);

namespace
{
	TAutoConsoleVariable<bool> RiderFootLock(TEXT("scaleborn.Locomotion.RiderFootLock"), false,
		TEXT("Use world-space stance anchors for the calibrated rider montage pilot."));
	TAutoConsoleVariable<bool> DragonFootLock(TEXT("scaleborn.Locomotion.DragonFootLock"), false,
		TEXT("Use four stance anchors for the calibrated dragon montage pilot."));
	TAutoConsoleVariable<bool> FootTerrain(TEXT("scaleborn.Locomotion.FootTerrain"), false,
		TEXT("Adapt new planted-foot anchors to ground height and slope."));
	TAutoConsoleVariable<bool> RiderStride(TEXT("scaleborn.Locomotion.RiderStride"), false,
		TEXT("Correct residual Scarlett stride length on the owned ground montage."));
	TAutoConsoleVariable<bool> DragonStride(TEXT("scaleborn.Locomotion.DragonStride"), false,
		TEXT("Correct residual stride length on the owned dragon ground montage."));
	TAutoConsoleVariable<bool> DragonStalkEntry(TEXT("scaleborn.Locomotion.DragonStalkEntry"), false,
		TEXT("Retain a supported rear-right paw during the incoming dragon stalk blend."));
	TAutoConsoleVariable<bool> BodySupport(TEXT("scaleborn.Locomotion.BodySupport"), false,
		TEXT("Adapt the biped pelvis or quadruped body to planted terrain contacts."));
#if !UE_BUILD_SHIPPING
	TAutoConsoleVariable<bool> DebugLocomotion(TEXT("scaleborn.Locomotion.Debug"), false, TEXT("Draw the active stance anchor and animated foot."));
#endif

	float EvaluateContact(const FScalebornFootContactTrack& Track, float Normalized)
	{
		if (Track.Samples.Num() < 2) return 0.f;
		const float Sample = Normalized * (Track.Samples.Num() - 1);
		const int32 Frame = FMath::Min(FMath::FloorToInt(Sample), Track.Samples.Num() - 2);
		return FMath::Lerp(Track.Samples[Frame], Track.Samples[Frame + 1], Sample - Frame);
	}

	struct FResolvedLeg
	{
		int32 Upper;
		int32 Lower;
		int32 End;
		int32 Index;
		FVector Target;
		FVector UncorrectedFoot;
		FVector Normal;
		float LockWeight;
		TOptional<FQuat> EntryRotation;
	};

	struct FSupportPoint
	{
		FVector Position = FVector::ZeroVector;
		double HeightChange = 0.0;
		double Weight = 0.0;
	};

	double SupportTilt(const FSupportPoint& FromA, const FSupportPoint& ToA, const FSupportPoint& FromB,
		const FSupportPoint& ToB, const FVector& Axis, double LimitDegrees)
	{
		double Angle = 0.0, TotalWeight = 0.0;
		const auto AddPair = [&](const FSupportPoint& From, const FSupportPoint& To)
		{
			const double Weight = FMath::Min(From.Weight, To.Weight);
			const double Span = FVector::DotProduct(To.Position - From.Position, Axis);
			if (Weight <= .1 || Span < 35.0) return;
			Angle += Weight * FMath::Atan2(To.HeightChange - From.HeightChange, Span);
			TotalWeight += Weight;
		};
		AddPair(FromA, ToA);
		AddPair(FromB, ToB);
		const double Limit = FMath::DegreesToRadians(LimitDegrees);
		return FMath::Clamp(Angle / FMath::Max(1.0, TotalWeight), -Limit, Limit);
	}

	double LegLength(const TArray<FTransform>& Pose, const FResolvedLeg& Leg)
	{
		const FVector Knee = Pose[Leg.Lower].GetLocation();
		return FVector::Distance(Pose[Leg.Upper].GetLocation(), Knee) + FVector::Distance(Knee, Pose[Leg.End].GetLocation());
	}
}

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
namespace ScalebornBladeSolverWitness
{
	struct FLegSample
	{
		bool bValid = false;
		bool bLocked = false;
		bool bSolved = false;
		float Strength = 0.f;
		float LockWeight = 0.f;
		FVector Before = FVector::ZeroVector;
		FVector Stride = FVector::ZeroVector;
		FVector Anchor = FVector::ZeroVector;
		FVector Applied = FVector::ZeroVector;
	};

	bool IsEnabled(const ACharacter& Character, const USkeletalMeshComponent& Mesh, const FScalebornGroundClip& Clip, bool bDragon)
	{
		FString Slot, Probe, Preview, Metadata, Profile;
		const TCHAR* Command = FCommandLine::Get();
		if (bDragon || !IsInGameThread() || !Character.GetWorld() || Character.GetWorld()->WorldType != EWorldType::PIE
			|| !Character.GetWorld()->HasBegunPlay() || Character.GetWorld()->GetNumPlayerControllers() != 1
			|| !FParse::Param(Command, TEXT("nop4")) || !FParse::Value(Command, TEXT("ScalebornFixtureSlot="), Slot)
			|| !FParse::Value(Command, TEXT("ScalebornBladeSolverProbe="), Probe)
			|| !FParse::Value(Command, TEXT("ScalebornBladePreview="), Preview)
			|| !FParse::Value(Command, TEXT("ScalebornBladePreviewMetadata="), Metadata)
			|| !FParse::Value(Command, TEXT("UserDir="), Profile) || Slot != Probe || Slot != Preview || Slot != Metadata
			|| !Slot.StartsWith(TEXT("PlanPilot_")) || Slot.Len() != 18 || FPaths::IsRelative(Profile)) return false;
		for (TCHAR CharacterDigit : Slot.Right(8))
			if (!FChar::IsDigit(CharacterDigit) && (CharacterDigit < TEXT('a') || CharacterDigit > TEXT('f'))) return false;
		FString ProfileDir = Profile, EffectiveProfile = FPaths::ProjectUserDir();
		FString ParentDir = FPaths::GetPath(Profile), TempDir = FPlatformProcess::UserTempDir();
		FPaths::NormalizeDirectoryName(ProfileDir); FPaths::NormalizeDirectoryName(EffectiveProfile);
		FPaths::NormalizeDirectoryName(ParentDir); FPaths::NormalizeDirectoryName(TempDir);
		const APlayerController* Player = Character.GetWorld()->GetFirstPlayerController();
		const FString Root = FString::Printf(TEXT("/Game/Scaleborn/Verification/BladeFootPreview_%s/"), *Slot.Right(8));
		const FString ClipPath = Clip.Sequence.ToSoftObjectPath().ToString();
		return FPaths::IsSamePath(ProfileDir, EffectiveProfile) && FPaths::IsSamePath(ParentDir, TempDir)
			&& FPaths::GetCleanFilename(Profile).StartsWith(TEXT("ScalebornBlade-single_blade_walk_"))
			&& Player && Player->IsLocalController() && Player->GetPawn() == &Character && Mesh.GetOwner() == &Character
			&& (ClipPath == Root + TEXT("WalkF.WalkF") || ClipPath == Root + TEXT("WalkB.WalkB"));
	}
}

namespace ScalebornMountedDragonSolverWitness
{
    bool IsEnabled(const ACharacter& Character, const USkeletalMeshComponent& Mesh, const FScalebornGroundClip& Clip, bool bDragon)
    {
        FString Slot;
        if (!bDragon || !IsInGameThread() || !Character.GetWorld() || Character.GetWorld()->WorldType != EWorldType::PIE
            || !Character.GetWorld()->HasBegunPlay() || Character.GetWorld()->GetNumPlayerControllers() != 1
            || !ScalebornMountedPilotGuard::GetFixtureSlot(Slot)) return false;
        const APlayerController* Player = Character.GetWorld()->GetFirstPlayerController();
        const FString Path = Clip.Sequence.ToSoftObjectPath().ToString();
        return Player && Player->IsLocalController() && Player->GetPawn() == &Character && Mesh.GetOwner() == &Character
            && (Path == TEXT("/Game/Scaleborn/Dragon/Actions/AS_SB_Dragon_Strafe_L.AS_SB_Dragon_Strafe_L")
             || Path == TEXT("/Game/Scaleborn/Dragon/Actions/AS_SB_Dragon_Strafe_R.AS_SB_Dragon_Strafe_R")
             || Path == TEXT("/Game/Dragon/Animations/AS_Dragon_Walk_Back.AS_Dragon_Walk_Back"));
    }
}
#endif

bool FScalebornGroundFootLock::IsEnabled(bool bDragon)
{
	return bDragon ? DragonFootLock.GetValueOnGameThread() || DragonStride.GetValueOnGameThread()
		: RiderFootLock.GetValueOnGameThread() || RiderStride.GetValueOnGameThread();
}

bool FScalebornGroundFootLock::IsStalkEntryEnabled()
{
	return DragonFootLock.GetValueOnGameThread() && DragonStalkEntry.GetValueOnGameThread();
}

void FScalebornGroundFootLock::Reset()
{
	Contacts.Reset();
	ActiveSequence.Reset();
	PendingSequence.Reset();
	PendingUntil = 0.0;
	PreviousPosition.Reset();
	PreviousForward = FVector::ZeroVector;
	StrideScale = 1.f;
	BodyDrop = 0.0;
	BodyTilt = FQuat::Identity;
}

void FScalebornGroundFootLock::RetainFor(const FScalebornGroundClip& From, const FScalebornGroundClip& To, double Until)
{
	if (ActiveSequence == From.Sequence.ToSoftObjectPath() && From.Skeleton == To.Skeleton)
	{
		PendingSequence = To.Sequence.ToSoftObjectPath();
		PendingUntil = Until;
	}
	else Reset();
}

bool FScalebornGroundFootLock::IsRetainedFor(const FSoftObjectPath& Sequence, double Now) const
{
	return !PendingSequence.IsNull() && PendingSequence == Sequence && Now <= PendingUntil;
}

namespace ScalebornGroundMontagePhase
{
	static const FAnimSegment* FindSegment(const FPlayback& Playback)
	{
		const auto& [Montage, Sequence, Clip, TrackSeconds, InstanceRate] = Playback;
		if (!FMath::IsFinite(TrackSeconds) || !FMath::IsFinite(InstanceRate)
			|| !FMath::IsFinite(Montage.RateScale) || !FMath::IsFinite(Sequence.RateScale)
			|| Montage.TimeStretchCurve.IsValid() || Montage.SlotAnimTracks.Num() != 1
			|| !FMath::IsFinite(Clip.Duration) || Clip.Duration <= UE_SMALL_NUMBER
			|| FSoftObjectPath(&Sequence) != Clip.Sequence.ToSoftObjectPath()) return nullptr;
		const FSlotAnimationTrack& Slot = Montage.SlotAnimTracks[0];
		if (Slot.SlotName != TEXT("DefaultSlot") || Slot.AnimTrack.AnimSegments.Num() != 1) return nullptr;
		const FAnimSegment& Segment = Slot.AnimTrack.AnimSegments[0];
		if (!FMath::IsFinite(Segment.AnimPlayRate) || FMath::IsNearlyZero(Segment.AnimPlayRate)
			|| FMath::IsNearlyZero(Sequence.RateScale) || Segment.LoopingCount < 1
			|| !FMath::IsFinite(Segment.StartPos) || Segment.StartPos < 0.f
			|| !FMath::IsFinite(Segment.AnimStartTime) || !FMath::IsFinite(Segment.AnimEndTime)
			|| Segment.AnimStartTime < 0.f || Segment.AnimEndTime <= Segment.AnimStartTime
			|| Segment.AnimEndTime > Clip.Duration + KINDA_SMALL_NUMBER
			|| Segment.GetAnimReference() != &Sequence) return nullptr;
		const float SegmentRate = Segment.AnimPlayRate * Sequence.RateScale;
		const float Rate = InstanceRate * Montage.RateScale * SegmentRate;
		return FMath::IsFinite(Rate) && FMath::IsFinite(SegmentRate) && !FMath::IsNearlyZero(SegmentRate)
			&& FMath::Abs(Rate) > UE_SMALL_NUMBER ? &Segment : nullptr;
	}

	static bool ResolveSource(const FPlayback& Playback, const FAnimSegment& Segment, float& SourceSeconds)
	{
		return Segment.GetAnimationData(Playback.TrackSeconds, SourceSeconds) == &Playback.Sequence
			&& FMath::IsFinite(SourceSeconds) && SourceSeconds >= -KINDA_SMALL_NUMBER
			&& SourceSeconds <= Playback.Clip.Duration + KINDA_SMALL_NUMBER;
	}

	bool Resolve(const UAnimMontage& Montage, const UAnimSequence& Sequence, const FScalebornGroundClip& Clip,
		float TrackSeconds, float InstanceRate, float& SourceSeconds, float& EffectiveCadence)
	{
		const FPlayback Playback{Montage, Sequence, Clip, TrackSeconds, InstanceRate};
		const FAnimSegment* Segment = FindSegment(Playback);
		if (!Segment || !ResolveSource(Playback, *Segment, SourceSeconds)) return false;
		EffectiveCadence = FMath::Abs(InstanceRate * Montage.RateScale * Segment->GetValidPlayRate());
		return true;
	}

	TOptional<float> Transfer(const FPlayback& Outgoing, const FPlayback& Incoming)
	{
		const FAnimSegment* From = FindSegment(Outgoing);
		const FAnimSegment* To = FindSegment(Incoming);
		if (!From || !To || Outgoing.Clip.Skeleton != Incoming.Clip.Skeleton
			|| Outgoing.Sequence.GetSkeleton() != Incoming.Sequence.GetSkeleton()
			|| Outgoing.InstanceRate * Outgoing.Montage.RateScale <= 0.f
			|| Incoming.InstanceRate * Incoming.Montage.RateScale <= 0.f) return {};
		const float IncomingRate = To->GetValidPlayRate();
		if (&Outgoing.Sequence == &Incoming.Sequence && From->GetValidPlayRate() * IncomingRate < 0.f) return {};
		float Source = 0.f, FallbackSource = 0.f;
		if (!ResolveSource(Outgoing, *From, Source) || !ResolveSource(Incoming, *To, FallbackSource)) return {};
		bool bMatched = false;
		const float TransferredSource = UScalebornGroundMotion::TransferPhase(
			Outgoing.Clip, Incoming.Clip, Source, FallbackSource, &bMatched);
		if (!bMatched || !FMath::IsFinite(TransferredSource) || TransferredSource < To->AnimStartTime - KINDA_SMALL_NUMBER
			|| TransferredSource > To->AnimEndTime + KINDA_SMALL_NUMBER) return {};

		const float Desired = FMath::Clamp(TransferredSource, To->AnimStartTime, To->AnimEndTime);
		const float Distance = IncomingRate > 0.f ? Desired - To->AnimStartTime : To->AnimEndTime - Desired;
		float Track = To->StartPos + Distance / FMath::Abs(IncomingRate);
		float Evaluated = 0.f;
		const auto MatchesEngine = [&](float Position)
		{
			return To->GetAnimationData(Position, Evaluated) == &Incoming.Sequence
				&& FMath::IsNearlyEqual(Evaluated, Desired, .0002f);
		};
		if (!MatchesEngine(Track))
		{
			// At the far endpoint of a repeated segment UE samples the next loop's first pose.
			Track -= .0001f / FMath::Abs(IncomingRate);
			if (To->LoopingCount <= 1 || Track < To->StartPos || !MatchesEngine(Track)) return {};
		}
		UE_LOG(LogScalebornGroundPhase, Verbose,
			TEXT("Contact handoff %s to %s outgoing_track=%.6f outgoing_source=%.6f incoming_track=%.6f incoming_source=%.6f"),
			*Outgoing.Sequence.GetName(), *Incoming.Sequence.GetName(), Outgoing.TrackSeconds, Source, Track, Evaluated);
		return Track;
	}
}

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
void ScalebornMountedPilotGuard::ObservePhase(const ACharacter& Character, const USkeletalMeshComponent& Mesh)
{
    FString Slot;
    const UWorld* World = Character.GetWorld();
    if (!IsInGameThread() || !World || World->WorldType != EWorldType::PIE || !GetFixtureSlot(Slot)) return;
    UAnimInstance* Anim = Mesh.GetAnimInstance();
    UAnimMontage* Montage = Anim ? Anim->GetCurrentActiveMontage() : nullptr;
    FAnimMontageInstance* Instance = Montage && Anim ? Anim->GetActiveInstanceForMontage(Montage) : nullptr;
    if (!Instance || Montage->SlotAnimTracks.Num() != 1) return;
    const FSlotAnimationTrack& SlotTrack = Montage->SlotAnimTracks[0];
    if (SlotTrack.SlotName != TEXT("DefaultSlot") || SlotTrack.AnimTrack.AnimSegments.Num() != 1) return;
    const FAnimSegment& Segment = SlotTrack.AnimTrack.AnimSegments[0];
    float Preliminary = 0.f;
    const UAnimSequence* Sequence = Cast<UAnimSequence>(Segment.GetAnimationData(Instance->GetPosition(), Preliminary));
    auto* Ground = World->GetSubsystem<UScalebornGroundMotion>();
    const FScalebornGroundClip* Clip = Sequence && Ground ? Ground->FindClip(*Sequence) : nullptr;
    if (!Clip || !ScalebornMountedDragonSolverWitness::IsEnabled(Character, Mesh, *Clip, true)) return;
    float Source = 0.f, Cadence = 0.f;
    if (!ScalebornGroundMontagePhase::Resolve(*Montage, *Sequence, *Clip, Instance->GetPosition(), Instance->GetPlayRate(), Source, Cadence)) return;
    const auto* Movement = Character.GetCharacterMovement();
    const UPrimitiveComponent* Floor = Movement && Movement->CurrentFloor.IsWalkableFloor() && !Movement->CurrentFloor.HitResult.bStartPenetrating
        ? Movement->CurrentFloor.HitResult.GetComponent() : nullptr;
    if (!Floor || !Floor->IsRegistered() || Floor->Mobility != EComponentMobility::Static) return;
    const float Normalized = FMath::Fmod(FMath::Max(0.f, Source), Clip->Duration) / Clip->Duration;
    static const FName Bones[] = {TEXT("DEF-hand_L"), TEXT("DEF-hand_R"), TEXT("DEF-foot_L"), TEXT("DEF-foot_R")};
    for (const FName Bone : Bones)
    {
        const FScalebornFootContactTrack* Track = Clip->Contacts.FindByPredicate([Bone](const FScalebornFootContactTrack& Item) { return Item.Bone == Bone; });
        if (!Track || Track->Samples.Num() < 2) return;
    }
    for (const FName Bone : Bones)
    {
        const FScalebornFootContactTrack* Track = Clip->Contacts.FindByPredicate([Bone](const FScalebornFootContactTrack& Item) { return Item.Bone == Bone; });
        UE_LOG(LogTemp, Display, TEXT("MOUNTED_PILOT_PHASE frame=%llu mesh=%s sequence=%s bone=%s source=%.6f duration=%.6f strength=%.6f weight=%.6f floor=%s static=1"),
            static_cast<unsigned long long>(GFrameCounter), *Mesh.GetPathName(), *Sequence->GetPathName(), *Bone.ToString(),
            Source, Clip->Duration, EvaluateContact(*Track, Normalized), Instance->GetWeight(), *Floor->GetPathName());
    }
}
#endif

void FScalebornGroundFootLock::Apply(ACharacter& Character, USkeletalMeshComponent& Mesh,
	const FScalebornGroundClip& Clip, const UAnimMontage& Montage, const UAnimSequence& SequenceAsset,
	float MontagePosition, float MontageRate, TConstArrayView<FScalebornGroundLeg> Legs,
	bool bDragon, float MontageWeight, FName EarlySupportFoot)
{
	check(IsInGameThread());
	const auto* Movement = Character.GetCharacterMovement();
	const auto* Asset = Mesh.GetSkeletalMeshAsset();
	const auto* Slide = bDragon ? nullptr : Character.FindComponentByClass<UScalebornSandSlideComponent>();
	if (!Movement->IsMovingOnGround() || (Slide && Slide->IsSliding()) || !Asset
		|| !FMath::IsFinite(MontagePosition) || Clip.Duration <= UE_SMALL_NUMBER)
	{
		Reset();
		return;
	}
	float SourceSeconds = 0.f;
	float EffectiveCadence = 0.f;
	if (!ScalebornGroundMontagePhase::Resolve(Montage, SequenceAsset, Clip, MontagePosition, MontageRate,
		SourceSeconds, EffectiveCadence) || !FMath::IsFinite(Mesh.GlobalAnimRateScale)
		|| Mesh.GlobalAnimRateScale <= UE_SMALL_NUMBER)
	{
		Reset();
		return;
	}
	EffectiveCadence *= Mesh.GlobalAnimRateScale;
	if (!FMath::IsFinite(EffectiveCadence))
	{
		Reset();
		return;
	}
	const float Dt = Character.GetWorld()->GetDeltaSeconds();
	const FVector ActorPosition = Character.GetActorLocation();
	const FVector Forward = Character.GetActorForwardVector().GetSafeNormal2D();
	const bool bSharpTurn = PreviousPosition && FVector::DotProduct(Forward, PreviousForward) < 0.70;
	const FSoftObjectPath& Sequence = Clip.Sequence.ToSoftObjectPath();
	const bool bRetained = IsRetainedFor(Sequence, Character.GetWorld()->GetTimeSeconds());
	if ((ActiveSequence != Sequence && !bRetained) || Contacts.Num() != Legs.Num()
		|| (PreviousPosition && FVector::DistSquared(*PreviousPosition, ActorPosition) > FMath::Square(bDragon ? 320.0 : 120.0))
		|| bSharpTurn || Dt > .14f)
	{
		Reset();
		Contacts.SetNum(Legs.Num());
		if (bSharpTurn)
			for (FContact& Contact : Contacts) Contact.bWaitUntilSwing = true;
	}
	ActiveSequence = Sequence;
	if (bRetained)
	{
		PendingSequence.Reset();
		PendingUntil = 0.0;
	}
	PreviousPosition = ActorPosition;
	PreviousForward = Forward;
	if (Dt <= 0.f || Dt > .14f) return;

	const float Normalized = FMath::Fmod(FMath::Max(0.f, SourceSeconds), Clip.Duration) / Clip.Duration;
	const FReferenceSkeleton& Skeleton = Asset->GetRefSkeleton();
	const FTransform MeshToWorld = Mesh.GetComponentTransform();
	const bool bEntry = MontageWeight < .75f && !EarlySupportFoot.IsNone();
	const bool bUseTerrainNormal = FootTerrain.GetValueOnGameThread() && Movement->CurrentFloor.IsWalkableFloor();
	const bool bAdaptTerrain = !bEntry && bUseTerrainNormal;
	const bool bLockEnabled = bDragon ? DragonFootLock.GetValueOnGameThread() : RiderFootLock.GetValueOnGameThread();
	const bool bWarpStride = !bEntry && (bDragon ? DragonStride.GetValueOnGameThread() : RiderStride.GetValueOnGameThread());
	const bool bBodySupport = bAdaptTerrain && bLockEnabled && BodySupport.GetValueOnGameThread();
	const FVector GroundUp = bAdaptTerrain ? Movement->CurrentFloor.HitResult.ImpactNormal : FVector::UpVector;
	const FVector Right = FVector::CrossProduct(FVector::UpVector, Forward);
	const FVector ClipDirection = (Clip.Direction.X * Forward + Clip.Direction.Y * Right).GetSafeNormal();
	const FVector Velocity = FVector::VectorPlaneProject(Movement->Velocity, GroundUp);
	const FVector StrideDirection = Velocity.GetSafeNormal();
	const double AuthoredSpeed = Clip.AuthoredSpeed * EffectiveCadence * MeshToWorld.GetScale3D().GetAbsMax();
	const bool bConsistentDirection = FVector::DotProduct(ClipDirection, StrideDirection) > 0.70;
	const bool bCanWarp = bWarpStride && bConsistentDirection && FMath::IsFinite(AuthoredSpeed) && AuthoredSpeed > 20.0;
	const float TargetStride = bCanWarp && Velocity.SizeSquared() > FMath::Square(30.0)
		? FMath::Clamp(static_cast<float>(Velocity.Size() / AuthoredSpeed), 0.8f, 1.25f) : 1.f;
	StrideScale = bCanWarp ? FMath::Lerp(StrideScale, TargetStride, 1.f - FMath::Exp(-16.f * Dt)) : 1.f;
	// Finalization has swapped the buffers. Use the same game-thread pose path as rider aerial corrections.
	TArray<FTransform>& Pose = const_cast<TArray<FTransform>&>(Mesh.GetComponentSpaceTransforms());
	if (Pose.Num() > Skeleton.GetNum()) return;
	TArray<FResolvedLeg, TInlineAllocator<4>> Goals;
#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
	const bool bBladeWitness = ScalebornBladeSolverWitness::IsEnabled(Character, Mesh, Clip, bDragon) && Legs.Num() == 2;
    const bool bDragonWitness = ScalebornMountedDragonSolverWitness::IsEnabled(Character, Mesh, Clip, bDragon) && Legs.Num() == 4;
    ScalebornBladeSolverWitness::FLegSample DragonWitness[4];
    auto EmitDragonWitness = [&]()
    {
        if (!bDragonWitness) return;
        for (int32 Index = 0; Index < 4; ++Index)
        {
            const auto& Sample = DragonWitness[Index];
            UE_LOG(LogTemp, Display, TEXT("MOUNTED_DRAGON_SOLVER frame=%llu clip=%s mesh=%s bone=%s source=%.6f cadence=%.6f strength=%.6f valid=%d locked=%d weight=%.6f solved=%d before=%.4f,%.4f,%.4f anchor=%.4f,%.4f,%.4f result=%.4f,%.4f,%.4f"),
                static_cast<unsigned long long>(GFrameCounter), *Clip.Sequence.ToSoftObjectPath().ToString(), *Mesh.GetPathName(), *Legs[Index].End.ToString(),
                SourceSeconds, EffectiveCadence, Sample.Strength, Sample.bValid, Sample.bLocked, Sample.LockWeight, Sample.bSolved,
                Sample.Before.X, Sample.Before.Y, Sample.Before.Z, Sample.Anchor.X, Sample.Anchor.Y, Sample.Anchor.Z,
                Sample.Applied.X, Sample.Applied.Y, Sample.Applied.Z);
        }
    };

	ScalebornBladeSolverWitness::FLegSample BladeWitness[2];
	auto EmitBladeWitness = [&]()
	{
		if (!bBladeWitness) return;
		for (int32 Index = 0; Index < 2; ++Index)
		{
			const auto& Sample = BladeWitness[Index];
			UE_LOG(LogTemp, Display, TEXT("BLADE_SOLVER frame=%llu clip=%s mesh=%s bone=%s source=%.6f cadence=%.6f strength=%.6f valid=%d locked=%d weight=%.6f solved=%d before=%.4f,%.4f,%.4f stride=%.4f,%.4f,%.4f anchor=%.4f,%.4f,%.4f result=%.4f,%.4f,%.4f"),
				static_cast<unsigned long long>(GFrameCounter), *Clip.Sequence.ToSoftObjectPath().ToString(), *Mesh.GetPathName(), *Legs[Index].End.ToString(),
				SourceSeconds, EffectiveCadence, Sample.Strength, Sample.bValid, Sample.bLocked, Sample.LockWeight, Sample.bSolved,
				Sample.Before.X, Sample.Before.Y, Sample.Before.Z, Sample.Stride.X, Sample.Stride.Y, Sample.Stride.Z,
				Sample.Anchor.X, Sample.Anchor.Y, Sample.Anchor.Z, Sample.Applied.X, Sample.Applied.Y, Sample.Applied.Z);
		}
	};
#endif
	const double Reach = bDragon ? 125.0 : 48.0;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(ScalebornFootLock), false, &Character);
	if (bLockEnabled)
	{
		TArray<AActor*> Attached;
		Character.GetAttachedActors(Attached, true, true);
		Params.AddIgnoredActors(Attached);
	}

	for (int32 I = 0; I < Legs.Num(); ++I)
	{
		const FScalebornGroundLeg& Bones = Legs[I];
		if (bEntry && Bones.End != EarlySupportFoot) continue;
		const int32 Thigh = Skeleton.FindBoneIndex(Bones.Upper);
		const int32 Calf = Skeleton.FindBoneIndex(Bones.Lower);
		const int32 Foot = Skeleton.FindBoneIndex(Bones.End);
		const auto* Track = Clip.Contacts.FindByPredicate([&Bones](const FScalebornFootContactTrack& Item) { return Item.Bone == Bones.End; });
		if (!Track || !Pose.IsValidIndex(Thigh) || !Pose.IsValidIndex(Calf) || !Pose.IsValidIndex(Foot)) continue;
		if (!Skeleton.BoneIsChildOf(Calf, Thigh) || !Skeleton.BoneIsChildOf(Foot, Calf)) continue;

		FContact& Contact = Contacts[I];
		const float Strength = EvaluateContact(*Track, Normalized);
		const FVector UncorrectedFoot = MeshToWorld.TransformPosition(Pose[Foot].GetTranslation());
		FVector StrideFoot = UncorrectedFoot;
		if (!FMath::IsNearlyEqual(StrideScale, 1.f, .005f) && GroundUp.Z > .10)
		{
			// The projected thigh is the stride origin in the foot's floor-parallel plane.
			const FVector ThighWorld = MeshToWorld.TransformPosition(Pose[Thigh].GetTranslation());
			const FVector Origin = FMath::LinePlaneIntersection(ThighWorld, ThighWorld + FVector::UpVector, UncorrectedFoot, GroundUp);
			const double Limit = bDragon ? 32.0 : 14.0;
			const double Stretch = FVector::DotProduct(UncorrectedFoot - Origin, StrideDirection) * (StrideScale - 1.0);
			StrideFoot += StrideDirection * FMath::Clamp(Stretch, -Limit, Limit);
		}
#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
		if (bBladeWitness)
		{
			BladeWitness[I].bValid = true; BladeWitness[I].Strength = Strength;
			BladeWitness[I].Before = UncorrectedFoot; BladeWitness[I].Stride = StrideFoot; BladeWitness[I].Applied = UncorrectedFoot;
		}
        if (bDragonWitness) { DragonWitness[I].bValid = true; DragonWitness[I].Strength = Strength;
            DragonWitness[I].Before = UncorrectedFoot; DragonWitness[I].Applied = UncorrectedFoot; }
#endif
		if (!bLockEnabled)
		{
			Contact = {};
			if (!StrideFoot.Equals(UncorrectedFoot, .10))
				Goals.Add({Thigh, Calf, Foot, I, MeshToWorld.InverseTransformPosition(StrideFoot), UncorrectedFoot, GroundUp, 0.f, {}});
			continue;
		}
		if (Strength <= .35f)
		{
			Contact.bLocked = false;
			Contact.bWaitUntilSwing = false;
		}
		if (!Contact.bLocked && !Contact.bWaitUntilSwing && Strength >= .75f)
		{
			FHitResult Hit;
			FVector TraceOrigin = StrideFoot;
			double Depth = bDragon ? 130.0 : 42.0;
			if (bEntry)
			{
				const int32 Pad = Skeleton.FindBoneIndex(Bones.SupportPad);
				if (!Pose.IsValidIndex(Pad)) continue;
				TraceOrigin = MeshToWorld.TransformPosition(Pose[Pad].GetTranslation());
				Depth = 26.0;
			}
			if (Character.GetWorld()->LineTraceSingleByChannel(Hit, TraceOrigin + FVector(0, 0, Depth * .45),
				TraceOrigin - FVector(0, 0, Depth), ECC_Pawn, Params) && Movement->IsWalkable(Hit))
			{
				UPrimitiveComponent* Base = Hit.GetComponent();
				Contact.Base = Base && Base->GetMobility() != EComponentMobility::Static ? Base : nullptr;
				FVector AnchorPoint = StrideFoot;
				const FVector SupportNormal = bUseTerrainNormal ? Hit.ImpactNormal : FVector::UpVector;
				if (bAdaptTerrain)
				{
					// Keep the clip's ankle clearance and change its height by the local grade difference.
					const double Limit = bDragon ? 52.0 : 19.0;
					const double DeltaZ = Hit.ImpactPoint.Z - Movement->CurrentFloor.HitResult.ImpactPoint.Z;
					AnchorPoint.Z += FMath::Clamp(DeltaZ, -Limit, Limit);
				}
				if (Contact.Base.IsValid())
				{
					const FTransform& BaseToWorld = Base->GetComponentTransform();
					Contact.Anchor = BaseToWorld.InverseTransformPosition(AnchorPoint);
					Contact.GroundNormal = BaseToWorld.InverseTransformVectorNoScale(SupportNormal);
				}
				else
				{
					Contact.Anchor = AnchorPoint;
					Contact.GroundNormal = SupportNormal;
				}
				Contact.EntryRotation.Reset();
				if (bEntry)
				{
					const FQuat FootRotation = MeshToWorld.TransformRotation(Pose[Foot].GetRotation());
					Contact.EntryRotation = Contact.Base.IsValid()
						? Contact.Base->GetComponentTransform().InverseTransformRotation(FootRotation) : FootRotation;
				}
				Contact.bLocked = true;
			}
			else if (!bEntry) Contact.bWaitUntilSwing = true;
		}
		const FVector Anchor = Contact.Base.IsValid()
			? Contact.Base->GetComponentTransform().TransformPosition(Contact.Anchor) : Contact.Anchor;
		const double AnchorDistanceSq = FVector::DistSquared(StrideFoot, Anchor);
		if (Contact.Base.IsStale() || AnchorDistanceSq > FMath::Square(Reach))
		{
			Contact.Weight = 0.f;
			if (Contact.bLocked) Contact.bWaitUntilSwing = true;
			Contact.bLocked = false;
		}
#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
		if (bBladeWitness) { BladeWitness[I].bLocked = Contact.bLocked; BladeWitness[I].Anchor = Anchor; }
        if (bDragonWitness) { DragonWitness[I].bLocked = Contact.bLocked; DragonWitness[I].Anchor = Anchor; }
#endif
		const float TargetWeight = Contact.bLocked ? 1.f : 0.f;
		Contact.Weight = FMath::Lerp(Contact.Weight, TargetWeight, 1.f - FMath::Exp(-22.f * Dt));
#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
		if (bBladeWitness) BladeWitness[I].LockWeight = Contact.Weight;
        if (bDragonWitness) DragonWitness[I].LockWeight = Contact.Weight;
#endif
		const float EntryWeight = bEntry ? FMath::Lerp(.35f, 1.f, MontageWeight / .75f) : 1.f;
		// Ease the dragon paw back toward its animated path before a fast stride runs out of reach.
		const float ReachWeight = bDragon && !bEntry
			? static_cast<float>(1.0 - FMath::SmoothStep(Reach * .4, Reach, FMath::Sqrt(AnchorDistanceSq))) : 1.f;
		const float LockWeight = Contact.Weight * EntryWeight * ReachWeight;
#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
		if (bBladeWitness) BladeWitness[I].LockWeight = LockWeight;
        if (bDragonWitness) DragonWitness[I].LockWeight = LockWeight;
#endif
		if (Contact.Weight <= .01f && StrideFoot.Equals(UncorrectedFoot, .10)) continue;
		const FVector Goal = MeshToWorld.InverseTransformPosition(FMath::Lerp(StrideFoot, Anchor, LockWeight));
		const FVector Normal = Contact.Base.IsValid()
			? Contact.Base->GetComponentTransform().TransformVectorNoScale(Contact.GroundNormal) : Contact.GroundNormal;
		TOptional<FQuat> EntryRotation;
		if (Contact.EntryRotation)
		{
			const FQuat WorldRotation = Contact.Base.IsValid()
				? Contact.Base->GetComponentTransform().TransformRotation(*Contact.EntryRotation) : *Contact.EntryRotation;
			EntryRotation = MeshToWorld.InverseTransformRotation(WorldRotation);
		}
		Goals.Add({Thigh, Calf, Foot, I, Goal, UncorrectedFoot, Normal, LockWeight, EntryRotation});
#if !UE_BUILD_SHIPPING
		if (DebugLocomotion.GetValueOnGameThread() && Contact.Weight > .01f)
		{
			DrawDebugPoint(Character.GetWorld(), Anchor, 10.f, FColor::Green, false, -1.f);
			DrawDebugLine(Character.GetWorld(), Anchor, Anchor + Normal * 15.f, FColor::White, false, -1.f);
			DrawDebugLine(Character.GetWorld(), StrideFoot, Anchor, FColor::Yellow, false, -1.f);
		}
#endif
	}

	const int32 Pelvis = bBodySupport ? Skeleton.FindBoneIndex(bDragon ? TEXT("DEF-pelvis") : TEXT("pelvis")) : INDEX_NONE;
	const double BodyAlpha = 1.0 - FMath::Exp(-13.0 * Dt);
	const FVector ComponentUp = MeshToWorld.InverseTransformVectorNoScale(FVector::UpVector);
	if (Pose.IsValidIndex(Pelvis))
	{
		double TargetDrop = 0.0;
		FSupportPoint Support[4];
		for (const FResolvedLeg& Leg : Goals)
		{
			if (Leg.LockWeight <= .01f || !Skeleton.BoneIsChildOf(Leg.Upper, Pelvis)) continue;
			const double Length = LegLength(Pose, Leg) * .995;
			const FVector Offset = Pose[Leg.Upper].GetLocation() - Leg.Target;
			const double AlongUp = FVector::DotProduct(Offset, ComponentUp);
			const double HorizontalSquared = FMath::Max(0.0, Offset.SizeSquared() - FMath::Square(AlongUp));
			const double ReachableHeight = FMath::Sqrt(FMath::Max(0.0, FMath::Square(Length) - HorizontalSquared));
			TargetDrop = FMath::Max(TargetDrop, AlongUp - ReachableHeight);
			if (bDragon && Leg.Index < UE_ARRAY_COUNT(Support))
			{
				const double HeightChange = MeshToWorld.TransformPosition(Leg.Target).Z - Leg.UncorrectedFoot.Z;
				Support[Leg.Index] = {Leg.UncorrectedFoot, HeightChange, Leg.LockWeight};
			}
		}
		const double Limit = MeshToWorld.InverseTransformVector(FVector::UpVector * (bDragon ? 26.0 : 10.0)).Size();
		BodyDrop = FMath::Lerp(BodyDrop, FMath::Clamp(TargetDrop, 0.0, Limit), BodyAlpha);
		FQuat TargetTilt = FQuat::Identity;
		if (bDragon)
		{
			const auto& [FrontLeft, FrontRight, RearLeft, RearRight] = Support;
			const double Pitch = SupportTilt(RearLeft, FrontLeft, RearRight, FrontRight, Forward, 6.0);
			const double Roll = SupportTilt(FrontLeft, FrontRight, RearLeft, RearRight, Right, 5.0);
			TargetTilt = FQuat(MeshToWorld.InverseTransformVectorNoScale(Forward), Roll)
				* FQuat(MeshToWorld.InverseTransformVectorNoScale(Right), -Pitch);
		}
		BodyTilt = FQuat::Slerp(BodyTilt, TargetTilt, BodyAlpha);
	}
	else
	{
		BodyDrop = 0.0;
		BodyTilt = FQuat::Identity;
	}

	const bool bAdjustBody = Pose.IsValidIndex(Pelvis) && (BodyDrop > .02 || BodyTilt.GetAngle() > .001);
	if (Goals.IsEmpty() && !bAdjustBody)
	{
#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
		EmitBladeWitness();
		EmitDragonWitness();
#endif
		return;
	}
	TArray<FTransform, TInlineAllocator<320>> Local;
	Local.SetNumUninitialized(Pose.Num());
	for (int32 Index = 0; Index < Pose.Num(); ++Index)
	{
		const int32 Parent = Skeleton.GetParentIndex(Index);
		Local[Index] = Parent == INDEX_NONE ? Pose[Index] : Pose[Index].GetRelativeTransform(Pose[Parent]);
	}
	if (bAdjustBody)
	{
		Pose[Pelvis].AddToTranslation(-ComponentUp * BodyDrop);
		Pose[Pelvis].SetRotation((BodyTilt * Pose[Pelvis].GetRotation()).GetNormalized());
		for (int32 Child = Pelvis + 1; Child < Pose.Num(); ++Child)
			if (Skeleton.BoneIsChildOf(Child, Pelvis)) Pose[Child] = Local[Child] * Pose[Skeleton.GetParentIndex(Child)];
	}

	for (const FResolvedLeg& Leg : Goals)
	{
		FTransform Upper = Pose[Leg.Upper], Lower = Pose[Leg.Lower], End = Pose[Leg.End];
		const FVector Hip = Upper.GetLocation();
		const FVector EndDirection = (End.GetLocation() - Hip).GetSafeNormal();
		const FVector KneeOffset = Lower.GetLocation() - Hip;
		const FVector Bend = (KneeOffset - EndDirection * (KneeOffset | EndDirection)).GetSafeNormal();
		if (Bend.IsNearlyZero()) continue;
		const double Length = LegLength(Pose, Leg);
		const FVector BoundedGoal = Hip + (Leg.Target - Hip).GetClampedToMaxSize(Length * .995);
		AnimationCore::SolveTwoBoneIK(Upper, Lower, End, Lower.GetLocation() + Bend * Length,
			BoundedGoal, false, 1.0, 1.0);
		if (Leg.EntryRotation)
		{
			End.SetRotation(FQuat::Slerp(End.GetRotation(), *Leg.EntryRotation, Leg.LockWeight));
		}
		else if (bAdaptTerrain && Leg.LockWeight > .01f)
		{
			const FQuat Tilt = FQuat::FindBetweenNormals(FVector::UpVector, Leg.Normal);
			const double Angle = Tilt.GetAngle();
			if (Angle > UE_SMALL_NUMBER)
			{
				const double TiltFraction = Leg.LockWeight * FMath::Min(0.75, FMath::DegreesToRadians(16.0) / Angle);
				const FQuat WorldRotation = FQuat::Slerp(FQuat::Identity, Tilt, TiltFraction) * MeshToWorld.TransformRotation(End.GetRotation());
				End.SetRotation(MeshToWorld.InverseTransformRotation(WorldRotation));
			}
		}
		Pose[Leg.Upper] = Upper;
		for (int32 Child = Leg.Upper + 1; Child < Pose.Num(); ++Child)
		{
			if (Child == Leg.Lower) Pose[Child] = Lower;
			else if (Child == Leg.End) Pose[Child] = End;
			else if (Skeleton.BoneIsChildOf(Child, Leg.Upper)) Pose[Child] = Local[Child] * Pose[Skeleton.GetParentIndex(Child)];
		}
#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
		if (bBladeWitness && Leg.Index >= 0 && Leg.Index < 2)
		{
			BladeWitness[Leg.Index].bSolved = true;
			BladeWitness[Leg.Index].Applied = MeshToWorld.TransformPosition(Pose[Leg.End].GetLocation());
		}
		if (bDragonWitness && Leg.Index >= 0 && Leg.Index < 4)
		{
			DragonWitness[Leg.Index].bSolved = true;
			DragonWitness[Leg.Index].Applied = MeshToWorld.TransformPosition(Pose[Leg.End].GetLocation());
		}
#endif
	}
#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
	EmitBladeWitness();
		EmitDragonWitness();
#endif
}
