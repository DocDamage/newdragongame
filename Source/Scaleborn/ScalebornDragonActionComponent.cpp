#include "ScalebornDragonActionComponent.h"

#include "DrawDebugHelpers.h"

#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Animation/BlendSpace.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/DamageType.h"
#include "ScalebornBiteDamage.h"
#include "GameFramework/PhysicsVolume.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/PackageName.h"
#include "ScalebornDragonAnimInstance.h"
#include "ScalebornFlightAnimComponent.h"
#include "ScalebornPlayerController.h"
#include "ScalebornWater.h"
#include "ScalebornGroundMotion.h"
#include "ScalebornBeachSentry.h"
#include "ScalebornPopulationCharacter.h"
#include "ScalebornWorldBoss.h"

namespace
{
	bool DragonPadDown(const APlayerController* PC, FKey Key, bool bAllowSaddle = false)
	{
		const auto* Player = Cast<AScalebornPlayerController>(PC);
		return Player && Player->IsGamepadActionDown(Key, bAllowSaddle);
	}

	bool DragonControlPressed(const APlayerController& PC, FKey Key)
	{
		const auto* Player = Cast<AScalebornPlayerController>(&PC);
		return Player && Player->ConsumeDragonControl(Key);
	}

	const FName DragonActionSlot(TEXT("DefaultSlot"));
	constexpr int32 LoopForever = 100000;
#if !UE_BUILD_SHIPPING
	TAutoConsoleVariable<bool> DragonMeleeTrace(TEXT("scaleborn.Dragon.DebugMeleeTrace"), false,
		TEXT("Log the live dragon melee path and collision witnesses for each eligible target."));
#endif

	float SmoothDragonAction(float X) { X = FMath::Clamp(X, 0.f, 1.f); return X * X * (3.f - 2.f * X); }

	struct FDragonMeleePermissions
	{
		bool bDamage = false; // Damage owns the target's reaction and status effects.
		bool bLaunch = false;
		bool bImpulse = false;
	};

	FDragonMeleePermissions DragonMeleePermissions(const AActor& Target, const UPrimitiveComponent* Part)
	{
		if (const auto* Resident = Cast<AScalebornPopulationCharacter>(&Target);
			Resident && (Resident->IsFriendly() || Resident->GetPopulationHealth() <= 0.f)) return {};
		if (const auto* Sentry = Cast<AScalebornBeachSentry>(&Target); Sentry && Sentry->GetHealth() <= 0.f) return {};
		if (const auto* Boss = Cast<AScalebornWorldBoss>(&Target)) return {Boss->GetHealth() > 0.f && Boss->CanBeDamaged()};
		if (const auto* Character = Cast<ACharacter>(&Target)) return {Character->CanBeDamaged(), Character->CanBeDamaged()};
		const bool bDamage = Target.CanBeDamaged()
			&& (Target.IsA<APawn>() || Target.ActorHasTag(TEXT("ScalebornDamageable")));
		const bool bImpulse = Part && Part->IsSimulatingPhysics();
		return {bDamage, false, bImpulse};
	}

	/** Every clip the component knows, by id: the pack's, the tucked copies, the built action clips, the review crouch. */
	void AddClips(TMap<FName, TSoftObjectPtr<UAnimSequence>>& Out)
	{
		auto Add = [&Out](const TCHAR* Folder, const TCHAR* Asset, const TCHAR* Id)
		{
			Out.Add(FName(Id), TSoftObjectPtr<UAnimSequence>(FSoftObjectPath(FString::Printf(TEXT("%s%s.%s"), Folder, Asset, Asset))));
		};
		const TCHAR* Pack = TEXT("/Game/Dragon/Animations/");
		for (const TCHAR* Name : {
			TEXT("Bite_Combo"), TEXT("Bite_Fast"), TEXT("Bite_Heavy"), TEXT("Charge"), TEXT("Claw_Swipe_L"), TEXT("Claw_Swipe_R"),
			TEXT("Death"), TEXT("Fire_End"), TEXT("Fire_Loop"), TEXT("Fire_Start"), TEXT("Fire_Sweep"), TEXT("Fireball"),
			TEXT("Fly_Death"), TEXT("Fly_To_Hover"), TEXT("Get_Up"), TEXT("Hit_Front"), TEXT("Hit_Left"), TEXT("Hit_Right"),
			TEXT("Hover_Claw"), TEXT("Hover_Fireball"), TEXT("Hover_Hit"), TEXT("Hover_Roar"), TEXT("Hover_To_Fly"),
			TEXT("Idle_Aggressive"), TEXT("Idle_Breathe"), TEXT("Idle_LookAround"), TEXT("Idle_Sniff"), TEXT("Idle_WingStretch"),
			TEXT("Lie_Down"), TEXT("Roar"), TEXT("Roar_Rage"), TEXT("Run_Start"), TEXT("Run_Stop"), TEXT("Sleep"), TEXT("Stagger"),
			TEXT("Stalk"), TEXT("Stomp"), TEXT("Swoop_Bite"), TEXT("Tail_Whip"), TEXT("Taunt"), TEXT("Turn_L90"), TEXT("Turn_R90"),
			TEXT("Walk_Back"), TEXT("Walk_Start"), TEXT("Walk_Stop"), TEXT("Wing_Buffet") })
		{
			const FString Asset = FString(TEXT("AS_Dragon_")) + Name;
			Add(Pack, *Asset, Name);
		}
		const TCHAR* Built = TEXT("/Game/Scaleborn/Dragon/Actions/");
		for (const TCHAR* Name : {
			TEXT("Fly_HardTurn_L"), TEXT("Fly_HardTurn_R"), TEXT("Fly_SnapTurn_L"), TEXT("Fly_SnapTurn_R"), TEXT("Fly_Evade_L"),
			TEXT("Fly_Evade_R"), TEXT("Fly_AirBrake"), TEXT("Fly_Boost"), TEXT("Fly_Fast_Start"), TEXT("Hover_Strafe_F"),
			TEXT("Hover_Strafe_B"), TEXT("Hover_Strafe_L"), TEXT("Hover_Strafe_R"), TEXT("Fly_Hit_Front"), TEXT("Fly_Hit_L"),
			TEXT("Fly_Hit_R"), TEXT("Fly_Tumble"), TEXT("Land_Hard"), TEXT("Land_Dive"), TEXT("Dodge_L"), TEXT("Dodge_R"),
			TEXT("Wing_Shield"), TEXT("Knockdown"), TEXT("Pounce_Pin"), TEXT("Hover_Carry_Drop"), TEXT("Fly_Carry_Throw"),
			TEXT("DismountCrouch_L"), TEXT("DismountCrouch_R"), TEXT("MountCrouch_L"), TEXT("MountCrouch_R"), TEXT("RiderJumpOff_React"), TEXT("Rest_WithRider"), TEXT("Nuzzle"),
			TEXT("Bow"), TEXT("Strafe_L"), TEXT("Strafe_R"), TEXT("Leap"), TEXT("Perch"), TEXT("Climb_Up"), TEXT("Shake_Off"),
			TEXT("Scratch"), TEXT("Yawn"), TEXT("Eat"), TEXT("Drink"), TEXT("Happy"), TEXT("Swim_Stroke"), TEXT("Swim_Glide"),
			TEXT("Swim_Surface"), TEXT("Swim_Resurface"), TEXT("Swim_ToWade"), TEXT("Wade_ToSwim"), TEXT("Swim_Brake"),
			TEXT("Swim_Pivot_L"), TEXT("Swim_Pivot_R"), TEXT("Swim_CatchFish_L"), TEXT("Swim_CatchFish_R"), TEXT("Cliff_Launch"),
			TEXT("Check_Rider") })
		{
			const FString Asset = FString(TEXT("AS_SB_Dragon_")) + Name;
			Add(Built, *Asset, Name);
		}
		Add(TEXT("/Game/Maps/Review/ScarlettMount/"), TEXT("AS_Dragon_MountCrouch"), TEXT("MountCrouch"));
	}
}

UScalebornDragonActionComponent::UScalebornDragonActionComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PrePhysics;
	AddClips(Clips);
}

TArray<FName> UScalebornDragonActionComponent::GetClipIds() const
{
	TArray<FName> Ids;
	Clips.GetKeys(Ids);
	return Ids;
}

ACharacter* UScalebornDragonActionComponent::Dragon() const { return Cast<ACharacter>(GetOwner()); }
UCharacterMovementComponent* UScalebornDragonActionComponent::Move() const { return Dragon() ? Dragon()->GetCharacterMovement() : nullptr; }
UScalebornFlightAnimComponent* UScalebornDragonActionComponent::Flight() const
{
	return GetOwner() ? GetOwner()->FindComponentByClass<UScalebornFlightAnimComponent>() : nullptr;
}
UScalebornDragonAnimInstance* UScalebornDragonActionComponent::Layers() const
{
	return Dragon() && Dragon()->GetMesh() ? Cast<UScalebornDragonAnimInstance>(Dragon()->GetMesh()->GetAnimInstance()) : nullptr;
}
APlayerController* UScalebornDragonActionComponent::ControllingPlayer() const
{
	APlayerController* PC = Dragon() ? Cast<APlayerController>(Dragon()->GetController()) : nullptr;
	return PC && PC->GetPawn() == Dragon() && !PC->IsMoveInputIgnored() ? PC : nullptr;
}

UAnimSequence* UScalebornDragonActionComponent::Get(FName ClipId) const
{
	const TSoftObjectPtr<UAnimSequence>* Soft = Clips.Find(ClipId);
	return Soft ? Soft->LoadSynchronous() : nullptr;
}

