#include "ScalebornRiderActionComponent.h"

#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "ScalebornRiderAnimationComponent.h"

namespace ScalebornDualWield
{
	constexpr uint8 StrikeRight = 1;
	constexpr uint8 StrikeLeft = 2;
	constexpr uint8 BothHands = StrikeRight | StrikeLeft;
	const TCHAR* const Directions[] = {
		TEXT("Forward"), TEXT("ForwardRight"), TEXT("Right"), TEXT("BackRight"),
		TEXT("Back"), TEXT("BackLeft"), TEXT("Left"), TEXT("ForwardLeft")
	};

	struct FDaggerMove
	{
		FDaggerMove(const TCHAR* Name, uint8 Lead, bool bBoth = false, float Damage = 17.f,
			float Reach = 119.f, bool bHeavy = false, bool bMoving = false, const TCHAR* Pack = TEXT("Daggers"),
			float Impact = .34f, float FollowImpact = .58f)
			: Strike(FName(FString::Printf(TEXT("DualWield/%s/%s"), Pack, Name)), 1.f, Impact,
				bBoth ? FollowImpact + .21f : Impact + .24f, Reach, Damage, bHeavy, bMoving)
			, LeadHand(Lead)
			, Hands(bBoth ? BothHands : Lead)
			, OffHandImpact(FollowImpact)
		{
		}

		FScalebornCombatMove Strike;
		uint8 LeadHand;
		uint8 Hands;
		float OffHandImpact;
	};

	const FDaggerMove Center[] = {
		{TEXT("Center1"), StrikeRight}, {TEXT("Center2"), StrikeLeft}, {TEXT("Center3"), StrikeRight},
		{TEXT("Center4"), StrikeLeft, false, 19.f, 135.f}, {TEXT("Center5"), StrikeRight, true, 15.f},
		{TEXT("Center6"), StrikeLeft, true, 19.f}
	};
	const FDaggerMove ForwardChain[] = {
		{TEXT("Forward1"), StrikeRight, false, 17.f, 133.f, false, true},
		{TEXT("Forward2"), StrikeLeft, false, 17.f, 128.f, false, true},
		{TEXT("Forward3"), StrikeRight, true, 15.f, 133.f, false, true},
		{TEXT("Forward4"), StrikeLeft, true, 18.f, 142.f, false, true}
	};
	const FDaggerMove Back[] = {
		{TEXT("Back1"), StrikeLeft}, {TEXT("Back2"), StrikeRight}, {TEXT("Back3"), StrikeLeft, true, 15.f},
		{TEXT("Back4"), StrikeRight, true, 18.f}
	};
	const FDaggerMove Right[] = {
		{TEXT("Right1"), StrikeRight}, {TEXT("Right2"), StrikeLeft}, {TEXT("Right3"), StrikeRight, true, 15.f},
		{TEXT("Right4"), StrikeRight, true, 18.f}
	};
	const FDaggerMove Left[] = {
		{TEXT("Left1"), StrikeLeft}, {TEXT("Left2"), StrikeRight}, {TEXT("Left3"), StrikeLeft, true, 15.f},
		{TEXT("Left4"), StrikeLeft, true, 18.f}
	};
	const FDaggerMove Heavy[] = {
		{TEXT("HeavyCenter"), StrikeRight, true, 23.f, 133.f, true}, {TEXT("HeavyForward"), StrikeLeft, true, 22.f, 158.f, true, true},
		{TEXT("HeavyBack"), StrikeRight, true, 23.f, 127.f, true}, {TEXT("HeavyRight"), StrikeRight, true, 22.f, 131.f, true},
		{TEXT("HeavyLeft"), StrikeLeft, true, 22.f, 131.f, true}
	};
	const FDaggerMove Sprint(TEXT("Sprint"), StrikeRight, true, 17.f, 152.f, false, true);
	const FDaggerMove Riposte(TEXT("Riposte"), StrikeLeft, true, 22.f, 142.f, true);
	const FDaggerMove Flourish(TEXT("Flourish"), StrikeRight, true, 16.f, 130.f);
	const FDaggerMove DoubleStab(TEXT("DoubleStab"), StrikeRight, true, 20.f, 130.f, true);
	const FDaggerMove AirSlash(TEXT("AirSlash"), StrikeRight, false, 20.f, 136.f);
	const FDaggerMove AirSweep(TEXT("AirSweep"), StrikeLeft, true, 15.f, 144.f);
	const FDaggerMove AirDive(TEXT("AirDive"), StrikeRight, true, 22.f, 160.f, true);

