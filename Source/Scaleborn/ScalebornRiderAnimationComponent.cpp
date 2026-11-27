#include "ScalebornRiderAnimationComponent.h"

#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HAL/IConsoleManager.h"
#include "ScalebornPlayerController.h"

namespace RiderClips
{
	const FName Seated(TEXT("Riding/Rider_Idle_Animations/AS_Relaxed_Sitting"));
	const FName Ready(TEXT("Riding/Rider_Idle_Animations/AS_Leaning_Forward_Ready_Pose"));
	const FName FastFlight(TEXT("Riding/Flying_Animations/AS_Fast_Flight_Loop"));
	const FName FastLeft(TEXT("Riding/Flying_Animations/AS_High-Speed_Turn_Left_Loop"));
	const FName FastRight(TEXT("Riding/Flying_Animations/AS_High-Speed_Turn_Right_Loop"));
	const FName MountLeft(TEXT("Riding/Mount_Dismount_Animations/AS_Mount_Dragon_from_Left"));
	const FName MountRight(TEXT("Riding/Mount_Dismount_Animations/AS_Mount_Dragon_from_Right"));
	const FName DismountLeft(TEXT("Riding/Mount_Dismount_Animations/AS_Dismount_Left"));
	const FName DismountRight(TEXT("Riding/Mount_Dismount_Animations/AS_Dismount_Right"));
	const FName AirDismount(TEXT("Riding/Mount_Dismount_Animations/AS_Jump_Off_Dragon_Mid-Air"));
	const FName FallLoop(TEXT("Fab/Recovery/FallLoop"));
	const FName SoftLanding(TEXT("Mannequin/Unarmed/Jump/MM_Land"));
	const FName SwimIdle(TEXT("Swimming/anim_SwimIdle"));
	const FName SwimForward(TEXT("Swimming/anim_Swim_Surface_Fwd"));
	const FName SwimLeft(TEXT("Swimming/anim_Swim_Surface_Left"));
	const FName SwimRight(TEXT("Swimming/anim_Swim_Surface_Right"));

	constexpr float BlendInTime = 0.16f;
	constexpr float FallLoopSpeed = 650.f;
	constexpr float SoftLandingMovementExitPhase = 0.26f;