void UScalebornDragonActionComponent::BeginPlay()
{
	Super::BeginPlay();
	Health = MaxHealth;
	NextFidget = FMath::FRandRange(FidgetDelay.X, FidgetDelay.Y);
	if (ACharacter* D = Dragon())
	{
		BaseWalkSpeed = D->GetCharacterMovement()->MaxWalkSpeed;
		MeshBaseRotation = D->GetMesh()->GetRelativeRotation().Quaternion();
		D->OnTakeAnyDamage.AddDynamic(this, &UScalebornDragonActionComponent::OnDamaged);
		GroundFootLockHandle = D->GetMesh()->RegisterOnBoneTransformsFinalizedDelegate(
			FOnBoneTransformsFinalizedMultiCast::FDelegate::CreateUObject(this, &UScalebornDragonActionComponent::ApplyGroundFootLock));
	}
	// Select the authored lateral pair together and retain configured clip overrides.
	const auto FindLateral = [this](const TCHAR* Id) -> TSoftObjectPtr<UAnimSequence>
	{
		const TSoftObjectPtr<UAnimSequence>* Assigned = Clips.Find(FName(Id));
		const FString StockName = FString(TEXT("AS_SB_Dragon_")) + Id;
		const FString Folder(TEXT("/Game/Scaleborn/Dragon/Actions/"));
		if (!Assigned || Assigned->ToSoftObjectPath() != FSoftObjectPath(Folder + StockName + TEXT(".") + StockName)) return {};
		const FString LateralName = StockName + TEXT("_Lateral");
		const FString Package = Folder + LateralName;
		if (!FPackageName::DoesPackageExist(Package)) return {};
		return TSoftObjectPtr<UAnimSequence>(FSoftObjectPath(Package + TEXT(".") + LateralName));
	};
	const auto LeftLateral = FindLateral(TEXT("Strafe_L"));
	const auto RightLateral = FindLateral(TEXT("Strafe_R"));
	if (!LeftLateral.IsNull() && !RightLateral.IsNull() && LeftLateral.LoadSynchronous() && RightLateral.LoadSynchronous())
	{
		Clips.Add(TEXT("Strafe_L"), LeftLateral);
		Clips.Add(TEXT("Strafe_R"), RightLateral);
	}
	// Load everything up front so the first use of a clip doesn't hitch.
	int32 Missing = 0;
	for (const TPair<FName, TSoftObjectPtr<UAnimSequence>>& Pair : Clips)
	{
		if (!Pair.Value.LoadSynchronous())
		{
			++Missing;
			UE_LOG(LogTemp, Warning, TEXT("ScalebornDragonActions: missing clip %s (%s)"), *Pair.Key.ToString(), *Pair.Value.ToString());
		}
	}
	UE_LOG(LogTemp, Log, TEXT("ScalebornDragonActions: %d clips, %d missing, layers %s"), Clips.Num(), Missing,
		Layers() ? TEXT("on") : TEXT("off (anim blueprint not reparented)"));
}

void UScalebornDragonActionComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (ACharacter* D = Dragon())
	{
		D->OnTakeAnyDamage.RemoveDynamic(this, &UScalebornDragonActionComponent::OnDamaged);
		if (GroundFootLockHandle.IsValid()) D->GetMesh()->UnregisterOnBoneTransformsFinalizedDelegate(GroundFootLockHandle);
	}
	Super::EndPlay(EndPlayReason);
}

void UScalebornDragonActionComponent::ApplyGroundFootLock()
{
	auto* D = Dragon();
	const auto* F = Flight();
	if (D)
	{
		if (auto* Animation = D->GetMesh()->GetAnimInstance())
			if (auto* Ground = GetWorld()->GetSubsystem<UScalebornGroundMotion>())
				Ground->SelectTemplateBlendSpace(*Animation, true, D->GetCharacterMovement()->IsMovingOnGround()
					&& !bDowned && (!F || !F->IsTakingOff()) && !OwnsSlot());
	}
	if (D && !bDowned && FScalebornGroundFootLock::IsEnabled(true) && Current.bLoop && (!F || !F->IsTakingOff())
		&& (Current.Kind == EKind::Stalk || Current.Kind == EKind::BackUp || Current.Kind == EKind::Strafe))
	{
		auto* Mesh = D->GetMesh();
		auto* Anim = Mesh->GetAnimInstance();
		const auto* Instance = Anim && Current.Montage.IsValid() ? Anim->GetActiveInstanceForMontage(Current.Montage.Get()) : nullptr;
		const float MontageWeight = Instance ? Instance->GetWeight() : 0.f;
		const bool bStalkEntry = Current.Kind == EKind::Stalk && FScalebornGroundFootLock::IsStalkEntryEnabled();
		const auto* Sequence = MontageWeight >= .75f || (bStalkEntry && MontageWeight > .001f) ? Get(Current.Clip) : nullptr;
		auto* Ground = GetWorld()->GetSubsystem<UScalebornGroundMotion>();
		if (const auto* Clip = Sequence && Ground && !Sequence->HasRootMotion() ? Ground->FindClip(*Sequence) : nullptr)
		{
			static const FScalebornGroundLeg Legs[] = {
				{TEXT("DEF-upper_arm_L"), TEXT("DEF-forearm_L"), TEXT("DEF-hand_L")},
				{TEXT("DEF-upper_arm_R"), TEXT("DEF-forearm_R"), TEXT("DEF-hand_R")},
				{TEXT("DEF-thigh_L"), TEXT("DEF-shin_L"), TEXT("DEF-foot_L")},
				{TEXT("DEF-thigh_R"), TEXT("DEF-shin_R"), TEXT("DEF-foot_R"), TEXT("DEF-toe_R")}
			};
			static const FName StalkSupportFoot(TEXT("DEF-foot_R"));
			GroundFootLock.Apply(*D, *Mesh, *Clip, *Current.Montage.Get(), *Sequence, Instance->GetPosition(), Instance->GetPlayRate(), Legs, true,
				MontageWeight, bStalkEntry ? StalkSupportFoot : NAME_None);
			return;
		}
	}
	GroundFootLock.Reset();
}

// ------------------------------------------------------------------------------------------------ playing

FString UScalebornDragonActionComponent::GetGroundBlendEvidence() const
{
#if !UE_BUILD_SHIPPING
	const ACharacter* D = Dragon();
	UAnimInstance* Animation = D && D->GetMesh() ? D->GetMesh()->GetAnimInstance() : nullptr;
	const UCharacterMovementComponent* Movement = D ? D->GetCharacterMovement() : nullptr;
	if (!Animation || !Movement || !Movement->IsMovingOnGround())
	{
		return {};
	}

	static const FName Original(TEXT("BS_Dragon_Locomotion"));
	static const FName Calibrated(TEXT("BS_CalibratedDragonGround"));
	FString Evidence;
	const auto Append = [&Evidence](const TArray<FAnimTickRecord>& Players)
	{
		for (const FAnimTickRecord& Player : Players)
		{
			const UBlendSpace* Asset = Cast<UBlendSpace>(Player.SourceAsset.Get());
			if (!Asset || (Asset->GetFName() != Original && Asset->GetFName() != Calibrated)
				|| Player.EffectiveBlendWeight <= UE_SMALL_NUMBER || !Player.BlendSpace.BlendSampleDataCache)
			{
				continue;
			}
			const FVector Input = Player.BlendSpace.BlendFilter ? Player.BlendSpace.BlendFilter->GetFilterLastOutput()
				: FVector(Player.BlendSpace.BlendSpacePositionX, Player.BlendSpace.BlendSpacePositionY, 0.0);
			for (const FBlendSampleData& Sample : *Player.BlendSpace.BlendSampleDataCache)
			{
				if (Sample.Animation && Sample.TotalWeight > UE_SMALL_NUMBER)
				{
					Evidence += FString::Printf(TEXT("%s\t%s\t%.6f\t%.6f\t%.6f\t%.6f\t%.6f\n"),
						*Asset->GetPathName(), *Sample.Animation->GetPathName(), Input.X, Input.Y, Sample.Time,
						Sample.TotalWeight, Player.EffectiveBlendWeight);
				}
			}
		}
	};

	Append(Animation->GetUngroupedActivePlayersRead());
	for (const TPair<FName, FAnimGroupInstance>& Group : Animation->GetSyncGroupMapRead())
	{
		Append(Group.Value.ActivePlayers);
	}
	return Evidence;
#else
	return {};
#endif
}

bool UScalebornDragonActionComponent::OwnsSlot() const
{
	const UAnimInstance* Anim = Dragon() && Dragon()->GetMesh() ? Dragon()->GetMesh()->GetAnimInstance() : nullptr;
	return !Current.Clip.IsNone() && Anim && Current.Montage.IsValid() && Anim->Montage_IsPlaying(Current.Montage.Get());
}

bool UScalebornDragonActionComponent::CanAct(int32 Priority) const
{
	const UScalebornFlightAnimComponent* F = Flight();
	if (bDowned || RecoveryRemaining > 0.f || (F && (F->IsTakingOff() || F->IsDoingTrick())))
	{
		return false;
	}
	return Current.Clip.IsNone() || Current.Priority < Priority;
}

bool UScalebornDragonActionComponent::PlayAction(FName ClipId, float Rate, int32 Priority)
{
	return CanAct(Priority) && Start(ClipId, EKind::Plain, Priority, Rate);
}