	enum class EChainSweep { Cast, Arc, Reverse, Rise, Overhead, Low, Orbit };

	struct FChainMove : FDaggerMove
	{
		FChainMove(const TCHAR* Name, uint8 Hand, EChainSweep InSweep, bool bBoth = false,
			float Reach = 223.f, float Damage = 16.f, bool bHeavy = false, bool bMoving = false,
			float Impact = .34f, float Follow = .58f)
			: FDaggerMove(Name, Hand, bBoth, Damage, Reach, bHeavy, bMoving, TEXT("ChainKnives"), Impact, Follow)
			, Sweep(InSweep)
		{
		}

		EChainSweep Sweep;
	};

	using ESweep = EChainSweep;
	const FChainMove ChainCenter[] = {
		{TEXT("Center1"), StrikeRight, ESweep::Arc}, {TEXT("Center2"), StrikeLeft, ESweep::Reverse},
		{TEXT("Center3"), StrikeRight, ESweep::Rise}, {TEXT("Center4"), StrikeLeft, ESweep::Cast, false, 287.f},
		{TEXT("Center5"), StrikeRight, ESweep::Overhead, true}, {TEXT("Center6"), StrikeLeft, ESweep::Low, true},
		{TEXT("Center7"), StrikeRight, ESweep::Reverse, true}, {TEXT("Center8"), StrikeLeft, ESweep::Orbit, true, 264.f}
	};
	const FChainMove ChainForward[] = {
		{TEXT("Forward1"), StrikeRight, ESweep::Cast, false, 285.f, 16.f, false, true},
		{TEXT("Forward2"), StrikeLeft, ESweep::Arc, false, 225.f, 17.f, false, true},
		{TEXT("Forward3"), StrikeRight, ESweep::Rise, true, 230.f, 15.f, false, true},
		{TEXT("Forward4"), StrikeLeft, ESweep::Overhead, true, 265.f, 16.f, false, true},
		{TEXT("Forward5"), StrikeRight, ESweep::Cast, true, 293.f, 16.f, false, true}
	};
	const FChainMove ChainBack[] = {
		{TEXT("Back1"), StrikeLeft, ESweep::Reverse}, {TEXT("Back2"), StrikeRight, ESweep::Low},
		{TEXT("Back3"), StrikeLeft, ESweep::Cast, false, 279.f}, {TEXT("Back4"), StrikeRight, ESweep::Rise, true},
		{TEXT("Back5"), StrikeLeft, ESweep::Orbit, true, 250.f}
	};
	const FChainMove ChainRight[] = {
		{TEXT("Right1"), StrikeRight, ESweep::Arc}, {TEXT("Right2"), StrikeLeft, ESweep::Reverse},
		{TEXT("Right3"), StrikeRight, ESweep::Low}, {TEXT("Right4"), StrikeLeft, ESweep::Rise, true},
		{TEXT("Right5"), StrikeRight, ESweep::Orbit, true, 256.f}
	};
	const FChainMove ChainLeft[] = {
		{TEXT("Left1"), StrikeLeft, ESweep::Arc}, {TEXT("Left2"), StrikeRight, ESweep::Reverse},
		{TEXT("Left3"), StrikeLeft, ESweep::Low}, {TEXT("Left4"), StrikeRight, ESweep::Rise, true},
		{TEXT("Left5"), StrikeLeft, ESweep::Orbit, true, 256.f}
	};
	const FChainMove ChainHeavy[] = {
		{TEXT("HeavyCenter"), StrikeRight, ESweep::Overhead, true, 270.f, 23.f, true, false, .41f, .64f},
		{TEXT("HeavyForward"), StrikeLeft, ESweep::Cast, true, 305.f, 21.f, true, true, .41f, .64f},
		{TEXT("HeavyBack"), StrikeRight, ESweep::Low, true, 263.f, 21.f, true, false, .41f, .64f},
		{TEXT("HeavyRight"), StrikeRight, ESweep::Orbit, true, 261.f, 21.f, true, false, .41f, .64f},
		{TEXT("HeavyLeft"), StrikeLeft, ESweep::Orbit, true, 261.f, 21.f, true, false, .41f, .64f}
	};
	const FChainMove ChainDash(TEXT("DashCast"), StrikeRight, ESweep::Cast, true, 291.f, 16.f, false, true);
	const FChainMove ChainRiposte(TEXT("ParryCounter"), StrikeLeft, ESweep::Reverse, true, 250.f, 22.f, true);
	const FChainMove ChainSpiral(TEXT("SpiralFinisher"), StrikeRight, ESweep::Orbit, true, 298.f, 24.f, true, false, .41f, .64f);
	const FChainMove ChainLift(TEXT("RisingCross"), StrikeRight, ESweep::Rise, true, 228.f, 17.f);
	const FChainMove ChainHook(TEXT("ReapingCircle"), StrikeLeft, ESweep::Low, true, 268.f, 19.f);
	const FChainMove ChainAir(TEXT("AirSlash"), StrikeRight, ESweep::Arc);
	const FChainMove ChainAirSweep(TEXT("AirSweep"), StrikeLeft, ESweep::Reverse, true);
	const FChainMove ChainAirCross(TEXT("AirCross"), StrikeLeft, ESweep::Orbit, true, 244.f);
	const FChainMove ChainAirDive(TEXT("AirDive"), StrikeRight, ESweep::Overhead, true, 253.f, 22.f, true);
}

