#include "ScalebornFlightAnimComponent.h"
#include "ScalebornWater.h"

#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/ScopedMovementUpdate.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PhysicsVolume.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "ScalebornPlayerController.h"
#include "ScalebornDragonActionComponent.h"
#include "ScalebornFishGroup.h"
#include "ScalebornFishSchool.h"
#include "ScalebornRiderAnimationComponent.h"
#include "UObject/Class.h"
#include "CoreGlobals.h"
#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "HAL/PlatformProcess.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#endif

DEFINE_LOG_CATEGORY_STATIC(LogScalebornShoreMotion, Log, All);

namespace
{
	TAutoConsoleVariable<bool> CVarDragonShoreClearance(
		TEXT("scaleborn.Dragon.ShoreClearance"), false,
		TEXT("Require walkable support for wading and allow swept clearance at a shallow reference coast bank."), ECVF_Default);

	TAutoConsoleVariable<bool> CVarDragonShoreIncremental(TEXT("scaleborn.Dragon.ShoreIncremental"), false,
		TEXT("Advance the validated mounted shallow-shore path with bounded swept steps."), ECVF_Default);

	TAutoConsoleVariable<bool> CVarDragonShoreEarlyCenter(TEXT("scaleborn.Dragon.ShoreEarlyCenter"), false,
		TEXT("Allow a screened early centerline approach for mounted incremental shore clearance."), ECVF_Default);

	TAutoConsoleVariable<bool> CVarDragonShoreWadeLead(TEXT("scaleborn.Dragon.ShoreWadeLead"), false,
		TEXT("Preview the authored shore reach during the verified incremental forward sweep."), ECVF_Default);
	// The authored forehand plant envelope starts near 0.326 seconds. Keep the preview before it.
	constexpr float WadeLeadMaxPosition = 0.28f;
	// Stock PhysCustom has no movement of its own. Reserve this mode only for the verified synchronous stock owner.
	constexpr uint8 IncrementalShoreMode = 253;
	constexpr double ShoreStepTolerance = 0.5;
	constexpr double ShoreRetryDelay = 0.5;
	constexpr double ShoreReach = 225.0;
	constexpr double EarlyShoreReach = 480.0;

	bool OwnsShoreMovement(const UCharacterMovementComponent& Move)
	{
		return Move.MovementMode == MOVE_Custom && Move.CustomMovementMode == IncrementalShoreMode;
	}

	bool IsShoreMovementCompatible(ACharacter& Dragon, const UCharacterMovementComponent& Move)
	{
		const IConsoleVariable* AsyncMovement = IConsoleManager::Get().FindConsoleVariable(TEXT("p.AsyncCharacterMovement"));
		const UFunction* ScriptedCustomMovement = Dragon.FindFunction(TEXT("K2_UpdateCustomMovement"));
		return Dragon.GetNetMode() == NM_Standalone && Dragon.IsLocallyControlled() && Dragon.HasAuthority()
			&& Move.GetClass() == UCharacterMovementComponent::StaticClass() && AsyncMovement && AsyncMovement->GetInt() == 0
			&& (!ScriptedCustomMovement || ScriptedCustomMovement->Script.IsEmpty()) && !Dragon.IsPlayingRootMotion()
			&& !Move.HasAnimRootMotion() && !Move.HasRootMotionSources() && Move.GetGravityDirection().Equals(FVector::DownVector);
	}

	bool IsSeatedShoreRider(const ACharacter& Dragon, const ACharacter& Rider)
	{
		const USceneComponent* Root = Rider.GetRootComponent();
		const auto* Animation = Rider.FindComponentByClass<UScalebornRiderAnimationComponent>();
		return Root && Root->GetAttachParent() == Dragon.GetMesh()
			&& Root->GetAttachSocketName() == TEXT("DEF-chest") && Animation && Animation->IsSeated()
			&& !Animation->IsRideTransitionActive();
	}

	struct FShoreClearancePath
	{
		FVector Start;
		FVector Raised;
		FVector Target;
		TWeakObjectPtr<UPrimitiveComponent> Bank;
	};