bool UScalebornDragonActionComponent::Start(FName ClipId, EKind Kind, int32 Priority, float Rate, bool bLoop, float StartAt, float BlendIn)
{
	if (bDowned && Kind != EKind::Dead) return false;
	ACharacter* D = Dragon();
	UAnimInstance* Anim = D && D->GetMesh() ? D->GetMesh()->GetAnimInstance() : nullptr;
	UAnimSequence* Seq = Get(ClipId);
	if (!Anim || !Seq)
	{
		return false;
	}
	UScalebornFlightAnimComponent* F = Flight();
	if (F && Priority < 3 && (F->IsTakingOff() || F->IsDoingTrick()))
	{
		return false;   // the flight code's take-off / landing / trick owns the slot; only hits and death cut in
	}
	if (!Current.Clip.IsNone())
	{
		Finish(false);
	}
	if (F)
	{
		F->YieldSlotToAction();
	}
	UAnimMontage* Montage = Anim->PlaySlotAnimationAsDynamicMontage(Seq, DragonActionSlot, BlendIn, 0.25f, Rate, bLoop ? LoopForever : 1, -1.f, StartAt);
	if (!Montage)
	{
		return false;
	}
	Current = FAction();
	Current.Clip = ClipId;
	Current.Kind = Kind;
	Current.Priority = Priority;
	Current.Rate = Current.AppliedGroundRate = Rate;
	Current.bLoop = bLoop;
	Current.Length = (Seq->GetPlayLength() - StartAt) / FMath::Max(Rate, 0.01f);
	Current.Montage = Montage;
	Current.StartYaw = D->GetActorRotation().Yaw;
	if (Kind != EKind::Idle && Kind != EKind::Locomotion && Kind != EKind::Sleep)
	{
		IdleTime = 0.f;
	}
	return true;
}

void UScalebornDragonActionComponent::StopAction(float BlendOut)
{
	if (Current.Clip.IsNone())
	{
		return;
	}
	if (UAnimInstance* Anim = Dragon() && Dragon()->GetMesh() ? Dragon()->GetMesh()->GetAnimInstance() : nullptr)
	{
		if (Current.Montage.IsValid())
		{
			Anim->Montage_Stop(BlendOut, Current.Montage.Get());
		}
	}
	Finish(false);
}

void UScalebornDragonActionComponent::Finish(bool bCompleted)
{
	const FAction Done = Current;
	Current = FAction();
	UCharacterMovementComponent* M = Move();
	if (M && BaseWalkSpeed > 0.f)
	{
		M->MaxWalkSpeed = BaseWalkSpeed;
	}
	if (Done.FlameFrom >= 0.f || Done.Kind == EKind::Fire)
	{
		if (UScalebornFlightAnimComponent* F = Flight())
		{
			F->SetBreathFlame(false);
		}
	}
	if (Done.Kind == EKind::BackUp && M && !bStrafing)
	{
		M->bOrientRotationToMovement = bSavedOrient;
	}
	if (Done.Kind == EKind::Climb && M && M->IsFlying())
	{
		M->SetMovementMode(MOVE_Walking);
	}
	if (bCompleted && !Done.Then.IsNone())
	{
		Start(Done.Then, Done.ThenKind, Done.Priority, 1.f, Done.bThenLoop);
	}
}

void UScalebornDragonActionComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (!Move())
	{
		return;
	}
	Clock += DeltaTime;
	if (HasRiderWard() && !bDowned)
	{
		const FVector Center = GetOwner()->GetActorLocation() - FVector::UpVector * 105.f;
		DrawDebugCircle(GetWorld(), Center, 270.f, 48, FColor(88, 227, 205), false, -1.f, 0, 5.f,
			FVector::ForwardVector, FVector::RightVector, false);
	}
	CombatTime = FMath::Max(0.f, CombatTime - DeltaTime);
	FlightCooldown = FMath::Max(0.f, FlightCooldown - DeltaTime);
	if (Move()->IsSwimming())
	{
		WetTime = 25.f;
	}
	else
	{
		WetTime = FMath::Max(0.f, WetTime - DeltaTime * 0.25f);
	}

	if (!Current.Clip.IsNone())
	{
		TickAction(DeltaTime);
	}
	if (bDowned)
	{
		ACharacter* DownedDragon = Dragon();
		UCharacterMovementComponent* Movement = Move();
		DownedDragon->ConsumeMovementInputVector();
		const bool bWaitingForSupport = WaitForDownedSupport(*Movement);
		if (Movement->IsFalling())
		{
			// A streamed floor can disappear after a grounded defeat has already dismounted the rider.
			if (!DownedDragon->GetController() && !Movement->bRunPhysicsWithNoController)
			{
				Movement->bRunPhysicsWithNoController = true;
				bKeepFallingWithoutController = true;
			}
		}
		else
		{
			Movement->StopMovementImmediately();
		}
		DownTime += DeltaTime;
		if (DownTime >= ReviveTime && !bWaitingForSupport && !Movement->IsFalling())
		{
			Revive();
		}
	}
	else if (RecoveryRemaining > 0.f)
	{
		RecoveryRemaining = FMath::Max(0.f, RecoveryRemaining - DeltaTime);
	}
	else
	{
		TickInput(DeltaTime);
		TickAutomatic(DeltaTime);
	}
	ApplyLayers(DeltaTime);
	PrevSpeed = Move()->Velocity.Size2D();
	bHadInput = HasMoveInput();
}

void UScalebornDragonActionComponent::TickAction(float DeltaTime)
{
	ACharacter* D = Dragon();
	UCharacterMovementComponent* M = Move();
	UAnimInstance* Anim = D->GetMesh() ? D->GetMesh()->GetAnimInstance() : nullptr;
	Current.Time += DeltaTime;
	const bool bPlaying = Anim && Current.Montage.IsValid() && Anim->Montage_IsPlaying(Current.Montage.Get());
	if (!bPlaying)
	{
		// Finished on its own (chain on), or cut off by another clip in the slot (the flight code taking over).
		const bool bCompleted = Current.Time >= Current.Length - 0.35f;
		if (Current.Kind == EKind::Dead)
		{
			return;   // the held death pose is replayed below
		}
		Finish(bCompleted);
		return;
	}
	if (Current.MaxTime > 0.f && Current.Time >= Current.MaxTime)
	{
		StopAction(0.3f);
		return;
	}
	if (M->IsMovingOnGround() && BaseWalkSpeed > 0.f)
	{
		M->MaxWalkSpeed = BaseWalkSpeed * Current.MoveScale;
	}
	if (Current.bLoop && (Current.Kind == EKind::Stalk || Current.Kind == EKind::BackUp || Current.Kind == EKind::Strafe))
	{
		float Rate = Current.Rate;
		const bool bCorrectRate = UScalebornGroundMotion::IsDragonCorrectionEnabled();
		const bool bCalibrateSpeed = UScalebornGroundMotion::IsDragonSpeedCalibrationEnabled()
			&& (Current.Kind == EKind::Stalk || Current.Kind == EKind::BackUp);
		if (M->IsMovingOnGround() && (bCorrectRate || bCalibrateSpeed))
		{
			const auto* Sequence = Get(Current.Clip);
			auto* Ground = GetWorld()->GetSubsystem<UScalebornGroundMotion>();
			if (const auto* Clip = Sequence && Ground && !Sequence->HasRootMotion() ? Ground->FindClip(*Sequence) : nullptr)
			{
				const float AuthoredSpeed = Clip->AuthoredSpeed * D->GetMesh()->GetComponentScale().X;
				if (bCalibrateSpeed) M->MaxWalkSpeed = FMath::Min(M->MaxWalkSpeed, AuthoredSpeed * Current.Rate);
				if (bCorrectRate)
					Rate = UScalebornGroundMotion::CorrectRate(Current.Rate, Current.AppliedGroundRate,
						UScalebornGroundMotion::GroundSpeed(*D), AuthoredSpeed, DeltaTime);
			}
		}
		if (!FMath::IsNearlyEqual(Rate, Current.AppliedGroundRate, .001f))
		{
			Anim->Montage_SetPlayRate(Current.Montage.Get(), Rate);
			Current.AppliedGroundRate = Rate;
		}
	}
	TickHits();

	// Flame on for its window (fireball bursts, the sweep, the breath).
	if (Current.FlameFrom >= 0.f)
	{
		if (UScalebornFlightAnimComponent* F = Flight())
		{
			F->SetBreathFlame(Current.Time >= Current.FlameFrom && Current.Time <= Current.FlameTo);
		}
	}

	const float A = Current.Length > 0.f ? FMath::Clamp(Current.Time / Current.Length, 0.f, 1.f) : 1.f;
	const APlayerController* PC = ControllingPlayer();
	switch (Current.Kind)
	{
	case EKind::Fire:
	{
		// Start (jaws open, flame lights) -> loop while G is held -> end.
		const bool bHeld = PC && (PC->IsInputKeyDown(EKeys::G) || DragonPadDown(PC, EKeys::Gamepad_RightShoulder));
		UScalebornFlightAnimComponent* F = Flight();
		if (Current.Clip == TEXT("Fire_Start"))
		{
			if (F && Current.Time >= 0.45f / Current.Rate) F->SetBreathFlame(true);
			// Hand over before the clip's own blend-out starts (the montage stops counting as playing then).
			if (Current.Time >= Current.Length - 0.3f)
			{
				const int32 P = Current.Priority;
				Start(bHeld ? FName(TEXT("Fire_Loop")) : FName(TEXT("Fire_End")), EKind::Fire, P, 1.f, bHeld, 0.f, 0.1f);
				if (F && bHeld) F->SetBreathFlame(true);
			}
		}
		else if (Current.Clip == TEXT("Fire_Loop"))
		{
			if (F) F->SetBreathFlame(true);
			if (!bHeld)
			{
				Start(TEXT("Fire_End"), EKind::Fire, Current.Priority, 1.f, false, 0.f, 0.1f);
			}
		}
		else if (F)
		{
			F->SetBreathFlame(false);
		}
		CombatTime = CombatStanceTime;
		break;
	}
	case EKind::Charge:
		D->AddMovementInput(D->GetActorForwardVector(), 1.f);
		break;
	case EKind::Stalk:
		if (!PC || (!(PC->IsInputKeyDown(EKeys::LeftControl) || (Cast<AScalebornPlayerController>(PC) && Cast<AScalebornPlayerController>(PC)->IsDragonStalking()))) || PC->IsInputKeyDown(EKeys::S)) StopAction(0.2f);
		break;
	case EKind::BackUp:
		D->AddMovementInput(-D->GetActorForwardVector(), 1.f);
		if (!PC || !PC->IsInputKeyDown(EKeys::LeftControl) || !PC->IsInputKeyDown(EKeys::S)) StopAction(0.2f);
		break;
	case EKind::Shield:
		if (!PC || (!PC->IsInputKeyDown(EKeys::I) && !DragonPadDown(PC, EKeys::Gamepad_LeftTrigger))) StopAction(0.35f);
		break;
	case EKind::Turn:
	{
		// Turn the body as the clip turns (root motion is off): each clip is a quarter turn, eased; a 180 chains two.
		const float Quarter = FMath::Abs(Current.Param) > 100.f ? 90.f * FMath::Sign(Current.Param) : Current.Param;
		FRotator R = D->GetActorRotation();
		R.Yaw = Current.StartYaw + Quarter * SmoothDragonAction((A - 0.1f) / 0.75f);
		D->SetActorRotation(R);
		if (Current.Time >= Current.Length - 0.3f && FMath::Abs(Current.Param) > 100.f)
		{
			R.Yaw = Current.StartYaw + Quarter;
			D->SetActorRotation(R);
			// A 180: the second quarter turn.
			const float Rest = Current.Param - FMath::Sign(Current.Param) * 90.f;
			const FName Clip = Current.Clip;
			const int32 P = Current.Priority;
			if (Start(Clip, EKind::Turn, P, 1.4f))
			{
				Current.Param = Rest;
			}
		}
		break;
	}
	case EKind::Dodge:
		if (Current.Param != 0.f && Current.Time >= 0.12f)
		{
			const FVector Side = D->GetActorRightVector() * Current.Param;
			D->LaunchCharacter(Side * (DodgeDistance / 0.34f) + FVector(0, 0, 320.f), true, true);
			Current.Param = 0.f;
		}
		break;
	case EKind::Leap:
		if (Current.Param != 0.f && Current.Time >= 0.55f)
		{
			D->LaunchCharacter(D->GetActorForwardVector() * LeapSpeed + FVector(0, 0, 260.f), true, true);
			Current.Param = 0.f;
		}
		break;
	case EKind::Pounce:
		if (Current.Param != 0.f && Current.Time >= 0.3f)
		{
			D->LaunchCharacter(D->GetActorForwardVector() * 950.f + FVector(0, 0, 200.f), true, true);
			Current.Param = 0.f;
		}
		break;
	case EKind::Climb:
	{
		// Rise up the face (first half), then over the lip onto the top.
		const float Up = SmoothDragonAction(A / 0.5f);
		const float Over = SmoothDragonAction((A - 0.4f) / 0.45f);
		FVector P = Current.From;
		P.Z = FMath::Lerp(Current.From.Z, Current.To.Z, Up);
		P.X = FMath::Lerp(Current.From.X, Current.To.X, Over);
		P.Y = FMath::Lerp(Current.From.Y, Current.To.Y, Over);
		D->SetActorLocation(P, false);
		M->Velocity = FVector::ZeroVector;
		break;
	}
	case EKind::SnapTurn:
	{
		// A 90 degree heading change in 0.6 s: velocity, body and camera all swing round together.
		const float Step = Current.Param * (SmoothDragonAction(FMath::Min(Current.Time / 0.6f, 1.f)) - SmoothDragonAction(FMath::Min((Current.Time - DeltaTime) / 0.6f, 1.f)));
		if (Step != 0.f)
		{
			const FQuat Q(FVector::UpVector, FMath::DegreesToRadians(Step));
			M->Velocity = Q.RotateVector(M->Velocity);
			D->SetActorRotation(Q * D->GetActorQuat());
			if (APlayerController* Ctrl = Cast<APlayerController>(D->GetController()))
			{
				FRotator C = Ctrl->GetControlRotation();
				C.Yaw += Step;
				Ctrl->SetControlRotation(C);
			}
		}
		break;
	}
	case EKind::Evade:
		if (Current.Param != 0.f)
		{
			M->Velocity += D->GetActorRightVector() * Current.Param * 1400.f;
			Current.Param = 0.f;
		}
		break;
	case EKind::Dead:
		if (M->IsMovingOnGround() && Current.Clip == TEXT("Fly_Death"))
		{
			// Fell out of the sky: lie in the death pose once on the ground.
			UAnimSequence* Death = Get(TEXT("Death"));
			if (Death && Anim)
			{
				Current.Montage = Anim->PlaySlotAnimationAsDynamicMontage(Death, DragonActionSlot, 0.3f, 0.3f, 0.0001f, 1, -1.f, Death->GetPlayLength() - 0.05f);
				Current.Clip = TEXT("Death");
			}
		}
		break;
	default:
		break;
	}
}