bool UScalebornRiderActionComponent::IsDualWielding() const
{
	return EquippedWeapon == EScalebornRiderWeapon::DualPistols || UsesDaggerMoveset();
}

bool UScalebornRiderActionComponent::UsesDaggerMoveset() const
{
	return EquippedWeapon == EScalebornRiderWeapon::DualDaggers || EquippedWeapon == EScalebornRiderWeapon::ChainKnives;
}

FName UScalebornRiderActionComponent::GetDualWieldClip(const TCHAR* Name) const
{
	const FName Daggers(FString::Printf(TEXT("DualWield/Daggers/%s"), Name));
	if (EquippedWeapon == EScalebornRiderWeapon::ChainKnives)
	{
		return PreferRiderClip(FName(FString::Printf(TEXT("DualWield/ChainKnives/%s"), Name)), Daggers);
	}
	if (EquippedWeapon != EScalebornRiderWeapon::DualPistols) return Daggers;
	return FName(FString::Printf(TEXT("DualWield/Pistols/%s"), Name));
}

void UScalebornRiderActionComponent::UpdateOffHandWeapon()
{
	if (!IsDualWielding() || !HeldWeapon || !HeldWeapon->GetStaticMesh())
	{
		if (OffHandWeapon) OffHandWeapon->SetVisibility(false);
		return;
	}

	UStaticMesh* Model = HeldWeapon->GetStaticMesh();
	if (!OffHandWeapon) OffHandWeapon = MakeProp(TEXT("OffHandWeapon"), Model);
	OffHandWeapon->SetStaticMesh(Model);
	OffHandWeapon->AttachToComponent(Rider->GetMesh(), FAttachmentTransformRules::SnapToTargetNotIncludingScale, TEXT("hand_l"));
	if (UsesDaggerMoveset())
	{
		FTransform Grip = HeldWeapon->GetRelativeTransform();
		Grip.Mirror(EAxis::X, EAxis::X);
		OffHandWeapon->SetRelativeTransform(Grip);
		if (EquippedWeapon == EScalebornRiderWeapon::ChainKnives)
		{
			RightChainGrip = HeldWeapon->GetRelativeTransform();
			LeftChainGrip = Grip;
		}
	}
	else
	{
		UpdateFirearmGrip();
	}
	OffHandWeapon->SetVisibility(true);
}