	bool FindShallowShorePath(ACharacter& Dragon, const UCharacterMovementComponent& Move, double WaterZ,
		double WadeDepth, FShoreClearancePath& Path, TOptional<float> EarlyWaterOffset = {})
	{
		UCapsuleComponent* Capsule = Dragon.GetCapsuleComponent();
		if (Move.UpdatedComponent != Capsule || !Move.GetGravityDirection().Equals(FVector::DownVector))
		{
			return false;
		}

		const FVector PendingInput = Dragon.GetPendingMovementInputVector();
		const FVector Input = PendingInput.IsNearlyZero() ? Move.GetLastInputVector() : PendingInput;
		const FVector Direction = Input.GetSafeNormal2D();
		const FVector Start = Capsule->GetComponentLocation();
		if (Direction.IsNearlyZero() || Start.Z < WaterZ - WadeDepth || Start.Z > WaterZ)
		{
			return false;
		}

		const double MaxBankHeight = FMath::Min(WadeDepth * 0.5, 40.0);
		const double Radius = Capsule->GetScaledCapsuleRadius();
		const double HalfHeight = Capsule->GetScaledCapsuleHalfHeight();
		FVector Advance = Direction * FMath::Min(2.5 * Radius, ShoreReach);
		const FQuat Rotation = Capsule->GetComponentQuat();
		const FCollisionShape Shape = Capsule->GetCollisionShape();
		const ECollisionChannel Channel = Capsule->GetCollisionObjectType();
		FCollisionQueryParams Query(SCENE_QUERY_STAT(DragonShoreClearance), false, &Dragon);
		FCollisionResponseParams Response;
		Capsule->InitSweepCollisionParams(Query, Response);
		TArray<AActor*> Attached;
		Dragon.GetAttachedActors(Attached);
		Query.AddIgnoredActors(Attached);
		UWorld& World = *Dragon.GetWorld();

		FHitResult Lip;
		static const FName ReferenceTerrainTag(TEXT("ScalebornReferenceTerrain"));
		bool bLip = World.SweepSingleByChannel(Lip, Start, Start + Advance, Rotation, Channel, Shape, Query, Response);
		const APhysicsVolume* EarlyWater = nullptr;
		if (!bLip && EarlyWaterOffset.IsSet())
		{
			// The pilot only extends a clear approach in the stock brush water volume.
			const APhysicsVolume* Volume = Move.GetPhysicsVolume();
			if (IsValid(Volume) && Volume->bWaterVolume && Volume->GetClass() == APhysicsVolume::StaticClass())
			{
				EarlyWater = Volume;
				Advance = Direction * EarlyShoreReach;
				bLip = World.SweepSingleByChannel(Lip, Start, Start + Advance, Rotation, Channel, Shape, Query, Response);
			}
		}
		if (!bLip || !Lip.GetActor() || !Lip.GetActor()->ActorHasTag(ReferenceTerrainTag)
			|| (EarlyWater && Lip.bStartPenetrating))
		{
			return false;
		}

		const FVector LandingXY = Start + Advance;
		FHitResult Bank;
		if (!World.LineTraceSingleByChannel(Bank, FVector(LandingXY.X, LandingXY.Y, WaterZ + MaxBankHeight + HalfHeight),
			FVector(LandingXY.X, LandingXY.Y, WaterZ - 2.0), Channel, Query, Response)
			|| Bank.GetComponent() != Lip.GetComponent() || !Move.IsWalkable(Bank)
			|| Bank.ImpactPoint.Z > WaterZ + MaxBankHeight || Bank.ImpactPoint.Z < WaterZ
			|| (EarlyWater && (Bank.bStartPenetrating || !Bank.GetComponent()
				|| !Bank.GetComponent()->IsRegistered() || Bank.GetComponent()->Mobility != EComponentMobility::Static)))
		{
			return false;
		}

		// When the center is still in the water, the rise also needs to clear the capsule's lower half.
		constexpr double FloorClearance = 2.15;
		const double Lift = Bank.ImpactPoint.Z + HalfHeight + FloorClearance - Start.Z;
		const FVector Raised = Start + FVector::UpVector * Lift;
		const FVector Target = Raised + Advance;
		if (Lift <= 0.0 || Lift > HalfHeight + WadeDepth + MaxBankHeight + FloorClearance
			|| World.SweepTestByChannel(Start, Raised, Rotation, Channel, Shape, Query, Response)
			|| World.SweepTestByChannel(Raised, Target, Rotation, Channel, Shape, Query, Response)
			|| World.OverlapBlockingTestByChannel(Target, Rotation, Channel, Shape, Query, Response))
		{
			return false;
		}

		if (EarlyWater)
		{
			// Sample the active water under the projected approach, including the landing XY.
			constexpr int32 WaterIntervals = 6;
			for (int32 Index = 0; Index <= WaterIntervals; ++Index)
			{
				FVector Point = Start + Advance * (double(Index) / WaterIntervals);
				Point.Z = WaterZ - 2.0;
				float SampleWaterZ = 0.f;
				if (!EarlyWater->EncompassesPoint(Point)
					|| !ScalebornWater::Immersion(World, Point, SampleWaterZ, EarlyWaterOffset.GetValue(), EarlyWater)
					|| !FMath::IsNearlyEqual(double(SampleWaterZ), WaterZ, 0.5))
				{
					return false;
				}
			}
		}

		Path = {Start, Raised, Target, Bank.GetComponent()};
		return true;
	}

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
// Read-only replay witness. Extra collision queries, no movement, animation or asset writes.
static bool ShoreQueryWitnessAllowed(const ACharacter& Dragon)
{
    const UWorld* World=Dragon.GetWorld();
    if (!IsInGameThread() || !World || World->WorldType!=EWorldType::PIE || !World->HasBegunPlay()
        || World->GetNumPlayerControllers()!=1 || !FParse::Param(FCommandLine::Get(),TEXT("nop4"))) return false;
    FString Slot,OptIn,Cadence,Profile;
    if (!FParse::Value(FCommandLine::Get(),TEXT("ScalebornFixtureSlot="),Slot)
        || !FParse::Value(FCommandLine::Get(),TEXT("ScalebornShoreQueryWitness="),OptIn)
        || !FParse::Value(FCommandLine::Get(),TEXT("ScalebornShore60AfterMount="),Cadence)
        || Slot!=OptIn || Slot!=Cadence || !Slot.StartsWith(TEXT("MasterRepairs_")) || Slot.Len()!=22
        || !FParse::Value(FCommandLine::Get(),TEXT("UserDir="),Profile) || FPaths::IsRelative(Profile)) return false;
    for (TCHAR Digit : Slot.Right(8)) if (!FChar::IsDigit(Digit) && (Digit<TEXT('a') || Digit>TEXT('f'))) return false;
    FString Root=FPaths::Combine(FPlatformProcess::UserTempDir(),TEXT("ScalebornShoreProfiles"));
    FString Effective=FPaths::ProjectUserDir(),Saved=FPaths::ProjectSavedDir();
    FPaths::NormalizeDirectoryName(Profile);FPaths::NormalizeDirectoryName(Root);
    FPaths::NormalizeDirectoryName(Effective);FPaths::NormalizeDirectoryName(Saved);
    if (!FPaths::CollapseRelativeDirectories(Profile) || !FPaths::IsSamePath(Profile,Effective)
        || !FPaths::IsSamePath(FPaths::GetPath(Profile),Root)
        || !FPaths::IsSamePath(FPaths::Combine(Profile,TEXT("Saved")),Saved)
        || !FPaths::GetCleanFilename(Profile).StartsWith(TEXT("ScalebornShoreMatrix-beach-headless-1-"))) return false;
    const APlayerController* PC=World->GetFirstPlayerController();
    return PC && PC->IsLocalController() && PC->GetPawn()==&Dragon;
}

static void ObserveShoreApproachReadOnly(ACharacter& Dragon, const UCharacterMovementComponent& Move, double WaterZ, double WadeDepth)
{
    // Caller already checked the exact opt-in, world, profile and possessed rider.
    const UCapsuleComponent* Capsule=Dragon.GetCapsuleComponent();
    if (!Capsule || Move.UpdatedComponent!=Capsule || !Move.GetGravityDirection().Equals(FVector::DownVector)) return;
    const FVector Pending=Dragon.GetPendingMovementInputVector();
    const FVector Direction=(Pending.IsNearlyZero()?Move.GetLastInputVector():Pending).GetSafeNormal2D();
    const FVector Start=Capsule->GetComponentLocation();
    if (Direction.IsNearlyZero()) return;
    const double Radius=Capsule->GetScaledCapsuleRadius(),Half=Capsule->GetScaledCapsuleHalfHeight();
    const double MaxBankHeight=FMath::Min(WadeDepth*.5,40.);
    const FQuat Rotation=Capsule->GetComponentQuat();
    const FCollisionShape Shape=Capsule->GetCollisionShape();
    const ECollisionChannel Channel=Capsule->GetCollisionObjectType();
    FCollisionQueryParams Query(SCENE_QUERY_STAT(ShoreApproachWitness),false,&Dragon);
    FCollisionResponseParams Response;Capsule->InitSweepCollisionParams(Query,Response);
    TArray<AActor*> Attached;Dragon.GetAttachedActors(Attached);Query.AddIgnoredActors(Attached);
    UWorld& World=*Dragon.GetWorld();
    const double ExactDistance=FMath::Min(2.5*Radius,ShoreReach);
    FHitResult Lip,ExtendedLip,Bank;
    const bool bLip=World.SweepSingleByChannel(Lip,Start,Start+Direction*ExactDistance,Rotation,Channel,Shape,Query,Response);
    // This additional diagnostic horizon has no authority over movement or input.
    const bool bExtended=World.SweepSingleByChannel(ExtendedLip,Start,Start+Direction*300.,Rotation,Channel,Shape,Query,Response);
    const FVector Landing=Start+Direction*ExactDistance;
    const bool bBank=World.LineTraceSingleByChannel(Bank,FVector(Landing.X,Landing.Y,WaterZ+MaxBankHeight+Half),
        FVector(Landing.X,Landing.Y,WaterZ-2.),Channel,Query,Response);
    const bool bDepth=Start.Z>=WaterZ-WadeDepth && Start.Z<=WaterZ;
    static const FName ReferenceTerrainTag(TEXT("ScalebornReferenceTerrain"));
    const bool bLipReference=bLip && Lip.GetActor() && Lip.GetActor()->ActorHasTag(ReferenceTerrainTag);
    const bool bSame=bLip&&bBank&&Lip.GetComponent()==Bank.GetComponent();
    const bool bWalkable=bBank&&Move.IsWalkable(Bank);
    const bool bBankInRange=bBank && Bank.ImpactPoint.Z<=WaterZ+MaxBankHeight && Bank.ImpactPoint.Z>=WaterZ;
    const double Lift=bBank?Bank.ImpactPoint.Z+Half+2.15-Start.Z:0.;
    const bool bLiftLegal=bBank&&Lift>0.&&Lift<=Half+WadeDepth+MaxBankHeight+2.15;
    int32 RiseBlocked=-1,AdvanceBlocked=-1,TargetBlocked=-1;
    if (bDepth&&bLipReference&&bSame&&bWalkable&&bBankInRange&&bLiftLegal)
    {
        const FVector Raised=Start+FVector::UpVector*Lift,Target=Raised+Direction*ExactDistance;
        RiseBlocked=World.SweepTestByChannel(Start,Raised,Rotation,Channel,Shape,Query,Response)?1:0;
        if (RiseBlocked==0)
        {
            AdvanceBlocked=World.SweepTestByChannel(Raised,Target,Rotation,Channel,Shape,Query,Response)?1:0;
            if (AdvanceBlocked==0)
                TargetBlocked=World.OverlapBlockingTestByChannel(Target,Rotation,Channel,Shape,Query,Response)?1:0;
        }
    }
    // Mirrors FindShallowShorePath from these extra queries; it is not a committed movement result.
    const bool bMirrored225=bDepth&&bLipReference&&bSame&&bWalkable&&bBankInRange&&bLiftLegal
        && RiseBlocked==0&&AdvanceBlocked==0&&TargetBlocked==0;
    // Both sweeps here are diagnostic. Only the centerline has a movement pilot.
    // The second sweep is offset 20 cm toward the recorded limb-facing side.
    constexpr double ExperimentalReach = EarlyShoreReach;
    constexpr double LimbFacingOffset = -20.0;
    const FVector Side(-Direction.Y, Direction.X, 0.0);
    const FVector OffsetStart = Start + Side * LimbFacingOffset;
    FHitResult LongLip, OffsetLip, LongBank;
    const bool bLongLip = World.SweepSingleByChannel(LongLip, Start, Start + Direction * ExperimentalReach,
        Rotation, Channel, Shape, Query, Response);
    const bool bOffsetLip = World.SweepSingleByChannel(OffsetLip, OffsetStart, OffsetStart + Direction * ExperimentalReach,
        Rotation, Channel, Shape, Query, Response);
    const FVector LongLanding = Start + Direction * ExperimentalReach;
    const bool bLongBank = World.LineTraceSingleByChannel(LongBank,
        FVector(LongLanding.X, LongLanding.Y, WaterZ + MaxBankHeight + Half),
        FVector(LongLanding.X, LongLanding.Y, WaterZ - 2.0), Channel, Query, Response);
    const bool bLongReference = bLongLip && LongLip.GetActor() && LongLip.GetActor()->ActorHasTag(ReferenceTerrainTag);
    const bool bLongSame = bLongLip && bLongBank && LongLip.GetComponent() == LongBank.GetComponent();
    const bool bLongStatic = bLongBank && LongBank.GetComponent() && LongBank.GetComponent()->IsRegistered()
        && LongBank.GetComponent()->Mobility == EComponentMobility::Static;
    const bool bLongWalkable = bLongBank && Move.IsWalkable(LongBank);
    const bool bLongHeight = bLongBank && LongBank.ImpactPoint.Z >= WaterZ && LongBank.ImpactPoint.Z <= WaterZ + MaxBankHeight;
    const double LongLift = bLongBank ? LongBank.ImpactPoint.Z + Half + 2.15 - Start.Z : 0.0;
    const bool bLongLiftLegal = bLongBank && LongLift > 0.0 && LongLift <= Half + WadeDepth + MaxBankHeight + 2.15;
    int32 LongRiseBlocked = -1, LongAdvanceBlocked = -1, LongTargetBlocked = -1;
    if (bDepth && bLongReference && bLongSame && bLongStatic && bLongWalkable && bLongHeight && bLongLiftLegal
        && !LongLip.bStartPenetrating && !LongBank.bStartPenetrating)
    {
        const FVector Raised = Start + FVector::UpVector * LongLift;
        const FVector Target = Raised + Direction * ExperimentalReach;
        LongRiseBlocked = World.SweepTestByChannel(Start, Raised, Rotation, Channel, Shape, Query, Response) ? 1 : 0;
        if (LongRiseBlocked == 0)
        {
            LongAdvanceBlocked = World.SweepTestByChannel(Raised, Target, Rotation, Channel, Shape, Query, Response) ? 1 : 0;
            if (LongAdvanceBlocked == 0)
                LongTargetBlocked = World.OverlapBlockingTestByChannel(Target, Rotation, Channel, Shape, Query, Response) ? 1 : 0;
        }
    }
    const bool bProspectiveClear = LongRiseBlocked == 0 && LongAdvanceBlocked == 0 && LongTargetBlocked == 0;
    UE_LOG(LogScalebornShoreMotion, Display, TEXT("SHORE_EARLY480 frame=%llu center_lip=%s center_block=%d center_initial=%d center_time=%.6f offset_cm=%.2f offset_lip=%s offset_block=%d offset_initial=%d offset_time=%.6f landing=%s landing_block=%d landing_initial=%d landing_point=%s landing_normal=%s reference=%d same=%d static=%d walkable=%d height=%d lift=%.4f legal=%d rise_block=%d advance_block=%d target_block=%d prospective_clear=%d"),
        static_cast<unsigned long long>(GFrameCounter), *GetPathNameSafe(LongLip.GetComponent()), bLongLip, LongLip.bStartPenetrating, LongLip.Time,
        LimbFacingOffset, *GetPathNameSafe(OffsetLip.GetComponent()), bOffsetLip, OffsetLip.bStartPenetrating, OffsetLip.Time,
        *GetPathNameSafe(LongBank.GetComponent()), bLongBank, LongBank.bStartPenetrating, *LongBank.ImpactPoint.ToCompactString(), *LongBank.ImpactNormal.ToCompactString(),
        bLongReference, bLongSame, bLongStatic, bLongWalkable, bLongHeight, LongLift, bLongLiftLegal, LongRiseBlocked, LongAdvanceBlocked, LongTargetBlocked, bProspectiveClear);
    UE_LOG(LogScalebornShoreMotion,Display,TEXT("SHORE_QUERY_V2 frame=%llu center=%s direction=%s water_z=%.5f wade_depth=%.5f radius=%.4f half=%.4f depth_ok=%d exact_distance=%.4f lip=%s lip_block=%d lip_initial=%d lip_reference=%d lip_point=%s extended_distance=300 extended_lip=%s extended_block=%d extended_initial=%d bank=%s bank_block=%d bank_initial=%d bank_point=%s bank_normal=%s same=%d walkable=%d bank_in_range=%d lift=%.4f legal=%d rise_block=%d advance_block=%d target_block=%d mirror_225=%d"),
        static_cast<unsigned long long>(GFrameCounter),*Start.ToCompactString(),*Direction.ToCompactString(),WaterZ,WadeDepth,Radius,Half,bDepth,ExactDistance,
        *GetPathNameSafe(Lip.GetComponent()),bLip,Lip.bStartPenetrating,bLipReference,*Lip.ImpactPoint.ToCompactString(),
        *GetPathNameSafe(ExtendedLip.GetComponent()),bExtended,ExtendedLip.bStartPenetrating,*GetPathNameSafe(Bank.GetComponent()),bBank,Bank.bStartPenetrating,
        *Bank.ImpactPoint.ToCompactString(),*Bank.ImpactNormal.ToCompactString(),bSame,bWalkable,bBankInRange,Lift,bLiftLegal,
        RiseBlocked,AdvanceBlocked,TargetBlocked,bMirrored225);
}
#endif