void UScalebornDragonActionComponent::TickHits()
{
	ACharacter* D = Dragon();
	const bool bBite = Current.Clip == TEXT("Bite_Fast") || Current.Clip == TEXT("Bite_Heavy")
		|| Current.Clip == TEXT("Bite_Combo") || Current.Clip == TEXT("Swoop_Bite");
	const TSubclassOf<UDamageType> DamageType = bBite ? UScalebornBiteDamage::StaticClass() : UDamageType::StaticClass();
	for (FHit& Hit : Current.Hits)
	{
		if (Hit.bDone || Current.Time < Hit.Time * Current.Length)
		{
			continue;
		}
		Hit.bDone = true;
		const float Half = D->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		const FVector AttackRoot = D->GetActorLocation() - FVector(0, 0, Half * 0.3f);
		const FVector Centre = AttackRoot + D->GetActorForwardVector() * Hit.Reach;
		const FName Limb = bBite ? FName(TEXT("DEF-tongue_01")) : Hit.Reach < 0.f ? FName(TEXT("DEF-tail_03")) : NAME_None;
		TArray<FOverlapResult> Overlaps;
		FCollisionQueryParams Query(SCENE_QUERY_STAT(ScalebornDragonMelee), false, D);
		TArray<AActor*> Riding;
		D->GetAttachedActors(Riding, true, true);
		Query.AddIgnoredActors(Riding);
		FCollisionObjectQueryParams Objects;
		Objects.AddObjectTypesToQuery(ECC_Pawn);
		Objects.AddObjectTypesToQuery(ECC_PhysicsBody);
		Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
		GetWorld()->OverlapMultiByObjectType(Overlaps, Centre, FQuat::Identity, Objects, FCollisionShape::MakeSphere(Hit.Radius), Query);
#if !UE_BUILD_SHIPPING
		if (DragonMeleeTrace.GetValueOnGameThread())
		{
			UE_LOG(LogTemp, Display, TEXT("SCALEBORN_DRAGON_MELEE_WINDOW clip=%s phase=%.2f center={%s} radius=%.1f components=%d"),
				*Current.Clip.ToString(), Hit.Time, *Centre.ToCompactString(), Hit.Radius, Overlaps.Num());
		}
#endif
		TSet<AActor*> Struck;
		for (const FOverlapResult& O : Overlaps)
		{
			AActor* Victim = O.GetActor();
			UPrimitiveComponent* Part = O.GetComponent();
			if (!Victim || Struck.Contains(Victim) || Victim == D)
			{
				continue;
			}
			if (const auto* Boss = Cast<AScalebornWorldBoss>(Victim); Boss && !Boss->AcceptsHitComponent(Part)) continue;
			const FDragonMeleePermissions Permissions = DragonMeleePermissions(*Victim, Part);
			if (!Permissions.bDamage && !Permissions.bLaunch && !Permissions.bImpulse) continue;
			FVector Contact = Part ? Part->Bounds.Origin : Victim->GetActorLocation();
			FVector Closest;
			if (Part && Part->GetClosestPointOnCollision(Centre, Closest) > 0.f) Contact = Closest;
			FCollisionQueryParams CoverQuery = Query;
			CoverQuery.AddIgnoredActor(Victim);
			const auto* Mesh = D->GetMesh();
			const FVector Origin = !Limb.IsNone() && Mesh && Mesh->DoesSocketExist(Limb)
				? Mesh->GetSocketLocation(Limb) : AttackRoot;
			const bool bCovered = (!Origin.Equals(AttackRoot) && GetWorld()->LineTraceTestByChannel(AttackRoot, Origin, ECC_Pawn, CoverQuery))
				|| GetWorld()->LineTraceTestByChannel(Origin, Contact, ECC_Pawn, CoverQuery);
#if !UE_BUILD_SHIPPING
			if (DragonMeleeTrace.GetValueOnGameThread())
			{
				FHitResult RootHit, LimbHit, DirectHit;
				GetWorld()->LineTraceSingleByChannel(RootHit, AttackRoot, Origin, ECC_Pawn, CoverQuery);
				GetWorld()->LineTraceSingleByChannel(LimbHit, Origin, Contact, ECC_Pawn, CoverQuery);
				GetWorld()->LineTraceSingleByChannel(DirectHit, AttackRoot, Contact, ECC_Pawn, CoverQuery);
				UE_LOG(LogTemp, Display, TEXT("SCALEBORN_DRAGON_MELEE_TRACE clip=%s target=%s covered=%d root={%s} limb={%s} contact={%s} root_segment=%s limb_segment=%s direct=%s"),
					*Current.Clip.ToString(), *Victim->GetPathName(), bCovered, *AttackRoot.ToCompactString(),
					*Origin.ToCompactString(), *Contact.ToCompactString(), *GetPathNameSafe(RootHit.GetComponent()),
					*GetPathNameSafe(LimbHit.GetComponent()), *GetPathNameSafe(DirectHit.GetComponent()));
			}
#endif
			if (bCovered)
				continue;
			Struck.Add(Victim);
			if (Permissions.bDamage) UGameplayStatics::ApplyDamage(Victim, Hit.Damage, D->GetController(), D, DamageType);
			if (Hit.Push > 0.f && IsValid(Victim))
			{
				const FVector Dir = (Victim->GetActorLocation() - D->GetActorLocation()).GetSafeNormal2D();
				const FVector Impulse = Dir * Hit.Push + FVector(0, 0, Hit.Push * 0.35f);
				if (Permissions.bLaunch)
				{
					CastChecked<ACharacter>(Victim)->LaunchCharacter(Impulse, true, true);
				}
				else if (Permissions.bImpulse && IsValid(Part) && Part->IsSimulatingPhysics())
				{
					Part->AddImpulse(Impulse, NAME_None, true);
				}
			}
		}
		CombatTime = CombatStanceTime;
	}
}

