#include "ScalebornRiderActionComponent.h"

#include "Animation/Skeleton.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/SkeletalMeshSocket.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/DamageType.h"
#include "GameFramework/PhysicsVolume.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/ScopeExit.h"
#include "ScalebornRiderAnimationComponent.h"
#include "UObject/ConstructorHelpers.h"

struct FScalebornCombatMove
{
	FName Clip;
	float PlayRate;
	float Impact;
	float Link;
	float Reach;
	float Damage;
};

namespace
{
	FName MartialClip(const TCHAR* Name)
	{
		return FName(*(FString(TEXT("Fab/MotifectCombat/")) + Name));
	}

	FName CloseCombatClip(const TCHAR* Name)
	{
		return FName(*(FString(TEXT("Fab/CloseCombat/")) + Name));
	}

	FName BladeClip(const TCHAR* Name)
	{
		return FName(*(FString(TEXT("Combat/DualSword/")) + Name));
	}

	FName FishingClip(const TCHAR* Name)
	{
		return FName(*(FString(TEXT("Fishing/")) + Name));
	}

	const FName BladeIdle = BladeClip(TEXT("Anim_Idle_01"));
	const FName DrawBlades = BladeClip(TEXT("Anim_EquipWeapon"));
	const FName StowBlades = BladeClip(TEXT("Anim_Unequip_Weapon"));
	const FName GuardStart = BladeClip(TEXT("Anim_Defence_01"));
	const FName GuardLoop = BladeClip(TEXT("Anim_Defence_Loop"));
	const FName GuardHit = BladeClip(TEXT("Anim_Defence_Hit_Front"));
	const FName DrawSingle = MartialClip(TEXT("SingleDraw"));
	const FName StowSingle = MartialClip(TEXT("SingleStow"));
	const FName DrawDualInCombo = MartialClip(TEXT("DualDraw"));
	const FScalebornCombatMove Jab{ CloseCombatClip(TEXT("PunchJab")), 1.10f, 0.28f, 0.76f, 130.f, 10.f };
	const FScalebornCombatMove Cross{ CloseCombatClip(TEXT("PunchCross")), 1.25f, 0.30f, 0.76f, 140.f, 12.f };
	const FScalebornCombatMove Hook{ MartialClip(TEXT("Hook")), 1.20f, 0.41f, 0.76f, 135.f, 14.f };
	const FScalebornCombatMove Counter{ MartialClip(TEXT("CounterPunch")), 1.55f, 0.53f, 0.79f, 145.f, 15.f };
	const FScalebornCombatMove BodyKick{ MartialClip(TEXT("BodyKick")), 1.42f, 0.46f, 0.77f, 163.f, 17.f };
	const FScalebornCombatMove FrontKick{ CloseCombatClip(TEXT("PunchFrontKick")), 1.42f, 0.50f, 0.78f, 176.f, 17.f };
	const FScalebornCombatMove SideKick{ MartialClip(TEXT("SideKick")), 1.44f, 0.48f, 0.78f, 168.f, 18.f };
	const FScalebornCombatMove BackKick{ MartialClip(TEXT("BackKick")), 1.48f, 0.52f, 0.80f, 170.f, 18.f };
	const FScalebornCombatMove SpinningKick{ MartialClip(TEXT("SpinningKick")), 1.52f, 0.50f, 0.80f, 175.f, 22.f };
	const FScalebornCombatMove HighFrontKick{ MartialClip(TEXT("HighFrontKick")), 1.45f, 0.49f, 0.79f, 165.f, 19.f };
	const FScalebornCombatMove AxeKick{ MartialClip(TEXT("AxeKick")), 1.50f, 0.61f, 0.84f, 174.f, 23.f };
	const FScalebornCombatMove Roundhouse{ MartialClip(TEXT("Roundhouse")), 1.50f, 0.40f, 0.77f, 177.f, 20.f };
	const FScalebornCombatMove Elbow{ TEXT("Fab/AgileCombat/Elbow"), 1.45f, 0.40f, 0.72f, 135.f, 17.f };
	const FScalebornCombatMove Knee{ TEXT("Fab/AgileCombat/Knee"), 1.45f, 0.42f, 0.75f, 145.f, 20.f };
	const FScalebornCombatMove Sweep{ TEXT("Fab/AgileCombat/Sweep"), 1.35f, 0.38f, 0.76f, 181.f, 21.f };
	const FScalebornCombatMove BladeReverse{ TEXT("Fab/AgileCombat/SwordReverse"), 1.42f, 0.37f, 0.75f, 193.f, 26.f };
	const FScalebornCombatMove AxeChase{ TEXT("Fab/AgileCombat/AxeChase"), 1.48f, 0.38f, 0.75f, 220.f, 33.f };
	const FScalebornCombatMove BowKick{ TEXT("Fab/AgileCombat/BowKick"), 1.48f, 0.46f, 0.73f, 170.f, 18.f };
	const FScalebornCombatMove BowSweep{ TEXT("Fab/AgileCombat/BowSweep"), 1.48f, 0.38f, 0.73f, 178.f, 20.f };
	const FScalebornCombatMove AirPunch{ TEXT("Fab/AgileCombat/AirPunch"), 1.50f, 0.36f, 0.68f, 154.f, 15.f };
	const FScalebornCombatMove AirKick{ TEXT("Fab/AgileCombat/AirKick"), 1.50f, 0.37f, 0.71f, 186.f, 20.f };
	const FScalebornCombatMove AirSpin{ TEXT("Fab/AgileCombat/AirSpin"), 1.52f, 0.39f, 0.72f, 185.f, 23.f };
	const FScalebornCombatMove AirAxe{ TEXT("Fab/AgileCombat/AirAxe"), 1.60f, 0.43f, 0.77f, 230.f, 34.f };
	const FScalebornCombatMove AirBlade{ TEXT("Fab/AgileCombat/AirBlade"), 1.52f, 0.44f, 0.75f, 220.f, 28.f };
	const FScalebornCombatMove AirSabre{ TEXT("Fab/AgileCombat/AirSabre"), 1.52f, 0.44f, 0.75f, 203.f, 26.f };
	constexpr int32 BladeChainLength = 3;
	const FScalebornCombatMove SabreStrikes[BladeChainLength] = {
		{ CloseCombatClip(TEXT("SabreSlash")), 1.40f, 0.27f, 0.76f, 214.f, 23.f },
		{ CloseCombatClip(TEXT("SabreAdvance")), 1.36f, 0.40f, 0.77f, 235.f, 24.f },
		{ CloseCombatClip(TEXT("SabreSweep")), 1.32f, 0.40f, 0.79f, 204.f, 26.f },
	};
	const FScalebornCombatMove SwordStrikes[BladeChainLength] = {
		{ CloseCombatClip(TEXT("SwordSlash")), 1.36f, 0.43f, 0.78f, 219.f, 28.f },
		{ CloseCombatClip(TEXT("SwordAdvance")), 1.35f, 0.39f, 0.78f, 235.f, 24.f },
		{ CloseCombatClip(TEXT("SwordSweep")), 1.30f, 0.34f, 0.80f, 225.f, 29.f },
	};
	const FScalebornCombatMove DualCross{ MartialClip(TEXT("DualDrawSlash")), 1.40f, 0.48f, 0.79f, 210.f, 27.f };
	const FScalebornCombatMove DualLunge{ CloseCombatClip(TEXT("DualLunge")), 1.45f, 0.34f, 0.78f, 216.f, 28.f };
	const FScalebornCombatMove DualRight{ BladeClip(TEXT("Anim_Attack_04")), 1.35f, 0.53f, 0.81f, 208.f, 26.f };
	const FScalebornCombatMove DualLeft{ BladeClip(TEXT("Anim_Attack_06")), 1.45f, 0.49f, 0.80f, 208.f, 27.f };
	const FScalebornCombatMove CountessQuick{ TEXT("Fab/Paragon/CountessQuick"), 1.20f, 0.25f, 0.78f, 208.f, 25.f };
	const FScalebornCombatMove CountessBackhand{ TEXT("Fab/Paragon/CountessBackhand"), 1.25f, 0.22f, 0.79f, 212.f, 28.f };
	const FScalebornCombatMove CountessAir{ TEXT("Fab/Paragon/CountessAir"), 1.30f, 0.28f, 0.75f, 217.f, 28.f };
	const FScalebornCombatMove CrunchCross{ TEXT("Fab/Paragon/CrunchCross"), 1.35f, 0.49f, 0.80f, 164.f, 17.f };
	const FScalebornCombatMove CrunchUppercut{ TEXT("Fab/Paragon/CrunchUppercut"), 1.35f, 0.37f, 0.80f, 148.f, 20.f };
	// Order matches the existing neutral, forward, side and back input directions.
	const FScalebornCombatMove* const DualFollowUps[2][4] = {
		{ &DualCross, &DualLunge, &DualRight, &DualLeft },
		{ &DualLeft, &DualCross, &DualLeft, &DualRight },
	};
	const FScalebornCombatMove AxeStrikes[BladeChainLength] = {
		{ TEXT("Fab/Warrax/Chop"), 1.60f, 0.50f, 0.80f, 223.f, 28.f },
		{ TEXT("Fab/Warrax/FollowThrough"), 1.64f, 0.55f, 0.81f, 228.f, 31.f },
		{ TEXT("Fab/Warrax/Finisher"), 1.52f, 0.48f, 0.81f, 238.f, 37.f },
	};
	const FScalebornCombatMove AxeHeavy{ TEXT("Fab/Warrax/Heavy"), 1.50f, 0.52f, 0.86f, 242.f, 41.f };
	const FName LandingRoll(TEXT("Fab/Recovery/LandingForwardRoll"));
	const FName LegacyLandingRoll(TEXT("Fab/Recovery/LandingRoll"));
	// Let the roll bring both feet back underneath Scarlett before handing off.
	constexpr float LandingRollMovementExitPhase = 0.98f;
	constexpr float LandingDrawPlayRate = 2.25f;
	constexpr float LandingDrawReadyPhase = 0.80f;
}