	bool TryClearShallowShore(ACharacter& Dragon, UCharacterMovementComponent& Move, double WaterZ, double WadeDepth)
	{
		FShoreClearancePath Path;
		if (!FindShallowShorePath(Dragon, Move, WaterZ, WadeDepth, Path))
		{
			return false;
		}

		UCapsuleComponent* Capsule = Dragon.GetCapsuleComponent();
		const FQuat Rotation = Capsule->GetComponentQuat();
		{
			FScopedMovementUpdate ShoreMove(Capsule, EScopedUpdate::DeferredUpdates);
			const auto MoveTo = [&](const FVector& Location)
			{
				FHitResult Hit;
				return Move.MoveUpdatedComponent(Location - Capsule->GetComponentLocation(), Rotation, true, &Hit)
					&& !Hit.bBlockingHit && Capsule->GetComponentLocation().Equals(Location, 0.5);
			};
			FFindFloorResult Floor;
			if (MoveTo(Path.Raised) && MoveTo(Path.Target))
			{
				Move.FindFloor(Capsule->GetComponentLocation(), Floor, false);
			}
			if (!Floor.IsWalkableFloor() || Floor.HitResult.GetComponent() != Path.Bank.Get())
			{
				ShoreMove.RevertMove();
				return false;
			}
		}

		// The scoped move updates the physics volume. Walking initializes the engine floor and base.
		Move.SetMovementMode(MOVE_Walking);
		UE_LOG(LogScalebornShoreMotion, Verbose, TEXT("Swept clearance %s -> %s on %s"),
			*Path.Start.ToCompactString(), *Capsule->GetComponentLocation().ToCompactString(), *GetNameSafe(Path.Bank.Get()));
		return true;
	}
}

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
	return Anim && (Anim->Montage_IsPlaying(ActiveMontage)
		|| (IncrementalShore.WadeLeadMontage.Get() == ActiveMontage.Get() && Anim->Montage_IsActive(ActiveMontage)));
}