bool UScalebornRiderActionComponent::TickDualWieldLocomotion(const FVector& Input, float LookYaw, float DeltaTime)
{
	using namespace ScalebornDualWield;
	if (Animation->IsPlayingGroundLanding()) return true;
	const bool bMoving = !Input.IsNearlyZero();
	const bool bAim = EquippedWeapon == EScalebornRiderWeapon::DualPistols && bFirearmAimHeld;
	const bool bRun = bMoving && !bAim && !bSneakHeld && (bSprintHeld || bRunLikeHellHeld);
	const FVector Local = FRotator(0.f, LookYaw, 0.f).UnrotateVector(Input);
	const int32 Octant = (FMath::RoundToInt(FMath::RadiansToDegrees(FMath::Atan2(Local.Y, Local.X)) / 45.0) + 8) % 8;
	const TCHAR* Gait = bAim ? (bSneakHeld ? TEXT("CrouchAim") : TEXT("Aim")) : bSneakHeld ? TEXT("Crouch") : bRun ? TEXT("Run") : TEXT("Walk");
	const TCHAR* IdlePose = bAim ? (bSneakHeld ? TEXT("CrouchAimIdle") : TEXT("AimIdle")) : bSneakHeld ? TEXT("CrouchIdle") : TEXT("Idle");
	const FName Clip = bMoving ? GetDualWieldClip(*FString::Printf(TEXT("%s%s"), Gait, Directions[Octant])) : GetDualWieldClip(IdlePose);
	if (Animation->GetActiveRiderAnimation() != Clip && !Animation->PlayRiderAnimation(Clip, true, 1.f, true, true))
	{
		return false;
	}

	const float Speed = !bMoving ? 0.f : bSneakHeld ? (bAim ? 115.f : 145.f) : bAim ? 165.f : bRun ? 570.f : 255.f;
	SetParagonMovement(Speed, bMoving || bAim, LookYaw, DeltaTime);
	LocomotionClip = Clip;
	if (bMoving) Animation->UpdateGroundLoopRate(Clip, DeltaTime);
	BackJogPhase = EBackJogPhase::None;
	bIdleTurnInitialized = false;
	return true;
}

bool UScalebornRiderActionComponent::CanDaggerRiposte() const
{
	return UsesDaggerMoveset() && CombatAction == ECombatAction::React
		&& ActionClip == GetDualWieldClip(TEXT("Parry"));
}

bool UScalebornRiderActionComponent::BeginChainKnifeStrike(const FAttackRequest& Request, int32 Index, const FVector& Facing)
{
	using namespace ScalebornDualWield;
	const FChainMove* Move = nullptr;
	if (IsAirborne())
	{
		Move = Request.bHeavy || Request.bKick ? &ChainAirDive
			: Index > 0 ? &ChainAirCross
			: Request.Direction == EAttackDirection::Side ? &ChainAirSweep : &ChainAir;
	}
	else if (CanDaggerRiposte()) Move = &ChainRiposte;
	else if (Request.bHeavy && Index >= 3) Move = &ChainSpiral;
	else if (Request.bKick) Move = Index % 2 == 0 ? &ChainLift : &ChainHook;
	else if (Index == 0 && bSprintHeld && Request.Direction == EAttackDirection::Forward
		&& Rider->GetVelocity().SizeSquared2D() > FMath::Square(250.0))
	{
		Move = &ChainDash;
	}
	else
	{
		int32 HeavyIndex = 0;
		TArrayView<const FChainMove> Chain = MakeArrayView(ChainCenter);
		switch (Request.Direction)
		{
		case EAttackDirection::Forward: Chain = MakeArrayView(ChainForward); HeavyIndex = 1; break;
		case EAttackDirection::Back: Chain = MakeArrayView(ChainBack); HeavyIndex = 2; break;
		case EAttackDirection::Side:
			Chain = Request.bLeft ? MakeArrayView(ChainLeft) : MakeArrayView(ChainRight);
			HeavyIndex = Request.bLeft ? 4 : 3;
			break;
		default: break;
		}
		Move = Request.bHeavy ? &ChainHeavy[HeavyIndex] : &Chain[Index % Chain.Num()];
	}

	if (!BeginStrike(Move->Strike, Index, Facing)) return false;
	DaggerHands = Move->Hands;
	DaggerHits = 0;
	DaggerFollowImpact = Move->OffHandImpact;
	bDaggerLeadLeft = Move->LeadHand == StrikeLeft;
	bDaggerDownward = Move == &ChainAirDive;
	switch (Move->Sweep)
	{
	case ESweep::Cast: ChainKnifeTrajectory = {-20.f, 18.f, 0.f, 6.f}; break;
	case ESweep::Arc: ChainKnifeTrajectory = {-91.f, 105.f, -4.f, 8.f}; break;
	case ESweep::Reverse: ChainKnifeTrajectory = {101.f, -85.f, -5.f, 3.f}; break;
	case ESweep::Rise: ChainKnifeTrajectory = {-45.f, 49.f, 9.f, 32.f}; break;
	case ESweep::Overhead: ChainKnifeTrajectory = {-19.f, 27.f, -8.f, -42.f}; break;
	case ESweep::Low: ChainKnifeTrajectory = {-111.f, 91.f, -21.f, 6.f}; break;
	case ESweep::Orbit: ChainKnifeTrajectory = {-143.f, 136.f, -4.f, 13.f}; break;
	}
	if (bDaggerDownward) Rider->LaunchCharacter(Facing * 170.f - FVector::UpVector * 440.f, true, true);
	return true;
}