// ------------------------------------------------------------------------------------------------ input

bool UScalebornDragonActionComponent::HasMoveInput() const
{
	const UCharacterMovementComponent* M = Move();
	return M && M->GetLastInputVector().SizeSquared() > 0.01f;
}

float UScalebornDragonActionComponent::InputSide(const APlayerController& PC) const
{
	if (PC.IsInputKeyDown(EKeys::D)) return 1.f;
	if (PC.IsInputKeyDown(EKeys::A)) return -1.f;
	const float X = PC.GetInputAnalogKeyState(EKeys::Gamepad_LeftX);
	return FMath::Abs(X) > 0.3f ? FMath::Sign(X) : 0.f;
}

void UScalebornDragonActionComponent::TickInput(float DeltaTime)
{
	const APlayerController* PC = ControllingPlayer();
	UScalebornFlightAnimComponent* F = Flight();
	if (!PC)
	{
		if (F) F->SetFlightInputModifiers(false, false);
		SetStrafe(false);
		return;
	}
	const UCharacterMovementComponent* M = Move();
	if (M->IsFlying())
	{
		SetStrafe(false);
		TickAirInput(*PC, DeltaTime);
	}
	else
	{
		if (F) F->SetFlightInputModifiers(false, false);
		if (M->IsMovingOnGround())
		{
			TickGroundInput(*PC, DeltaTime);
		}
	}
}

void UScalebornDragonActionComponent::TickGroundInput(const APlayerController& PC, float DeltaTime)
{
	ACharacter* D = Dragon();
	auto Pressed = [&PC](const FKey& K) { return PC.WasInputKeyJustPressed(K) || DragonControlPressed(PC, K); };
	auto Down = [&PC](const FKey& K) { return PC.IsInputKeyDown(K); };
	auto Melee = [this](FName Clip, int32 P, std::initializer_list<FHit> Hits) -> bool
	{
		if (!CanAct(P) || !Start(Clip, EKind::Melee, P))
		{
			return false;
		}
		Current.Hits = Hits;
		CombatTime = CombatStanceTime;
		return true;
	};

	// Any deliberate key wakes a sleeping dragon.
	if (Current.Kind == EKind::Sleep && (HasMoveInput() || Pressed(EKeys::M) || Pressed(EKeys::SpaceBar) || DragonPadDown(&PC, EKeys::Gamepad_FaceButton_Bottom, true)))
	{
		Start(TEXT("Get_Up"), EKind::Plain, 2);
		return;
	}

	// Strafing while the rider draws her bow: face where the camera looks, step sideways / back.
	const AScalebornPlayerController* SPC = Cast<AScalebornPlayerController>(&PC);
	SetStrafe(SPC && SPC->IsRiderAimingBow());

	// --- bite: tap = fast bite, tap again while it plays = combo, hold = heavy bite
	if (Pressed(EKeys::Z))
	{
		BiteHeld = 0.f;
		bBitePending = true;
		if (Current.Clip == TEXT("Bite_Fast") && Current.Time < 0.8f)
		{
			bBitePending = false;
			const int32 P = Current.Priority + 1;
			if (Start(TEXT("Bite_Combo"), EKind::Melee, P))
			{
				Current.Hits = { { 0.22f, 30.f, 420.f, 220.f }, { 0.45f, 30.f, 420.f, 220.f }, { 0.68f, 40.f, 450.f, 240.f } };
				CombatTime = CombatStanceTime;
			}
		}
	}
	if (bBitePending)
	{
		BiteHeld += DeltaTime;
		const bool bHoldingBite = Down(EKeys::Z) || DragonPadDown(&PC, EKeys::Gamepad_RightTrigger);
		if (bHoldingBite && BiteHeld >= 0.32f)
		{
			bBitePending = false;
			Melee(TEXT("Bite_Heavy"), 1, { { 0.42f, 75.f, 460.f, 250.f, 300.f } });
		}
		else if (!bHoldingBite)
		{
			bBitePending = false;
			Melee(TEXT("Bite_Fast"), 1, { { 0.4f, 30.f, 420.f, 220.f } });
		}
	}

	if (Pressed(EKeys::J))
	{
		bClawLeft = !bClawLeft;
		Melee(bClawLeft ? FName(TEXT("Claw_Swipe_L")) : FName(TEXT("Claw_Swipe_R")), 1, { { 0.42f, 40.f, 330.f, 260.f, 250.f } });
	}
	if (Pressed(EKeys::K)) Melee(TEXT("Tail_Whip"), 1, { { 0.45f, 50.f, -520.f, 330.f, 650.f } });
	if (Pressed(EKeys::LeftBracket)) Melee(TEXT("Stomp"), 1, { { 0.47f, 45.f, 150.f, 480.f, 400.f } });
	if (Pressed(EKeys::RightBracket)) Melee(TEXT("Wing_Buffet"), 1, { { 0.4f, 15.f, 380.f, 620.f, 1100.f } });
	if (Pressed(EKeys::P) && CanAct(1) && Start(TEXT("Pounce_Pin"), EKind::Pounce, 1))
	{
		Current.Param = 1.f;
		Current.Hits = { { 0.3f, 90.f, 420.f, 260.f, 0.f } };
		CombatTime = CombatStanceTime;
	}
	if (Pressed(EKeys::L) && CanAct(1) && Start(TEXT("Leap"), EKind::Leap, 1))
	{
		Current.Param = 1.f;
	}
	if (Pressed(EKeys::O) && CanAct(1))
	{
		const float Side = InputSide(PC) != 0.f ? InputSide(PC) : -1.f;
		if (Start(Side > 0.f ? FName(TEXT("Dodge_R")) : FName(TEXT("Dodge_L")), EKind::Dodge, 1))
		{
			Current.Param = Side;
		}
	}

	// --- fire: G holds the breath, Shift+G sweeps it; N spits a fireball (a short burst)
	if (Pressed(EKeys::G) && CanAct(1))
	{
		if (Down(EKeys::LeftShift))
		{
			if (Start(TEXT("Fire_Sweep"), EKind::FireSweep, 1))
			{
				Current.FlameFrom = 0.9f; Current.FlameTo = Current.Length - 0.7f;
				CombatTime = CombatStanceTime;
			}
		}
		else
		{
			Start(TEXT("Fire_Start"), EKind::Fire, 1);
		}
	}
	if (Pressed(EKeys::N) && CanAct(1) && Start(TEXT("Fireball"), EKind::Fireball, 1))
	{
		Current.FlameFrom = Current.Length * 0.42f; Current.FlameTo = Current.Length * 0.58f;
		CombatTime = CombatStanceTime;
	}

	// --- roar: tap = roar, hold = rage roar; U taunts
	if (Pressed(EKeys::Y)) { RoarHeld = 0.f; bRoarPending = true; }
	if (bRoarPending)
	{
		RoarHeld += DeltaTime;
		if (Down(EKeys::Y) && RoarHeld >= 0.5f) { bRoarPending = false; if (CanAct(1)) Start(TEXT("Roar_Rage"), EKind::Plain, 1); }
		else if (!Down(EKeys::Y)) { bRoarPending = false; if (CanAct(1)) Start(TEXT("Roar"), EKind::Plain, 1); }
	}
	if (Pressed(EKeys::U) && CanAct(1)) Start(TEXT("Taunt"), EKind::Plain, 1);

	// --- held stances
	if (Pressed(EKeys::I) && CanAct(1)) Start(TEXT("Wing_Shield"), EKind::Shield, 1, 1.f, true);
	// Left Ctrl: stalk low and slow; Left Ctrl + S: back away still facing forward.
	const bool bCrouchKey = Down(EKeys::LeftControl) || (SPC && SPC->IsDragonStalking());
	const bool bBackKey = bCrouchKey && Down(EKeys::S);
	if (bCrouchKey && !bBackKey && CanAct(1) && Current.Kind != EKind::Stalk && Start(TEXT("Stalk"), EKind::Stalk, 1, 1.f, true))
	{
		Current.MoveScale = StalkSpeedScale;
	}
	if (bBackKey && !bStrafing && (CanAct(1) || Current.Kind == EKind::Stalk) && Current.Kind != EKind::BackUp
		&& Start(TEXT("Walk_Back"), EKind::BackUp, 1, 1.f, true))
	{
		Current.MoveScale = BackUpSpeedScale;
		bSavedOrient = Move()->bOrientRotationToMovement;
		Move()->bOrientRotationToMovement = false;
	}
	if (Pressed(EKeys::LeftShift) && HasMoveInput() && CanAct(1) && Start(TEXT("Charge"), EKind::Charge, 1))
	{
		Current.MoveScale = ChargeSpeedScale;
		Current.Hits = { { 0.55f, 60.f, 380.f, 280.f, 800.f } };
		CombatTime = CombatStanceTime;
	}

	// --- moments with the rider and personality
	if (Pressed(EKeys::M) && CanAct(1) && Start(TEXT("Lie_Down"), EKind::Sleep, 1))
	{
		Current.Then = TEXT("Rest_WithRider"); Current.ThenKind = EKind::Sleep; Current.bThenLoop = true;
	}
	if (Pressed(EKeys::Comma) && CanAct(1)) Start(TEXT("Bow"), EKind::Plain, 1);
	if (Pressed(EKeys::Period) && CanAct(1) && Start(TEXT("Nuzzle"), EKind::Plain, 1) && FMath::FRand() < 0.5f)
	{
		Current.Then = TEXT("Happy");
	}
	if (Pressed(EKeys::Slash) && CanAct(1)) Start(TEXT("Happy"), EKind::Plain, 1);
	if (Pressed(EKeys::Apostrophe) && CanAct(1)) Start(WaterAhead() ? FName(TEXT("Drink")) : FName(TEXT("Eat")), EKind::Plain, 1);
}