FName UScalebornFlightAnimComponent::GetActiveTraversalAnimation() const
{
	return IsTraversalAnimationPlaying() ? FName(TraversalAnimationName(ETraversalAnimation(ActiveClip))) : NAME_None;
}

bool UScalebornFlightAnimComponent::PlayTraversalAnimation(ETraversalAnimation Animation, float StartAt, bool bPreviewInPlace)
{
	const TCHAR* Name = TraversalAnimationName(Animation);
	const FString Path = FString::Printf(TEXT("/Game/Scaleborn/Dragon/Actions/AS_SB_Dragon_%s.AS_SB_Dragon_%s"), Name, Name);
	const TSoftObjectPtr<UAnimSequence> Asset{FSoftObjectPath(Path)};
	if (bPreviewInPlace)
	{
		const UAnimSequence* Sequence = Asset.LoadSynchronous();
		if (!Sequence || Sequence->HasRootMotion() || !Sequence->Notifies.IsEmpty()
			|| Sequence->GetPlayLength() <= WadeLeadMaxPosition)
		{
			return false;
		}
	}
	if (UScalebornDragonActionComponent* Actions = GetOwner()->FindComponentByClass<UScalebornDragonActionComponent>();
		Actions && !Actions->YieldPassiveAction())
	{
		return false;
	}
	PlayClip(int32(Animation), Asset, 1, StartAt, 1.f, 0.12f);
	return ActiveClip == int32(Animation) && IsTraversalAnimationPlaying();
}