	bool HasLockedAirDismountRoot(FName ClipId, const UAnimSequence& Clip)
	{
		return ClipId == AirDismount && Clip.bForceRootLock && Clip.RootMotionRootLock == ERootMotionRootLock::Zero && !Clip.HasRootMotion();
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
	for (const UScalebornRiderAnimationLibrary* Extra : { FabLibrary.LoadSynchronous(), WeaponLibrary.LoadSynchronous() })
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
}

void UScalebornRiderAnimationComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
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

bool UScalebornRiderAnimationComponent::PlayClip(FName ClipId, bool bLoop, float PlayRate, bool bCombatBlend, bool bHoldUntilEnd)
{
	USkeletalMeshComponent* Driver = GetDriver();
	UAnimInstance* Anim = Driver ? Driver->GetAnimInstance() : nullptr;
	if (!Anim || !FMath::IsFinite(PlayRate) || PlayRate <= 0.f)
	{
		return false;
	}
	UAnimSequence* Sequence = ResolveClip(ClipId);
	const float BlendIn = bCombatBlend || ClipId == RiderClips::SoftLanding ? 0.09f : RiderClips::BlendInTime;
	const float BlendOut = bCombatBlend ? 0.14f : 0.18f;
	const bool bHoldClip = bHoldUntilEnd || (Sequence && RiderClips::HasLockedAirDismountRoot(ClipId, *Sequence));
	const float BlendOutTrigger = bHoldClip ? 0.f : bCombatBlend ? 0.06f : -1.f;
	UAnimMontage* Montage = Sequence ? Anim->PlaySlotAnimationAsDynamicMontage(
		Sequence, TEXT("DefaultSlot"), BlendIn, BlendOut, PlayRate, bLoop ? 100000 : 1, BlendOutTrigger) : nullptr;
	if (!Montage)
	{
		return false;
	}
	ActiveMontage = Montage;
	ActiveClip = ClipId;
	return true;
}

UAnimSequence* UScalebornRiderAnimationComponent::ResolveClip(FName ClipId) const
{
	const TSoftObjectPtr<UAnimSequence>* Clip = CatalogClips.Find(ClipId);
	return Clip ? Clip->LoadSynchronous() : nullptr;
}

float UScalebornRiderAnimationComponent::GetClipLength(FName ClipId) const
{
	const UAnimSequence* Clip = ResolveClip(ClipId);
	return Clip ? Clip->GetPlayLength() : 0.f;
}

bool UScalebornRiderAnimationComponent::PlayRiderAnimation(FName ClipId, bool bLoop, float PlayRate)
{
	if (IsRideTransitionActive() || !PlayClip(ClipId, bLoop, PlayRate))
	{
		return false;
	}
	bManualClip = true;
	return true;
}

bool UScalebornRiderAnimationComponent::PlayCombatAnimation(FName ClipId, float PlayRate, bool bHoldUntilEnd)
{
	if (IsRideTransitionActive() || !PlayClip(ClipId, false, PlayRate, true, bHoldUntilEnd))
	{
		return false;
	}
	bManualClip = true;
	return true;
}

bool UScalebornRiderAnimationComponent::IsPlayingFallLoop() const
{
	return ActiveClip == RiderClips::FallLoop;
}

void UScalebornRiderAnimationComponent::PlaySoftLanding()
{
	if (!bManualClip && !IsRideTransitionActive())
	{
		PlayClip(RiderClips::SoftLanding, false, 1.4f);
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

FVector UScalebornRiderAnimationComponent::GetRideClipRoot(const ACharacter& Dragon, const UAnimSequence& Clip, float Time) const
{
	const FTransform Root = Clip.ExtractRootTrackTransform(FAnimExtractContext(static_cast<double>(Time)), nullptr);
	return (Root * GetDriver()->GetRelativeTransform() * GetSaddleWorldTransform(Dragon)).GetLocation();
}

bool UScalebornRiderAnimationComponent::FindRideGround(const ACharacter& Dragon, FVector Root, FVector& CapsuleLocation) const
{
	const ACharacter* Rider = CastChecked<ACharacter>(GetOwner());
	FCollisionQueryParams Query(SCENE_QUERY_STAT(RiderMountGround), false, Rider);
	Query.AddIgnoredActor(&Dragon);
	FHitResult Hit;
	const bool bFoundGround = GetWorld()->LineTraceSingleByObjectType(Hit, Root + FVector(0, 0, 110),
		Root - FVector(0, 0, 235), FCollisionObjectQueryParams(ECC_WorldStatic), Query);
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
	const UCharacterMovementComponent* DragonMovement = Dragon.GetCharacterMovement();
	const bool bBothSwimming = DragonMovement->IsSwimming() && Rider->GetCharacterMovement()->IsSwimming();
	if (!LoadedLibrary || bSeated || IsRideTransitionActive() || !Dragon.GetMesh() || !Dragon.GetMesh()->DoesSocketExist(SaddleBone)
		|| (!DragonMovement->IsMovingOnGround() && !bBothSwimming) || Dragon.GetVelocity().SizeSquared2D() > FMath::Square(75.0))
	{
		return false;
	}
	FName BestClip;
	double BestDistance = TNumericLimits<double>::Max();
	for (const FName ClipId : {RiderClips::MountLeft, RiderClips::MountRight})
	{
		const UAnimSequence* Clip = ResolveClip(ClipId);
		if (!Clip)
		{
			continue;
		}
		FVector Spot = GetRideClipRoot(Dragon, *Clip, 0.f);
		if (bBothSwimming)
		{
			Spot.Z = Rider->GetActorLocation().Z;
		}
		else if (!FindRideGround(Dragon, Spot, Spot))
		{
			continue;
		}
		const double Distance = FVector::DistSquared(Rider->GetActorLocation(), Spot);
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
	Mount = &Dragon;
	StopRiderAnimation();
	OnRideFinished = MoveTemp(OnFinished);
	RideElapsed = 0.f;
	bWaterMount = bBothSwimming;
	RidePhase = ERidePhase::Approach;
	return true;
}

bool UScalebornRiderAnimationComponent::SeatOnDragon(ACharacter& Dragon)
{
	ACharacter* Rider = CastChecked<ACharacter>(GetOwner());
	if (!Rider->AttachToComponent(Dragon.GetMesh(), FAttachmentTransformRules::KeepWorldTransform, SaddleBone))
	{
		return false;
	}
	Mount = &Dragon;
	bSeated = true;
	bWasCollisionEnabled = Rider->GetActorEnableCollision();
	LastHeading = Dragon.GetActorRotation().Yaw;
	TurnRate = 0.f;
	Rider->SetActorEnableCollision(false);
	Rider->GetCharacterMovement()->StopMovementImmediately();
	Rider->GetCharacterMovement()->DisableMovement();
	Rider->SetActorRelativeTransform(LoadedLibrary->SaddleTransform);
	return true;
}

bool UScalebornRiderAnimationComponent::BeginDismount(FScalebornRideFinished OnFinished)
{
	ACharacter* Dragon = Mount.Get();
	if (!bSeated || IsRideTransitionActive() || !Dragon)
	{
		return false;
	}
	RideClip = RiderClips::AirDismount;
	bGroundDismount = false;
	if (Dragon->GetCharacterMovement()->IsMovingOnGround())
	{
		for (const FName ClipId : {RiderClips::DismountRight, RiderClips::DismountLeft})
		{
			const UAnimSequence* Clip = ResolveClip(ClipId);
			if (Clip && FindRideGround(*Dragon, GetRideClipRoot(*Dragon, *Clip, Clip->GetPlayLength()), RideGroundSpot))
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
	ACharacter* Rider = CastChecked<ACharacter>(GetOwner());
	const double HalfHeight = Rider->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	RideElapsed += DeltaTime;
	if (RidePhase == ERidePhase::Approach)
	{
		const FVector StartRoot = GetRideClipRoot(*Dragon, *Clip, 0.f);
		bool bCanApproach;
		if (bWaterMount)
		{
			RideGroundSpot = FVector(StartRoot.X, StartRoot.Y, Rider->GetActorLocation().Z);
			bCanApproach = Dragon->GetCharacterMovement()->IsSwimming() && Rider->GetCharacterMovement()->IsSwimming();
		}
		else
		{
			bCanApproach = Dragon->GetCharacterMovement()->IsMovingOnGround() && FindRideGround(*Dragon, StartRoot, RideGroundSpot);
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
	}

	const float Length = Clip->GetPlayLength();
	const float Phase = FMath::Clamp(RideElapsed / Length, 0.f, 1.f);
	const bool bUsesDismountRoot = RiderClips::HasLockedAirDismountRoot(RideClip, *Clip);
	FTransform Anchor = GetSaddleWorldTransform(*Dragon);
	if (RidePhase == ERidePhase::Mounting)
	{
		Anchor.AddToTranslation(FVector(0, 0, RideHeightCorrection * (1.f - Phase)));
	}
	else if (bGroundDismount)
	{
		const double Offset = RideGroundSpot.Z - HalfHeight - GetRideClipRoot(*Dragon, *Clip, Length).Z;
		Anchor.AddToTranslation(FVector(0, 0, Offset * Phase));
	}
	else if (bUsesDismountRoot)
	{
		// The montage keeps its root in place. Move the capsule along the authored path so both poses share it during the blend.
		const FVector RootOffset = GetRideClipRoot(*Dragon, *Clip, Phase * Length) - Anchor.TransformPosition(GetDriver()->GetRelativeLocation());
		Anchor.AddToTranslation(RootOffset * FMath::Min(RideElapsed / RiderClips::BlendInTime, 1.f));
		if (ActiveClip == RideClip && RideElapsed >= Length - RiderClips::BlendInTime)
		{
			PlayClip(RiderClips::FallLoop, true, 1.f);
		}
	}
	Rider->SetActorTransform(Anchor);
	if (RideElapsed >= Length)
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
		if (Dragon && bGroundDismount)
		{
			Exit = RideGroundSpot;
		}
		else if (Dragon)
		{
			if (const UAnimSequence* Clip = ResolveClip(RideClip))
			{
				Exit = GetRideClipRoot(*Dragon, *Clip, Clip->GetPlayLength());
				Exit.Z += Rider->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
			}
			InheritedVelocity = Dragon->GetVelocity() * 0.5;
		}
		const bool bFallBlendStarted = ActiveClip == RiderClips::FallLoop;
		const FRotator Facing = bFallBlendStarted ? FRotator(0.f, Rider->GetActorRotation().Yaw, 0.f)
			: (Exit - (Dragon ? Dragon->GetActorLocation() : Rider->GetActorLocation())).GetSafeNormal2D().Rotation();
		Rider->SetActorLocationAndRotation(Exit, Facing, false, nullptr, ETeleportType::TeleportPhysics);
		LeaveSaddle(bFallBlendStarted);
		UCharacterMovementComponent* Movement = Rider->GetCharacterMovement();
		Movement->Velocity = InheritedVelocity;
		if (RideClip == RiderClips::AirDismount && Movement->IsFalling() && !bFallBlendStarted)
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

FName UScalebornRiderAnimationComponent::GetAutomaticClip(float DeltaTime)
{
	if (const ACharacter* Dragon = Mount.Get())
	{
		const float Heading = Dragon->GetActorRotation().Yaw;
		const float Sample = FMath::FindDeltaAngleDegrees(LastHeading, Heading) / FMath::Max(DeltaTime, UE_SMALL_NUMBER);
		LastHeading = Heading;
		TurnRate = FMath::FInterpTo(TurnRate, Sample, DeltaTime, 6.f);
		if (Dragon->GetCharacterMovement()->IsFlying() && Dragon->GetVelocity().SizeSquared2D() >= FMath::Square(1200.0))
		{
			if (FMath::Abs(TurnRate) > (ActiveClip == RiderClips::FastLeft || ActiveClip == RiderClips::FastRight ? 20.f : 35.f))
			{
				return TurnRate > 0.f ? RiderClips::FastRight : RiderClips::FastLeft;
			}
			return RiderClips::FastFlight;
		}
		return Dragon->GetVelocity().SizeSquared() > FMath::Square(45.0) ? RiderClips::Ready : RiderClips::Seated;
	}

	const ACharacter* Rider = CastChecked<ACharacter>(GetOwner());
	const UCharacterMovementComponent* Movement = Rider->GetCharacterMovement();
	if (Movement->IsSwimming())
	{
		const FVector Velocity = Rider->GetVelocity();
		if (Velocity.SizeSquared2D() < FMath::Square(15.0))
		{
			return RiderClips::SwimIdle;
		}
		const double Side = FVector::DotProduct(Velocity.GetSafeNormal2D(), Rider->GetActorRightVector());
		if (FMath::Abs(Side) > 0.65)
		{
			return Side > 0.0 ? RiderClips::SwimRight : RiderClips::SwimLeft;
		}
		return RiderClips::SwimForward;
	}
	if (Movement->IsFalling() && (IsPlayingFallLoop() || -Movement->GetGravitySpaceZ(Movement->Velocity) >= RiderClips::FallLoopSpeed))
	{
		return RiderClips::FallLoop;
	}
	if (ActiveClip == RiderClips::SoftLanding && Movement->IsMovingOnGround())
	{
		return RiderClips::SoftLanding;
	}
	return NAME_None;
}

void UScalebornRiderAnimationComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction)
{
	Super::TickComponent(DeltaTime, TickType, TickFunction);
	if (IsRideTransitionActive())
	{
		TickRideTransition(DeltaTime);
		return;
	}
	if (bSeated && !Mount.IsValid())
	{
		LeaveSaddle();
	}
	UAnimInstance* Anim = GetDriver()->GetAnimInstance();
	if (ActiveMontage && (!Anim || !Anim->Montage_IsActive(ActiveMontage)))
	{
		ActiveMontage = nullptr;
		ActiveClip = NAME_None;
		bManualClip = false;
	}
	const FName DesiredClip = GetAutomaticClip(DeltaTime);
	if (bManualClip)
	{
		return;
	}
	if (ActiveClip == DesiredClip)
	{
		if (DesiredClip == RiderClips::SoftLanding)
		{
			TryBlendToLocomotion(RiderClips::SoftLandingMovementExitPhase);
		}
		return;
	}
	if (DesiredClip.IsNone())
	{
		StopRiderAnimation();
		return;
	}
	PlayClip(DesiredClip, true, 1.f);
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