void UScalebornDragonActionComponent::TickAirInput(const APlayerController& PC, float DeltaTime)
{
	ACharacter* D = Dragon();
	UCharacterMovementComponent* M = Move();
	UScalebornFlightAnimComponent* F = Flight();
	auto Pressed = [&PC](const FKey& K) { return PC.WasInputKeyJustPressed(K) || DragonControlPressed(PC, K); };
	const float Speed = M->Velocity.Size();
	const bool bFast = F && Speed > F->FlySpeed + 150.f;

	// Boost and air brake: held keys the flight code turns into speed and wing-beat clips.
	const bool bBoost = PC.IsInputKeyDown(EKeys::LeftShift) || DragonPadDown(&PC, EKeys::Gamepad_LeftThumbstick, true);
	const bool bBrake = PC.IsInputKeyDown(EKeys::Tab) || DragonPadDown(&PC, EKeys::Gamepad_LeftTrigger);
	if (F) F->SetFlightInputModifiers(bBoost, bBrake && !bBoost);
	if (Pressed(EKeys::LeftShift) && F && Speed < F->FlySpeed + 200.f && CanAct(1))
	{
		Start(TEXT("Fly_Fast_Start"), EKind::FastStart, 1);
	}

	// Double-tap A / D: a snap turn that way.
	const float Now = Clock;
	for (int32 Side : { -1, 1 })
	{
		const FKey& Key = Side < 0 ? EKeys::A : EKeys::D;
		float& Last = Side < 0 ? LastTapA : LastTapD;
		if (Pressed(Key))
		{
			if (Now - Last < 0.3f && bFast && CanAct(1) && Start(Side < 0 ? FName(TEXT("Fly_SnapTurn_L")) : FName(TEXT("Fly_SnapTurn_R")), EKind::SnapTurn, 1))
			{
				Current.Param = 90.f * Side;
			}
			Last = Now;
		}
	}
	if (Pressed(EKeys::O) && CanAct(1))
	{
		const float Side = InputSide(PC) != 0.f ? InputSide(PC) : -1.f;
		if (Start(Side > 0.f ? FName(TEXT("Fly_Evade_R")) : FName(TEXT("Fly_Evade_L")), EKind::Evade, 1))
		{
			Current.Param = Side;
		}
	}
	if (Pressed(EKeys::Z) && CanAct(1))
	{
		if (bFast ? Start(TEXT("Swoop_Bite"), EKind::Melee, 1) : Start(TEXT("Hover_Claw"), EKind::Melee, 1))
		{
			Current.Hits = { { bFast ? 0.45f : 0.4f, bFast ? 60.f : 45.f, 430.f, 280.f, 300.f } };
			CombatTime = CombatStanceTime;
		}
	}
	if (Pressed(EKeys::J) && CanAct(1) && Start(TEXT("Hover_Claw"), EKind::Melee, 1))
	{
		Current.Hits = { { 0.4f, 45.f, 400.f, 280.f, 300.f } };
		CombatTime = CombatStanceTime;
	}
	if (Pressed(EKeys::N) && CanAct(1) && Start(TEXT("Hover_Fireball"), EKind::Fireball, 1))
	{
		Current.FlameFrom = Current.Length * 0.45f; Current.FlameTo = Current.Length * 0.6f;
		CombatTime = CombatStanceTime;
	}
	if (Pressed(EKeys::Y) && CanAct(1)) Start(TEXT("Hover_Roar"), EKind::Flight, 1);
}

void UScalebornDragonActionComponent::SetStrafe(bool bOn)
{
	UCharacterMovementComponent* M = Move();
	ACharacter* D = Dragon();
	if (bOn != bStrafing)
	{
		bStrafing = bOn;
		if (bOn)
		{
			bSavedOrient = M->bOrientRotationToMovement;
			bSavedDesired = M->bUseControllerDesiredRotation;
			M->bOrientRotationToMovement = false;
			M->bUseControllerDesiredRotation = true;
		}
		else
		{
			M->bOrientRotationToMovement = bSavedOrient;
			M->bUseControllerDesiredRotation = bSavedDesired;
			if (Current.Kind == EKind::Strafe) StopAction();
		}
	}
	// Which strafe clip: sideways steps with the body turned into them, or backing up.
	float WantYaw = 0.f;
	if (bStrafing && M->IsMovingOnGround())
	{
		const FVector Local = D->GetActorTransform().InverseTransformVectorNoScale(M->GetLastInputVector());
		FName Want;
		if (FMath::Abs(Local.Y) > 0.5f && FMath::Abs(Local.Y) > FMath::Abs(Local.X))
		{
			Want = Local.Y > 0.f ? TEXT("Strafe_R") : TEXT("Strafe_L");
			WantYaw = StrafeBodyYaw * FMath::Sign(Local.Y);
		}
		else if (Local.X < -0.5f)
		{
			Want = TEXT("Walk_Back");
		}
		if (!Want.IsNone() && Current.Clip != Want && (Current.Clip.IsNone() || Current.Kind == EKind::Strafe || Current.Priority == 0))
		{
			if (Start(Want, EKind::Strafe, 0, 1.f, true, 0.f, 0.2f)) Current.MoveScale = 0.6f;
		}
		else if (Want.IsNone() && Current.Kind == EKind::Strafe)
		{
			StopAction(0.2f);
		}
	}
	StrafeYawNow = FMath::FInterpTo(StrafeYawNow, WantYaw, GetWorld()->GetDeltaSeconds(), 6.f);
	if (M->IsMovingOnGround() && (bStrafing || FMath::Abs(StrafeYawNow) > 0.05f))
	{
		D->GetMesh()->SetRelativeRotation(FQuat(FVector::UpVector, FMath::DegreesToRadians(StrafeYawNow)) * MeshBaseRotation);
	}
}

// ------------------------------------------------------------------------------------------------ automatic

void UScalebornDragonActionComponent::TickAutomatic(float DeltaTime)
{
	ACharacter* D = Dragon();
	UCharacterMovementComponent* M = Move();
	UScalebornFlightAnimComponent* F = Flight();
	const bool bInput = HasMoveInput();
	const bool bPossessed = ControllingPlayer() != nullptr;
	if (F && F->IsTraversalAnimationPlaying())
	{
		return;
	}

	// Low-priority clips give way: an idle fidget to any movement, a start to letting go, a stop to pressing again.
	if (Current.Priority == 0 && !Current.Clip.IsNone())
	{
		const bool bStartClip = Current.Clip == TEXT("Walk_Start") || Current.Clip == TEXT("Run_Start");
		if ((Current.Kind == EKind::Idle && bInput) || (bStartClip && !bInput)
			|| (Current.Kind == EKind::Locomotion && !bStartClip && bInput)
			|| (Current.Kind == EKind::Flight && (!M->IsFlying() || (F && F->IsDiving()))))
		{
			StopAction(0.25f);
		}
	}

	if (M->IsFlying())
	{
		IdleTime = 0.f;
		// Fly <-> hover: the pack's transition beats when the speed crosses the hover threshold.
		if (F && !F->IsDiving() && !F->GetHeldActor() && FlightCooldown <= 0.f && Current.Clip.IsNone() && !F->IsBreathingFire())
		{
			const float Speed = M->Velocity.Size();
			if (bWasFast && Speed < F->FlySpeed - 60.f)
			{
				if (Start(TEXT("Fly_To_Hover"), EKind::Flight, 0, 1.6f)) Current.MaxTime = 1.0f;
				FlightCooldown = 4.f;
			}
			else if (!bWasFast && Speed > F->FlySpeed + 300.f)
			{
				if (Start(TEXT("Hover_To_Fly"), EKind::Flight, 0, 1.6f)) Current.MaxTime = 1.0f;
				FlightCooldown = 4.f;
			}
		}
		if (F)
		{
			bWasFast = M->Velocity.Size() > F->FlySpeed;
		}
		return;
	}
	if (!M->IsMovingOnGround())
	{
		return;
	}

	TickLocomotionClips(DeltaTime);

	// Walking into a low ledge: climb it.
	if (bInput && Current.Clip.IsNone() && M->Velocity.Size2D() > 80.f && TryClimb())
	{
		return;
	}

	// Turning on the spot toward the camera when it has swung round and the dragon stands still.
	if (bPossessed && !bInput && !bStrafing && Current.Clip.IsNone() && M->Velocity.Size2D() < 20.f)
	{
		const float Delta = FMath::FindDeltaAngleDegrees(D->GetActorRotation().Yaw, D->GetControlRotation().Yaw);
		TurnWantTime = FMath::Abs(Delta) > 80.f ? TurnWantTime + DeltaTime : 0.f;
		if (TurnWantTime > 0.6f)
		{
			TurnWantTime = 0.f;
			const float Turn = FMath::Abs(Delta) > 150.f ? 180.f * FMath::Sign(Delta) : 90.f * FMath::Sign(Delta);
			if (Start(Delta > 0.f ? FName(TEXT("Turn_R90")) : FName(TEXT("Turn_L90")), EKind::Turn, 0, 1.4f))
			{
				Current.Param = Turn;
			}
			return;
		}
	}

	// Standing idle: shake off water, then fidgets (or the fighting stance), then lie down and sleep.
	const bool bStill = !bInput && M->Velocity.Size2D() < 10.f;
	if (!bStill || (!Current.Clip.IsNone() && Current.Kind != EKind::Idle))
	{
		IdleTime = 0.f;
		return;
	}
	IdleTime += DeltaTime;
	if (!Current.Clip.IsNone())
	{
		return;   // a fidget is playing
	}
	if (WetTime > 0.f && IdleTime > 0.8f)
	{
		WetTime = 0.f;
		Start(TEXT("Shake_Off"), EKind::Idle, 0);
		return;
	}
	if (CombatTime > 0.f)
	{
		Start(TEXT("Idle_Aggressive"), EKind::Idle, 0, 1.f, true);
		return;
	}
	if (AtDropEdge() && IdleTime > 1.5f)
	{
		Start(TEXT("Perch"), EKind::Idle, 0, 1.f, true);
		return;
	}
	if (IdleTime >= SleepDelay)
	{
		if (Start(TEXT("Lie_Down"), EKind::Sleep, 0))
		{
			Current.Then = bPossessed ? FName(TEXT("Rest_WithRider")) : FName(TEXT("Sleep"));
			Current.ThenKind = EKind::Sleep;
			Current.bThenLoop = true;
		}
		return;
	}
	if (IdleTime >= NextFidget)
	{
		static const FName Fidgets[] = { TEXT("Idle_Breathe"), TEXT("Idle_LookAround"), TEXT("Idle_Sniff"), TEXT("Idle_WingStretch"),
		                                 TEXT("Scratch"), TEXT("Yawn"), TEXT("Idle_LookAround"), TEXT("Happy") };
		const int32 Pick = FMath::RandRange(0, UE_ARRAY_COUNT(Fidgets) - (bPossessed ? 1 : 2));
		Start(Fidgets[Pick], EKind::Idle, 0);
		NextFidget = IdleTime + FMath::FRandRange(FidgetDelay.X, FidgetDelay.Y);
	}
}