bool UScalebornFlightAnimComponent::BeginIncrementalShore(ACharacter& Dragon, UCharacterMovementComponent& Move, float WaterZ)
{
	APhysicsVolume* Volume = Move.GetPhysicsVolume();
	if (!Volume || !Volume->bWaterVolume || Dragon.GetMovementBaseObject() || !IsShoreMovementCompatible(Dragon, Move))
	{
		return false;
	}
	TArray<AActor*> Attached;
	Dragon.GetAttachedActors(Attached);
	ACharacter* Rider = nullptr;
	for (AActor* Actor : Attached)
	{
		if (ACharacter* AttachedRider = Cast<ACharacter>(Actor); AttachedRider && IsSeatedShoreRider(Dragon, *AttachedRider))
		{
			if (Rider) return false;
			Rider = AttachedRider;
		}
	}
	FShoreClearancePath Path;
	const TOptional<float> EarlyWaterOffset = CVarDragonShoreEarlyCenter.GetValueOnGameThread()
		? TOptional<float>(SurfaceBelowVolumeTop) : TOptional<float>();
	if (!Rider || !FindShallowShorePath(Dragon, Move, WaterZ, WadeDepth, Path, EarlyWaterOffset))
	{
		return false;
	}

	const UPrimitiveComponent* Bank = Path.Bank.Get();
	if (!Bank || !Bank->IsRegistered() || Bank->Mobility != EComponentMobility::Static)
	{
		return false;
	}
	UCapsuleComponent* Capsule = Dragon.GetCapsuleComponent();
	FIncrementalShore& Shore = IncrementalShore;
	if (++LastShoreGeneration == 0) ++LastShoreGeneration;
	const uint32 Generation = Shore.Generation = LastShoreGeneration;
	Shore.Rider = Rider;
	Shore.Controller = Dragon.GetController();
	Shore.Movement = &Move;
	Shore.Capsule = Capsule;
	Shore.Bank = Path.Bank;
	Shore.SourceWater = Volume;
	Shore.BankTransform = Bank->GetComponentTransform();
	Shore.LastCenter = Path.Start;
	Shore.StartZ = Path.Start.Z;
	Shore.Raised = Path.Raised;
	Shore.Target = Path.Target;
	Shore.CapsuleRadius = Capsule->GetScaledCapsuleRadius();
	Shore.CapsuleHalfHeight = Capsule->GetScaledCapsuleHalfHeight();
	Shore.EntryVelocity = Move.Velocity;
	Move.Velocity = FVector::ZeroVector;
	Move.SetMovementMode(MOVE_Custom, IncrementalShoreMode);
	if (Shore.Generation != Generation || !OwnsShoreMovement(Move) || !Path.Bank.IsValid())
	{
		if (Shore.Generation == Generation) CancelIncrementalShore(TEXT("mode_acquisition"));
		return false;
	}
	UE_LOG(LogScalebornShoreMotion, Verbose,
		TEXT("Incremental begin gen=%u start=%s raised=%s target=%s bank=%s"),
		Generation, *Path.Start.ToCompactString(), *Path.Raised.ToCompactString(), *Path.Target.ToCompactString(), *Bank->GetPathName());
	const double Advance = FVector::Dist2D(Path.Raised, Path.Target);
	if (Advance > ShoreReach + ShoreStepTolerance)
	{
		UE_LOG(LogScalebornShoreMotion, Verbose, TEXT("Incremental early center gen=%u reach=%.2f water=%s"),
			Generation, Advance, *GetPathNameSafe(Shore.SourceWater.Get()));
	}
	return true;
}