UScalebornRiderActionComponent::UScalebornRiderActionComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Katana(TEXT("/Game/DualSwordKit/Mesh/Katana_export_Katana_blade"));
	static ConstructorHelpers::FObjectFinder<USkeleton> KatanaSockets(TEXT("/Game/DualSwordKit/Mesh/UE4_Mannequin_Skeleton"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> FishingRod(TEXT("/Game/FishingPack/Maps/FishingPole"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> FishModel(TEXT("/Game/PIrateIsland/VFX/Static_Meshes/SM_Fish_01"));
	BladeMesh = Katana.Object;
	BladeSocketSkeleton = KatanaSockets.Object;
	RodMesh = FishingRod.Object;
	BobberMesh = Sphere.Object;
	FishingLineMesh = Cylinder.Object;
	CatchMesh = FishModel.Object;
	LoadWeaponMeshes();
}

void UScalebornRiderActionComponent::BeginPlay()
{
	Super::BeginPlay();
	Rider = Cast<ACharacter>(GetOwner());
	Animation = Rider ? Rider->FindComponentByClass<UScalebornRiderAnimationComponent>() : nullptr;
	if (Animation)
	{
		AddTickPrerequisiteComponent(Rider->GetMesh());
		Rider->OnTakeAnyDamage.AddDynamic(this, &UScalebornRiderActionComponent::OnOwnerDamaged);
		Rider->LandedDelegate.AddDynamic(this, &UScalebornRiderActionComponent::OnOwnerLanded);
	}
	else
	{
		SetComponentTickEnabled(false);
	}
}

void UScalebornRiderActionComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (Rider)
	{
		Rider->OnTakeAnyDamage.RemoveDynamic(this, &UScalebornRiderActionComponent::OnOwnerDamaged);
		Rider->LandedDelegate.RemoveDynamic(this, &UScalebornRiderActionComponent::OnOwnerLanded);
		ClearFishing();
	}
	UnlockMovement();
	Super::EndPlay(EndPlayReason);
}

bool UScalebornRiderActionComponent::IsOnFoot() const
{
	return Rider && !Animation->IsSeated() && Rider->GetController() && Rider->GetCharacterMovement()->IsMovingOnGround();
}

bool UScalebornRiderActionComponent::IsAirborne() const
{
	return Rider && !Animation->IsSeated() && Rider->GetController() && Rider->GetCharacterMovement()->IsFalling();
}

bool UScalebornRiderActionComponent::CanUseActions() const
{
	return Animation && !Animation->IsRideTransitionActive();
}

UStaticMeshComponent* UScalebornRiderActionComponent::MakeProp(FName Name, UStaticMesh* Mesh)
{
	if (!Mesh)
	{
		return nullptr;
	}
	UStaticMeshComponent* Prop = NewObject<UStaticMeshComponent>(Rider, Name);
	Prop->SetStaticMesh(Mesh);
	Prop->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Prop->SetCanEverAffectNavigation(false);
	Prop->SetupAttachment(Rider->GetRootComponent());
	Rider->AddInstanceComponent(Prop);
	Prop->RegisterComponent();
	return Prop;
}

void UScalebornRiderActionComponent::SetBladeStyle(EScalebornBladeStyle Style)
{
	if (Style == EScalebornBladeStyle::None && HasDrawnBlades() && Animation->GetActiveRiderAnimation() == BladeIdle)
	{
		Animation->StopRiderAnimation();
	}
	if (Style != EScalebornBladeStyle::None && !RightBlade && BladeMesh)
	{
		RightBlade = MakeProp(TEXT("RightKatana"), BladeMesh);
		LeftBlade = MakeProp(TEXT("LeftKatana"), BladeMesh);
		const auto FitBlade = [this](UStaticMeshComponent* Prop, FName SocketName, FName Hand)
		{
			const USkeletalMeshSocket* Socket = BladeSocketSkeleton ? BladeSocketSkeleton->FindSocket(SocketName) : nullptr;
			Prop->AttachToComponent(Rider->GetMesh(), FAttachmentTransformRules::SnapToTargetNotIncludingScale, Socket ? Socket->BoneName : Hand);
			if (Socket)
			{
				Prop->SetRelativeTransform(FTransform(Socket->RelativeRotation, Socket->RelativeLocation, Socket->RelativeScale));
			}
		};
		FitBlade(RightBlade, TEXT("RightKatanaHandSocket"), TEXT("hand_r"));
		FitBlade(LeftBlade, TEXT("LeftKatanaHandSocket"), TEXT("hand_l"));
	}
	BladeStyle = Style;
	if (RightBlade)
	{
		RightBlade->SetVisibility(Style == EScalebornBladeStyle::Dual);
		LeftBlade->SetVisibility(HasDrawnBlades());
	}
}

void UScalebornRiderActionComponent::ClearCombo()
{
	QueuedAttack.Reset();
	QueuedWeapon.Reset();
	QueuedEvade.Reset();
	bQueuedLandingBladeDraw = false;
	ActiveMove = nullptr;
	bComboHasKick = false;
}

bool UScalebornRiderActionComponent::BeginCombat(ECombatAction Action, FName Clip, bool bLoop, float PlayRate)
{
	const bool bStrike = Action == ECombatAction::Attack || Action == ECombatAction::DrawSlash;
	const bool bBowPhase = !Animation->IsSeated() && (Action == ECombatAction::BowDraw || Action == ECombatAction::BowFire);
	const bool bHoldCombatClip = bBowPhase || Action == ECombatAction::LandingDraw;
	if (!(bStrike || bHoldCombatClip ? Animation->PlayCombatAnimation(Clip, PlayRate, bHoldCombatClip)
		: Animation->PlayRiderAnimation(Clip, bLoop, PlayRate)))
	{
		return false;
	}
	if (!bStrike && Action != ECombatAction::BowDraw && Action != ECombatAction::BowAim && Action != ECombatAction::BowFire)
	{
		ClearCombo();
	}
	CombatAction = Action;
	ActionClip = Clip;
	Elapsed = 0.f;
	PhaseLength = Animation->GetClipLength(Clip) / PlayRate;
	bImpactApplied = false;
	return true;
}

void UScalebornRiderActionComponent::ToggleBlades()
{
	if (!CanUseActions() || (!IsOnFoot() && !IsAirborne()) || FishingPhase != EScalebornFishingPhase::Idle)
	{
		return;
	}
	if (IsLandingRollActive())
	{
		if (!HasDrawnBlades())
		{
			QueuedAttack.Reset();
			bQueuedLandingBladeDraw = true;
		}
		return;
	}
	if (QueueWeaponCombo(HasDrawnBlades() ? EComboWeapon::Unarmed : EComboWeapon::Blades))
	{
		return;
	}
	if (IsAimingBow())
	{
		EndBowAction();
	}
	if (CombatAction == ECombatAction::None)
	{
		if (IsAirborne() && !HasDrawnBlades())
		{
			BeginWeaponCombo(EComboWeapon::Blades);
			return;
		}
		SetEquippedWeapon(EScalebornRiderWeapon::None);
		DrawStyle = EScalebornBladeStyle::Dual;
		if (HasDrawnBlades())
		{
			const bool bSingle = BladeStyle == EScalebornBladeStyle::Single;
			BeginCombat(ECombatAction::Stow, bSingle ? StowSingle : StowBlades, false, bSingle ? 1.5f : 1.f);
		}
		else
		{
			BeginCombat(ECombatAction::Draw, DrawBlades);
		}
	}
}

bool UScalebornRiderActionComponent::BeginStrike(const FScalebornCombatMove& Move, int32 Index, const FVector& Facing)
{
	if (!BeginCombat(ECombatAction::Attack, Move.Clip, false, Move.PlayRate))
	{
		return false;
	}
	ComboIndex = Index;
	ActiveMove = &Move;
	if (!Facing.IsNearlyZero())
	{
		Rider->SetActorRotation(Facing.Rotation());
	}
	if (!IsAirborne())
	{
		Rider->GetCharacterMovement()->StopMovementImmediately();
	}
	return true;
}

bool UScalebornRiderActionComponent::BeginAttack(const FAttackRequest& Request, bool bContinue)
{
	const int32 Index = bContinue ? ComboIndex + 1 : 0;
	const FScalebornCombatMove* Move = nullptr;
	const FScalebornCombatMove* Fallback = nullptr;
	if (EquippedWeapon == EScalebornRiderWeapon::Bow && !Request.bKick)
	{
		BeginBowDraw(true);
		return IsAimingBow();
	}
	if (IsAirborne())
	{
		if (EquippedWeapon == EScalebornRiderWeapon::Axe)
		{
			Move = &AirAxe;
		}
		else if (HasDrawnBlades())
		{
			Move = BladeStyle == EScalebornBladeStyle::Single ? &AirSabre : &AirBlade;
			if (BladeStyle == EScalebornBladeStyle::Dual && !Request.bKick && Request.Direction == EAttackDirection::Forward)
			{
				Fallback = Move;
				Move = &CountessAir;
			}
		}
		else
		{
			Move = !Request.bKick ? &AirPunch : Request.Direction == EAttackDirection::Side ? &AirSpin : &AirKick;
		}
	}
	else if (EquippedWeapon == EScalebornRiderWeapon::Bow)
	{
		Move = Request.Direction == EAttackDirection::Side ? &BowSweep : &BowKick;
	}
	else if (EquippedWeapon == EScalebornRiderWeapon::Axe)
	{
		const int32 Step = Request.Direction == EAttackDirection::Side ? 1 : Index % BladeChainLength;
		Move = Request.bKick || Request.Direction == EAttackDirection::Back ? &AxeHeavy
			: Index % 4 == 3 || (Request.Direction == EAttackDirection::Forward && Index == 0) ? &AxeChase : &AxeStrikes[Step];
	}
	else if (HasDrawnBlades())
	{
		const auto& Chain = BladeStyle == EScalebornBladeStyle::Single ? SabreStrikes : SwordStrikes;
		int32 Step = Index % BladeChainLength;
		if (Request.bKick || Request.Direction == EAttackDirection::Side)
		{
			Step = 2;
		}
		else if (Request.Direction == EAttackDirection::Forward)
		{
			Step = 1;
		}
		else if (Request.Direction == EAttackDirection::Back)
		{
			Step = 0;
		}
		Move = &Chain[Step];
		const int32 DualStep = Index % 4;
		if (BladeStyle == EScalebornBladeStyle::Dual && DualStep != 0)
		{
			Fallback = Move;
			const EAttackDirection Direction = Request.bKick ? EAttackDirection::Side : Request.Direction;
			Move = DualStep == 3 ? &BladeReverse : DualFollowUps[DualStep - 1][static_cast<uint8>(Direction)];
			if (DualStep == 1 && Direction == EAttackDirection::Side)
			{
				Fallback = Move;
				Move = &CountessQuick;
			}
			else if (DualStep == 2 && Direction == EAttackDirection::Forward)
			{
				Fallback = Move;
				Move = &CountessBackhand;
			}
		}
	}
	else if (Request.bKick)
	{
		switch (Request.Direction)
		{
		case EAttackDirection::Forward:
			Fallback = &FrontKick;
			Move = Index % 3 == 1 ? &HighFrontKick : Index % 3 == 2 ? &AxeKick : &FrontKick;
			break;
		case EAttackDirection::Side:
			Fallback = &SideKick;
			Move = Index % 3 == 1 ? &Roundhouse : Index % 3 == 2 ? &SpinningKick : &SideKick;
			break;
		case EAttackDirection::Back: Move = bContinue ? &Sweep : &BackKick; break;
		default:
			Move = Index % 4 == 1 ? &Knee : Index % 4 == 2 ? &SpinningKick : Index % 4 == 3 ? &Sweep : &BodyKick;
			break;
		}
	}
	else
	{
		const FScalebornCombatMove* Chain[] = { &Jab, &Cross, &Hook, &Elbow };
		switch (Request.Direction)
		{
		case EAttackDirection::Forward: Move = Chain[(Index + 1) % UE_ARRAY_COUNT(Chain)]; break;
		case EAttackDirection::Side: Move = bContinue ? &Elbow : &Hook; break;
		case EAttackDirection::Back: Move = &Counter; break;
		default: Move = Chain[Index % UE_ARRAY_COUNT(Chain)]; break;
		}
		if (Index % 4 == 1 && Request.Direction == EAttackDirection::Forward)
		{
			Fallback = Move;
			Move = &CrunchCross;
		}
		else if (Index % 4 == 3 && Request.Direction == EAttackDirection::Neutral)
		{
			Fallback = Move;
			Move = &CrunchUppercut;
		}
	}
	if (!BeginStrike(*Move, Index, Request.Facing) && (!Fallback || Fallback == Move || !BeginStrike(*Fallback, Index, Request.Facing)))
	{
		return false;
	}
	bComboHasKick = EquippedWeapon == EScalebornRiderWeapon::None && !HasDrawnBlades()
		&& (Request.bKick || (bContinue && bComboHasKick));
	return true;
}

bool UScalebornRiderActionComponent::QueueWeaponCombo(EComboWeapon Weapon)
{
	if (CombatAction != ECombatAction::Attack && CombatAction != ECombatAction::DrawSlash
		&& CombatAction != ECombatAction::Evade && CombatAction != ECombatAction::BowFire)
	{
		return false;
	}
	QueuedWeapon = Weapon;
	bBowFollowUpQueued = false;
	return true;
}

bool UScalebornRiderActionComponent::BeginWeaponCombo(EComboWeapon Weapon)
{
	if (Weapon == EComboWeapon::Blades)
	{
		const bool bDual = bComboHasKick || EquippedWeapon == EScalebornRiderWeapon::Axe;
		DrawStyle = bDual ? EScalebornBladeStyle::Dual : EScalebornBladeStyle::Single;
		SetEquippedWeapon(EScalebornRiderWeapon::None);
		return BeginCombat(ECombatAction::DrawSlash, bDual ? DrawDualInCombo : DrawSingle, false, bDual ? 1.95f : 1.90f);
	}

	const EScalebornRiderWeapon NextWeapon = Weapon == EComboWeapon::Axe ? EScalebornRiderWeapon::Axe
		: Weapon == EComboWeapon::Bow ? EScalebornRiderWeapon::Bow : EScalebornRiderWeapon::None;
	SetEquippedWeapon(NextWeapon);
	if (EquippedWeapon != NextWeapon)
	{
		return false;
	}
	SetBladeStyle(EScalebornBladeStyle::None);
	const FAttackRequest Next = QueuedAttack.Get(FAttackRequest{});
	QueuedAttack.Reset();
	return BeginAttack(NextWeapon == EScalebornRiderWeapon::Bow ? FAttackRequest{} : Next, false);
}

bool UScalebornRiderActionComponent::UseBufferedCombatInput(bool bContinue)
{
	if (QueuedWeapon.IsSet())
	{
		const EComboWeapon NextWeapon = QueuedWeapon.GetValue();
		QueuedWeapon.Reset();
		if (BeginWeaponCombo(NextWeapon))
		{
			return true;
		}
	}
	if (QueuedEvade.IsSet())
	{
		const FVector Input = QueuedEvade.GetValue();
		QueuedEvade.Reset();
		if (BeginEvade(Input))
		{
			return true;
		}
	}
	if (!QueuedAttack.IsSet())
	{
		return false;
	}
	const FAttackRequest Next = QueuedAttack.GetValue();
	QueuedAttack.Reset();
	EndBowAction(false);
	return BeginAttack(Next, bContinue);
}

void UScalebornRiderActionComponent::Attack(bool bKick, const FVector2D& Stick)
{
	if (!CanUseActions() || FishingPhase != EScalebornFishingPhase::Idle || (!IsOnFoot() && !IsAirborne() && !Animation->IsSeated()))
	{
		return;
	}
	if (Animation->IsSeated())
	{
		if (EquippedWeapon == EScalebornRiderWeapon::Bow)
		{
			if (!bKick && GetMountedBowController())
			{
				RequestBowShot();
			}
		}
		else if (!bKick && CombatAction == ECombatAction::None
			&& BeginCombat(ECombatAction::MountedAttack, FName(*FString::Printf(TEXT("Riding/Magic/AS_Attack_%d"), MountedAttackIndex + 1))))
		{
			MountedAttackIndex = 1 - MountedAttackIndex;
		}
		return;
	}
	FAttackRequest Request;
	Request.bKick = bKick;
	if (Stick.SizeSquared() >= FMath::Square(0.30))
	{
		Request.Direction = FMath::Abs(Stick.X) > FMath::Abs(Stick.Y) ? EAttackDirection::Side
			: Stick.Y > 0.0 ? EAttackDirection::Forward : EAttackDirection::Back;
		const FRotator Camera(0.f, Rider->GetController()->GetControlRotation().Yaw, 0.f);
		Request.Facing = Camera.RotateVector(FVector(Stick.Y, Stick.X, 0.f)).GetSafeNormal();
	}
	if (IsLandingRollActive())
	{
		if (bKick || EquippedWeapon == EScalebornRiderWeapon::Bow)
		{
			bQueuedLandingBladeDraw = false;
			QueuedAttack = Request;
		}
	}
	else if (CombatAction == ECombatAction::Attack || CombatAction == ECombatAction::DrawSlash
		|| CombatAction == ECombatAction::Evade || CombatAction == ECombatAction::LandingDraw)
	{
		QueuedAttack = Request;
	}
	else if (IsAimingBow())
	{
		if (!bKick)
		{
			RequestBowShot();
		}
		else if (bBowShotQueued || CombatAction == ECombatAction::BowFire)
		{
			QueuedAttack = Request;
			bBowFollowUpQueued = false;
		}
		else
		{
			EndBowAction(false);
			ClearCombo();
			BeginAttack(Request, false);
		}
	}
	else if (CombatAction == ECombatAction::None || CombatAction == ECombatAction::Guard || CombatAction == ECombatAction::GuardIntro)
	{
		ClearCombo();
		BeginAttack(Request, false);
	}
}

void UScalebornRiderActionComponent::SetGuarding(bool bHeld)
{
	if (EquippedWeapon == EScalebornRiderWeapon::Bow)
	{
		SetBowAiming(bHeld);
		return;
	}
	bGuardHeld = bHeld;
	if (bHeld && CanUseActions() && IsOnFoot() && HasDrawnBlades() && CombatAction == ECombatAction::None)
	{
		BeginCombat(ECombatAction::GuardIntro, GuardStart);
	}
	else if (!bHeld && (CombatAction == ECombatAction::Guard || CombatAction == ECombatAction::GuardIntro))
	{
		Animation->StopRiderAnimation();
		CombatAction = ECombatAction::None;
	}
}

void UScalebornRiderActionComponent::EvadeOrCancel()
{
	if (!CanUseActions())
	{
		return;
	}
	if (FishingPhase != EScalebornFishingPhase::Idle)
	{
		if (FishingPhase != EScalebornFishingPhase::Stowing)
		{
			SetFishingPhase(EScalebornFishingPhase::Stowing, FishingClip(TEXT("A_TakingOffRodVar1")));
		}
		return;
	}
	const FVector Input = Rider->GetLastMovementInputVector();
	if ((IsOnFoot() || IsAirborne()) && (CombatAction == ECombatAction::Attack || CombatAction == ECombatAction::DrawSlash
		|| CombatAction == ECombatAction::BowFire))
	{
		QueuedEvade = Input;
		bBowFollowUpQueued = false;
		return;
	}
	if (IsAimingBow())
	{
		EndBowAction();
		ClearCombo();
		return;
	}
	if ((IsOnFoot() || IsAirborne()) && (CombatAction == ECombatAction::None || CombatAction == ECombatAction::Guard
		|| CombatAction == ECombatAction::GuardIntro))
	{
		BeginEvade(Input);
	}
}

bool UScalebornRiderActionComponent::BeginEvade(const FVector& Input)
{
	if (IsAirborne() && bAirEvadeUsed)
	{
		return false;
	}
	EndBowAction(false);
	if (IsAirborne())
	{
		if (!BeginCombat(ECombatAction::Evade, TEXT("Fab/AgileCombat/AirEvade"), false, 1.35f))
		{
			return false;
		}
		bAirEvadeUsed = true;
		const FVector Facing = Input.IsNearlyZero() ? Rider->GetActorForwardVector() : Input.GetSafeNormal2D();
		Rider->SetActorRotation(Facing.Rotation());
		Rider->LaunchCharacter(Facing * 900.f, true, false);
		return true;
	}
	const bool bBack = FVector::DotProduct(Input, Rider->GetActorForwardVector()) < -0.3;
	const double Side = FVector::DotProduct(Input, Rider->GetActorRightVector());
	const FName Clip = FMath::Abs(Side) > 0.65
		? FName(Side < 0.0 ? TEXT("Combat/Unarmed/Dodge_Roll/AS_Roll_L") : TEXT("Combat/Unarmed/Dodge_Roll/AS_Roll_R"))
		: EquippedWeapon == EScalebornRiderWeapon::Axe
		? FName(bBack ? TEXT("Fab/Warrax/DodgeBack") : TEXT("Fab/Warrax/DodgeForward"))
		: HasDrawnBlades() ? BladeClip(bBack ? TEXT("Anim_Back_Evade") : TEXT("Anim_Forward_Evade"))
		: FName(bBack ? TEXT("Combat/Unarmed/Dodge_Roll/AS_Roll_B") : TEXT("Combat/Unarmed/Dodge_Roll/AS_Roll_F"));
	return BeginCombat(ECombatAction::Evade, Clip);
}

void UScalebornRiderActionComponent::OnOwnerDamaged(AActor*, float Damage, const UDamageType*, AController*, AActor*)
{
	if (Damage <= 0.f || !CanUseActions() || IsLandingRollActive())
	{
		return;
	}
	if (FishingPhase != EScalebornFishingPhase::Idle)
	{
		ClearFishing();
	}
	if (CombatAction == ECombatAction::MountedBowEquip || CombatAction == ECombatAction::MountedBowStow)
	{
		SetEquippedWeapon(EScalebornRiderWeapon::None);
	}
	EndBowAction();
	if (Animation->IsSeated())
	{
		BeginCombat(ECombatAction::React, TEXT("Riding/Bow_Arrow/Hit_React/AS_React_1"));
	}
	else if (IsOnFoot())
	{
		const bool bBlocked = CombatAction == ECombatAction::Guard || CombatAction == ECombatAction::GuardIntro;
		BeginCombat(ECombatAction::React, bBlocked ? GuardHit : FName(TEXT("Mannequin/Rifle/HitReact/MM_HitReact_Front_Med_01")));
	}
}

void UScalebornRiderActionComponent::OnOwnerLanded(const FHitResult& Hit)
{
	if (!CanUseActions() || Animation->IsSeated() || !Rider->GetController())
	{
		return;
	}
	const UCharacterMovementComponent* Movement = Rider->GetCharacterMovement();
	if (Movement->IsInWater() || (!Animation->IsPlayingFallLoop() && -Movement->GetGravitySpaceZ(Movement->Velocity) < HardLandingSpeed))
	{
		return;
	}
	const AActor* Surface = Hit.GetActor();
	const UClass* WaterBody = FindObject<UClass>(nullptr, TEXT("/Script/Water.WaterBody"));
	if (Surface && WaterBody && Surface->IsA(WaterBody))
	{
		return;
	}
	// Landed fires before character movement switches out of falling and clears downward speed.
	PendingLandingVelocity = Movement->Velocity;
}

void UScalebornRiderActionComponent::StartLandingRecovery(const FVector& ImpactVelocity)
{
	UCharacterMovementComponent* Movement = Rider->GetCharacterMovement();
	if (!IsOnFoot() || Movement->IsInWater())
	{
		return;
	}
	EndBowAction();
	if (-Movement->GetGravitySpaceZ(ImpactVelocity) < HardLandingSpeed)
	{
		Animation->PlaySoftLanding();
		return;
	}
	if (!Animation->PlayCombatAnimation(LandingRoll, 1.f, /*bHoldUntilEnd=*/true)
		&& !Animation->PlayCombatAnimation(LegacyLandingRoll, 1.7f, /*bHoldUntilEnd=*/true))
	{
		return;
	}
	ClearFishing();
	CombatAction = ECombatAction::LandingRoll;
	ClearCombo();
	Movement->StopMovementImmediately();
	Rider->StopJumping();
	const FVector Travel = Movement->ProjectToGravityFloor(ImpactVelocity);
	if (Travel.SizeSquared() > FMath::Square(100.0))
	{
		Rider->SetActorRotation(FRotationMatrix::MakeFromXZ(Travel, -Movement->GetGravityDirection()).Rotator());
	}
	LockMovement();
}

bool UScalebornRiderActionComponent::ApplyAttackImpact(bool bMounted)
{
	APawn* Dragon = bMounted ? Cast<APawn>(Rider->GetAttachParentActor()) : nullptr;
	APlayerController* PC = Cast<APlayerController>(Dragon ? Dragon->GetController() : Rider->GetController());
	FCollisionQueryParams Query(SCENE_QUERY_STAT(ScarlettAttack), false, Rider);
	TArray<AActor*> AttachedActors;
	Rider->GetAttachedActors(AttachedActors);
	Query.AddIgnoredActors(AttachedActors);
	Query.AddIgnoredActor(Dragon);
	FVector Start = Rider->GetActorLocation() + FVector(0, 0, 16);
	FVector End = Start + Rider->GetActorForwardVector() * (ActiveMove ? ActiveMove->Reach : 145.f);
	if (bMounted && PC)
	{
		FVector ViewLocation;
		FRotator ViewRotation;
		PC->GetPlayerViewPoint(ViewLocation, ViewRotation);
		FHitResult Aim;
		End = ViewLocation + ViewRotation.Vector() * 3500.0;
		if (GetWorld()->LineTraceSingleByChannel(Aim, ViewLocation, End, ECC_Visibility, Query))
		{
			End = Aim.ImpactPoint + ViewRotation.Vector() * 2.0;
		}
		Start = Rider->GetMesh()->GetSocketLocation(TEXT("hand_r"));
	}
	const FCollisionShape HitShape = FCollisionShape::MakeSphere(bMounted ? 22.f : 35.f);
	FHitResult Obstacle;
	if (GetWorld()->SweepSingleByObjectType(Obstacle, Start, End, FQuat::Identity, FCollisionObjectQueryParams(ECC_WorldStatic), HitShape, Query))
	{
		End = Obstacle.Location;
	}
	FCollisionObjectQueryParams Targets;
	Targets.AddObjectTypesToQuery(ECC_Pawn);
	Targets.AddObjectTypesToQuery(ECC_WorldDynamic);
	Targets.AddObjectTypesToQuery(ECC_PhysicsBody);
	TArray<FHitResult> Hits;
	GetWorld()->SweepMultiByObjectType(Hits, Start, End, FQuat::Identity, Targets, HitShape, Query);
	for (const FHitResult& Hit : Hits)
	{
		AActor* Target = Hit.GetActor();
		if (Target && Target->CanBeDamaged() && (Target->IsA<APawn>() || Target->ActorHasTag(TEXT("ScalebornDamageable"))))
		{
			const float Damage = bMounted ? 32.f : ActiveMove ? ActiveMove->Damage : 12.f;
			UGameplayStatics::ApplyPointDamage(Target, Damage, (End - Start).GetSafeNormal(), Hit, PC, Rider, UDamageType::StaticClass());
			return true;
		}
	}
	return false;
}

void UScalebornRiderActionComponent::TickCombat()
{
	if (CombatAction == ECombatAction::None)
	{
		if (EquippedWeapon != EScalebornRiderWeapon::None)
		{
			TickWeaponLocomotion();
			return;
		}
		const bool bIdleDrawn = HasDrawnBlades() && IsOnFoot() && Rider->GetVelocity().SizeSquared2D() < FMath::Square(25.0);
		const FName Active = Animation->GetActiveRiderAnimation();
		if (bIdleDrawn && Active.IsNone())
		{
			Animation->PlayRiderAnimation(BladeIdle, true);
		}
		else if (!bIdleDrawn && Active == BladeIdle)
		{
			Animation->StopRiderAnimation();
		}
		return;
	}
	const bool bAirAction = IsAirborne() && (IsAimingBow() || CombatAction == ECombatAction::Attack
		|| CombatAction == ECombatAction::Evade || CombatAction == ECombatAction::DrawSlash || CombatAction == ECombatAction::Stow);
	if (!Animation->IsSeated() && !IsOnFoot() && !bAirAction)
	{
		EndBowAction(false);
		Animation->StopRiderAnimation();
		CombatAction = ECombatAction::None;
		ClearCombo();
		return;
	}

	const float Progress = Elapsed / FMath::Max(PhaseLength, 0.01f);
	if (CombatAction == ECombatAction::MountedBowEquip || CombatAction == ECombatAction::MountedBowStow)
	{
		TickMountedBowEquipment(Progress);
		return;
	}
	if (IsAimingBow())
	{
		TickBow(Progress);
		return;
	}
	const bool bLandingDraw = CombatAction == ECombatAction::LandingDraw;
	if ((bLandingDraw || CombatAction == ECombatAction::Draw || CombatAction == ECombatAction::DrawSlash
		|| CombatAction == ECombatAction::Stow) && Progress >= 0.48f)
	{
		const EScalebornBladeStyle Wanted = CombatAction == ECombatAction::Stow ? EScalebornBladeStyle::None : DrawStyle;
		if (BladeStyle != Wanted)
		{
			SetBladeStyle(Wanted);
		}
	}
	if (CombatAction == ECombatAction::DrawSlash && Progress >= 0.80f && BeginAttack(FAttackRequest{}, false))
	{
		return;
	}
	if (bLandingDraw && Progress >= LandingDrawReadyPhase && UseBufferedCombatInput(false))
	{
		return;
	}
	if (CombatAction == ECombatAction::MountedAttack && !bImpactApplied && Progress >= 0.53f)
	{
		bImpactApplied = true;
		ApplyAttackImpact(true);
	}
	else if (CombatAction == ECombatAction::Attack && ActiveMove && !bImpactApplied
		&& Progress >= ActiveMove->Impact && Progress < FMath::Min(ActiveMove->Link, ActiveMove->Impact + 0.26f))
	{
		// A lunge may carry Scarlett past a target before the end of the swing.
		bImpactApplied = ApplyAttackImpact(false);
	}
	if (((CombatAction == ECombatAction::Attack && ActiveMove && Progress >= ActiveMove->Link)
		|| (CombatAction == ECombatAction::Evade && Progress >= 0.58f)) && UseBufferedCombatInput(CombatAction == ECombatAction::Attack))
	{
		return;
	}
	if (Progress < (bLandingDraw ? LandingDrawReadyPhase : 1.f) || CombatAction == ECombatAction::Guard)
	{
		return;
	}
	CombatAction = ECombatAction::None;
	ClearCombo();
	if (bGuardHeld && HasDrawnBlades() && IsOnFoot())
	{
		BeginCombat(ECombatAction::Guard, GuardLoop, true);
	}
}

bool UScalebornRiderActionComponent::FindFishingSpot(FVector& Spot, FVector& Bank) const
{
	const FVector Feet = Rider->GetActorLocation() - FVector(0, 0, Rider->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	const AController* PC = Rider->GetController();
	const FVector Forward = PC ? FRotator(0, PC->GetControlRotation().Yaw, 0).Vector() : Rider->GetActorForwardVector();
	FCollisionQueryParams Query(SCENE_QUERY_STAT(FishingShore), false, Rider);
	// The Water plugin's ocean surface also answers static collision queries. The depth test needs the ground below it.
	if (UClass* WaterBody = FindObject<UClass>(nullptr, TEXT("/Script/Water.WaterBody")))
	{
		for (TActorIterator<AActor> Body(GetWorld(), WaterBody); Body; ++Body)
		{
			Query.AddIgnoredActor(*Body);
		}
	}
	const FCollisionObjectQueryParams StaticObjects(ECC_WorldStatic);
	for (TActorIterator<APhysicsVolume> Volume(GetWorld()); Volume; ++Volume)
	{
		if (!Volume->bWaterVolume)
		{
			continue;
		}
		FVector Origin, Extent;
		Volume->GetActorBounds(false, Origin, Extent);
		const double Surface = Origin.Z + Extent.Z - 20.0;
		if (Feet.Z < Surface - 12.0 || Feet.Z > Surface + 360.0)
		{
			continue;
		}
		for (const double Yaw : {0.0, -30.0, 30.0, -57.0, 57.0})
		{
			const FVector Direction = Forward.RotateAngleAxis(Yaw, FVector::UpVector);
			for (const double Distance : {620.0, 420.0, 825.0})
			{
				FVector Candidate = Feet + Direction * Distance;
				Candidate.Z = Surface;
				if (!Volume->EncompassesPoint(Candidate - FVector(0, 0, 14)))
				{
					continue;
				}
				FHitResult Hit;
				const bool bDry = GetWorld()->LineTraceSingleByObjectType(Hit, Candidate + FVector(0, 0, 850),
					Candidate - FVector(0, 0, 28), StaticObjects, Query);
				const bool bBlocked = GetWorld()->LineTraceSingleByObjectType(Hit, Feet + FVector(0, 0, 130),
					Candidate + FVector(0, 0, 12), StaticObjects, Query);
				if (!bDry && !bBlocked)
				{
					Spot = Candidate;
					Bank = Direction;
					return true;
				}
			}
		}
	}
	return false;
}

void UScalebornRiderActionComponent::Fish()
{
	if (!CanUseActions() || !IsOnFoot())
	{
		return;
	}
	switch (FishingPhase)
	{
	case EScalebornFishingPhase::Idle:
	{
		FVector Direction;
		if (CombatAction != ECombatAction::None)
		{
			return;
		}
		if (!FindFishingSpot(FishingSpot, Direction))
		{
			ShowMessage(TEXT("Face open water from the shore or a dock."));
			return;
		}
		SetBladeStyle(EScalebornBladeStyle::None);
		SetEquippedWeapon(EScalebornRiderWeapon::None);
		Rider->GetCharacterMovement()->StopMovementImmediately();
		Rider->SetActorRotation(Direction.Rotation());
		SetFishingPhase(EScalebornFishingPhase::Equipping, FishingClip(TEXT("A_TakingOutRodVar1")));
		if (FishingPhase == EScalebornFishingPhase::Equipping)
		{
			LockMovement();
		}
		break;
	}
	case EScalebornFishingPhase::Waiting:
		ShowMessage(TEXT("Too early. Wait for a bite."));
		SetFishingPhase(EScalebornFishingPhase::Lost, FishingClip(TEXT("A_LosingTheFish")));
		break;
	case EScalebornFishingPhase::Bite:
		SetFishingPhase(EScalebornFishingPhase::Reeling, FishingClip(TEXT("A_BattlingFish")));
		break;
	default:
		break;
	}
}

void UScalebornRiderActionComponent::LockMovement()
{
	if (AController* Controller = Rider->GetController())
	{
		Controller->SetIgnoreMoveInput(true);
		MovementLockController = Controller;
	}
}

void UScalebornRiderActionComponent::UnlockMovement()
{
	if (AController* Controller = MovementLockController.Get())
	{
		Controller->SetIgnoreMoveInput(false);
	}
	MovementLockController.Reset();
}

void UScalebornRiderActionComponent::SetFishingPhase(EScalebornFishingPhase Phase, FName Clip, bool bLoop, float Time)
{
	if (!Animation->PlayRiderAnimation(Clip, bLoop))
	{
		ClearFishing();
		return;
	}
	FishingPhase = Phase;
	ActionClip = Clip;
	Elapsed = 0.f;
	PhaseLength = Time > 0.f ? Time : Animation->GetClipLength(Clip);
	if (!Rod)
	{
		Rod = MakeProp(TEXT("ScarlettFishingRod"), RodMesh);
		Bobber = MakeProp(TEXT("ScarlettFishingFloat"), BobberMesh);
		FishingLine = MakeProp(TEXT("ScarlettFishingLine"), FishingLineMesh);
		CatchProp = MakeProp(TEXT("ScarlettCatch"), CatchMesh);
		if (Rod)
		{
			Rod->AttachToComponent(Rider->GetMesh(), FAttachmentTransformRules::SnapToTargetNotIncludingScale, TEXT("ik_hand_gun"));
		}
		if (CatchProp)
		{
			CatchProp->AttachToComponent(Rider->GetMesh(), FAttachmentTransformRules::SnapToTargetNotIncludingScale, TEXT("hand_l"));
			CatchProp->SetRelativeLocation(FVector(4, 0, 4));
		}
	}
}

void UScalebornRiderActionComponent::ShowMessage(const FString& Message) const
{
	if (GEngine && Rider && Rider->IsLocallyControlled())
	{
		const uint64 MessageKey = GetUniqueID();
		GEngine->AddOnScreenDebugMessage(MessageKey, 3.f, FColor::White, Message);
	}
}

void UScalebornRiderActionComponent::UpdateFishingProps()
{
	const bool bOnWater = FishingPhase == EScalebornFishingPhase::Waiting || FishingPhase == EScalebornFishingPhase::Bite
		|| FishingPhase == EScalebornFishingPhase::Reeling || (FishingPhase == EScalebornFishingPhase::Casting && Elapsed >= PhaseLength * 0.48f);
	if (CatchProp)
	{
		CatchProp->SetVisibility(FishingPhase == EScalebornFishingPhase::Landing && Elapsed > PhaseLength * 0.33f);
	}
	if (Rod)
	{
		const bool bHasRod = (FishingPhase != EScalebornFishingPhase::Equipping || Elapsed > PhaseLength * 0.3f)
			&& (FishingPhase != EScalebornFishingPhase::Stowing || Elapsed < PhaseLength * 0.53f);
		Rod->SetVisibility(bHasRod);
		RodTip = Rod->GetComponentTransform().TransformPosition(FVector(0, RodMesh->GetBoundingBox().Min.Y, 0));
	}
	if (Bobber && FishingLine)
	{
		Bobber->SetVisibility(bOnWater);
		FishingLine->SetVisibility(bOnWater && Rod != nullptr);
		if (bOnWater)
		{
			const double Dip = FishingPhase == EScalebornFishingPhase::Bite ? -8.0 : 2.0;
			const FVector Float = FishingSpot + FVector(0, 0, Dip + 3.0 * FMath::Sin(GetWorld()->GetTimeSeconds() * 7.0));
			Bobber->SetWorldLocation(Float);
			Bobber->SetWorldScale3D(FVector(0.075));
			const FVector Line = Float - RodTip;
			FishingLine->SetWorldLocationAndRotation((RodTip + Float) * 0.5, FQuat::FindBetweenNormals(FVector::UpVector, Line.GetSafeNormal()));
			FishingLine->SetWorldScale3D(FVector(0.005, 0.005, Line.Size() / 100.0));
		}
	}
}

void UScalebornRiderActionComponent::ClearFishing()
{
	if (FishingPhase != EScalebornFishingPhase::Idle)
	{
		UnlockMovement();
	}
	FishingPhase = EScalebornFishingPhase::Idle;
	for (UStaticMeshComponent* Prop : {Rod.Get(), Bobber.Get(), FishingLine.Get(), CatchProp.Get()})
	{
		if (Prop)
		{
			Prop->SetVisibility(false);
		}
	}
}

void UScalebornRiderActionComponent::TickFishing()
{
	if (!IsOnFoot() || Rider->GetController() != MovementLockController.Get())
	{
		ClearFishing();
		Animation->StopRiderAnimation();
		return;
	}
	UpdateFishingProps();
	if (Elapsed < PhaseLength)
	{
		return;
	}
	switch (FishingPhase)
	{
	case EScalebornFishingPhase::Equipping:
		SetFishingPhase(EScalebornFishingPhase::Casting, FishingClip(TEXT("A_Cast1Var1")));
		break;
	case EScalebornFishingPhase::Casting:
		SetFishingPhase(EScalebornFishingPhase::Waiting, FishingClip(TEXT("A_IdleVar1")), true, FMath::FRandRange(2.0f, 3.25f));
		ShowMessage(TEXT("Wait for a bite. Q packs up the rod."));
		break;
	case EScalebornFishingPhase::Waiting:
		SetFishingPhase(EScalebornFishingPhase::Bite, FishingClip(TEXT("A_FishBite1")));
		ShowMessage(TEXT("Bite! Press F to reel in."));
		break;
	case EScalebornFishingPhase::Bite:
		ShowMessage(TEXT("The fish got away."));
		SetFishingPhase(EScalebornFishingPhase::Lost, FishingClip(TEXT("A_LosingTheFish")));
		break;
	case EScalebornFishingPhase::Reeling:
		SetFishingPhase(EScalebornFishingPhase::Landing, FishingClip(TEXT("A_PullOut1")));
		break;
	case EScalebornFishingPhase::Landing:
		++FishCaught;
		ShowMessage(FString::Printf(TEXT("Fish caught: %d"), FishCaught));
		SetFishingPhase(EScalebornFishingPhase::Stowing, FishingClip(TEXT("A_TakingOffRodVar1")));
		break;
	case EScalebornFishingPhase::Lost:
		SetFishingPhase(EScalebornFishingPhase::Stowing, FishingClip(TEXT("A_TakingOffRodVar1")));
		break;
	case EScalebornFishingPhase::Stowing:
		ClearFishing();
		Animation->StopRiderAnimation();
		break;
	default:
		break;
	}
}

void UScalebornRiderActionComponent::ResetActions()
{
	ClearFishing();
	EndBowAction(false);
	UnlockMovement();
	PendingLandingVelocity.Reset();
	SetBladeStyle(EScalebornBladeStyle::None);
	SetEquippedWeapon(EScalebornRiderWeapon::None);
	bGuardHeld = false;
	bAirEvadeUsed = false;
	ClearCombo();
	CombatAction = ECombatAction::None;
	if (Animation && !Animation->IsRideTransitionActive())
	{
		Animation->StopRiderAnimation();
	}
}

void UScalebornRiderActionComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction)
{
	Super::TickComponent(DeltaTime, TickType, TickFunction);
	ON_SCOPE_EXIT { TickBowstring(DeltaTime); };
	if (bAirEvadeUsed && IsOnFoot())
	{
		bAirEvadeUsed = false;
	}
	if (IsLandingRollActive())
	{
		const bool bCanAct = CanUseActions();
		const bool bCanResume = bCanAct && IsOnFoot() && Rider->GetController() == MovementLockController.Get()
			&& !Rider->GetCharacterMovement()->IsInWater();
		const FName Active = Animation->GetActiveRiderAnimation();
		const bool bPlayingLandingRoll = Active == LandingRoll || Active == LegacyLandingRoll;
		if (bCanAct && bPlayingLandingRoll)
		{
			if (bCanResume)
			{
				if (!Animation->TryBlendToLocomotion(LandingRollMovementExitPhase))
				{
					return;
				}
			}
			else
			{
				Animation->StopRiderAnimation();
			}
		}
		UnlockMovement();
		CombatAction = ECombatAction::None;
		// Movement and buffered actions share the same recovery frame.
		if (bCanResume && (bPlayingLandingRoll || Active.IsNone()) && !PendingLandingVelocity.IsSet())
		{
			if (bQueuedLandingBladeDraw)
			{
				SetEquippedWeapon(EScalebornRiderWeapon::None);
				DrawStyle = EScalebornBladeStyle::Dual;
				if (BeginCombat(ECombatAction::LandingDraw, DrawDualInCombo, false, LandingDrawPlayRate)
					|| BeginCombat(ECombatAction::LandingDraw, DrawBlades, false, 4.f))
				{
					return;
				}
			}
			else if (UseBufferedCombatInput(false))
			{
				return;
			}
		}
		ClearCombo();
	}
	if (PendingLandingVelocity.IsSet())
	{
		const FVector ImpactVelocity = PendingLandingVelocity.GetValue();
		PendingLandingVelocity.Reset();
		if (CanUseActions())
		{
			StartLandingRecovery(ImpactVelocity);
			if (IsLandingRollActive())
			{
				return;
			}
		}
	}
	if (!CanUseActions())
	{
		EndBowAction(false);
		return;
	}
	Elapsed += DeltaTime;
	const bool bInAction = CombatAction != ECombatAction::None || FishingPhase != EScalebornFishingPhase::Idle;
	const bool bLooping = CombatAction == ECombatAction::Guard || CombatAction == ECombatAction::BowAim
		|| FishingPhase == EScalebornFishingPhase::Waiting;
	if (bInAction && (bLooping || Elapsed + 0.22f < PhaseLength) && Animation->GetActiveRiderAnimation() != ActionClip)
	{
		if (CombatAction == ECombatAction::MountedBowEquip || CombatAction == ECombatAction::MountedBowStow)
		{
			SetEquippedWeapon(EScalebornRiderWeapon::None);
		}
		EndBowAction(false);
		ClearFishing();
		CombatAction = ECombatAction::None;
		ClearCombo();
		return;
	}
	if (FishingPhase == EScalebornFishingPhase::Idle)
	{
		TickCombat();
	}
	else
	{
		TickFishing();
	}
}