bool UScalebornRiderActionComponent::BeginDualDaggerStrike(const FAttackRequest& Request, int32 Index)
{
	using namespace ScalebornDualWield;

	const bool bAir = IsAirborne();
	const bool bMoving = Rider->GetVelocity().SizeSquared2D() > FMath::Square(250.0);
	const FVector Facing = Request.Facing.IsNearlyZero()
		? FRotator(0.f, Rider->GetControlRotation().Yaw, 0.f).Vector() : Request.Facing;
	if (EquippedWeapon == EScalebornRiderWeapon::ChainKnives && BeginChainKnifeStrike(Request, Index, Facing))
	{
		return true;
	}
	const FDaggerMove* Move = nullptr;
	int32 HeavyIndex = 0;
	TArrayView<const FDaggerMove> Chain = MakeArrayView(Center);
	switch (Request.Direction)
	{
	case EAttackDirection::Forward: Chain = MakeArrayView(ForwardChain); HeavyIndex = 1; break;
	case EAttackDirection::Back: Chain = MakeArrayView(Back); HeavyIndex = 2; break;
	case EAttackDirection::Side:
		Chain = Request.bLeft ? MakeArrayView(Left) : MakeArrayView(Right);
		HeavyIndex = Request.bLeft ? 4 : 3;
		break;
	default: break;
	}

	if (bAir)
	{
		Move = Request.bHeavy || Request.bKick ? &AirDive
			: Request.Direction == EAttackDirection::Side ? &AirSweep : &AirSlash;
	}
	else if (CanDaggerRiposte()) Move = &Riposte;
	else if (Request.bHeavy) Move = &Heavy[HeavyIndex];
	else if (Request.bKick) Move = Index % 2 == 0 ? &DoubleStab : &Flourish;
	else if (Index == 0 && bMoving && bSprintHeld && Request.Direction == EAttackDirection::Forward) Move = &Sprint;
	else Move = &Chain[Index % Chain.Num()];

	if (!BeginStrike(Move->Strike, Index, Facing)) return false;
	DaggerHands = Move->Hands;
	DaggerHits = 0;
	DaggerFollowImpact = Move->OffHandImpact;
	ChainKnifeTrajectory = {};
	bDaggerLeadLeft = Move->LeadHand == StrikeLeft;
	bDaggerDownward = Move == &AirDive;
	if (bDaggerDownward)
	{
		Rider->LaunchCharacter(Facing * 170.f - FVector::UpVector * 440.f, true, true);
	}
	return true;
}

void UScalebornRiderActionComponent::TickDualDaggerStrike(float Progress)
{
	using namespace ScalebornDualWield;
	for (uint8 Hand : {StrikeRight, StrikeLeft})
	{
		if (!(DaggerHands & Hand) || (DaggerHits & Hand)) continue;
		const bool bLeft = Hand == StrikeLeft;
		const float Contact = bLeft == bDaggerLeadLeft ? ActiveMove->Impact : DaggerFollowImpact;
		const UStaticMeshComponent* Blade = bLeft ? OffHandWeapon.Get() : HeldWeapon.Get();
		if (Blade && Progress >= Contact && ApplyAttackImpact(false, Blade, bDaggerDownward, Progress))
		{
			DaggerHits |= Hand;
		}
		else if (Progress > Contact + .14f)
		{
			DaggerHits |= Hand;
		}
	}
}