uint32 UScalebornFlightAnimComponent::GetIncrementalShoreRiseProgress(float& OutProgress) const
{
	const FIncrementalShore& Shore = IncrementalShore;
	const UCharacterMovementComponent* Move = Shore.Movement.Get();
	if (Shore.Generation == 0 || Shore.bRaised || !Move || !OwnsShoreMovement(*Move)
		|| !CVarDragonShoreClearance.GetValueOnGameThread() || !CVarDragonShoreIncremental.GetValueOnGameThread())
	{
		return 0;
	}

	const double Rise = Shore.Raised.Z - Shore.StartZ;
	if (Rise <= UE_SMALL_NUMBER) return 0;
	OutProgress = static_cast<float>(FMath::Clamp((Shore.LastCenter.Z - Shore.StartZ) / Rise, 0.0, 1.0));
	return Shore.Generation;
}

void UScalebornFlightAnimComponent::UpdateIncrementalWadeLead(ACharacter& Dragon, bool bFinal)
{
	FIncrementalShore& Shore = IncrementalShore;
	if (!CVarDragonShoreWadeLead.GetValueOnGameThread())
	{
		StopIncrementalWadeLead(Shore.Generation, Shore.WadeLeadMontage.Get(), TEXT("preview_disabled"));
		Shore.WadeLeadMontage.Reset();
		return;
	}

	UAnimInstance* Anim = Dragon.GetMesh() ? Dragon.GetMesh()->GetAnimInstance() : nullptr;
	if (!Anim) return;
	if (!Shore.bWadeLeadAttempted && !bFinal)
	{
		const uint32 Generation = Shore.Generation;
		Shore.bWadeLeadAttempted = true;
		if (PlayTraversalAnimation(ETraversalAnimation::SwimToWade, 0.f, true))
		{
			UAnimMontage* Preview = ActiveMontage.Get();
			if (Shore.Generation != Generation)
			{
				StopIncrementalWadeLead(Generation, Preview, TEXT("owner_changed"));
				return;
			}
			Shore.WadeLeadMontage = Preview;
			// A playing montage at rate zero accumulates substep time. Pause keeps the slot active without that backlog.
			Anim->Montage_Pause(Preview);
			UE_LOG(LogScalebornShoreMotion, Verbose, TEXT("Shore wade lead begin gen=%u montage=%s"),
				Generation, *GetPathNameSafe(Preview));
		}
	}
	UAnimMontage* Montage = Shore.WadeLeadMontage.Get();
	if (!Montage || ActiveMontage != Montage || !Anim->Montage_IsActive(Montage)) return;

	const double Span = FVector::Dist2D(Shore.Raised, Shore.Target);
	if (Span <= UE_SMALL_NUMBER) return;
	const double Elapsed = FVector::Dist2D(Shore.Raised, Shore.LastCenter);
	const float Position = WadeLeadMaxPosition * static_cast<float>(FMath::Clamp(Elapsed / Span, 0.0, 1.0));
	Anim->Montage_SetPosition(Montage, Position);
}

void UScalebornFlightAnimComponent::StopIncrementalWadeLead(uint32 Generation, UAnimMontage* Montage, const TCHAR* Reason)
{
	if (!Montage) return;
	const ACharacter* Dragon = Cast<ACharacter>(GetOwner());
	UAnimInstance* Anim = IsValid(Dragon) && Dragon->GetMesh() ? Dragon->GetMesh()->GetAnimInstance() : nullptr;
	if (Anim) Anim->Montage_Stop(0.12f, Montage);
	if (ActiveMontage == Montage)
	{
		ActiveMontage = nullptr;
		ActiveClip = -1;
	}
	UE_LOG(LogScalebornShoreMotion, Verbose, TEXT("Shore wade lead stop gen=%u montage=%s reason=%s"),
		Generation, *GetPathNameSafe(Montage), Reason);
}

void UScalebornFlightAnimComponent::CancelIncrementalShore(const TCHAR* Reason)
{
	if (!IncrementalShore.Generation) return;
	const FIncrementalShore Shore = IncrementalShore;
	IncrementalShore = {};
	StopIncrementalWadeLead(Shore.Generation, Shore.WadeLeadMontage.Get(), Reason);
	if (const UWorld* World = GetWorld()) ShoreRetryAt = World->GetTimeSeconds() + ShoreRetryDelay;
	ACharacter* Dragon = Cast<ACharacter>(GetOwner());
	UCharacterMovementComponent* Move = Shore.Movement.Get();
	if (IsValid(Dragon) && Move && Move->GetOwner() == Dragon
		&& (OwnsShoreMovement(*Move) || (Shore.bCommittingWalk && Move->MovementMode == MOVE_Walking)))
	{
		const APhysicsVolume* Volume = Move->GetPhysicsVolume();
		Move->Velocity = FVector::ZeroVector;
		bWading = false;
		bPreviouslySwimming = false;
		Move->SetMovementMode(Volume && Volume->bWaterVolume ? MOVE_Swimming : MOVE_Falling);
	}
	UE_LOG(LogScalebornShoreMotion, Verbose, TEXT("Incremental abort gen=%u reason=%s last=%s"),
		Shore.Generation, Reason, *Shore.LastCenter.ToCompactString());
}

