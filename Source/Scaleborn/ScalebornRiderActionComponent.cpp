#include "ScalebornRiderActionComponent.h"
#include "ScalebornPlayerController.h"

#include "Animation/Skeleton.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/SkeletalMeshSocket.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "Engine/OverlapResult.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/DamageType.h"
#include "ScalebornWater.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/ScopeExit.h"
#include "ScalebornFabGameplay.h"
#include "ScalebornRiderAnimationComponent.h"
#include "ScalebornGuardBreakDamage.h"
#include "ScalebornInventory.h"
#include "ScalebornWorldBoss.h"
#include "ScalebornBiteDamage.h"
#include "UObject/ConstructorHelpers.h"

DEFINE_LOG_CATEGORY_STATIC(LogScalebornMelee, Log, All);

namespace
{
	bool CanHitWithMelee(const AActor* Target)
	{
		return IsValid(Target) && Target->CanBeDamaged()
			&& (Target->IsA<APawn>() || Target->ActorHasTag(TEXT("ScalebornDamageable")));
	}

	bool CanHitWithMelee(const AActor* Target, const UPrimitiveComponent* Part)
	{
		if (!CanHitWithMelee(Target)) return false;
		const auto* Boss = Cast<AScalebornWorldBoss>(Target);
		return !Boss || Boss->AcceptsHitComponent(Part);
	}

	bool IsMeleePathBlocked(const UWorld& World, const FVector& Start, const FVector& End, const FCollisionQueryParams& Query)
	{
		FCollisionResponseParams Response(ECR_Ignore);
		Response.CollisionResponse.SetResponse(ECC_WorldStatic, ECR_Block);
		return World.LineTraceTestByChannel(Start, End, ECC_Pawn, Query, Response);
	}

	FVector MeleeBodyPoint(const AActor& Target, double Height, const UPrimitiveComponent* Part)
	{
		if (const auto* Boss = Cast<AScalebornWorldBoss>(&Target); Part && Boss && Boss->UsesSkeletalHitTargets())
		{
			FVector Closest;
			const FVector Probe(Boss->GetActorLocation().X, Boss->GetActorLocation().Y, Height);
			return Part->GetClosestPointOnCollision(Probe, Closest) >= 0.f ? Closest : Part->Bounds.Origin;
		}
		FVector Body = Target.GetActorLocation();
		if (const ACharacter* Character = Cast<ACharacter>(&Target))
		{
			const UCapsuleComponent* Capsule = Character->GetCapsuleComponent();
			Body = Capsule->GetComponentLocation();
			const double HalfCore = FMath::Max(0.0, Capsule->GetScaledCapsuleHalfHeight() - 18.0);
			Body.Z = FMath::Clamp(Height, Body.Z - HalfCore, Body.Z + HalfCore);
		}
		return Body;
	}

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
	const FScalebornCombatMove LeadJab{ TEXT("Mixamo/Unarmed_Combat/Lead_Jab"), 1.55f, 0.43f, 0.75f, 130.f, 10.f };
	const FScalebornCombatMove FieldUppercut{ TEXT("Mixamo/Unarmed_Combat/Uppercut"), 1.55f, 0.40f, 0.75f, 133.f, 18.f };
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
	const FScalebornCombatMove FieldCross{ TEXT("Mixamo/Field_Combat/Cross_Punch"), 2.55f, .56f, .78f, 140.f, 12.f };
	const FScalebornCombatMove FieldHook{ TEXT("Mixamo/Field_Combat/Hook_Punch"), 2.55f, .58f, .80f, 135.f, 14.f };
	const FScalebornCombatMove FieldKick{ TEXT("Mixamo/Field_Combat/Kicking"), 2.45f, .54f, .79f, 165.f, 17.f };
	const FScalebornCombatMove FieldSweep{ TEXT("Mixamo/Field_Combat/Leg_Sweep"), 2.38f, .48f, .78f, 180.f, 21.f };
	const FScalebornCombatMove FieldSlash{ TEXT("Mixamo/Field_Combat/Stable_Sword_Inward_Slash"), 2.45f, .31f, .76f, 215.f, 24.f };
	const FScalebornCombatMove FieldDagger{ TEXT("Mixamo/Field_Combat/Double_Dagger_Stab"), 2.55f, .40f, .78f, 177.f, 26.f };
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
	const FScalebornCombatMove KatanaAerialCombo{ TEXT("Combat/Sword/Air/AerialCombo"), 1.65f, .22f, .88f, 205.f, 16.f };
	constexpr float KatanaAerialFollowImpact = .70f;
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
	const FScalebornCombatMove CrowdSpin{ TEXT("Fab/Paragon/CrowdSpin"), 1.12f, .44f, .82f, 205.f, 30.f, false, false, 360.f };
	const FScalebornCombatMove SwordSweepHeavy{ TEXT("Fab/Paragon/SwordSweepHeavy"), 1.22f, .48f, .85f, 230.f, 42.f, true, false, 220.f };
	const FScalebornCombatMove DashSlash{ TEXT("Fab/Paragon/DashSlash"), 1.12f, .52f, .80f, 178.f, 29.f, false, false, 0.f, 270.f };
	const FScalebornCombatMove CountessQuick{ TEXT("Fab/Paragon/CountessQuick"), 1.20f, 0.25f, 0.78f, 208.f, 25.f };
	const FScalebornCombatMove CountessBackhand{ TEXT("Fab/Paragon/CountessBackhand"), 1.25f, 0.22f, 0.79f, 212.f, 28.f };
	const FScalebornCombatMove CountessAir{ TEXT("Fab/Paragon/CountessAir"), 1.30f, 0.28f, 0.75f, 217.f, 28.f };
	const FScalebornCombatMove CrunchCross{ TEXT("Fab/Paragon/CrunchCross"), 1.35f, 0.49f, 0.80f, 164.f, 17.f };
	const FScalebornCombatMove CrunchUppercut{ TEXT("Fab/Paragon/CrunchUppercut"), 1.35f, 0.37f, 0.80f, 148.f, 20.f };
	const FScalebornCombatMove GuardBreak{ TEXT("Fab/Paragon/GuardBreak"), 1.10f, 0.42f, 0.82f, 200.f, 34.f, true };
	const FScalebornCombatMove GuardBreakFinisher{ TEXT("Fab/Paragon/GuardBreakFinisher"), 1.15f, 0.48f, 0.82f, 225.f, 42.f, true };
	const FScalebornCombatMove MovingBlade[] = {
		{ TEXT("Fab/Paragon/MovingBladeA"), 1.25f, 0.32f, 0.72f, 205.f, 24.f, false, true },
		{ TEXT("Fab/Paragon/MovingBladeB"), 1.25f, 0.27f, 0.74f, 211.f, 26.f, false, true },
		{ TEXT("Fab/Paragon/MovingBladeC"), 1.25f, 0.23f, 0.77f, 215.f, 29.f, false, true },
	};
	const FScalebornCombatMove MovingBladeFast[] = {
		{ TEXT("Fab/Paragon/MovingBladeFastA"), 1.25f, 0.36f, 0.68f, 205.f, 21.f, false, true },
		{ TEXT("Fab/Paragon/MovingBladeFastB"), 1.25f, 0.31f, 0.70f, 211.f, 23.f, false, true },
		{ TEXT("Fab/Paragon/MovingBladeFastC"), 1.25f, 0.30f, 0.71f, 213.f, 25.f, false, true },
		{ TEXT("Fab/Paragon/MovingBladeFastD"), 1.25f, 0.25f, 0.74f, 222.f, 28.f, false, true },
	};
	const FScalebornCombatMove MovingBladeHeavy[] = {
		{ TEXT("Fab/Paragon/MovingBladeHeavyA"), 1.22f, 0.25f, 0.77f, 222.f, 32.f, true, true },
		{ TEXT("Fab/Paragon/MovingBladeHeavyB"), 1.22f, 0.22f, 0.78f, 227.f, 35.f, true, true },
		{ TEXT("Fab/Paragon/MovingBladeHeavyC"), 1.22f, 0.23f, 0.81f, 233.f, 38.f, true, true },
		{ TEXT("Fab/Paragon/MovingBladeHeavyD"), 1.22f, 0.28f, 0.82f, 239.f, 42.f, true, true },
	};
	const FName MovingBladeRecoverA(TEXT("Fab/Paragon/MovingBladeRecoverA"));
	const FName MovingBladeRecoverB(TEXT("Fab/Paragon/MovingBladeRecoverB"));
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
	const FScalebornCombatMove PolearmStrikes[BladeChainLength] = {
		{ TEXT("Fab/Paragon/PolearmFirst"), 1.35f, 0.28f, 0.70f, 278.f, 25.f },
		{ TEXT("Fab/Paragon/PolearmSecond"), 1.35f, 0.33f, 0.73f, 295.f, 28.f },
		{ TEXT("Fab/Paragon/PolearmSweep"), 1.32f, 0.39f, 0.78f, 310.f, 31.f },
	};
	const FScalebornCombatMove PolearmLunge{ TEXT("Fab/Paragon/PolearmLunge"), 1.4f, 0.36f, 0.79f, 330.f, 36.f };
	const FScalebornCombatMove SpearStrikes[BladeChainLength] = {
		{ TEXT("Weapons/New/SpearThrust"), 1.28f, 0.36f, 0.73f, 305.f, 25.f },
		{ TEXT("Weapons/New/SpearSweep"), 1.20f, 0.42f, 0.78f, 295.f, 28.f },
		{ TEXT("Weapons/New/SpearRising"), 1.25f, 0.43f, 0.76f, 285.f, 30.f },
	};
	const FScalebornCombatMove StaffStrikes[BladeChainLength] = {
		{ TEXT("Weapons/New/SpearSweep"), 1.40f, 0.42f, 0.75f, 256.f, 22.f },
		{ TEXT("Weapons/New/SpearRising"), 1.37f, 0.43f, 0.79f, 243.f, 26.f },
		{ TEXT("Weapons/New/SpearOverhead"), 1.34f, 0.50f, 0.81f, 255.f, 30.f },
	};
	const FScalebornCombatMove SpearHeavy{ TEXT("Weapons/New/SpearOverhead"), 1.16f, 0.50f, 0.83f, 292.f, 37.f, true };
	const FScalebornCombatMove HammerStrikes[BladeChainLength] = {
		{ TEXT("Weapons/New/HammerStrike1"), 1.17f, 0.63f, 0.81f, 250.f, 34.f },
		{ TEXT("Weapons/New/HammerStrike2"), 1.25f, 0.45f, 0.78f, 252.f, 38.f },
		{ TEXT("Weapons/New/HammerStrike3"), 1.12f, 0.54f, 0.78f, 257.f, 42.f },
	};
	const FScalebornCombatMove HammerHeavy{ TEXT("Weapons/New/HammerHeavy"), 1.02f, 0.56f, 0.83f, 264.f, 50.f, true };
	constexpr TCHAR HammerPackPrefix[] = TEXT("Weapons/Hammer/");
	const FName HammerGuard(TEXT("Weapons/Hammer/AS_1-Places_its_guard"));
	const FName HammerHolster(TEXT("Weapons/Hammer/AS_1-Holster_his_weapon"));
	const FName HammerGuardIdle(TEXT("Weapons/New/HammerIdle"));