void UScalebornDragonActionComponent::TickLocomotionClips(float DeltaTime)
{
	// Starts and stops over the blend space: only when nothing else plays, cut short so the locomotion takes over.
	const UCharacterMovementComponent* M = Move();
	if (!Current.Clip.IsNone() || bStrafing || !ControllingPlayer())
	{
		return;
	}
	const bool bInput = HasMoveInput();
	const float Speed = M->Velocity.Size2D();
	if (bInput && !bHadInput && PrevSpeed < 30.f)
	{
		const bool bRun = ControllingPlayer()->IsInputKeyDown(EKeys::LeftShift);
		if (Start(bRun ? FName(TEXT("Run_Start")) : FName(TEXT("Walk_Start")), EKind::Locomotion, 0, 1.5f, false, 0.f, 0.15f))
		{
			Current.MaxTime = 0.75f;
			Current.MoveScale = 1.f;
		}
	}
	else if (!bInput && bHadInput && Speed > 220.f)
	{
		const bool bRun = BaseWalkSpeed > 0.f && Speed > BaseWalkSpeed * 0.65f;
		if (Start(bRun ? FName(TEXT("Run_Stop")) : FName(TEXT("Walk_Stop")), EKind::Locomotion, 0, 1.4f, false, 0.f, 0.15f))
		{
			Current.MaxTime = bRun ? 1.1f : 1.3f;
			Current.MoveScale = 1.f;
		}
	}
}

bool UScalebornDragonActionComponent::TryClimb()
{
	ACharacter* D = Dragon();
	const UCapsuleComponent* Cap = D->GetCapsuleComponent();
	const float R = Cap->GetScaledCapsuleRadius();
	const float H = Cap->GetScaledCapsuleHalfHeight();
	const FVector Loc = D->GetActorLocation();
	const FVector Fwd = D->GetActorForwardVector();
	const float FeetZ = Loc.Z - H;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(ScalebornDragonClimb), false, D);
	TArray<AActor*> Riding;
	D->GetAttachedActors(Riding, true, true);
	Q.AddIgnoredActors(Riding);

	// A wall just ahead at knee height...
	FHitResult Wall;
	const FVector Knee(Loc.X, Loc.Y, FeetZ + 60.f);
	if (!GetWorld()->LineTraceSingleByChannel(Wall, Knee, Knee + Fwd * (R + 160.f), ECC_Visibility, Q) || Wall.ImpactNormal.Z > 0.6f)
	{
		return false;
	}
	// ...with a walkable top within reach, and room for the body up there.
	FHitResult Top;
	const FVector Probe = Wall.ImpactPoint + Fwd * (R * 0.8f);
	if (!GetWorld()->LineTraceSingleByChannel(Top, FVector(Probe.X, Probe.Y, FeetZ + ClimbMaxHeight + 60.f), FVector(Probe.X, Probe.Y, FeetZ + 20.f), ECC_Visibility, Q)
		|| Top.ImpactNormal.Z < 0.7f)
	{
		return false;
	}
	const float Height = Top.ImpactPoint.Z - FeetZ;
	if (Height < ClimbMinHeight || Height > ClimbMaxHeight)
	{
		return false;
	}
	const FVector Dest(Probe.X, Probe.Y, Top.ImpactPoint.Z + H + 4.f);
	if (GetWorld()->OverlapAnyTestByChannel(Dest, FQuat::Identity, ECC_Pawn, Cap->GetCollisionShape(-2.f), Q))
	{
		return false;
	}
	if (!Start(TEXT("Climb_Up"), EKind::Climb, 1))
	{
		return false;
	}
	Current.From = Loc;
	Current.To = Dest;
	Move()->SetMovementMode(MOVE_Flying);
	Move()->Velocity = FVector::ZeroVector;
	return true;
}

bool UScalebornDragonActionComponent::YieldPassiveAction()
{
	if (bDowned || (OwnsSlot() && (Current.Priority > 0 || Current.Kind == EKind::Sleep)))
	{
		return false;
	}
	StopAction(0.12f);
	return true;
}

bool UScalebornDragonActionComponent::AtDropEdge() const
{
	const ACharacter* D = Dragon();
	const float R = D->GetCapsuleComponent()->GetScaledCapsuleRadius();
	const float FeetZ = D->GetActorLocation().Z - D->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const FVector Ahead = D->GetActorLocation() + D->GetActorForwardVector() * (R + 220.f);
	FHitResult Hit;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(ScalebornDragonEdge), false, D);
	const bool bGround = GetWorld()->LineTraceSingleByChannel(Hit, FVector(Ahead.X, Ahead.Y, FeetZ + 100.f),
		FVector(Ahead.X, Ahead.Y, FeetZ - PerchDropDepth - 50.f), ECC_Visibility, Q);
	return !bGround || Hit.ImpactPoint.Z < FeetZ - PerchDropDepth;
}

bool UScalebornDragonActionComponent::WaterAhead() const
{
	const ACharacter* D = Dragon();
	const float R = D->GetCapsuleComponent()->GetScaledCapsuleRadius();
	const float FeetZ = D->GetActorLocation().Z - D->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	FVector Ahead = D->GetActorLocation() + D->GetActorForwardVector() * (R + 300.f);
	Ahead.Z = FeetZ;
	float SurfaceZ = 0.f;
	const auto* Anim = Flight();
	return ScalebornWater::SurfaceBelow(*GetWorld(), Ahead, SurfaceZ,
		Anim ? Anim->SurfaceBelowVolumeTop : ScalebornWater::DefaultSurfaceOffset, 250.0, 70.0);
}

// ------------------------------------------------------------------------------------------------ layers

void UScalebornDragonActionComponent::ApplyLayers(float DeltaTime)
{
	UScalebornDragonAnimInstance* L = Layers();
	if (!L)
	{
		return;
	}
	const ACharacter* D = Dragon();
	const UCharacterMovementComponent* M = Move();
	const UScalebornFlightAnimComponent* F = Flight();
	const float Speed = M->Velocity.Size();

	// Breathing: full when standing, lighter on the move, a touch in flight (the wing beats move the chest anyway).
	float Breathe = M->IsFlying() ? 0.3f : (Speed < 50.f ? 1.f : 0.5f);
	if (bDowned || Current.Kind == EKind::Sleep) Breathe = 1.4f;
	L->BreatheAlpha = FMath::FInterpTo(L->BreatheAlpha, Breathe, DeltaTime, 3.f);

	// Wing fold: drawn in toward the back as it flies faster than its normal top speed.
	float Fold = 0.f;
	if (M->IsFlying() && F && !F->IsDiving() && Current.Clip.IsNone())
	{
		Fold = FMath::Clamp((Speed - F->FastSpeed) / 2600.f, 0.f, 0.55f);
	}
	L->WingFoldAlpha = FMath::FInterpTo(L->WingFoldAlpha, Fold, DeltaTime, 4.f);

	// Head aim: toward where the camera looks while breathing fire or while the rider aims; a gentle look otherwise
	// when standing (so it watches what the player looks at); off while a clip has its own head motion.
	const APlayerController* PC = ControllingPlayer();
	float WantAlpha = 0.f;
	float WantYaw = 0.f, WantPitch = 0.f;
	if (PC)
	{
		const FRotator Ctrl = PC->GetControlRotation();
		WantYaw = FMath::Clamp(FMath::FindDeltaAngleDegrees(D->GetActorRotation().Yaw, Ctrl.Yaw), -75.f, 75.f);
		WantPitch = FMath::Clamp(FRotator::NormalizeAxis(Ctrl.Pitch) + 8.f, -35.f, 30.f);
		const AScalebornPlayerController* SPC = Cast<AScalebornPlayerController>(PC);
		const bool bAiming = SPC && SPC->IsRiderAimingBow();
		const bool bFire = Current.Kind == EKind::Fire || Current.Kind == EKind::FireSweep || (F && F->IsBreathingFire());
		if (bFire || bAiming)
		{
			WantAlpha = 1.f;
		}
		else if (Current.Clip.IsNone() && M->IsMovingOnGround() && Speed < 60.f)
		{
			WantAlpha = 0.45f;
		}
	}
	LookAlpha = FMath::FInterpTo(LookAlpha, WantAlpha, DeltaTime, 3.f);
	LookYaw = FMath::FInterpTo(LookYaw, WantYaw, DeltaTime, 4.f);
	LookPitch = FMath::FInterpTo(LookPitch, WantPitch, DeltaTime, 4.f);
	L->LookAlpha = LookAlpha;
	L->LookYaw = LookYaw;
	L->LookPitch = LookPitch;
}