UScalebornFlightAnimComponent::EShoreAdvance UScalebornFlightAnimComponent::AdvanceIncrementalShore(
	ACharacter& Dragon, UCharacterMovementComponent& Move, float DeltaTime)
{
	const FIncrementalShore Path = IncrementalShore;
	const auto Abort = [this, Generation = Path.Generation](const TCHAR* Reason)
	{
		if (IncrementalShore.Generation == Generation) CancelIncrementalShore(Reason);
		return EShoreAdvance::Aborted;
	};
	const bool bEarly = FVector::DistSquared2D(Path.Raised, Path.Target) > FMath::Square(ShoreReach + ShoreStepTolerance);
	if (!CVarDragonShoreClearance.GetValueOnGameThread() || !CVarDragonShoreIncremental.GetValueOnGameThread()
		|| (bEarly && !CVarDragonShoreEarlyCenter.GetValueOnGameThread()))
		return Abort(TEXT("switch_disabled"));
	if (IsDiveInputHeld() || bDiving || bSubmerged) return Abort(TEXT("dive"));
	if (Phase != EPhase::None || ActionOwnsSlot()) return Abort(TEXT("action"));
	const APhysicsVolume* SourceWater = Path.SourceWater.Get();
	if (!SourceWater || !SourceWater->bWaterVolume) return Abort(TEXT("water_unloaded"));
	const ACharacter* Rider = Path.Rider.Get();
	if (!Rider || !IsSeatedShoreRider(Dragon, *Rider) || Dragon.GetController() != Path.Controller.Get())
		return Abort(TEXT("mount_changed"));
	if (Path.Movement.Get() != &Move || !OwnsShoreMovement(Move) || Dragon.GetMovementBaseObject()
		|| !IsShoreMovementCompatible(Dragon, Move))
		return Abort(TEXT("movement_owner_changed"));

	UCapsuleComponent* Capsule = Path.Capsule.Get();
	UPrimitiveComponent* Bank = Path.Bank.Get();
	const auto ValidBank = [&]()
	{
		return Path.Bank.Get() == Bank && IsValid(Bank) && Bank->IsRegistered()
			&& Bank->GetComponentTransform().Equals(Path.BankTransform);
	};
	if (!Capsule || Move.UpdatedComponent != Capsule || !ValidBank()
		|| !Capsule->GetUpVector().Equals(FVector::UpVector)
		|| !FMath::IsNearlyEqual(Capsule->GetScaledCapsuleRadius(), Path.CapsuleRadius)
		|| !FMath::IsNearlyEqual(Capsule->GetScaledCapsuleHalfHeight(), Path.CapsuleHalfHeight)
		|| !Capsule->GetComponentLocation().Equals(Path.LastCenter, ShoreStepTolerance))
		return Abort(TEXT("geometry_changed"));
	if (DeltaTime <= 0.f || Path.LastStepFrame == GFrameCounter) return EShoreAdvance::Active;
	IncrementalShore.LastStepFrame = GFrameCounter;

	const FVector From = Capsule->GetComponentLocation();
	const FVector Goal = Path.bRaised ? Path.Target : Path.Raised;
	const double Budget = (Path.bRaised ? 900.0 : 1200.0) * FMath::Min<double>(DeltaTime, 1.0 / 30.0);
	const FVector Offset = Goal - From;
	const bool bSegmentDone = Offset.SizeSquared() <= FMath::Square(Budget);
	const bool bFinal = Path.bRaised && bSegmentDone;
	const FVector Next = bSegmentDone ? Goal : From + Offset.GetSafeNormal() * Budget;
	const TCHAR* Failure = nullptr;
	FString Obstruction;
	{
		FScopedMovementUpdate Step(Capsule, EScopedUpdate::DeferredUpdates);
		FHitResult Hit;
		if (!Move.MoveUpdatedComponent(Next - From, Capsule->GetComponentQuat(), true, &Hit)
			|| Hit.bBlockingHit || Hit.bStartPenetrating || !Capsule->GetComponentLocation().Equals(Next, ShoreStepTolerance))
		{
			Failure = TEXT("sweep_blocked");
			Obstruction = GetPathNameSafe(Hit.GetComponent());
		}
		else if (bFinal)
		{
			FFindFloorResult Floor;
			Move.FindFloor(Capsule->GetComponentLocation(), Floor, false);
			if (!Floor.IsWalkableFloor() || Floor.HitResult.bStartPenetrating || Floor.HitResult.GetComponent() != Bank
				|| !ValidBank())
				Failure = TEXT("landing_support");
		}
		if (Failure) Step.RevertMove();
	}
	if (Failure)
	{
		if (!Obstruction.IsEmpty())
		{
			UE_LOG(LogScalebornShoreMotion, Verbose, TEXT("Incremental obstruction gen=%u blocker=%s"),
				Path.Generation, *Obstruction);
		}
		return Abort(Failure);
	}
	if (IncrementalShore.Generation != Path.Generation) return EShoreAdvance::Aborted;
	if (!OwnsShoreMovement(Move)) return Abort(TEXT("volume_changed"));
	IncrementalShore.LastCenter = Capsule->GetComponentLocation();
	IncrementalShore.bRaised |= bSegmentDone;
	UE_LOG(LogScalebornShoreMotion, Verbose, TEXT("Incremental step gen=%u segment=%s from=%s to=%s"),
		Path.Generation, Path.bRaised ? TEXT("forward") : TEXT("rise"), *From.ToCompactString(),
		*IncrementalShore.LastCenter.ToCompactString());
	if (Path.bRaised) UpdateIncrementalWadeLead(Dragon, bFinal);
	if (IncrementalShore.Generation != Path.Generation) return EShoreAdvance::Aborted;
	if (!bFinal) return EShoreAdvance::Active;

	IncrementalShore.bCommittingWalk = true;
	Move.Velocity = FVector(Path.EntryVelocity.X, Path.EntryVelocity.Y, 0.0);
	Move.SetMovementMode(MOVE_Walking);
	if (IncrementalShore.Generation != Path.Generation) return EShoreAdvance::Aborted;
	if (Move.MovementMode != MOVE_Walking || Dragon.GetMovementBaseObject() != Bank || !ValidBank()
		|| !Move.CurrentFloor.IsWalkableFloor() || Move.CurrentFloor.HitResult.bStartPenetrating
		|| Move.CurrentFloor.HitResult.GetComponent() != Bank || !Capsule->GetComponentLocation().Equals(Path.Target, 3.0))
		return Abort(TEXT("walking_support"));
	if (UAnimMontage* Montage = IncrementalShore.WadeLeadMontage.Get())
	{
		UAnimInstance* Anim = Dragon.GetMesh() ? Dragon.GetMesh()->GetAnimInstance() : nullptr;
		if (Anim && ActiveMontage == Montage && Anim->Montage_IsActive(Montage))
		{
			Anim->Montage_Resume(Montage);
			UE_LOG(LogScalebornShoreMotion, Verbose, TEXT("Shore wade lead continue gen=%u montage=%s position=%.4f"),
				Path.Generation, *GetPathNameSafe(Montage), Anim->Montage_GetPosition(Montage));
		}
		else
		{
			StopIncrementalWadeLead(Path.Generation, Montage, TEXT("preview_replaced"));
		}
	}
	IncrementalShore = {};
	UE_LOG(LogScalebornShoreMotion, Verbose, TEXT("Incremental finish gen=%u landed=%s bank=%s base=%s"),
		Path.Generation, *Capsule->GetComponentLocation().ToCompactString(), *Bank->GetPathName(), *GetPathNameSafe(Dragon.GetMovementBaseObject()));
	return EShoreAdvance::Complete;
}