	FScalebornCombatMove HammerTake(const TCHAR* Name, float Impact)
	{
		return {FName(*(FString(HammerPackPrefix) + Name)), 1.25f, Impact, 0.94f, 253.f, 39.f};
	}

	const FScalebornCombatMove HammerTakes[] = {
		HammerTake(TEXT("AS_3-Move1-Take1"), 0.338f),
		HammerTake(TEXT("AS_3-Move1-Take2"), 0.553f),
		HammerTake(TEXT("AS_3-Move2"), 0.350f),
		HammerTake(TEXT("AS_3-Move3"), 0.529f),
		HammerTake(TEXT("AS_3-Move4"), 0.392f),
		HammerTake(TEXT("AS_3-Move5"), 0.315f),
		HammerTake(TEXT("AS_3-Move6"), 0.396f),
		HammerTake(TEXT("AS_3-Move7"), 0.216f),
		HammerTake(TEXT("AS_3-Move8"), 0.187f),
		HammerTake(TEXT("AS_3-Move9"), 0.567f),
		HammerTake(TEXT("AS_3-Move10"), 0.571f),
		HammerTake(TEXT("AS_3-Move11-Take1"), 0.531f),
		HammerTake(TEXT("AS_3-Move11-Take2"), 0.364f),
		HammerTake(TEXT("AS_3-Move12"), 0.556f),
		HammerTake(TEXT("AS_3-Move13"), 0.300f),
		HammerTake(TEXT("AS_3-Move14"), 0.626f),
		HammerTake(TEXT("AS_3-Move15"), 0.287f),
		HammerTake(TEXT("AS_3-Move16-Take1"), 0.447f),
		HammerTake(TEXT("AS_3-Move16-Take2"), 0.832f),
		HammerTake(TEXT("AS_3-Move17"), 0.355f),
		HammerTake(TEXT("AS_3-Move18"), 0.617f),
		HammerTake(TEXT("AS_3-Move19"), 0.332f),
		HammerTake(TEXT("AS_3-Move20"), 0.562f),
		HammerTake(TEXT("AS_3-Move21-Take1"), 0.450f),
		HammerTake(TEXT("AS_3-Move21-Take2"), 0.423f),
		HammerTake(TEXT("AS_3-Move22"), 0.312f),
		HammerTake(TEXT("AS_3-Move23"), 0.204f),
		HammerTake(TEXT("AS_3-Move24"), 0.545f),
		HammerTake(TEXT("AS_3-Move25"), 0.492f),
	};
	const FScalebornCombatMove KnifeStrikes[BladeChainLength] = {
		{ CloseCombatClip(TEXT("SabreSlash")), 1.72f, 0.27f, 0.74f, 148.f, 19.f },
		{ CloseCombatClip(TEXT("SabreAdvance")), 1.68f, 0.40f, 0.77f, 164.f, 21.f },
		{ CloseCombatClip(TEXT("SabreSweep")), 1.58f, 0.40f, 0.79f, 152.f, 24.f },
	};
	const FScalebornCombatMove KnifeAir{ TEXT("Fab/AgileCombat/AirSabre"), 1.60f, 0.44f, 0.75f, 152.f, 23.f };
	const FScalebornCombatMove PolearmAir{ TEXT("Fab/Paragon/PolearmAir"), 1.35f, 0.40f, 0.76f, 265.f, 28.f };
	const FScalebornCombatMove PolearmShove{ TEXT("Fab/Paragon/PolearmShove"), 1.3f, 0.42f, 0.78f, 245.f, 18.f };
	const FScalebornCombatMove PolearmDown{ TEXT("Fab/Paragon/PolearmDown"), 1.35f, 0.44f, 0.80f, 260.f, 36.f, true };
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
	static ConstructorHelpers::FObjectFinder<UStaticMesh> FishModel(TEXT("/Game/PIrateIsland/VFX/Static_Meshes/SM_Fish_1"));
	ExecutionSet = TSoftObjectPtr<UScalebornExecutionSet>(FSoftObjectPath(
		TEXT("/Game/Scaleborn/Rider/Executions/DA_ScarlettExecutions.DA_ScarlettExecutions")));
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
		GreatswordPoseHandle = Rider->GetMesh()->RegisterOnBoneTransformsFinalizedDelegate(
			FOnBoneTransformsFinalizedMultiCast::FDelegate::CreateUObject(this, &UScalebornRiderActionComponent::UpdateGreatswordGrip));
		Rider->LandedDelegate.AddDynamic(this, &UScalebornRiderActionComponent::OnOwnerLanded);
		CaptureRoost();
		LoadExecutions();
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
		if (GreatswordPoseHandle.IsValid())
		{
			Rider->GetMesh()->UnregisterOnBoneTransformsFinalizedDelegate(GreatswordPoseHandle);
			GreatswordPoseHandle.Reset();
		}
		StowCannabis(true);
		Rider->LandedDelegate.RemoveDynamic(this, &UScalebornRiderActionComponent::OnOwnerLanded);
		FinishTechnique(false);
		ResetCrawl();
		StopParagonLocomotion();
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
	return Animation && !bDefeated && !Animation->IsRideTransitionActive() && !IsCrawling() && !IsPlayingExecution();
}

bool UScalebornRiderActionComponent::CanStartAerialTrick() const
{
	return CanUseActions() && IsAirborne() && CombatAction == ECombatAction::None && FishingPhase == EScalebornFishingPhase::Idle;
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
	RightHandKatanaClip = NAME_None;
	if (bSwordPlanted && Style == EScalebornBladeStyle::Dual)
	{
		Style = EScalebornBladeStyle::Single;
	}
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
	const bool bChanged = BladeStyle != Style;
	BladeStyle = Style;
	if (RightBlade)
	{
		RightBlade->SetVisibility(Style == EScalebornBladeStyle::Dual);
		LeftBlade->SetVisibility(HasDrawnBlades());
	}
	if (bChanged) OnEquipmentChanged.Broadcast();
}

void UScalebornRiderActionComponent::CycleHammerAnimation(bool bReverse)
{
	// The attacks follow the publisher's take numbers. Include every other full sequence after them.
	const TArray<FName> Available = Animation->GetRiderAnimationIds();
	TArray<FName> Choices = {NAME_None};
	for (const FScalebornCombatMove& Take : HammerTakes)
	{
		if (Available.Contains(Take.Clip))
		{
			Choices.Add(Take.Clip);
		}
	}

	for (const FName Id : Available)
	{
		const FString Name = Id.ToString();
		if (Name.StartsWith(HammerPackPrefix) && !Name.StartsWith(TEXT("Weapons/Hammer/AS_3-")))
		{
			Choices.Add(Id);
		}
	}

	const int32 Index = FMath::Max(0, Choices.IndexOfByKey(SelectedHammerAnimation));
	const int32 NextIndex = (Index + (bReverse ? Choices.Num() - 1 : 1)) % Choices.Num();
	SelectedHammerAnimation = Choices[NextIndex];
	FString Label = TEXT("Quick combo");
	if (!SelectedHammerAnimation.IsNone())
	{
		Label = SelectedHammerAnimation.ToString();
		Label.RightChopInline(UE_ARRAY_COUNT(HammerPackPrefix) - 1);
		Label.RightChopInline(5); // Strip the pack's "AS_1-" category prefix.
		Label.ReplaceInline(TEXT("_"), TEXT(" "));
	}
	ShowMessage(FString::Printf(TEXT("Hammer  %s  (%d/%d)"), *Label, NextIndex + 1, Choices.Num()));
}

void UScalebornRiderActionComponent::ClearCombo()
{
	QueuedAttack.Reset();
	QueuedWeapon.Reset();
	QueuedEvade.Reset();
	bQueuedLandingBladeDraw = false;
	bQueuedGuardBreakFinisher = false;
	ActiveMove = nullptr;
	DaggerHands = 0;
	DaggerHits = 0;
	QueuedPistolVolley.Reset();
	EvadeTravel = FVector::ZeroVector;
	bComboHasKick = false;
}