// ------------------------------------------------------------------------------------------------ health

void UScalebornDragonActionComponent::OnDamaged(AActor* DamagedActor, float Damage, const UDamageType* DamageType, AController* InstigatedBy, AActor* DamageCauser)
{
	const AActor* Source = DamageCauser ? DamageCauser : (InstigatedBy ? InstigatedBy->GetPawn() : nullptr);
	if (Source == GetOwner())
	{
		return;
	}
	React(Damage, Source ? Source->GetActorLocation() : GetOwner()->GetActorLocation() + GetOwner()->GetActorForwardVector() * 500.f);
}

void UScalebornDragonActionComponent::ApplyDragonDamage(float Amount, FVector FromWorld)
{
	React(Amount, FromWorld);
}

bool UScalebornDragonActionComponent::RestAtWateringTrough()
{
	if (bDowned) return false;
	Health = MaxHealth;
	return true;
}

bool UScalebornDragonActionComponent::HasRiderWard() const
{
	return GetWorld() && GetWorld()->GetTimeSeconds() < RiderWardUntil;
}

void UScalebornDragonActionComponent::ApplyRiderWard(float Duration)
{
	if (GetWorld() && !bDowned && Duration > 0.f)
	{
		RiderWardUntil = FMath::Max(RiderWardUntil, GetWorld()->GetTimeSeconds() + Duration);
	}
}

void UScalebornDragonActionComponent::React(float Amount, const FVector& FromWorld)
{
	if (Amount <= 0.f || bDowned)
	{
		return;
	}
	ACharacter* D = Dragon();
	UCharacterMovementComponent* M = Move();
	UScalebornFlightAnimComponent* F = Flight();
	if (Current.Kind == EKind::Shield)
	{
		Amount *= 0.25f;   // the wings take it
	}
	if (HasRiderWard())
	{
		Amount *= 0.45f;
	}
	Health = FMath::Max(0.f, Health - Amount);
	CombatTime = CombatStanceTime;
	if (UScalebornDragonAnimInstance* L = Layers())
	{
		L->TriggerFlinch(FMath::Clamp(Amount / StaggerDamage, 0.35f, 1.2f));
	}
	if (Current.Kind == EKind::Sleep)
	{
		Start(TEXT("Get_Up"), EKind::Plain, 2);
	}

	// Which side it came from.
	const FVector Local = D->GetActorTransform().InverseTransformPositionNoScale(FromWorld);
	const float Angle = FMath::RadiansToDegrees(FMath::Atan2(Local.Y, Local.X));
	const int32 SideIdx = FMath::Abs(Angle) < 50.f || FMath::Abs(Angle) > 140.f ? 0 : (Angle < 0.f ? -1 : 1);
	const bool bAir = M->IsFlying();

	if (Health <= 0.f)
	{
		bDowned = true;
		DownTime = 0.f;
		RecoveryRemaining = 0.f;
		if (auto* Base = Cast<UPrimitiveComponent>(D->GetMovementBaseObject()); M->IsMovingOnGround() && Base && Base->GetOwner()
			&& Base->GetOwner()->GetLevel() != GetWorld()->PersistentLevel)
		{
			DownedStreamedSupport = TWeakObjectPtr<UPrimitiveComponent>(Base);
			DownedSupportPosition = D->GetActorLocation();
		}
		StopAction(0.15f);
		SetStrafe(false);
		if (F) F->CancelForDownedDragon();
		if (bAir)
		{
			M->SetMovementMode(MOVE_Falling);
			Start(TEXT("Fly_Death"), EKind::Dead, 4);
		}
		else
		{
			Start(TEXT("Death"), EKind::Dead, 4);
			if (!M->IsFalling()) M->StopMovementImmediately();
		}
		Current.MoveScale = 0.f;
		if (AScalebornPlayerController* PC = Cast<AScalebornPlayerController>(D->GetController()))
			PC->KnockRiderOff(*D, D->GetActorLocation() - FromWorld);
		return;
	}
	if (Current.Kind == EKind::Shield || Amount < FlinchOnlyDamage)
	{
		return;   // the flinch layer is enough
	}
	if (bAir)
	{
		const float Speed = M->Velocity.Size();
		if (Amount >= StaggerDamage)
		{
			Start(TEXT("Fly_Tumble"), EKind::Hit, 3);
			if (AScalebornPlayerController* PC = Cast<AScalebornPlayerController>(D->GetController()); PC && Amount >= KnockdownDamage)
			{
				PC->KnockRiderOff(*D, D->GetActorLocation() - FromWorld);
			}
		}
		else if (F && Speed > F->FlySpeed)
		{
			Start(SideIdx == 0 ? FName(TEXT("Fly_Hit_Front")) : SideIdx < 0 ? FName(TEXT("Fly_Hit_L")) : FName(TEXT("Fly_Hit_R")), EKind::Hit, 2);
		}
		else
		{
			Start(TEXT("Hover_Hit"), EKind::Hit, 2);
		}
		return;
	}
	if (Amount >= KnockdownDamage)
	{
		if (Start(TEXT("Knockdown"), EKind::Knockdown, 3))
		{
			Current.Then = TEXT("Get_Up");
			Current.ThenKind = EKind::Plain;
		}
	}
	else if (Amount >= StaggerDamage)
	{
		Start(TEXT("Stagger"), EKind::Hit, 2);
	}
	else if (Current.Priority < 2)
	{
		Start(SideIdx == 0 ? FName(TEXT("Hit_Front")) : SideIdx < 0 ? FName(TEXT("Hit_Left")) : FName(TEXT("Hit_Right")), EKind::Hit, 2);
	}
}

bool UScalebornDragonActionComponent::WaitForDownedSupport(UCharacterMovementComponent& Movement)
{
	if (!DownedStreamedSupport.IsSet()) return false;
	if (!bWaitingForDownedSupport)
	{
		const UPrimitiveComponent* Base = DownedStreamedSupport->Get();
		if (!Movement.IsFalling() || (Base && Base->IsRegistered())) return false;

	// Hold the downed dragon at its last supported position until that floor can be resolved again.
		// A new stream instance can restore that floor without reusing the original component.
		Movement.DisableMovement();
		Dragon()->SetActorLocation(DownedSupportPosition, false, nullptr, ETeleportType::TeleportPhysics);
		bWaitingForDownedSupport = true;
	}

	FFindFloorResult Floor;
	Movement.FindFloor(DownedSupportPosition, Floor, false);
	if (!Floor.IsWalkableFloor()) return true;

	Movement.SetMovementMode(MOVE_Walking);
	bWaitingForDownedSupport = false;
	DownedStreamedSupport.Reset();
	return false;
}

void UScalebornDragonActionComponent::Revive()
{
	if (bKeepFallingWithoutController)
	{
		Move()->bRunPhysicsWithNoController = false;
		bKeepFallingWithoutController = false;
	}
	bDowned = false;
	DownedStreamedSupport.Reset();
	Health = MaxHealth;
	StopAction(0.2f);
	if (Move()->IsMovingOnGround() && Start(TEXT("Get_Up"), EKind::Plain, 2, 1.f, false, 0.f, 0.4f))
		RecoveryRemaining = Current.Length;
}

// ------------------------------------------------------------------------------------------------ the rider

void UScalebornDragonActionComponent::OnRiderMounting(bool bFromLeft)
{
	if (!CanBeMounted()) return;
	// Lower the shoulder for her to climb up, lifting the wing on her side out of her way.
	if (Move()->IsMovingOnGround())
	{
		if (Current.Priority < 2) StopAction(0.2f);
		if (Start(bFromLeft ? FName(TEXT("MountCrouch_L")) : FName(TEXT("MountCrouch_R")), EKind::Mount, 2)
			|| Start(TEXT("MountCrouch"), EKind::Mount, 2))
		{
			Current.MoveScale = 0.f;
		}
	}
}

void UScalebornDragonActionComponent::OnRiderMounted()
{
	if (!CanBeMounted()) return;
	if (Current.Kind == EKind::Mount) StopAction(.22f);
}

void UScalebornDragonActionComponent::OnRiderDismounting(bool bLeftSide, bool bInAir)
{
	if (bDowned) return;
	if (bInAir)
	{
		Start(TEXT("RiderJumpOff_React"), EKind::Flight, 2);
	}
	else if (Move()->IsMovingOnGround() && Start(bLeftSide ? FName(TEXT("DismountCrouch_L")) : FName(TEXT("DismountCrouch_R")), EKind::Mount, 2))
	{
		Current.MoveScale = 0.f;
	}
}

void UScalebornDragonActionComponent::OnTalonsReleased(bool bThrow)
{
	const UScalebornFlightAnimComponent* F = Flight();
	if (!Move()->IsFlying() || !CanAct(1))
	{
		return;
	}
	const bool bFast = F && Move()->Velocity.Size() > F->FlySpeed;
	Start(bFast || bThrow ? FName(TEXT("Fly_Carry_Throw")) : FName(TEXT("Hover_Carry_Drop")), EKind::Flight, 1);
}