bool UScalebornFlightAnimComponent::TickShoreTransition(UCharacterMovementComponent& Move, float DeltaTime)
{
	ACharacter* Dragon = CastChecked<ACharacter>(GetOwner());
#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
    // Additional read-only observations; no ownership, animation or movement changes.
    if (!IncrementalShore.Generation && Move.IsSwimming() && Phase == EPhase::None && !bSubmerged && !bDiving
        && !ActionOwnsSlot() && !IsDiveInputHeld() && ShoreQueryWitnessAllowed(*Dragon))
    {
        float WitnessWaterZ = 0.f;
        const bool bWitnessWater = WaterSurfaceBelow(Dragon->GetActorLocation(), WitnessWaterZ);
        UE_LOG(LogScalebornShoreMotion, Display, TEXT("SHORE_QUERY_CONTEXT frame=%llu water=%d retry_ready=%d water_z=%.5f"),
            static_cast<unsigned long long>(GFrameCounter), bWitnessWater, GetWorld()->GetTimeSeconds() >= ShoreRetryAt, WitnessWaterZ);
        if (bWitnessWater) ObserveShoreApproachReadOnly(*Dragon, Move, WitnessWaterZ, WadeDepth);
    }
#endif
	bool bClearedShore = false;
	const bool bHadIncremental = IncrementalShore.Generation != 0;
	if (bHadIncremental)
	{
		const EShoreAdvance Result = AdvanceIncrementalShore(*Dragon, Move, DeltaTime);
		if (Result == EShoreAdvance::Active) return true;
		bClearedShore = Result == EShoreAdvance::Complete;
	}
	// A same-tick dive request still belongs to TickSwim. The shore move would skip that tick's swim input.
	if (!bHadIncremental && GetWorld()->GetTimeSeconds() >= ShoreRetryAt && CVarDragonShoreClearance.GetValueOnGameThread() && Phase == EPhase::None && Move.IsSwimming()
		&& !bSubmerged && !bDiving && !ActionOwnsSlot() && Dragon->GetLocalRole() != ROLE_SimulatedProxy
		&& !IsDiveInputHeld())
	{
		float WaterZ = 0.f;
		if (WaterSurfaceBelow(Dragon->GetActorLocation(), WaterZ))
		{
			if (CVarDragonShoreIncremental.GetValueOnGameThread())
			{
				if (BeginIncrementalShore(*Dragon, Move, WaterZ))
					return true;
			}
			else
			{
				bClearedShore = TryClearShallowShore(*Dragon, Move, WaterZ, WadeDepth);
			}
		}
	}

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
		else if (bWalking && (bPreviouslySwimming || bClearedShore))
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
	return false;
}

bool UScalebornFlightAnimComponent::CanUseWadingFloor(const UCharacterMovementComponent& Move, double BaseZ, double SeabedZ) const
{
	if (!CVarDragonShoreClearance.GetValueOnGameThread()) return true;
	// A line from the capsule center can see the seabed even when it crosses the lower capsule.
	// Entering Walking from that pose leaves penetration recovery to move the dragon and rider.
	if (BaseZ < SeabedZ - UCharacterMovementComponent::MAX_FLOOR_DIST || !Move.UpdatedComponent)
	{
		return false;
	}
	FFindFloorResult Floor;
	Move.FindFloor(Move.UpdatedComponent->GetComponentLocation(), Floor, false);
	return Floor.IsWalkableFloor() && !Floor.HitResult.bStartPenetrating && Floor.GetDistanceToFloor() < WadeDepth;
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
	ScalebornWater::IgnoreVolumes(*GetWorld(), Query);
	const bool bInReach = FVector::DistSquared(Head, Target) <= FMath::Square(420.f)
		&& !GetWorld()->LineTraceTestByChannel(Head, Target, ECC_Visibility, Query);
	const bool bCaught = bInReach && (Group ? Group->CatchFishForDragon(HuntFishIndex) : School->CatchFishForDragon(HuntFishIndex));
	if (!bCaught)
	{
		StopClip();
	}
}