bool UScalebornRiderActionComponent::BeginCombat(ECombatAction Action, FName Clip, bool bLoop, float PlayRate, bool bDisableRootMotion, float BlendIn)
{
	StowCannabis(true);
	if (IsOnFoot() && !bChargedBow && (Action == ECombatAction::BowDraw || Action == ECombatAction::BowAim
		|| Action == ECombatAction::BowFire))
	{
		Clip = ResolveGameplayAnimation(Clip);
	}
	if (Action == ECombatAction::Draw || Action == ECombatAction::DrawSlash || Action == ECombatAction::Stow)
	{
		Clip = ResolveGameplayAnimation(Clip);
	}
	const bool bStrike = Action == ECombatAction::Attack || Action == ECombatAction::DrawSlash;
	const bool bBowPhase = !Animation->IsSeated() && (Action == ECombatAction::BowDraw || Action == ECombatAction::BowFire);
	const bool bHoldCombatClip = bBowPhase || Action == ECombatAction::LandingDraw;
	if (!(bStrike || bHoldCombatClip ? Animation->PlayCombatAnimation(Clip, PlayRate, bHoldCombatClip, bDisableRootMotion)
		: Animation->PlayRiderAnimation(Clip, bLoop, PlayRate, false, bDisableRootMotion, BlendIn)))
	{
		return false;
	}
	const bool bContinuingTechnique = CombatAction == ECombatAction::Technique && Action == ECombatAction::Technique;
	if (!bStrike && !bContinuingTechnique && Action != ECombatAction::BowDraw && Action != ECombatAction::BowAim && Action != ECombatAction::BowFire)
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
	if (CarriedCrate.IsValid() || IsPushingWheelbarrow()) return;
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

bool UScalebornRiderActionComponent::BeginStrike(const FScalebornCombatMove& Move, int32 Index, const FVector& Facing, bool bDisableRootMotion)
{
	if (!BeginCombat(ECombatAction::Attack, Move.Clip, false, Move.PlayRate, bDisableRootMotion))
	{
		return false;
	}
	ComboIndex = Index;
	ActiveMove = &Move;
	PreviousWeaponSpans.Reset();
	DaggerHands = 0;
	if (Move.Clip == FieldDagger.Clip && HeldWeapon && HeldWeapon->GetStaticMesh())
	{
		FTransform Grip = HeldWeapon->GetRelativeTransform();
		Grip.Mirror(EAxis::X, EAxis::X);
		ShowAnimationProp(true, HeldWeapon->GetStaticMesh(), TEXT("hand_l"), Grip);
	}
	FVector StrikeFacing = Facing;
	if (StrikeFacing.IsNearlyZero())
	{
		if (const auto* Player = Cast<AScalebornPlayerController>(Rider->GetController()))
			if (const AActor* Target = Player->GetFabGameplay()->GetLockedTarget(); CanHitWithMelee(Target))
				StrikeFacing = (Target->GetActorLocation() - Rider->GetActorLocation()).GetSafeNormal2D();
	}
	if (!StrikeFacing.IsNearlyZero()) Rider->SetActorRotation(StrikeFacing.Rotation());
	// Some attack animations turn the root during the swing. Keep the contact aimed along the attack input.
	StrikeDirection = Rider->GetActorForwardVector().GetSafeNormal2D();
	if (!IsAirborne() && !Move.bKeepsMovement)
	{
		Rider->GetCharacterMovement()->StopMovementImmediately();
	}
	return true;
}

bool UScalebornRiderActionComponent::IsMovingBladeStrike() const
{
	return (CombatAction == ECombatAction::Attack && ActiveMove && ActiveMove->bKeepsMovement)
		|| (CombatAction == ECombatAction::HeavyRecovery && (ActionClip == MovingBladeRecoverA || ActionClip == MovingBladeRecoverB));
}

bool UScalebornRiderActionComponent::BeginAttack(const FAttackRequest& Request, bool bContinue)
{
	if (UsesDaggerMoveset())
	{
		return BeginDualDaggerStrike(Request, bContinue ? ComboIndex + 1 : 0);
	}
	if (BeginCapoeiraStrike(Request, bContinue ? ComboIndex + 1 : 0)) return true;
	if (!bContinue && !Request.bHeavy && IsOnFoot() && BeginAssignedStrike(Request.bKick, Request.Facing))
	{
		return true;
	}
	if (!Request.bKick && !Request.bHeavy && IsOnFoot() && PlaySelectedWeaponPackAnimation(Request.Facing))
	{
		return true;
	}
	const int32 Index = bContinue ? ComboIndex + 1 : 0;
	if (IsOnFoot())
	{
		const FScalebornCombatMove* Technique = nullptr;
		if (Request.bKick && Request.Direction == EAttackDirection::Neutral && BladeStyle == EScalebornBladeStyle::Dual)
			Technique = &CrowdSpin;
		else if (Request.bHeavy && (IsSingleKatanaEquipped() || EquippedWeapon == EScalebornRiderWeapon::GreatSword
			|| EquippedWeapon == EScalebornRiderWeapon::ShatteredOath)) Technique = &SwordSweepHeavy;
		else if (!Request.bKick && !bContinue && !Request.bHeavy && bSprintHeld && Request.Direction == EAttackDirection::Forward
			&& BladeStyle == EScalebornBladeStyle::Dual) Technique = &DashSlash;
		if (Technique && BeginStrike(*Technique, Index, Request.Facing.IsNearlyZero()
			? FRotator(0.f, Rider->GetController()->GetControlRotation().Yaw, 0.f).Vector() : Request.Facing, true)) return true;
	}
	if (UsesSwordLoadout()) return BeginLoadoutStrike(Request, Index);
	if (EquippedWeapon == EScalebornRiderWeapon::ShatteredOath) return BeginOathStrike(Request, Index);
	const FScalebornCombatMove* Move = nullptr;
	const FScalebornCombatMove* Fallback = nullptr;
	if (!Request.bKick && EquippedWeapon == EScalebornRiderWeapon::None && HasDrawnBlades() && IsOnFoot()
		&& !bSneakHeld && Request.Direction != EAttackDirection::Neutral
		&& (Rider->GetVelocity().SizeSquared2D() >= FMath::Square(135.0)
			|| (bContinue && IsMovingBladeStrike() && !Rider->GetCharacterMovement()->GetCurrentAcceleration().IsNearlyZero())))
	{
		const bool bFast = bSprintHeld && Request.Direction != EAttackDirection::Back;
		const FScalebornCombatMove& Moving = Request.bHeavy ? MovingBladeHeavy[Index % UE_ARRAY_COUNT(MovingBladeHeavy)]
			: bFast ? MovingBladeFast[Index % UE_ARRAY_COUNT(MovingBladeFast)] : MovingBlade[Index % UE_ARRAY_COUNT(MovingBlade)];
		const FRotator Look(0.f, Rider->GetController()->GetControlRotation().Yaw, 0.f);
		const FVector Facing = Request.Direction == EAttackDirection::Back ? Look.Vector() : Request.Facing;
		if (BeginStrike(Moving, Index, Facing)) return true;
	}
	if (Request.bHeavy)
	{
		const FRotator Look(0.f, Rider->GetController()->GetControlRotation().Yaw, 0.f);
		if (IsSingleKatanaEquipped() && IsAirborne()) return BeginKatanaGroundPound(Look.Vector());
		return BladeStyle == EScalebornBladeStyle::Dual && BeginStrike(
			IsAirborne() ? GuardBreakFinisher : GuardBreak, 0, Look.Vector());
	}
	if (EquippedWeapon == EScalebornRiderWeapon::Bow && !Request.bKick)
	{
		BeginBowDraw(true);
		return IsAimingBow();
	}
	if (EquippedWeapon == EScalebornRiderWeapon::Polearm)
	{
		if (IsAirborne() || Request.bKick)
		{
			Move = IsAirborne() ? (Request.bKick ? &PolearmDown : &PolearmAir) : &PolearmShove;
		}
		else
		{
			if (!IsStaffEquipped() && BeginSpearGripStrike(Request, Index)) return true;
			const int32 Step = Request.Direction == EAttackDirection::Side ? 1 : Index % BladeChainLength;
			Move = IsStaffEquipped() ? &StaffStrikes[Step]
				: &SpearStrikes[Request.Direction == EAttackDirection::Forward ? 0 : Step];
			Fallback = &PolearmStrikes[Step];
		}
	}
	else if (EquippedWeapon == EScalebornRiderWeapon::Hammer)
	{
		Move = IsAirborne() ? &AirAxe : Request.bKick ? &HammerHeavy : &HammerStrikes[Index % BladeChainLength];
		if (IsOnFoot() && !Request.bKick && !SelectedHammerAnimation.IsNone())
		{
			const FScalebornCombatMove* Take = TArrayView<const FScalebornCombatMove>(HammerTakes).FindByPredicate(
				[this](const FScalebornCombatMove& Candidate) { return Candidate.Clip == SelectedHammerAnimation; });
			if (!Take)
			{
				Rider->GetCharacterMovement()->StopMovementImmediately();
				return BeginCombat(ECombatAction::WeaponPackMotion, SelectedHammerAnimation);
			}
			Move = Take;
		}
	}
	else if (EquippedWeapon == EScalebornRiderWeapon::Knife)
	{
		Move = IsAirborne() ? &KnifeAir : &KnifeStrikes[Request.bKick ? 2 : Index % BladeChainLength];
		if (IsOnFoot() && Request.bKick)
		{
			Fallback = Move;
			Move = &FieldDagger;
		}
	}
	else if (IsAirborne())
	{
		if (EquippedWeapon == EScalebornRiderWeapon::Axe)
		{
			Move = &AirAxe;
		}
		else if (HasDrawnBlades())
		{
			Move = BladeStyle == EScalebornBladeStyle::Single ? &AirSabre : &AirBlade;
			if (IsSingleKatanaEquipped() && !Request.bKick)
			{
				Fallback = Move;
				Move = &KatanaAerialCombo;
			}
			else if (BladeStyle == EScalebornBladeStyle::Dual && !Request.bKick && Request.Direction == EAttackDirection::Forward)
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
		if (BladeStyle == EScalebornBladeStyle::Single && Step == 0)
		{
			Fallback = Move;
			Move = &FieldSlash;
		}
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
			Fallback = &CrunchUppercut;
			Move = &FieldUppercut;
		}
	}
	if (Move == &Cross || Move == &Hook || Move == &BodyKick || Move == &Sweep)
	{
		Fallback = Move;
		Move = Move == &Cross ? &FieldCross : Move == &Hook ? &FieldHook : Move == &BodyKick ? &FieldKick : &FieldSweep;
	}
	if (Move == &Jab)
	{
		Fallback = Move;
		Move = &LeadJab;
	}
	const bool bInPlacePunch = Move == &LeadJab || Move == &FieldUppercut;
	if (!BeginStrike(*Move, Index, Request.Facing, bInPlacePunch)
		&& (!Fallback || Fallback == Move || !BeginStrike(*Fallback, Index, Request.Facing)))
	{
		return false;
	}
	if (ActiveMove == &KatanaAerialCombo) UseRightHandKatana();
	bComboHasKick = EquippedWeapon == EScalebornRiderWeapon::None && !HasDrawnBlades()
		&& (Request.bKick || (bContinue && bComboHasKick));
	return true;
}

bool UScalebornRiderActionComponent::QueueWeaponCombo(EComboWeapon Weapon)
{
	if (CombatAction != ECombatAction::Attack && CombatAction != ECombatAction::DrawSlash
		&& CombatAction != ECombatAction::Evade && CombatAction != ECombatAction::BowFire && TechniqueAction != ETechniqueAction::BackEvade)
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

	EScalebornRiderWeapon NextWeapon = EScalebornRiderWeapon::None;
	switch (Weapon)
	{
	case EComboWeapon::Axe: NextWeapon = EScalebornRiderWeapon::Axe; break;
	case EComboWeapon::Bow: NextWeapon = EScalebornRiderWeapon::Bow; break;
	case EComboWeapon::Polearm: NextWeapon = EScalebornRiderWeapon::Polearm; break;
	case EComboWeapon::Hammer: NextWeapon = EScalebornRiderWeapon::Hammer; break;
	case EComboWeapon::Knife: NextWeapon = EScalebornRiderWeapon::Knife; break;
	case EComboWeapon::GreatSword: NextWeapon = EScalebornRiderWeapon::GreatSword; break;
	case EComboWeapon::SwordShield: NextWeapon = EScalebornRiderWeapon::SwordShield; break;
	case EComboWeapon::ShatteredOath: NextWeapon = EScalebornRiderWeapon::ShatteredOath; break;
	default: break;
	}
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
	if (TechniqueAction == ETechniqueAction::ChainGrapple)
	{
		QueueChainGrappleFinisher(bKick, Stick.X);
		return;
	}
	if (TechniqueAction == ETechniqueAction::Cover)
	{
		if (bKick || !HasFirearm() || !bFirearmAimHeld) return;
		FinishTechnique();
	}
	if (HasFirearm())
	{
		if (!bKick) RequestFirearmShot();
		return;
	}
	if (EquippedWeapon == EScalebornRiderWeapon::Shuriken)
	{
		if (!bKick) RequestShurikenThrow();
		return;
	}
	if (IsPushingWheelbarrow())
	{
		if (!bKick) BeginWheelbarrowDump();
		return;
	}
	if (CarriedCrate.IsValid())
	{
		if (!bKick) TryThrowCarriedCrate();
		return;
	}
	if (!CanUseActions() || FishingPhase != EScalebornFishingPhase::Idle || (!IsOnFoot() && !IsAirborne() && !Animation->IsSeated()))
	{
		return;
	}
	if (TechniqueAction == ETechniqueAction::Emote || TechniqueAction == ETechniqueAction::GroundRest
		|| TechniqueAction == ETechniqueAction::FurnitureRest)
	{
		FinishTechnique();
	}
	if (TechniqueAction == ETechniqueAction::Knockdown && TechniqueStage == 1 && Elapsed <= 0.75f)
	{
		if (bKnockedDownForward)
		{
			CancelAdvancedTechnique();
			return;
		}
		if (BeginCombat(ECombatAction::Technique, TEXT("Fab/Paragon/GroundCounter"), false, 1.35f))
		{
			TechniqueStage = 3;
		}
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
	Request.bLeft = Stick.X < 0.0;
	if (Stick.SizeSquared() >= FMath::Square(0.30))
	{
		Request.Direction = FMath::Abs(Stick.X) > FMath::Abs(Stick.Y) ? EAttackDirection::Side
			: Stick.Y > 0.0 ? EAttackDirection::Forward : EAttackDirection::Back;
		const FRotator Camera(0.f, Rider->GetController()->GetControlRotation().Yaw, 0.f);
		Request.Facing = Camera.RotateVector(FVector(Stick.Y, Stick.X, 0.f)).GetSafeNormal();
	}
	if (IsLandingRollActive())
	{
		if (bKick || EquippedWeapon == EScalebornRiderWeapon::Bow || UsesDaggerMoveset())
		{
			bQueuedLandingBladeDraw = false;
			QueuedAttack = Request;
		}
	}
	else if (CombatAction == ECombatAction::Attack || CombatAction == ECombatAction::DrawSlash
		|| CombatAction == ECombatAction::Evade || CombatAction == ECombatAction::LandingDraw || CombatAction == ECombatAction::HeavyRecovery
		|| TechniqueAction == ETechniqueAction::BackEvade || CanDaggerRiposte())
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
	if (bHeld) StowCannabis(true);
	if (bHeld && (TechniqueAction == ETechniqueAction::Emote || TechniqueAction == ETechniqueAction::GroundRest
		|| TechniqueAction == ETechniqueAction::FurnitureRest))
	{
		FinishTechnique();
	}
	if (HasFirearm())
	{
		bFirearmAimHeld = bHeld && CanUseActions() && (IsOnFoot() || CanUseSaddleEquipment());
		return;
	}
	if (EquippedWeapon == EScalebornRiderWeapon::Bow)
	{
		SetBowAiming(bHeld);
		return;
	}
	if (EquippedWeapon == EScalebornRiderWeapon::Torch)
	{
		if (bHeld) InspectWithTorch();
		return;
	}
	bGuardHeld = bHeld && HasGameplayGuard();
	const bool bHammer = EquippedWeapon == EScalebornRiderWeapon::Hammer;
	if (bGuardHeld && CanUseActions() && IsOnFoot() && CombatAction == ECombatAction::None)
	{
		BeginGuardPhase(ECombatAction::GuardIntro, GetGameplayGuard(TEXT("guard start"), bHammer ? HammerGuard : GuardStart), bHammer ? 2.3f : 1.f);
	}
	else if (!bHeld && (CombatAction == ECombatAction::Guard || CombatAction == ECombatAction::GuardIntro
		|| CombatAction == ECombatAction::GuardHit))
	{
		const bool bUnarmed = EquippedWeapon == EScalebornRiderWeapon::None && !HasDrawnBlades();
		if (bUnarmed && CombatAction == ECombatAction::Guard && IsOnFoot()
			&& Rider->GetCharacterMovement()->GetCurrentAcceleration().IsNearlyZero()
			&& StartTechnique(ETechniqueAction::Emote, TEXT("Mixamo/Unarmed_Combat/Fight_Idle_To_Standing_Idle"), 2.5f, false)) return;
		Animation->StopRiderAnimation();
		CombatAction = ECombatAction::None;
	}
}

void UScalebornRiderActionComponent::BeginGuardPhase(ECombatAction Phase, FName Clip, float Rate)
{
	if (BeginCombat(Phase, Clip, Phase == ECombatAction::Guard, Rate)) return;
	Animation->StopRiderAnimation();
	CombatAction = Phase;
	ActionClip = NAME_None;
	Elapsed = 0.f;
	PhaseLength = 0.20f;
}

bool UScalebornRiderActionComponent::TryParry(const AActor& Attacker)
{
	if (!bGuardHeld || !GetGuardProfile().bCanParry || CombatAction != ECombatAction::GuardIntro || Elapsed > 0.19f || !IsOnFoot())
	{
		return false;
	}
	const bool bSingleKatana = IsSingleKatanaEquipped();
	const auto* Player = Cast<AScalebornPlayerController>(Rider->GetController());
	const bool bRetreating = bSingleKatana && Player
		&& (Player->GetRiderMovementInput().Y < -.30f || Player->IsInputKeyDown(EKeys::S));
	const FVector Facing = bRetreating ? FRotator(0.f, Player->GetControlRotation().Yaw, 0.f).Vector() : Rider->GetActorForwardVector();
	const FVector Source = (Attacker.GetActorLocation() - Rider->GetActorLocation()).GetSafeNormal2D();
	if (FVector::DotProduct(Source, Facing) < 0.5) return false;
	if (bSingleKatana)
	{
		const bool bLow = bSneakHeld || bRetreating;
		const FName KatanaParry = bLow ? TEXT("Combat/Sword/Parries/LowParry") : TEXT("Combat/Sword/Parries/InwardParry");
		if (BeginCombat(ECombatAction::React, KatanaParry, false, 1.7f))
		{
			if (bRetreating) Rider->SetActorRotation(Facing.Rotation());
			UseRightHandKatana();
			return true;
		}
	}
	const bool bDaggers = UsesDaggerMoveset();
	if (!BeginCombat(ECombatAction::React, bDaggers ? GetDualWieldClip(TEXT("Parry")) : FName(TEXT("Fab/Paragon/Parry")),
		false, bDaggers ? 1.f : 1.8f)) return false;
	return true;
}

void UScalebornRiderActionComponent::HeavyAttack(bool bPressed)
{
	if (bPressed && TechniqueAction == ETechniqueAction::Emote)
	{
		FinishTechnique();
	}
	if (EquippedWeapon == EScalebornRiderWeapon::Bow)
	{
		SetChargedBow(bPressed);
		return;
	}
	if (EquippedWeapon == EScalebornRiderWeapon::DualPistols)
	{
		if (bPressed) RequestFirearmShot(true);
		return;
	}
	if (UsesDaggerMoveset())
	{
		if (!bPressed || !CanUseActions() || (!IsOnFoot() && !IsAirborne())) return;
		FAttackRequest Request;
		Request.bHeavy = true;
		const FVector Velocity = Rider->GetActorTransform().InverseTransformVectorNoScale(Rider->GetVelocity());
		if (Velocity.SizeSquared2D() > FMath::Square(85.0))
		{
			Request.Direction = FMath::Abs(Velocity.Y) > FMath::Abs(Velocity.X) ? EAttackDirection::Side
				: Velocity.X > 0.0 ? EAttackDirection::Forward : EAttackDirection::Back;
			Request.bLeft = Velocity.Y < 0.0;
		}
		if (CombatAction == ECombatAction::Attack || CombatAction == ECombatAction::Evade
			|| CanDaggerRiposte())
		{
			QueuedAttack = Request;
		}
		else if (CombatAction == ECombatAction::None || CombatAction == ECombatAction::Guard || CombatAction == ECombatAction::GuardIntro)
		{
			BeginAttack(Request, false);
		}
		return;
	}
	if (UsesSwordLoadout())
	{
		if (bPressed && CanUseActions() && CombatAction == ECombatAction::None && (IsOnFoot() || IsAirborne()))
		{
			FAttackRequest Request;
			Request.bHeavy = true;
			Request.Facing = FRotator(0.f, Rider->GetController()->GetControlRotation().Yaw, 0.f).Vector();
			BeginAttack(Request, false);
		}
		return;
	}
	const bool bPolearm = EquippedWeapon == EScalebornRiderWeapon::Polearm;
	const bool bHammer = EquippedWeapon == EScalebornRiderWeapon::Hammer;
	if (bPolearm || bHammer || EquippedWeapon == EScalebornRiderWeapon::Knife)
	{
		if (bPressed && CanUseActions() && CombatAction == ECombatAction::None && (IsOnFoot() || IsAirborne()))
		{
			const bool bInAir = IsAirborne();
			const FRotator Facing(0.f, Rider->GetController()->GetControlRotation().Yaw, 0.f);
			if (bPolearm)
			{
				const FScalebornCombatMove& Move = bInAir ? PolearmDown : IsStaffEquipped() ? StaffStrikes[2] : SpearHeavy;
				if (BeginStrike(Move, 0, Facing.Vector()) || (!bInAir && BeginStrike(PolearmLunge, 0, Facing.Vector())))
				{
					Rider->LaunchCharacter(Facing.Vector() * (bInAir ? 220.f : 330.f)
						- FVector::UpVector * (bInAir ? 720.f : 0.f), true, bInAir);
				}
			}
			else
			{
				const FScalebornCombatMove& Move = bHammer ? (bInAir ? AirAxe : HammerHeavy)
					: (bInAir ? KnifeAir : KnifeStrikes[2]);
				BeginStrike(Move, 0, Facing.Vector());
			}
		}
		return;
	}
	if (!bPressed || !CanUseActions() || !HasDrawnBlades()
		|| (!IsOnFoot() && !IsAirborne()) || FishingPhase != EScalebornFishingPhase::Idle)
	{
		return;
	}
	if (IsSingleKatanaEquipped() && IsAirborne())
	{
		FAttackRequest Request;
		Request.bHeavy = true;
		if (CombatAction == ECombatAction::Attack) QueuedAttack = Request;
		else if (CombatAction == ECombatAction::None) BeginAttack(Request, false);
		return;
	}
	if (IsOnFoot() && IsSingleKatanaEquipped()
		&& (CombatAction == ECombatAction::None || CombatAction == ECombatAction::Guard || CombatAction == ECombatAction::GuardIntro))
	{
		const FRotator Facing(0.f, Rider->GetController()->GetControlRotation().Yaw, 0.f);
		if (BeginStrike(SwordSweepHeavy, 0, Facing.Vector(), true)) return;
	}
	const FVector Input = Rider->GetCharacterMovement()->GetCurrentAcceleration().GetSafeNormal2D();
	if (IsOnFoot() && !bSneakHeld && !Input.IsNearlyZero()
		&& (IsMovingBladeStrike() || Rider->GetVelocity().SizeSquared2D() >= FMath::Square(135.0)))
	{
		FAttackRequest Request;
		Request.bHeavy = true;
		Request.Facing = Input;
		const FRotator Look(0.f, Rider->GetController()->GetControlRotation().Yaw, 0.f);
		Request.Direction = FVector::DotProduct(Input, Look.Vector()) < -0.53 ? EAttackDirection::Back : EAttackDirection::Forward;
		if (IsMovingBladeStrike())
		{
			QueuedAttack = Request;
			return;
		}
		if (CombatAction == ECombatAction::None && BeginAttack(Request, false)) return;
	}
	if (BladeStyle != EScalebornBladeStyle::Dual) return;
	if (CombatAction == ECombatAction::Attack && ActiveMove == &GuardBreak)
	{
		bQueuedGuardBreakFinisher = true;
	}
	else if (CombatAction == ECombatAction::None || CombatAction == ECombatAction::Guard || CombatAction == ECombatAction::GuardIntro)
	{
		const FRotator Facing(0.f, Rider->GetController()->GetControlRotation().Yaw, 0.f);
		BeginStrike(IsAirborne() ? GuardBreakFinisher : GuardBreak, 0, Facing.Vector());
	}
}

void UScalebornRiderActionComponent::EvadeOrCancel(const FVector2D& Stick, bool bAcrobatics, bool bSideSkip)
{
	if (IsPushingWheelbarrow())
	{
		if (CombatAction == ECombatAction::None) ReleaseWheelbarrow();
		return;
	}
	if (TryStandFromFurniture()) return;
	if (TechniqueAction == ETechniqueAction::GroundRest)
	{
		StandFromGroundRest();
		return;
	}
	if (IsPlayingExecution() || TryTraversalDrop() || CancelAdvancedTechnique())
	{
		return;
	}
	if (TechniqueAction == ETechniqueAction::Emote)
	{
		FinishTechnique();
	}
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
	if (CombatAction == ECombatAction::Technique)
	{
		if (TechniqueAction != ETechniqueAction::Stagger && TechniqueAction != ETechniqueAction::Dive)
		{
			FinishTechnique();
		}
		return;
	}
	if (StopCatalogAnimation())
	{
		return;
	}
	if (CombatAction == ECombatAction::WeaponPackMotion || CombatAction == ECombatAction::MixamoMotion)
	{
		Animation->StopRiderAnimation();
		CombatAction = ECombatAction::None;
		return;
	}
	if (CombatAction == ECombatAction::None && BeginUnarmedStyleEvade(Stick, bAcrobatics, bSideSkip)) return;
	if ((bAcrobatics || bSideSkip) && CombatAction == ECombatAction::None && IsOnFoot() && !IsCrawling()
		&& BeginAcrobaticEvade(Stick, bAcrobatics, bSideSkip))
	{
		return;
	}
	const bool bBackInput = Stick.Y < -0.30 && -Stick.Y > FMath::Abs(Stick.X);
	FVector Input = bBackInput ? -Rider->GetActorForwardVector() : Rider->GetLastMovementInputVector();
	if (IsOnFoot() && EquippedWeapon == EScalebornRiderWeapon::None && !HasDrawnBlades()
		&& FMath::Abs(Stick.X) >= .35 && FMath::Abs(Stick.X) > FMath::Abs(Stick.Y))
	{
		Input = Rider->GetActorRightVector() * FMath::Sign(Stick.X);
	}
	if (EquippedWeapon == EScalebornRiderWeapon::Hammer && IsOnFoot())
	{
		const FRotator Look(0.f, Rider->GetController()->GetControlRotation().Yaw, 0.f);
		Input = Look.RotateVector(FVector(Stick.Y, Stick.X, 0.f));
	}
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

bool UScalebornRiderActionComponent::BeginAcrobaticEvade(const FVector2D& Stick, bool bAcrobatics, bool bSideSkip)
{
	const bool bLateral = FMath::Abs(Stick.X) >= 0.45 && FMath::Abs(Stick.X) > FMath::Abs(Stick.Y);
	FName Clip;
	float Rate = 1.f;
	if (bLateral && bSideSkip)
	{
		Clip = Stick.X < 0.0 ? TEXT("Locomotion/SideSkipLeft") : TEXT("Locomotion/SideSkipRight");
	}
	else if (bLateral && bAcrobatics)
	{
		Clip = Stick.X < 0.0 ? TEXT("Locomotion/CartwheelLeft") : TEXT("Locomotion/CartwheelRight");
		Rate = 1.35f;
	}
	else if (bAcrobatics && Stick.Y >= 0.45)
	{
		Clip = PreferRiderClip(TEXT("Mixamo/Acrobatics/Forward_Roll"), TEXT("Locomotion/ParkourRoll"));
		Rate = 1.70f;
	}
	else if (bAcrobatics && Stick.IsNearlyZero(.2))
	{
		Clip = PreferRiderClip(TEXT("Mixamo/Acrobatics/Backflip"), TEXT("Mixamo/Field_Movement/Flip_Evade"));
		Rate = 1.8f;
	}
	if (Clip.IsNone() || !BeginCombat(ECombatAction::Evade, Clip, false, Rate,
		Clip == TEXT("Mixamo/Acrobatics/Backflip")))
	{
		return false;
	}
	StopParagonLocomotion();
	Rider->GetCharacterMovement()->StopMovementImmediately();
	Rider->SetActorRotation(FRotator(0.f, Rider->GetController()->GetControlRotation().Yaw, 0.f));
	return true;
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
		const FName AirEvade = IsDualWielding() ? GetDualWieldClip(TEXT("DodgeAir")) : FName(TEXT("Fab/AgileCombat/AirEvade"));
		if (!BeginCombat(ECombatAction::Evade, AirEvade, false, 1.35f, IsDualWielding()))
		{
			return false;
		}
		bAirEvadeUsed = true;
		const FVector Facing = Input.IsNearlyZero() ? Rider->GetActorForwardVector() : Input.GetSafeNormal2D();
		Rider->SetActorRotation(Facing.Rotation());
		Rider->LaunchCharacter(Facing * 900.f, true, false);
		return true;
	}
	if (EquippedWeapon == EScalebornRiderWeapon::Hammer && BeginHammerDash(Input))
	{
		return true;
	}
	const bool bBack = FVector::DotProduct(Input, Rider->GetActorForwardVector()) < -0.3;
	const double Side = FVector::DotProduct(Input, Rider->GetActorRightVector());
	if (bBack && FMath::Abs(Side) <= 0.65 && BladeStyle == EScalebornBladeStyle::Dual
		&& StartTechnique(ETechniqueAction::BackEvade, TEXT("BackEvadeStart"), 2.f))
	{
		return true;
	}
	const FName Clip = FMath::Abs(Side) > 0.65
		? FName(Side < 0.0 ? TEXT("Combat/Unarmed/Dodge_Roll/AS_Roll_L") : TEXT("Combat/Unarmed/Dodge_Roll/AS_Roll_R"))
		: EquippedWeapon == EScalebornRiderWeapon::Axe
		? FName(bBack ? TEXT("Fab/Warrax/DodgeBack") : TEXT("Fab/Warrax/DodgeForward"))
		: HasDrawnBlades() ? BladeClip(bBack ? TEXT("Anim_Back_Evade") : TEXT("Anim_Forward_Evade"))
		: FName(bBack ? TEXT("Combat/Unarmed/Dodge_Roll/AS_Roll_B") : TEXT("Combat/Unarmed/Dodge_Roll/AS_Roll_F"));
	const FName Chosen = EquippedWeapon == EScalebornRiderWeapon::None && !HasDrawnBlades()
		? ResolveGameplayAnimation(Clip) : Clip;
	const FName Assigned = IsOnFoot() ? GetGameplayDodge(Side, bBack) : NAME_None;
	if (!Assigned.IsNone())
	{
		const bool bPair = IsDualWielding();
		if (!BeginCombat(ECombatAction::Evade, Assigned, false, 1.f, bPair)) return false;
		if (bPair)
		{
			Rider->GetCharacterMovement()->StopMovementImmediately();
			EvadeTravel = 155.0 * (FMath::Abs(Side) > .65 ? Rider->GetActorRightVector() * FMath::Sign(Side)
				: Rider->GetActorForwardVector() * (bBack ? -1.0 : 1.0));
		}
		return true;
	}
	const bool bUnarmed = EquippedWeapon == EScalebornRiderWeapon::None && !HasDrawnBlades();
	const FName FieldDodge = !bUnarmed ? NAME_None : FMath::Abs(Side) > .65
		? FName(Side < 0 ? TEXT("Mixamo/Field_Movement/Dodging_Left_Right_Dodge_Mirrored") : TEXT("Mixamo/Field_Movement/Dodging_Right"))
		: bBack ? FName(TEXT("Mixamo/Field_Movement/Dodging_Back")) : NAME_None;
	if (!FieldDodge.IsNone() && Chosen == Clip)
	{
		const float Duration = Animation->GetClipLength(FieldDodge);
		if (Duration > 0.f && BeginCombat(ECombatAction::Evade, FieldDodge, false, FMath::Max(1.f, Duration / .74f))) return true;
	}
	return BeginCombat(ECombatAction::Evade, Chosen);
}

void UScalebornRiderActionComponent::ReactToIncomingDamage(float Damage, const UDamageType* DamageType,
	const AActor* Source, const AActor* Causer, bool bBlocked)
{
	if (!Animation || !Rider) return;
	const bool bBite = DamageType && DamageType->IsA<UScalebornBiteDamage>() && Causer != Rider;
	if (Damage <= 0.f || bDefeated || (bBite && ActionClip == TEXT("Mixamo/Hit_Reactions/Bite_Recoil") && CombatAction == ECombatAction::React))
		return;
	if (bBite && IsCrawling() && IsOnFoot()) ResetCrawl();
	if (!CanUseActions() || IsLandingRollActive() || TechniqueAction == ETechniqueAction::Knockdown) return;
	StowCannabis(true);
	if (FishingPhase != EScalebornFishingPhase::Idle)
	{
		ClearFishing();
	}
	if (CombatAction == ECombatAction::MountedBowEquip || CombatAction == ECombatAction::MountedBowStow)
	{
		SetEquippedWeapon(EScalebornRiderWeapon::None);
	}
	ReleaseCarriedCrate();
	ReleaseWheelbarrow();
	FinishTechnique();
	EndBowAction();
	if (Animation->IsSeated())
	{
		BeginCombat(ECombatAction::React, ResolveGameplayAnimation(TEXT("Riding/Bow_Arrow/Hit_React/AS_React_1")));
	}
	else if (IsOnFoot())
	{
		const FVector Direction = Source ? Source->GetActorLocation() - Rider->GetActorLocation() : Rider->GetActorForwardVector();
		const double Forward = FVector::DotProduct(Direction, Rider->GetActorForwardVector());
		const double Right = FVector::DotProduct(Direction, Rider->GetActorRightVector());
		if (bBlocked)
		{
			BeginGuardPhase(ECombatAction::GuardHit, GetGameplayGuard(TEXT("guard hit"), GuardHit, Forward, Right));
			return;
		}
		if (bBite && BeginCombat(ECombatAction::React, TEXT("Mixamo/Hit_Reactions/Bite_Recoil"), false, 2.1f))
		{
			Rider->GetCharacterMovement()->StopMovementImmediately();
			if (!Direction.IsNearlyZero()) Rider->SetActorRotation(Direction.GetSafeNormal2D().Rotation());
			return;
		}
		if (Damage >= 70.f)
		{
			const auto* Boss = Cast<AScalebornWorldBoss>(Source);
			const bool bShock = Boss && Boss->GetBossKind() == EScalebornBoss::Vaelith
				&& Boss->GetBossAction() == EScalebornBossAction::SignatureRelease;
			const FName Knockdown = PreferRiderClip(bShock ? FName(TEXT("Mixamo/Hit_Reactions/Being_Electrocuted"))
				: Damage >= 110.f ? (Forward < 0.f ? FName(TEXT("Mixamo/Hit_Reactions/Getting_Thrown"))
					: FName(TEXT("Mixamo/Hit_Reactions/Big_Body_Blow"))) : FName(TEXT("Mixamo/Hit_Reactions/Sweep_Fall")));
			const bool bField = !Knockdown.IsNone() && StartTechnique(ETechniqueAction::Knockdown,
				*Knockdown.ToString(), FMath::Max(1.25f, Animation->GetClipLength(Knockdown) / 1.35f));
			if (bField || StartTechnique(ETechniqueAction::Knockdown, TEXT("GroundDown"), 1.35f))
			{
				bKnockedDownForward = !bShock && Forward < 0.f && Animation->GetClipLength(TEXT("Mixamo/Ground_Recovery/Prone_Hold")) > 0.f
					&& Animation->GetClipLength(TEXT("Mixamo/Ground_Recovery/Recover_From_Front")) > 0.f;
				ShowMessage(bKnockedDownForward ? TEXT("Press Q to get up early") : TEXT("Attack during the recovery window to counter"));
				return;
			}
		}
		if (Damage >= 30.f && (BeginCombat(ECombatAction::React, TEXT("Mixamo/Hit_Reactions/Wobbling"), false, 3.25f, true)
			|| StartTechnique(ETechniqueAction::Stagger, TEXT("StaggerStart"), 1.25f)))
		{
			return;
		}
		const FName FieldHit = PreferRiderClip(TEXT("Mixamo/Hit_Reactions/Punch_Impact"));
		const bool bUnarmed = EquippedWeapon == EScalebornRiderWeapon::None && !HasDrawnBlades();
		const FName SideHit(Right > 0.0 ? TEXT("Fab/Paragon/HitRight") : TEXT("Fab/Paragon/HitLeft"));
		const FName React = FMath::Abs(Right) > FMath::Abs(Forward)
			? (bUnarmed && Right < 0.0 ? PreferRiderClip(TEXT("Mixamo/Hit_Reactions/Rib_Hit"), SideHit) : SideHit)
			: Forward < 0.0 ? FName(TEXT("Fab/Paragon/HitBack"))
				: FieldHit.IsNone() ? FName(TEXT("Fab/Paragon/HitFront")) : FieldHit;
		if (!BeginCombat(ECombatAction::React, GetGameplayHitReact(Forward, Right, React), false, 1.25f))
		{
			BeginCombat(ECombatAction::React, TEXT("Mannequin/Rifle/HitReact/MM_HitReact_Front_Med_01"));
		}
	}
}

void UScalebornRiderActionComponent::OnOwnerLanded(const FHitResult& Hit)
{
	bAirBrakeSpent = false;
	if (!CanUseActions() || Animation->IsSeated() || !Rider->GetController())
	{
		return;
	}
	AScalebornPlayerController* Controller = Cast<AScalebornPlayerController>(Rider->GetController());
	const bool bFromDragon = Controller && Controller->IsRiderAerialDismount();
	const bool bTimedRoll = bFromDragon && Controller->IsAerialLandingRollBuffered();
	const bool bLowHover = bFromDragon && Controller->IsLowHoverDismount();
	if (bFromDragon)
	{
		Controller->EndAerialDismount();
	}
	if (BeginDiveLanding(Hit))
	{
		return;
	}
	const UCharacterMovementComponent* Movement = Rider->GetCharacterMovement();
	if (CombatAction == ECombatAction::Attack && ActiveMove == &KatanaAerialCombo && !bFromDragon
		&& -Movement->GetGravitySpaceZ(Movement->Velocity) < HardLandingSpeed)
	{
		return;
	}
	if (Movement->IsInWater() || (!bFromDragon && !Animation->IsPlayingFallLoop() && GetRiderLandingAnimation().IsNone()
		&& -Movement->GetGravitySpaceZ(Movement->Velocity) < HardLandingSpeed))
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
	bPendingAerialLanding = bFromDragon;
	bPendingTimedRoll = bTimedRoll;
	bPendingLowHoverLanding = bLowHover;
}

void UScalebornRiderActionComponent::StartLandingRecovery(const FVector& ImpactVelocity, bool bFromDragon, bool bTimedRoll, bool bFromLowHover)
{
	UCharacterMovementComponent* Movement = Rider->GetCharacterMovement();
	if (!IsOnFoot() || Movement->IsInWater())
	{
		return;
	}
	EndBowAction();
	const bool bHard = !bFromLowHover && (-Movement->GetGravitySpaceZ(ImpactVelocity) >= HardLandingSpeed
		|| (bFromDragon && ImpactVelocity.SizeSquared2D() >= FMath::Square(950.0)));
	if (bFromDragon && !bTimedRoll)
	{
		FinishTechnique();
		Animation->PlayAerialLanding(bHard);
		return;
	}
	if ((HasFirearm() || IsDualWielding()) && !bFromDragon)
	{
		const FString ActiveAttack = ActionClip.ToString();
		if (UsesDaggerMoveset() && CombatAction == ECombatAction::Attack
			&& (ActiveAttack.StartsWith(TEXT("DualWield/Daggers/Air")) || ActiveAttack.StartsWith(TEXT("DualWield/ChainKnives/Air"))))
		{
			if (bDaggerDownward)
			{
				bDaggerDownward = false;
				TickDualDaggerStrike(DaggerFollowImpact);
			}
			Animation->StopRiderAnimation();
			CombatAction = ECombatAction::None;
			ClearCombo();
		}
		const FName Landing = GetRiderLandingAnimation(NAME_None, &ImpactVelocity, bHard);
		if (!Landing.IsNone())
		{
			Animation->PlaySoftLanding(Landing);
			return;
		}
	}
	if (!bHard && !bTimedRoll)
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

bool UScalebornRiderActionComponent::ApplySweepingImpact()
{
	const FVector Origin = Rider->GetActorLocation() + FVector(0, 0, 16);
	const float Reach = ActiveMove->Reach;
	const double MinDot = FMath::Cos(FMath::DegreesToRadians(ActiveMove->HitArcDegrees * .5));
	const FVector Facing = StrikeDirection;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(ScarlettSweep), false, Rider);
	FCollisionObjectQueryParams Targets(ECC_Pawn);
	Targets.AddObjectTypesToQuery(ECC_WorldDynamic);
	Targets.AddObjectTypesToQuery(ECC_PhysicsBody);
	TArray<FOverlapResult> Hits;
	GetWorld()->OverlapMultiByObjectType(Hits, Origin, FQuat::Identity, Targets, FCollisionShape::MakeSphere(Reach), Query);
	TSet<AActor*> Visited;
	bool bLanded = false;
	for (const FOverlapResult& Hit : Hits)
	{
		AActor* Target = Hit.GetActor();
		if (!CanHitWithMelee(Target, Hit.GetComponent()) || Visited.Contains(Target) || Target->IsAttachedTo(Rider)) continue;
		const FVector Body = MeleeBodyPoint(*Target, Origin.Z, Hit.GetComponent());
		const FVector Delta = Body - Origin;
		if (FMath::Abs(Delta.Z) > 105.f || FVector::DotProduct(Facing, Delta.GetSafeNormal2D()) < MinDot) continue;
		if (IsMeleePathBlocked(*GetWorld(), Origin, Body, Query)) continue;
		Visited.Add(Target);
		const TSubclassOf<UDamageType> Type = ActiveMove->bBreaksGuard
			? UScalebornGuardBreakDamage::StaticClass() : UDamageType::StaticClass();
		const float Damage = UScalebornFabGameplay::ScaleRiderDamage(Rider->GetController(), EScalebornRiderDamage::Melee, ActiveMove->Damage);
		bLanded |= UGameplayStatics::ApplyDamage(Target, Damage, Rider->GetController(), Rider, Type) > 0.f;
	}
	return bLanded;
}

bool UScalebornRiderActionComponent::TraceWeaponContact(float Progress, float PreviousProgress, bool& bHasWeaponSpan)
{
	bHasWeaponSpan = false;
	if (!IsOnFoot() || ActiveMove->HitArcDegrees > 0.f) return false;
	const bool bHeldMelee = EquippedWeapon == EScalebornRiderWeapon::Axe || EquippedWeapon == EScalebornRiderWeapon::Polearm
		|| EquippedWeapon == EScalebornRiderWeapon::GreatSword || EquippedWeapon == EScalebornRiderWeapon::SwordShield
		|| EquippedWeapon == EScalebornRiderWeapon::Hammer || EquippedWeapon == EScalebornRiderWeapon::Knife
		|| EquippedWeapon == EScalebornRiderWeapon::ShatteredOath;
	const TPair<UStaticMeshComponent*, FName> Props[] = {
		{HasDrawnBlades() ? RightBlade.Get() : nullptr, TEXT("hand_r")},
		{HasDrawnBlades() ? LeftBlade.Get() : nullptr, TEXT("hand_l")},
		{bHeldMelee ? HeldWeapon.Get() : nullptr, TEXT("hand_r")}
	};
	const float WindowStart = FMath::Max(0.f, ActiveMove->Impact - .10f);
	const float WindowEnd = FMath::Min(ActiveMove->Link, ActiveMove->Impact + .16f);
	const bool bContactWindow = Progress >= WindowStart && PreviousProgress < WindowEnd;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(ScalebornWeaponContact), false, Rider);
	FCollisionObjectQueryParams Targets(ECC_Pawn);
	Targets.AddObjectTypesToQuery(ECC_WorldDynamic);
	Targets.AddObjectTypesToQuery(ECC_PhysicsBody);
	TArray<FHitResult> Hits;
	TSet<AActor*> Visited;
	const FVector Origin = Rider->GetActorLocation() + FVector(0, 0, 16);
	for (const auto& Prop : Props)
	{
		UStaticMeshComponent* Weapon = Prop.Key;
		if (!Weapon || !Weapon->IsVisible() || Weapon->GetAttachParent() != Rider->GetMesh() || !Weapon->GetStaticMesh()) continue;
		const FBox Bounds = Weapon->GetStaticMesh()->GetBoundingBox();
		const FVector Size = Bounds.GetSize();
		const int32 Axis = Size.X >= Size.Y && Size.X >= Size.Z ? 0 : Size.Y >= Size.Z ? 1 : 2;
		FVector Low = Bounds.GetCenter(), High = Low;
		Low[Axis] = Bounds.Min[Axis];
		High[Axis] = Bounds.Max[Axis];
		const FTransform& Transform = Weapon->GetComponentTransform();
		const FVector Hand = Rider->GetMesh()->GetSocketLocation(Prop.Value);
		FVector Grip = Transform.TransformPosition(Low);
		FVector Tip = Transform.TransformPosition(High);
		if (FVector::DistSquared(Hand, Grip) > FVector::DistSquared(Hand, Tip)) Swap(Grip, Tip);
		const FVector Start = FMath::Lerp(Grip, Tip, .22);
		const double Length = FVector::Distance(Start, Tip);
		if (Length < 12.0) continue;
		bHasWeaponSpan = true;
		const TPair<FVector, FVector> Current(Start, Tip);
		const TPair<FVector, FVector>* Old = PreviousWeaponSpans.Find(Weapon);
		const TPair<FVector, FVector> Previous = Old ? *Old : Current;
		PreviousWeaponSpans.Add(Weapon, Current);
		if (!bContactWindow) continue;
		const int32 Segments = FMath::Clamp(FMath::CeilToInt(Length / 22.0), 1, 12);
		for (int32 Index = 0; Index <= Segments; ++Index)
		{
			const double Alpha = static_cast<double>(Index) / Segments;
			const FVector From = FMath::Lerp(Previous.Key, Previous.Value, Alpha);
			const FVector To = FMath::Lerp(Start, Tip, Alpha);
			Hits.Reset();
			GetWorld()->SweepMultiByObjectType(Hits, From, To, FQuat::Identity, Targets, FCollisionShape::MakeSphere(13.f), Query);
			for (const FHitResult& Hit : Hits)
			{
				AActor* Target = Hit.GetActor();
				if (!CanHitWithMelee(Target, Hit.GetComponent()) || Target->IsAttachedTo(Rider) || Visited.Contains(Target)) continue;
				const FVector Body = MeleeBodyPoint(*Target, Origin.Z, Hit.GetComponent());
				if (IsMeleePathBlocked(*GetWorld(), Origin, Body, Query)) continue;
				Visited.Add(Target);
				const FVector Direction = (Body - Origin).GetSafeNormal(UE_SMALL_NUMBER, StrikeDirection);
				if (ApplyMeleeContact(Hit, Direction, Rider->GetController(), false))
				{
					UE_LOG(LogScalebornMelee, Verbose, TEXT("%s contacted %s during %s"),
						*Weapon->GetName(), *GetNameSafe(Target), *ActionClip.ToString());
					return true;
				}
			}
		}
	}
	return false;
}

bool UScalebornRiderActionComponent::ApplyMeleeContact(const FHitResult& Hit, const FVector& Direction,
	AController* Instigator, bool bMounted)
{
	AActor* Target = Hit.GetActor();
	const EScalebornRiderDamage Channel = bMounted ? EScalebornRiderDamage::Magic : EScalebornRiderDamage::Melee;
	const float BaseDamage = bMounted ? 32.f : ActiveMove ? ActiveMove->Damage : 12.f;
	const float Damage = UScalebornFabGameplay::ScaleRiderDamage(Instigator, Channel, BaseDamage);
	const bool bBreaksGuard = ActiveMove && ActiveMove->bBreaksGuard;
	const TSubclassOf<UDamageType> DamageType = bBreaksGuard ? UScalebornGuardBreakDamage::StaticClass() : UDamageType::StaticClass();
	if (!bMounted && TryAutoExecution(*Target, Damage, bBreaksGuard)) return true;
	if (UGameplayStatics::ApplyPointDamage(Target, Damage, Direction, Hit, Instigator, Rider, DamageType) <= 0.f) return false;
	if (ActiveMove == &PolearmShove)
	{
		if (ACharacter* Character = Cast<ACharacter>(Target))
			Character->LaunchCharacter(Direction.GetSafeNormal2D() * 500.f + FVector::UpVector * 120.f, true, true);
	}
	return true;
}

bool UScalebornRiderActionComponent::ApplyAttackImpact(bool bMounted, const UStaticMeshComponent* Blade, bool bDownward, float Progress)
{
	APawn* Dragon = bMounted ? Cast<APawn>(Rider->GetAttachParentActor()) : nullptr;
	APlayerController* PC = Cast<APlayerController>(Dragon ? Dragon->GetController() : Rider->GetController());
	FCollisionQueryParams Query(SCENE_QUERY_STAT(ScarlettAttack), false, Rider);
	TArray<AActor*> AttachedActors;
	Rider->GetAttachedActors(AttachedActors);
	Query.AddIgnoredActors(AttachedActors);
	Query.AddIgnoredActor(Dragon);
	FVector Start = Rider->GetActorLocation() + FVector(0, 0, 16);
	const FVector Facing = !bMounted && ActiveMove ? StrikeDirection : Rider->GetActorForwardVector();
	FVector End = Start + Facing * (ActiveMove ? ActiveMove->Reach : 145.f);
	const bool bChain = Blade && Blade->GetStaticMesh() && EquippedWeapon == EScalebornRiderWeapon::ChainKnives;
	if (bChain)
	{
		const bool bLeft = Blade == OffHandWeapon;
		const FTransform BladePose = GetChainKnifeTransform(bLeft, Progress);
		const FBox Bounds = Blade->GetStaticMesh()->GetBoundingBox();
		Start = Rider->GetMesh()->GetSocketLocation(bLeft ? TEXT("hand_l") : TEXT("hand_r"));
		End = BladePose.TransformPosition(FVector(0, 0, Bounds.Max.Z));
	}
	else if (Blade)
	{
		const FVector Hand = Blade->GetComponentLocation();
		const FVector Right = FVector::CrossProduct(FVector::UpVector, Facing);
		const double Offset = FMath::Clamp(FVector::DotProduct(Hand - Start, Right), -28.0, 28.0);
		Start += Right * Offset * .6;
		End += Right * Offset;
		if (bDownward) End -= FVector::UpVector * 145.0;
	}
	if (ActiveMove == &PolearmDown)
	{
		End -= FVector::UpVector * 230.f;
	}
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
	const bool bGroundStrike = !bMounted && !bChain && !bDownward && ActiveMove != &PolearmDown && !IsAirborne();
	const FCollisionShape HitShape = bGroundStrike ? FCollisionShape::MakeCapsule(39.f, 68.f)
		: FCollisionShape::MakeSphere(bMounted ? 22.f : 35.f);
	if (!bGroundStrike)
	{
		FHitResult Obstacle;
		FCollisionResponseParams Response(ECR_Ignore);
		Response.CollisionResponse.SetResponse(ECC_WorldStatic, ECR_Block);
		if (GetWorld()->SweepSingleByChannel(Obstacle, Start, End, FQuat::Identity, ECC_Pawn,
			FCollisionShape::MakeSphere(14.f), Query, Response)) End = Obstacle.Location;
	}
	FCollisionObjectQueryParams Targets;
	Targets.AddObjectTypesToQuery(ECC_Pawn);
	Targets.AddObjectTypesToQuery(ECC_WorldDynamic);
	Targets.AddObjectTypesToQuery(ECC_PhysicsBody);
	TArray<FHitResult> Hits;
	GetWorld()->SweepMultiByObjectType(Hits, Start, End, FQuat::Identity, Targets, HitShape, Query);
	TSet<AActor*> Visited;
	for (const FHitResult& Hit : Hits)
	{
		AActor* Target = Hit.GetActor();
		if (!CanHitWithMelee(Target, Hit.GetComponent()) || Visited.Contains(Target)) continue;
		if (bGroundStrike && IsMeleePathBlocked(*GetWorld(), Start, MeleeBodyPoint(*Target, Start.Z, Hit.GetComponent()), Query)) continue;
		Visited.Add(Target);
		const FVector Direction = (Target->GetActorLocation() - Rider->GetActorLocation()).GetSafeNormal(
			UE_SMALL_NUMBER, (End - Start).GetSafeNormal());
		if (ApplyMeleeContact(Hit, Direction, PC, bMounted)) return true;
	}
	return false;
}

void UScalebornRiderActionComponent::TickCombat(float DeltaTime)
{
	if (CombatAction == ECombatAction::CatalogMotion)
	{
		TickCatalogAnimation();
		return;
	}
	if (CombatAction == ECombatAction::Technique)
	{
		TickTechnique(DeltaTime);
		return;
	}
	if (CombatAction == ECombatAction::None)
	{
		if (UsePendingQuickSwap()) return;
		if (TickParagonLocomotion(DeltaTime))
		{
			return;
		}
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
	const bool bMixamo = CombatAction == ECombatAction::MixamoMotion;
	const bool bAirAction = IsAirborne() && (IsAimingBow() || CombatAction == ECombatAction::Attack || bMixamo
		|| CombatAction == ECombatAction::Evade || CombatAction == ECombatAction::DrawSlash || CombatAction == ECombatAction::Stow
		|| CombatAction == ECombatAction::WeaponPackMotion);
	const bool bWaterAction = bMixamo && ActionClip.ToString().StartsWith(TEXT("Mixamo/Swimming/"))
		&& Rider->GetCharacterMovement()->IsSwimming();
	if (!Animation->IsSeated() && !IsOnFoot() && !bAirAction && !bWaterAction)
	{
		EndBowAction(false);
		Animation->StopRiderAnimation();
		CombatAction = ECombatAction::None;
		ClearCombo();
		return;
	}

	const float Progress = Elapsed / FMath::Max(PhaseLength, 0.01f);
	if (CombatAction == ECombatAction::Attack && ActiveMove && ActiveMove->DashDistance > 0.f && IsOnFoot())
	{
		const float Previous = (Elapsed - DeltaTime) / FMath::Max(PhaseLength, .01f);
		const float Step = FMath::SmoothStep(.08f, .53f, Progress) - FMath::SmoothStep(.08f, .53f, Previous);
		Rider->AddActorWorldOffset(Rider->GetActorForwardVector() * (ActiveMove->DashDistance * Step), true);
	}
	if (CombatAction == ECombatAction::Evade && IsOnFoot())
	{
		const bool bStepLeft = ActionClip == TEXT("Mixamo/Field_Movement/Dodging_Left_Right_Dodge_Mirrored");
		const bool bStepRight = ActionClip == TEXT("Mixamo/Field_Movement/Dodging_Right");
		if (!EvadeTravel.IsNearlyZero())
		{
			const float Previous = (Elapsed - DeltaTime) / FMath::Max(PhaseLength, .01f);
			const float Step = FMath::SmoothStep(.05f, .72f, Progress) - FMath::SmoothStep(.05f, .72f, Previous);
			Rider->AddActorWorldOffset(EvadeTravel * Step, true);
		}
		else if (bStepLeft || bStepRight)
		{
			const float Previous = (Elapsed - DeltaTime) / FMath::Max(PhaseLength, .01f);
			const float Distance = 95.f * (FMath::SmoothStep(.07f, .61f, Progress) - FMath::SmoothStep(.07f, .61f, Previous));
			Rider->AddActorWorldOffset(Rider->GetActorRightVector() * (bStepLeft ? -Distance : Distance), true);
		}
	}
	if (CombatAction == ECombatAction::ShurikenThrow)
	{
		TickShurikenThrow(Progress);
		return;
	}
	if (CombatAction == ECombatAction::GunFire || CombatAction == ECombatAction::GunReload || CombatAction == ECombatAction::GunDryFire)
	{
		TickFirearmAction(Progress, DeltaTime);
		return;
	}
	if (CombatAction == ECombatAction::SpearGripChange && Progress >= 0.72f)
	{
		SpearGrip = PendingSpearGrip;
	}
	if (CombatAction == ECombatAction::MountedBowEquip || CombatAction == ECombatAction::MountedBowStow)
	{
		TickMountedBowEquipment(Progress);
		return;
	}
	if (IsAimingBow())
	{
		TickBow(Progress, DeltaTime);
		return;
	}
	const bool bLandingDraw = CombatAction == ECombatAction::LandingDraw;
	if (CombatAction == ECombatAction::Stow && ActionClip == HammerHolster && Progress >= 0.76f
		&& EquippedWeapon == EScalebornRiderWeapon::Hammer)
	{
		SetEquippedWeapon(EScalebornRiderWeapon::None);
	}
	if ((CombatAction == ECombatAction::WeaponPackMotion || bMixamo)
		&& Rider->GetCharacterMovement()->GetCurrentAcceleration().SizeSquared2D() > FMath::Square(10.0))
	{
		Animation->StopRiderAnimation();
		CombatAction = ECombatAction::None;
		return;
	}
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
	else if (CombatAction == ECombatAction::Attack && ActiveMove && DaggerHands != 0)
	{
		TickDualDaggerStrike(Progress);
	}
	else if (CombatAction == ECombatAction::Attack && ActiveMove == &KatanaAerialCombo)
	{
		const float Previous = (Elapsed - DeltaTime) / FMath::Max(PhaseLength, .01f);
		const bool bFollowUp = Progress >= KatanaAerialFollowImpact;
		if (bFollowUp && Previous < KatanaAerialFollowImpact) bImpactApplied = false;
		const float Impact = bFollowUp ? KatanaAerialFollowImpact : KatanaAerialCombo.Impact;
		if (!bImpactApplied && Progress >= Impact && (Previous < Impact || Progress < Impact + .12f))
		{
			bImpactApplied = ApplyAttackImpact(false, RightBlade.Get(), IsAirborne());
			if (IsPlayingExecution()) return;
		}
	}
	else if (CombatAction == ECombatAction::Attack && ActiveMove && !bImpactApplied)
	{
		const float Previous = (Elapsed - DeltaTime) / FMath::Max(PhaseLength, .01f);
		bool bHasWeaponSpan = false;
		bImpactApplied = TraceWeaponContact(Progress, Previous, bHasWeaponSpan);
		if (IsPlayingExecution()) return;
		const float FallbackTime = bHasWeaponSpan ? FMath::Min(ActiveMove->Link, ActiveMove->Impact + .16f) : ActiveMove->Impact;
		if (!bImpactApplied && Progress >= FallbackTime && (Previous < FallbackTime
			|| Progress < FMath::Min(ActiveMove->Link, ActiveMove->Impact + .26f)))
		{
			bImpactApplied = ActiveMove->HitArcDegrees > 0.f ? ApplySweepingImpact() : ApplyAttackImpact(false);
			if (IsPlayingExecution()) return;
		}
	}
	if (bQueuedGuardBreakFinisher && CombatAction == ECombatAction::Attack && ActiveMove == &GuardBreak && Progress >= GuardBreak.Link)
	{
		bQueuedGuardBreakFinisher = false;
		if (BeginStrike(GuardBreakFinisher, ComboIndex + 1, FVector::ZeroVector))
		{
			return;
		}
	}
	if (((CombatAction == ECombatAction::Attack && ActiveMove && Progress >= ActiveMove->Link)
		|| (CombatAction == ECombatAction::Evade && Progress >= 0.58f)
		|| (CombatAction == ECombatAction::HeavyRecovery && Progress >= 0.48f)
		|| (CanDaggerRiposte() && Progress >= 0.64f))
		&& (UsePendingQuickSwap() || UseBufferedCombatInput(CombatAction == ECombatAction::Attack || IsMovingBladeStrike())))
	{
		return;
	}
	if (Progress < (bLandingDraw ? LandingDrawReadyPhase : 1.f) || CombatAction == ECombatAction::Guard)
	{
		return;
	}
	if (CombatAction == ECombatAction::Attack && IsOnFoot()
		&& (ActiveMove == &MovingBladeHeavy[0] || ActiveMove == &MovingBladeHeavy[1]))
	{
		const FName Recovery = ActiveMove == &MovingBladeHeavy[0] ? MovingBladeRecoverA : MovingBladeRecoverB;
		if (BeginCombat(ECombatAction::HeavyRecovery, Recovery, false, 1.42f)) return;
	}
	if (CombatAction == ECombatAction::Evade && IsOnFoot()
		&& (ActionClip == TEXT("Mixamo/Acrobatics/Backflip") || ActionClip == TEXT("Mixamo/Acrobatics/Forward_Roll"))
		&& EquippedWeapon == EScalebornRiderWeapon::None && !HasDrawnBlades()
		&& Rider->GetCharacterMovement()->GetCurrentAcceleration().IsNearlyZero()
		&& StartTechnique(ETechniqueAction::Emote, TEXT("Mixamo/Posture/Action_Idle_To_Standing_Idle"), 2.25f, false))
		return;
	if (CombatAction == ECombatAction::EquipmentStow)
	{
		SetEquippedWeapon(EScalebornRiderWeapon::None);
	}
	if (CombatAction == ECombatAction::Attack && IsOnFoot() && (ActiveMove == &GuardBreak || ActiveMove == &GuardBreakFinisher))
	{
		const bool bMoving = Rider->GetCharacterMovement()->GetCurrentAcceleration().SizeSquared2D() > FMath::Square(20.0);
		if (BeginCombat(ECombatAction::HeavyRecovery,
			bMoving ? TEXT("Fab/Paragon/HeavyRecoverMoving") : TEXT("Fab/Paragon/HeavyRecover"), false, 1.75f))
		{
			return;
		}
	}
	CombatAction = ECombatAction::None;
	ClearCombo();
	if (bGuardHeld && IsOnFoot() && HasGameplayGuard())
	{
		const FName Default = EquippedWeapon == EScalebornRiderWeapon::Hammer ? HammerGuardIdle : GuardLoop;
		BeginGuardPhase(ECombatAction::Guard, GetGameplayGuard(TEXT("guard loop"), Default));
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
	ScalebornWater::IgnoreVolumes(*GetWorld(), Query);
	for (const double Yaw : {0.0, -30.0, 30.0, -57.0, 57.0})
	{
		const FVector Direction = Forward.RotateAngleAxis(Yaw, FVector::UpVector);
		for (const double Distance : {620.0, 420.0, 825.0})
		{
			FVector Candidate = Feet + Direction * Distance;
			float Surface = 0.f;
			if (!ScalebornWater::SurfaceBelow(*GetWorld(), Candidate, Surface, ScalebornWater::DefaultSurfaceOffset, 360.0, 12.0))
				continue;
			Candidate.Z = Surface;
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
	return false;
}

bool UScalebornRiderActionComponent::CanStartFishing() const
{
	FVector Spot;
	FVector Facing;
	return CanUseActions() && IsOnFoot() && CombatAction == ECombatAction::None && FindFishingSpot(Spot, Facing);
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
	const FName Assigned = ResolveGameplayAnimation(Clip);
	const bool bUseAssigned = Assigned != Clip;
	if (bUseAssigned)
	{
		Clip = Assigned;
	}
	if (!Animation->PlayRiderAnimation(Clip, bLoop, 1.f, false, bUseAssigned))
	{
		ClearFishing();
		return;
	}
	FishingPhase = Phase;
	ActionClip = Clip;
	Elapsed = 0.f;
	PhaseLength = Time > 0.f ? Time : bUseAssigned ? Animation->GetActiveMontageLength() : Animation->GetClipLength(Clip);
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
	{
		++FishCaught;
		auto* Inventory = Rider->FindComponentByClass<UScalebornInventoryComponent>();
		const bool bKept = Inventory && Inventory->AddHomeSupply(TEXT("FreshFish"), 1) == 1;
		ShowMessage(bKept ? FString::Printf(TEXT("Fresh fish packed. Fish caught: %d"), FishCaught)
			: TEXT("You caught a fish, but your pack is full."));
		SetFishingPhase(EScalebornFishingPhase::Stowing, FishingClip(TEXT("A_TakingOffRodVar1")));
		break;
	}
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
	StowCannabis(true);
	PendingQuickSwap = NAME_None;
	ReleaseCarriedCrate();
	ReleaseWheelbarrow();
	StopCatalogAnimation();
	ClearMixamoProps();
	ResetCrawl();
	ClearFishing();
	FinishTechnique(false);
	ClearPlantedSword();
	EndBowAction(false);
	UnlockMovement();
	bSneakHeld = bSprintHeld = bSkipHeld = false;
	StopParagonLocomotion();
	PendingLandingVelocity.Reset();
	SetBladeStyle(EScalebornBladeStyle::None);
	SetEquippedWeapon(EScalebornRiderWeapon::None);
	bGuardHeld = false;
	bAirEvadeUsed = false;
	bAirBrakeSpent = false;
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
	if (bDefeated) return;
	if (IsPlayingExecution())
	{
		TickExecution(DeltaTime);
		return;
	}
	if (IsPushingWheelbarrow() && !IsOnFoot())
	{
		const UCharacterMovementComponent* Movement = Rider->GetCharacterMovement();
		if (!IsAirborne() || FMath::Abs(Movement->GetGravitySpaceZ(Movement->Velocity)) > 175.f)
		{
			ReleaseWheelbarrow();
		}
	}
	ON_SCOPE_EXIT
	{
		TickBowstring(DeltaTime);
		UpdateWeaponPackPreview();
		const bool bHoldingTwoDaggers = CombatAction == ECombatAction::Attack && ActiveMove == &FieldDagger;
		const bool bPlayingLibraryClip = (CombatAction == ECombatAction::MixamoMotion || CombatAction == ECombatAction::CatalogMotion || bHoldingTwoDaggers)
			&& Animation->GetActiveRiderAnimation() == ActionClip;
		if (!bPlayingLibraryClip)
		{
			ClearMixamoProps();
			CatalogAnimation = NAME_None;
		}
		UpdateTwoHandedWeaponGrip();
		UpdateFirearmGrip();
		UpdateThrownWeaponProps();
		UpdateStowedOath();
	};
	if (IsCrawling() && TickCrawl())
	{
		return;
	}
	TickSmoking(DeltaTime);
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
			StartLandingRecovery(ImpactVelocity, bPendingAerialLanding, bPendingTimedRoll, bPendingLowHoverLanding);
			if (IsLandingRollActive())
			{
				return;
			}
		}
	}
	if (!CanUseActions())
	{
		StopCatalogAnimation();
		FinishTechnique(false);
		EndBowAction(false);
		StopParagonLocomotion();
		return;
	}
	if (CombatAction != ECombatAction::None || FishingPhase != EScalebornFishingPhase::Idle)
	{
		const bool bMovingStrike = IsMovingBladeStrike() && IsOnFoot();
		const bool bMovingBowAim = CombatAction == ECombatAction::BowAim && IsOnFoot() && !bChargedBow;
		StopParagonLocomotion(!bMovingStrike && !bMovingBowAim);
		if (bMovingStrike)
		{
			const UCharacterMovementComponent* Move = Rider->GetCharacterMovement();
			const FVector Input = Move->GetCurrentAcceleration().GetSafeNormal2D();
			const FRotator Look(0.f, Rider->GetController()->GetControlRotation().Yaw, 0.f);
			const bool bBack = FVector::DotProduct(Input, Look.Vector()) < -0.53;
			const float NormalSpeed = LocomotionSpeed.Get(Move->MaxWalkSpeed);
			const float Speed = bBack ? FMath::Min(320.f, NormalSpeed) : bSprintHeld && !Input.IsNearlyZero()
				? FMath::Max(625.f, NormalSpeed) : 0.f;
			SetParagonMovement(Speed, bBack, Look.Yaw, DeltaTime);
		}
	}
	Elapsed += DeltaTime;
	const bool bInAction = CombatAction != ECombatAction::None || FishingPhase != EScalebornFishingPhase::Idle;
	const bool bLooping = CombatAction == ECombatAction::Guard || CombatAction == ECombatAction::BowAim
		|| FishingPhase == EScalebornFishingPhase::Waiting;
	if (bInAction && CombatAction != ECombatAction::Technique && (bLooping || Elapsed + 0.22f < PhaseLength) && Animation->GetActiveRiderAnimation() != ActionClip)
	{
		PendingQuickSwap = NAME_None;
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
		TickCombat(DeltaTime);
	}
	else
	{
		TickFishing();
	}
}
