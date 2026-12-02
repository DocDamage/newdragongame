#include "ScalebornWorldBoss.h"

#include "Misc/ScopeExit.h"
#include "ScalebornNpcSmokingComponent.h"

#include "Animation/AnimSequence.h"
#include "Animation/AnimSingleNodeInstance.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DamageEvents.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ScalebornDragonActionComponent.h"
#include "ScalebornGuardBreakDamage.h"
#include "ScalebornBiteDamage.h"
#include "ScalebornFabGameplay.h"
#include "ScalebornOathShard.h"
#include "ScalebornPlayerController.h"
#include "ScalebornRiderActionComponent.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	using EAction = EScalebornBossAction;
	enum class ESpecial : uint8 { Mark, Ring, Leap };

	struct FStrike
	{
		float Offset;
		float Radius;
		float Damage;
		float Reach;
		const TCHAR* Name;
		float Impact = .48f;
	};

	const FStrike SpiderBite{176.f, 125.f, 52.f, 289.f, TEXT("Fang bite"), .57f};

	struct FBossProfile
	{
		const TCHAR* Asset;
		const TCHAR* Name;
		float Radius;
		float HalfHeight;
		float Health;
		float Speed;
		float Aggro;
		FStrike Attack;
		FStrike Special;
		FStrike FollowUp;
		FStrike Rush;
		FStrike Counter;
		FStrike FeintStrike;
		FStrike Desperation;
		ESpecial Mode;
		FLinearColor Tint;
	};

	const FBossProfile BossProfiles[] = {
		{TEXT("Empress"), TEXT("Abyssal Empress"), 64.f, 138.f, 510.f, 245.f, 1550.f,
			{160.f, 190.f, 92.f, 294.f, TEXT("Scepter cut")}, {0.f, 240.f, 139.f, 1070.f, TEXT("Abyssal sigil"), .60f},
			{140.f, 166.f, 78.f, 273.f, TEXT("Scepter riposte"), .52f},
			{733.f, 245.f, 98.f, 885.f, TEXT("Abyssal advance"), .63f},
			{155.f, 205.f, 97.f, 320.f, TEXT("Scepter deflection"), .49f}, {185.f, 232.f, 122.f, 360.f, TEXT("Veiled crescent"), .58f},
			{0.f, 470.f, 186.f, 452.f, TEXT("Eclipse break"), .69f}, ESpecial::Mark, FLinearColor(.5f, .08f, 1.f)},
		{TEXT("Reaper"), TEXT("Abyssal Reaper"), 88.f, 162.f, 610.f, 300.f, 1550.f,
			{225.f, 254.f, 109.f, 365.f, TEXT("Scythe sweep")}, {0.f, 515.f, 166.f, 485.f, TEXT("Soul storm"), .60f},
			{195.f, 214.f, 91.f, 336.f, TEXT("Backhand reap"), .52f},
			{766.f, 245.f, 103.f, 918.f, TEXT("Wraith charge"), .63f},
			{155.f, 205.f, 109.f, 320.f, TEXT("Reaper's return"), .49f}, {185.f, 232.f, 138.f, 360.f, TEXT("Shrouded reaping"), .58f},
			{0.f, 580.f, 199.f, 562.f, TEXT("Last toll"), .69f}, ESpecial::Ring, FLinearColor(.9f, .055f, .16f)},
		{TEXT("Pharaoh"), TEXT("Ammit's Bloodline"), 86.f, 162.f, 630.f, 230.f, 1580.f,
			{200.f, 245.f, 114.f, 350.f, TEXT("Judgment slam")}, {0.f, 285.f, 178.f, 1040.f, TEXT("Tomb curse"), .60f},
			{181.f, 200.f, 97.f, 319.f, TEXT("Twin claw crush"), .52f},
			{748.f, 245.f, 111.f, 900.f, TEXT("Sand rush"), .63f},
			{155.f, 205.f, 114.f, 320.f, TEXT("Claw reprisal"), .49f}, {185.f, 232.f, 142.f, 360.f, TEXT("Hidden judgment"), .58f},
			{0.f, 546.f, 212.f, 528.f, TEXT("Tomb collapse"), .69f}, ESpecial::Mark, FLinearColor(1.f, .32f, .035f)},
		{TEXT("Vaelith"), TEXT("Vaelith, Celestial Sentinel"), 73.f, 136.f, 565.f, 340.f, 1500.f,
			{187.f, 230.f, 101.f, 325.f, TEXT("Twin-blade cross cut")}, {470.f, 235.f, 154.f, 756.f, TEXT("Starfall lunge"), .60f},
			{178.f, 203.f, 89.f, 304.f, TEXT("Comet crosscut"), .52f},
			{778.f, 245.f, 105.f, 930.f, TEXT("Comet charge"), .63f},
			{155.f, 205.f, 102.f, 320.f, TEXT("Starlight parry"), .49f}, {185.f, 232.f, 130.f, 360.f, TEXT("Broken orbit"), .58f},
			{0.f, 512.f, 193.f, 494.f, TEXT("Falling constellation"), .69f}, ESpecial::Leap, FLinearColor(.14f, .53f, 1.f)},
		{TEXT("Revenant"), TEXT("Bloodfrost Revenant"), 99.f, 168.f, 750.f, 220.f, 1530.f,
			{175.f, 227.f, 118.f, 333.f, TEXT("Runeblade cleave")}, {0.f, 550.f, 180.f, 517.f, TEXT("Bloodfrost ring"), .60f},
			{155.f, 195.f, 98.f, 310.f, TEXT("Runeblade return"), .52f},
			{721.f, 245.f, 118.f, 873.f, TEXT("Shield march"), .63f},
			{155.f, 205.f, 119.f, 320.f, TEXT("Runic riposte"), .49f}, {185.f, 232.f, 147.f, 360.f, TEXT("False cleave"), .58f},
			{0.f, 592.f, 223.f, 574.f, TEXT("Shattering frost"), .69f}, ESpecial::Ring, FLinearColor(.17f, .62f, 1.f)},
		{TEXT("Spider"), TEXT("Demonic Spider"), 124.f, 114.f, 525.f, 345.f, 1350.f,
			{230.f, 255.f, 103.f, 385.f, TEXT("Pincer strike")}, {445.f, 270.f, 146.f, 740.f, TEXT("Venom pounce"), .60f},
			{198.f, 225.f, 84.f, 351.f, TEXT("Claw rake"), .52f},
			{746.f, 245.f, 104.f, 898.f, TEXT("Venom rush"), .63f},
			{155.f, 205.f, 104.f, 320.f, TEXT("Pincer snap"), .49f}, {185.f, 232.f, 132.f, 360.f, TEXT("False lunge"), .58f},
			{0.f, 503.f, 198.f, 485.f, TEXT("Broodquake"), .69f}, ESpecial::Leap, FLinearColor(.39f, .83f, .065f)},
		{TEXT("Infernal"), TEXT("Infernal Dragon Demon"), 117.f, 147.f, 850.f, 314.f, 1810.f,
			{245.f, 282.f, 129.f, 415.f, TEXT("Infernal cleave")}, {470.f, 345.f, 208.f, 842.f, TEXT("Wingfire dive"), .60f},
			{216.f, 228.f, 111.f, 375.f, TEXT("Ember backslash"), .52f},
			{806.f, 245.f, 121.f, 958.f, TEXT("Wing charge"), .63f},
			{155.f, 205.f, 131.f, 320.f, TEXT("Ashen reprisal"), .49f}, {185.f, 232.f, 157.f, 360.f, TEXT("False wingbeat"), .58f},
			{0.f, 627.f, 249.f, 609.f, TEXT("Infernal cataclysm"), .69f}, ESpecial::Leap, FLinearColor(1.f, .10f, .02f)},
		{TEXT("Briarbreaker"), TEXT("Briarbreaker"), 79.f, 126.f, 620.f, 320.f, 1480.f,
			{136.f, 168.f, 84.f, 262.f, TEXT("Axe hook"), .44f}, {264.f, 280.f, 140.f, 510.f, TEXT("Thorn rush"), .63f},
			{150.f, 186.f, 94.f, 280.f, TEXT("Cross cut"), .48f}, {417.f, 195.f, 103.f, 590.f, TEXT("Briar charge"), .60f},
			{140.f, 175.f, 89.f, 270.f, TEXT("Axe reversal")}, {174.f, 191.f, 112.f, 304.f, TEXT("False retreat")},
			{0.f, 390.f, 148.f, 378.f, TEXT("Riven ground")}, ESpecial::Leap, FLinearColor(.65f, .21f, .075f)},
		{TEXT("Tollkeeper"), TEXT("The Hollow Tollkeeper"), 82.f, 137.f, 710.f, 225.f, 1480.f,
			{166.f, 190.f, 94.f, 286.f, TEXT("Funeral sweep"), .51f}, {0.f, 330.f, 141.f, 880.f, TEXT("Grave seal"), .68f},
			{174.f, 208.f, 102.f, 300.f, TEXT("Tolling return"), .53f}, {458.f, 215.f, 100.f, 653.f, TEXT("Graveward"), .62f},
			{150.f, 182.f, 103.f, 285.f, TEXT("Iron toll")}, {184.f, 195.f, 108.f, 320.f, TEXT("Hushed step")},
			{0.f, 452.f, 157.f, 442.f, TEXT("Last bell")}, ESpecial::Mark, FLinearColor(.26f, .45f, .64f)},
		{TEXT("Marksman"), TEXT("The Ashbound Marksman"), 48.f, 105.f, 460.f, 305.f, 1750.f,
			{276.f, 298.f, 70.f, 515.f, TEXT("Ash shot"), .55f}, {0.f, 220.f, 139.f, 1100.f, TEXT("Cinder volley"), .59f},
			{270.f, 292.f, 76.f, 520.f, TEXT("Second chamber"), .47f}, {475.f, 238.f, 86.f, 680.f, TEXT("Running shot")},
			{235.f, 245.f, 79.f, 430.f, TEXT("Snap shot")}, {305.f, 230.f, 99.f, 490.f, TEXT("False reload")},
			{0.f, 265.f, 161.f, 1020.f, TEXT("Final round"), .69f}, ESpecial::Mark, FLinearColor(.9f, .35f, .13f)},
		{TEXT("Ironhide"), TEXT("Ironhide of the Mist"), 84.f, 132.f, 760.f, 268.f, 1510.f,
			{132.f, 187.f, 107.f, 266.f, TEXT("Iron claw"), .45f}, {0.f, 392.f, 157.f, 370.f, TEXT("Ridgebreaker"), .67f},
			{151.f, 195.f, 102.f, 286.f, TEXT("Forepaw return")}, {428.f, 210.f, 119.f, 626.f, TEXT("Predator charge"), .61f},
			{136.f, 183.f, 106.f, 265.f, TEXT("Claw reprisal")}, {166.f, 190.f, 122.f, 294.f, TEXT("False roar")},
			{0.f, 538.f, 182.f, 512.f, TEXT("Iron convulsion")}, ESpecial::Ring, FLinearColor(.54f, .66f, .72f)},
		{TEXT("Tideback"), TEXT("The Tideback"), 110.f, 145.f, 810.f, 249.f, 1610.f,
			{171.f, 225.f, 113.f, 330.f, TEXT("Breakwater fist"), .50f}, {0.f, 450.f, 171.f, 423.f, TEXT("Undertow smash"), .64f},
			{164.f, 228.f, 105.f, 320.f, TEXT("Returning surge")}, {447.f, 249.f, 111.f, 657.f, TEXT("Breakwater charge")},
			{158.f, 230.f, 115.f, 320.f, TEXT("Rising tide")}, {190.f, 237.f, 120.f, 349.f, TEXT("False surge")},
			{0.f, 560.f, 195.f, 530.f, TEXT("Fjordquake")}, ESpecial::Ring, FLinearColor(.14f, .66f, .61f)},
	};
	static_assert(UE_ARRAY_COUNT(BossProfiles) == static_cast<int32>(EScalebornBoss::Count));

	struct FStrikeZone
	{
		FVector2D Offset;
		FVector2D Extent;
		float Yaw;
		float Damage;
	};

	struct FSignature
	{
		const TCHAR* Name;
		float Reach;
		FStrikeZone Zones[2];
	};

	const FSignature Signatures[UE_ARRAY_COUNT(BossProfiles)] = {
		{TEXT("Twin abyssal seals"), 620.f, {{{270, -170}, {208, 208}, 0.f, 106.f}, {{410, 140}, {223, 223}, 0.f, 128.f}}},
		{TEXT("Crossing reaps"), 650.f, {{{270, 0}, {420, 149}, -53.f, 123.f}, {{210, 0}, {447, 150}, 54.f, 143.f}}},
		{TEXT("Graven claws"), 685.f, {{{335, -172}, {391, 146}, -7.f, 118.f}, {{423, 162}, {412, 152}, 8.f, 145.f}}},
		{TEXT("Starfall cross"), 665.f, {{{370, 0}, {452, 117}, -36.f, 116.f}, {{370, 0}, {452, 117}, 36.f, 141.f}}},
		{TEXT("Glacial wake"), 575.f, {{{45, 0}, {305, 305}, 0.f, 128.f}, {{435, 0}, {366, 176}, 0.f, 158.f}}},
		{TEXT("Venom fork"), 670.f, {{{300, -205}, {363, 132}, 4.f, 113.f}, {{375, 205}, {390, 132}, -4.f, 136.f}}},
		{TEXT("Wingfire crosswind"), 745.f, {{{325, 0}, {436, 178}, -43.f, 147.f}, {{440, 0}, {463, 185}, 49.f, 176.f}}},
	};
	static_assert(UE_ARRAY_COUNT(Signatures) == UE_ARRAY_COUNT(BossProfiles));

	struct FSequenceProfile
	{
		const TCHAR* ComboName;
		const TCHAR* PhaseName;
		const TCHAR* SuperName;
		const TCHAR* AerialName;
		float ComboScale;
		float Handedness;
		float AirHeight;
		float AirDamage;
		FStrikeZone Phase;
		FStrikeZone Super[2];
	};

	const FSequenceProfile Sequences[UE_ARRAY_COUNT(BossProfiles)] = {
		{TEXT("Undertow procession"), TEXT("Drowning decree"), TEXT("Throne beneath the tide"), nullptr, .94f, 1.f, 0.f, 0.f,
			{{260, 0}, {465, 133}, 0.f, 115.f}, {{{265, -100}, {330, 330}, 0.f, 132.f}, {{425, 110}, {465, 310}, 15.f, 182.f}}},
		{TEXT("The four harvests"), TEXT("Reaper's crescent"), TEXT("The last harvest"), TEXT("Gravesky descent"), 1.05f, -1.f, 330.f, 124.f,
			{{280, 0}, {215, 462}, -21.f, 122.f}, {{{340, 0}, {535, 212}, -33.f, 145.f}, {{295, 0}, {590, 254}, 43.f, 201.f}}},
		{TEXT("Tribunal of claws"), TEXT("Scales of judgment"), TEXT("Devour the unworthy"), nullptr, 1.01f, 1.f, 0.f, 0.f,
			{{315, 0}, {350, 221}, 0.f, 149.f}, {{{330, -192}, {525, 205}, -9.f, 151.f}, {{385, 176}, {530, 291}, 13.f, 209.f}}},
		{TEXT("Fourfold orbit"), TEXT("Astral severance"), TEXT("Collapse of the heavens"), TEXT("Falling star"), .98f, -1.f, 242.f, 118.f,
			{{382, 0}, {464, 125}, 18.f, 129.f}, {{{344, 0}, {558, 185}, 47.f, 135.f}, {{366, 0}, {492, 327}, -43.f, 185.f}}},
		{TEXT("March of the broken keep"), TEXT("Rimebreaker"), TEXT("Winter's dominion"), nullptr, 1.04f, -1.f, 0.f, 0.f,
			{{156, 0}, {290, 267}, 0.f, 153.f}, {{{90, 0}, {382, 382}, 0.f, 160.f}, {{338, 0}, {578, 330}, 0.f, 218.f}}},
		{TEXT("Broodmother's frenzy"), TEXT("Webquake"), TEXT("Venom bloom"), nullptr, 1.03f, 1.f, 0.f, 0.f,
			{{168, 0}, {285, 353}, 0.f, 142.f}, {{{350, -145}, {430, 230}, 17.f, 143.f}, {{342, 108}, {483, 308}, -15.f, 194.f}}},
		{TEXT("Cinderstorm chain"), TEXT("Furnace cleave"), TEXT("Heart of the caldera"), TEXT("Hellfire plunge"), 1.15f, -1.f, 360.f, 152.f,
			{{373, 0}, {525, 190}, -12.f, 164.f}, {{{280, 0}, {390, 420}, 0.f, 172.f}, {{410, 0}, {628, 372}, 0.f, 231.f}}},
	};
	static_assert(UE_ARRAY_COUNT(Sequences) == UE_ARRAY_COUNT(BossProfiles));

	struct FSequenceStep
	{
		EAction Action;
		EAction Next;
		float Impact;
	};

	// Impact fractions are also the contact poses in prepare_boss_animations.py.
	constexpr FSequenceStep SequenceSteps[] = {
		{EAction::ComboOpen, EAction::ComboCross, .52f},
		{EAction::ComboCross, EAction::ComboBreak, .48f},
		{EAction::ComboBreak, EAction::ComboFinish, .63f},
		{EAction::ComboFinish, EAction::ComboRecover, .56f},
		{EAction::PhaseStrike, EAction::PhaseRecover, .64f},
		{EAction::SuperCharge, EAction::SuperFirst, 0.f},
		{EAction::SuperFirst, EAction::SuperFinal, .57f},
		{EAction::SuperFinal, EAction::SuperRecover, .66f},
		{EAction::AerialRise, EAction::AerialDive, 0.f},
		{EAction::AerialDive, EAction::AerialLand, .70f},
	};
	constexpr int32 ComboStepCount = 4;

	const FSequenceStep* SequenceStep(EAction Action)
	{
		for (const FSequenceStep& Step : SequenceSteps)
		{
			if (Step.Action == Action) return &Step;
		}
		return nullptr;
	}

	bool IsSequenceRecovery(EAction Action)
	{
		return Action == EAction::ComboRecover || Action == EAction::PhaseRecover
			|| Action == EAction::SuperRecover || Action == EAction::AerialLand;
	}

	FStrikeZone SequenceZone(EAction Action, const FSequenceProfile& Boss)
	{
		const FStrikeZone Combo[] = {
			{{162, 0}, {236, 179}, -32.f, 76.f},
			{{185, -78}, {255, 167}, 42.f, 72.f},
			{{318, 0}, {342, 116}, -6.f, 104.f},
			{{205, 68}, {275, 279}, 21.f, 120.f},
		};
		static_assert(UE_ARRAY_COUNT(Combo) == ComboStepCount);
		const int32 Index = static_cast<int32>(Action) - static_cast<int32>(EAction::ComboOpen);
		if (Index >= 0 && Index < ComboStepCount)
		{
			FStrikeZone Zone = Combo[Index];
			Zone.Offset *= Boss.ComboScale;
			Zone.Offset.Y *= Boss.Handedness;
			Zone.Yaw *= Boss.Handedness;
			Zone.Extent *= Boss.ComboScale;
			Zone.Damage *= Boss.ComboScale;
			return Zone;
		}
		if (Action == EAction::PhaseStrike) return Boss.Phase;
		if (Action == EAction::AerialDive) return {{190, 0}, {278, 206}, 0.f, Boss.AirDamage};
		return Boss.Super[Action == EAction::SuperFinal ? 1 : 0];
	}

	const TCHAR* const ClipNames[] = {TEXT("Idle"), TEXT("Move"), TEXT("Attack"), TEXT("Special"), TEXT("Hit"), TEXT("Phase"), TEXT("Death"),
		TEXT("Intro"), TEXT("Backstep"), TEXT("StrafeLeft"), TEXT("StrafeRight"), TEXT("FollowUp"), TEXT("Stagger"), TEXT("Recover"), TEXT("HitRear"),
		TEXT("Rush"), TEXT("Guard"), TEXT("GuardImpact"), TEXT("Counter"), TEXT("Feint"), TEXT("FeintStrike"), TEXT("Desperation"),
		TEXT("HitLeft"), TEXT("HitRight"), TEXT("DeathForward"),
		TEXT("PursuitStart"), TEXT("PursuitRun"), TEXT("PursuitStop"), TEXT("PivotLeft"), TEXT("PivotRight"),
		TEXT("SignatureWindup"), TEXT("SignatureRelease"), TEXT("SignatureRecover"), TEXT("GuardBreak"), TEXT("EnragedIdle"),
		TEXT("Challenge"), TEXT("Taunt"), TEXT("PhaseThreat"),
		TEXT("ComboOpen"), TEXT("ComboCross"), TEXT("ComboBreak"), TEXT("ComboFinish"), TEXT("ComboRecover"),
		TEXT("PhaseStrike"), TEXT("PhaseRecover"), TEXT("SuperCharge"), TEXT("SuperFirst"), TEXT("SuperFinal"), TEXT("SuperRecover"),
		TEXT("AerialRise"), TEXT("AerialDive"), TEXT("AerialLand"), TEXT("Bite")};
	static_assert(UE_ARRAY_COUNT(ClipNames) == static_cast<int32>(EAction::Count));

	bool IsSignature(EAction Action)
	{
		return Action == EAction::SignatureWindup || Action == EAction::SignatureRelease;
	}

	bool IsPursuit(EAction Action)
	{
		return Action == EAction::PursuitStart || Action == EAction::PursuitRun;
	}

	bool IsStriking(EAction Action)
	{
		return Action == EAction::Attack || Action == EAction::Special || Action == EAction::FollowUp || Action == EAction::Bite
			|| Action == EAction::Rush || Action == EAction::Counter || Action == EAction::Feint
			|| Action == EAction::FeintStrike || Action == EAction::Desperation || IsSignature(Action) || SequenceStep(Action) != nullptr;
	}

	bool IsFootwork(EAction Action)
	{
		return Action == EAction::Backstep || Action == EAction::StrafeLeft || Action == EAction::StrafeRight;
	}

	const FStrike& StrikeFor(const FBossProfile& Boss, EAction Action)
	{
		switch (Action)
		{
		case EAction::Bite: return SpiderBite;
		case EAction::Special: return Boss.Special;
		case EAction::FollowUp: return Boss.FollowUp;
		case EAction::Rush: return Boss.Rush;
		case EAction::Counter: return Boss.Counter;
		case EAction::Feint:
		case EAction::FeintStrike: return Boss.FeintStrike;
		case EAction::Desperation: return Boss.Desperation;
		default: return Boss.Attack;
		}
	}

	const FBossProfile& Profile(EScalebornBoss Kind)
	{
		return BossProfiles[static_cast<int32>(Kind)];
	}

	// The warning stays legible against the boss's themed rim light.
	FLinearColor WarningColor(const FBossProfile& Boss)
	{
		return FMath::Lerp(FLinearColor(1.65f, .12f, .018f), Boss.Tint * 1.6f, .39f);
	}
}

AScalebornWorldBoss::AScalebornWorldBoss()
{
	AmbientSmoking = CreateDefaultSubobject<UScalebornNpcSmokingComponent>(TEXT("AmbientSmoking"));
	PrimaryActorTick.bCanEverTick = true;
	Tags.Add(TEXT("ScalebornDamageable"));
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	GetMesh()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPose;
	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->bRunPhysicsWithNoController = true;
	Move->bCanWalkOffLedges = false;
	Move->bOrientRotationToMovement = false;
	Move->MaxAcceleration = 1600.f;
	Move->BrakingDecelerationWalking = 1900.f;
	Move->MaxStepHeight = 57.f;

	StrikeMarker = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BossStrikeMarker"));
	StrikeMarker->SetupAttachment(RootComponent);
	StrikeMarker->SetAbsolute(true, true, true);
	StrikeMarker->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	StrikeMarker->SetCastShadow(false);
	StrikeMarker->SetVisibility(false);
	static ConstructorHelpers::FObjectFinderOptional<UStaticMesh> Plane(TEXT("/Engine/BasicShapes/Plane"));
	StrikeMarker->SetStaticMesh(Plane.Get());

	ChargeLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("BossChargeLight"));
	ChargeLight->SetupAttachment(RootComponent);
	ChargeLight->SetRelativeLocation(FVector(35, 0, 55));
	ChargeLight->SetCastShadows(false);
	ChargeLight->SetAttenuationRadius(660.f);
	ChargeLight->SetIntensity(500.f);
}

FVector2D AScalebornWorldBoss::GetCapsuleSize(EScalebornBoss Kind)
{
	const FBossProfile& Boss = Profile(Kind);
	return FVector2D(Boss.Radius, FMath::Max(Boss.Radius, Boss.HalfHeight));
}

FName AScalebornWorldBoss::GetDefeatId(EScalebornBoss Kind)
{
	const TCHAR* const Names[] = {TEXT("Boss.Empress"), TEXT("Oath.Wreck"), TEXT("Oath.Desert"), TEXT("Boss.Vaelith"),
		TEXT("Oath.Keep"), TEXT("Oath.Cave"), TEXT("Oath.Volcano"), TEXT("Boss.Briarbreaker"), TEXT("Boss.HollowTollkeeper"),
		TEXT("Boss.AshboundMarksman"), TEXT("Boss.Ironhide"), TEXT("Boss.Tideback")};
	static_assert(UE_ARRAY_COUNT(Names) == UE_ARRAY_COUNT(BossProfiles));
	return FName(Names[static_cast<int32>(Kind)]);
}

bool AScalebornWorldBoss::Configure(EScalebornBoss InKind, FName Id, int32 InShardIndex)
{
	const FBossProfile& Boss = Profile(InKind);
	const FString Folder = FString::Printf(TEXT("/Game/Scaleborn/Bosses/%s/"), Boss.Asset);
	USkeletalMesh* BossMesh = LoadObject<USkeletalMesh>(nullptr, *(Folder + TEXT("SK_") + Boss.Asset));
	if (!BossMesh) return false;
	Clips.Reset(UE_ARRAY_COUNT(ClipNames));
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(ClipNames); ++Index)
	{
		const EAction ClipAction = static_cast<EAction>(Index);
		if ((ClipAction == EAction::Bite && InKind != EScalebornBoss::Spider)
			|| (ClipAction >= EAction::AerialRise && ClipAction <= EAction::AerialLand
				&& Sequences[static_cast<int32>(InKind)].AirHeight <= 0.f))
		{
			Clips.Add(nullptr);
			continue;
		}
		const bool bRequired = Index <= static_cast<int32>(EAction::Death);
		const FString Asset = FString::Printf(TEXT("%sA_%s_%s"), *Folder, Boss.Asset, ClipNames[Index]);
		UAnimSequence* Clip = LoadObject<UAnimSequence>(nullptr, *Asset, nullptr, bRequired ? LOAD_None : LOAD_Quiet | LOAD_NoWarn);
		const bool bMatches = Clip && Clip->GetSkeleton() == BossMesh->GetSkeleton() && Clip->GetPlayLength() > 0.f;
		if (bRequired && !bMatches) return false;
		Clips.Add(bMatches ? Clip : nullptr);
	}
	Kind = InKind;
	DefeatId = Id;
	ShardIndex = InShardIndex;
	Home = GetActorLocation();
	MaximumHealth = Health = Boss.Health;
	const FVector2D Capsule = GetCapsuleSize(Kind);
	GetCapsuleComponent()->SetCapsuleSize(Capsule.X, Capsule.Y);
	GetMesh()->SetSkeletalMeshAsset(BossMesh);
	// Scale oversized imports to the encounter capsule while retaining the authored width and silhouette.
	const double MeshHeight = BossMesh->GetImportedBounds().BoxExtent.Z * 2.0;
	const double VisualScale = FMath::Min(1.0, (Capsule.Y * 2.0 + 42.0) / FMath::Max(MeshHeight, 1.0));
	GetMesh()->SetRelativeScale3D(FVector(VisualScale));
	GetMesh()->SetRelativeLocationAndRotation(FVector(0, 0, -Capsule.Y), FRotator(0, 0, 0));
	ChargeLight->SetLightColor(Boss.Tint);
	if (auto* Warning = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Scaleborn/Bosses/M_BossWarning")))
	{
		MarkerMaterial = StrikeMarker->CreateDynamicMaterialInstance(0, Warning);
		MarkerMaterial->SetVectorParameterValue(TEXT("Tint"), WarningColor(Boss));
	}
	Play(EAction::Idle);
	ConfigureHitTargets();
	return true;
}

FName AScalebornWorldBoss::GetActiveBossClip() const
{
	UAnimSingleNodeInstance* Instance = GetMesh()->GetSingleNodeInstance();
	const UAnimationAsset* Asset = Instance ? Instance->GetCurrentAsset() : nullptr;
	return Asset ? Asset->GetFName() : NAME_None;
}

FString AScalebornWorldBoss::GetBossName() const
{
	return DisplayName.IsEmpty() ? FString(Profile(Kind).Name) : DisplayName;
}

FString AScalebornWorldBoss::GetAttackName() const
{
	if (Action == EAction::Phase) return TEXT("Enraged");
	if (Action == EAction::Stagger) return TEXT("Staggered");
	if (Action == EAction::GuardBreak) return TEXT("Guard broken");
	if (Action == EAction::Recover || Action == EAction::SignatureRecover) return TEXT("Recovering");
	if (IsSequenceRecovery(Action)) return TEXT("Recovering");
	if (IsSignature(Action)) return Signatures[static_cast<int32>(Kind)].Name;
	if (Action == EAction::Guard || Action == EAction::GuardImpact) return TEXT("Guarding");
	const FSequenceProfile& Moves = Sequences[static_cast<int32>(Kind)];
	if (Action >= EAction::ComboOpen && Action <= EAction::ComboFinish) return Moves.ComboName;
	if (Action == EAction::PhaseStrike) return Moves.PhaseName;
	if (Action >= EAction::SuperCharge && Action <= EAction::SuperFinal) return Moves.SuperName;
	if (Action == EAction::AerialRise || Action == EAction::AerialDive) return Moves.AerialName;
	if (IsStriking(Action)) return StrikeFor(Profile(Kind), Action).Name;
	return FString();
}

FText AScalebornWorldBoss::GetEncounterLine() const
{
	if (Action != EAction::Challenge && Action != EAction::Taunt && Action != EAction::PhaseThreat) return FText::GetEmpty();
	static const FText Lines[UE_ARRAY_COUNT(BossProfiles)][3] = {
		{NSLOCTEXT("Boss", "EmpressChallenge", "Kneel, rider. Even the sea bows here."),
		 NSLOCTEXT("Boss", "EmpressTaunt", "Keep running. The tide will catch you."),
		 NSLOCTEXT("Boss", "EmpressPhase", "I will drag this shore beneath the waves.")},
		{NSLOCTEXT("Boss", "ReaperChallenge", "The wreck is mine. Leave your bones with it."),
		 NSLOCTEXT("Boss", "ReaperTaunt", "Another step. My blade has patience."),
		 NSLOCTEXT("Boss", "ReaperPhase", "Now the harvest begins.")},
		{NSLOCTEXT("Boss", "PharaohChallenge", "Your heart will weigh what your words cannot."),
		 NSLOCTEXT("Boss", "PharaohTaunt", "You dance well for the condemned."),
		 NSLOCTEXT("Boss", "PharaohPhase", "The scales have spoken.")},
		{NSLOCTEXT("Boss", "VaelithChallenge", "Turn back, rider. I guard what lies beyond."),
		 NSLOCTEXT("Boss", "VaelithTaunt", "You track my hands. Watch my feet."),
		 NSLOCTEXT("Boss", "VaelithPhase", "Then face the whole of the sky.")},
		{NSLOCTEXT("Boss", "RevenantChallenge", "This keep fell once. It will not fall to you."),
		 NSLOCTEXT("Boss", "RevenantTaunt", "Spend your breath. I have no need of mine."),
		 NSLOCTEXT("Boss", "RevenantPhase", "Winter takes the walls first.")},
		{NSLOCTEXT("Boss", "SpiderChallenge", "[The spider raises its front legs and clicks.]"),
		 NSLOCTEXT("Boss", "SpiderTaunt", "[The spider taps its pincers against the stone.]"),
		 NSLOCTEXT("Boss", "SpiderPhase", "[The spider rattles its legs and hisses.]")},
		{NSLOCTEXT("Boss", "InfernalChallenge", "Come closer. Let the mountain see you burn."),
		 NSLOCTEXT("Boss", "InfernalTaunt", "Fire has longer wings than you."),
		 NSLOCTEXT("Boss", "InfernalPhase", "Feel the mountain wake.")},
		{NSLOCTEXT("Boss", "BriarbreakerChallenge", "Your road ends at my briars.")},
		{NSLOCTEXT("Boss", "TollkeeperChallenge", "One more name for the bell.")},
		{NSLOCTEXT("Boss", "MarksmanChallenge", "I counted your steps from the ridge.")},
		{NSLOCTEXT("Boss", "IronhideChallenge", "[Ironhide rakes its claws across the stone.]")},
		{NSLOCTEXT("Boss", "TidebackChallenge", "[The Tideback lifts its head and lets out a low roar.]")},
	};
	static_assert(UE_ARRAY_COUNT(Lines) == UE_ARRAY_COUNT(BossProfiles));
	return Lines[static_cast<int32>(Kind)][static_cast<int32>(Action) - static_cast<int32>(EAction::Challenge)];
}

bool AScalebornWorldBoss::HasClip(EAction Clip) const
{
	const int32 Index = static_cast<int32>(Clip);
	return Clips.IsValidIndex(Index) && Clips[Index] != nullptr;
}

void AScalebornWorldBoss::Play(EAction Next)
{
	if (Next != EAction::Idle) AmbientSmoking->Stop();
	Action = Next;
	Age = 0.f;
	UAnimSequence* Clip = Clips[static_cast<int32>(Next)];
	const bool bLoop = Next == EAction::Idle || Next == EAction::Move || Next == EAction::PursuitRun || Next == EAction::EnragedIdle;
	const bool bSpeedUp = IsStriking(Next) && !IsSignature(Next) && !SequenceStep(Next);
	const float Rate = bPhaseTwo && (bSpeedUp || Next == EAction::Move) ? 1.15f : 1.f;
	Duration = Clip->GetPlayLength() / Rate;
	GetMesh()->PlayAnimation(Clip, bLoop);
	GetMesh()->SetPlayRate(Rate);
}

bool AScalebornWorldBoss::CanSee(const ACharacter& Target) const
{
	FCollisionQueryParams Query(SCENE_QUERY_STAT(ScalebornBossVision), false, this);
	FHitResult Hit;
	return !GetWorld()->LineTraceSingleByChannel(Hit, GetActorLocation() + FVector(0,0,35), Target.GetActorLocation(),
		ECC_Visibility, Query) || Hit.GetActor() == &Target;
}

void AScalebornWorldBoss::StartStrike(ACharacter& Target, EAction StrikeAction)
{
	const FBossProfile& Boss = Profile(Kind);
	const FStrike& Strike = StrikeFor(Boss, StrikeAction);
	const FVector Facing = (Target.GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
	SetActorRotation(Facing.Rotation());
	const FVector Feet = GetActorLocation() - FVector::UpVector * GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	FVector Center = Feet + Facing * Strike.Offset;
	if (StrikeAction == EAction::Rush)
	{
		const double Distance = FVector::Dist2D(Feet, Target.GetActorLocation());
		Center = Feet + Facing * FMath::Min(Distance, static_cast<double>(Strike.Offset));
		RushDelay = 9.f;
		if (Kind == EScalebornBoss::Infernal)
		{
			WingRushBaseZ = GetActorLocation().Z;
			GetCharacterMovement()->SetMovementMode(MOVE_Flying);
		}
	}
	if (StrikeAction == EAction::Special && Boss.Mode == ESpecial::Mark)
	{
		Center = Target.GetActorLocation();
		Center.Z = Feet.Z;
	}
	StrikeRadius = Strike.Radius;
	ShowStrikeZone(Center, FVector2D(StrikeRadius, StrikeRadius));
	GetCharacterMovement()->StopMovementImmediately();
	bImpact = false;
	bStrikeConnected = false;
	if (StrikeAction == EAction::Attack || StrikeAction == EAction::Special || StrikeAction == EAction::Feint || StrikeAction == EAction::Bite) ++Strikes;
	Play(StrikeAction);
}

void AScalebornWorldBoss::ShowStrikeZone(FVector Center, const FVector2D& Extent, float Yaw)
{
	FHitResult Floor;
	const FCollisionQueryParams Query(SCENE_QUERY_STAT(ScalebornBossStrikeFloor), false, this);
	const FCollisionObjectQueryParams Static(ECC_WorldStatic);
	if (GetWorld()->LineTraceSingleByObjectType(Floor, Center + FVector(0, 0, 180), Center - FVector(0, 0, 190), Static, Query)
		&& Floor.ImpactNormal.Z > .62)
	{
		Center = Floor.ImpactPoint;
	}
	StrikeCenter = Center;
	StrikeMarker->SetWorldLocationAndRotation(Center + FVector(0, 0, 9), FRotator(0, Yaw, 0));
	StrikeMarker->SetWorldScale3D(FVector(Extent.X / 50.f, Extent.Y / 50.f, 1.f));
	StrikeMarker->SetVisibility(MarkerMaterial != nullptr);
	ChargeLight->SetIntensity(6700.f);
}

void AScalebornWorldBoss::StartSignature(const ACharacter& Target)
{
	const FVector Facing = (Target.GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
	SignatureYaw = Facing.IsNearlyZero() ? GetActorRotation().Yaw : Facing.Rotation().Yaw;
	SetActorRotation(FRotator(0, SignatureYaw, 0));
	SignatureOrigin = GetActorLocation() - FVector::UpVector * GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	SignatureCooldown = 12.f;
	SignatureBeat = 0;
	GetCharacterMovement()->StopMovementImmediately();
	ShowSignatureZone(0);
	Play(EAction::SignatureWindup);
}

void AScalebornWorldBoss::ShowSignatureZone(int32 Index)
{
	const FStrikeZone& Zone = Signatures[static_cast<int32>(Kind)].Zones[Index];
	const FVector Offset = FRotator(0, SignatureYaw, 0).RotateVector(FVector(Zone.Offset, 0));
	ShowStrikeZone(SignatureOrigin + Offset, Zone.Extent, SignatureYaw + Zone.Yaw);
}

void AScalebornWorldBoss::TickSignature(ACharacter* Target)
{
	if (Action == EAction::SignatureWindup)
	{
		if (Age >= Duration) Play(EAction::SignatureRelease);
		return;
	}

	const float Progress = Age / Duration;
	if (SignatureBeat == 1 && Progress >= .43f && Progress < .77f)
	{
		ShowSignatureZone(1);
		SecondSignatureWarningAge = Age;
		SignatureBeat = 2;
	}
	else if ((SignatureBeat == 0 && Progress >= .25f)
		|| (SignatureBeat == 2 && Progress >= .77f && Age - SecondSignatureWarningAge >= .26f))
	{
		const int32 Index = SignatureBeat / 2;
		++SignatureBeat;
		StrikeMarker->SetVisibility(false);
		ChargeLight->SetIntensity(1350.f);
		const FStrikeZone& Zone = Signatures[static_cast<int32>(Kind)].Zones[Index];
		ResolveZone(Target, Zone.Extent, SignatureYaw + Zone.Yaw, Zone.Damage * 1.2f);
	}
	if (Age >= Duration)
	{
		ClearStrike();
		AttackDelay = 1.35f;
		Play(EAction::SignatureRecover);
	}
}

void AScalebornWorldBoss::ResolveZone(ACharacter* Target, const FVector2D& Extent, float Yaw, float Damage)
{
	if (!Target || !CanSee(*Target)) return;
	const FVector Offset = FRotator(0, Yaw, 0).UnrotateVector(Target->GetActorLocation() - StrikeCenter);
	const double Radius = FMath::Square(Offset.X / Extent.X) + FMath::Square(Offset.Y / Extent.Y);
	if (Radius <= 1.0 && Offset.Z >= -70.f && Offset.Z <= 340.f)
	{
		UGameplayStatics::ApplyDamage(Target, Damage, nullptr, this, nullptr);
	}
}

bool AScalebornWorldBoss::HasFullSequence(EAction First) const
{
	for (EAction Next = First; HasClip(Next);)
	{
		const FSequenceStep* Step = SequenceStep(Next);
		if (!Step) return true;
		Next = Step->Next;
	}
	return false;
}

void AScalebornWorldBoss::StartSequence(const ACharacter& Target, EAction First)
{
	const FVector Toward = (Target.GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
	SequenceYaw = Toward.IsNearlyZero() ? GetActorRotation().Yaw : Toward.Rotation().Yaw;
	SequenceOrigin = GetActorLocation() - FVector::UpVector * GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	SetActorRotation(FRotator(0, SequenceYaw, 0));
	GetCharacterMovement()->StopMovementImmediately();
	PlaySequenceStep(First);
}

void AScalebornWorldBoss::PlaySequenceStep(EAction Next)
{
	if (Next != EAction::AerialDive) ClearStrike();
	Play(Next);
	if (Next == EAction::AerialRise) GetCharacterMovement()->SetMovementMode(MOVE_Flying);
	if (IsSequenceRecovery(Next))
	{
		AttackDelay = Duration + (Next == EAction::SuperRecover ? .54f : .24f);
		return;
	}
	const FSequenceStep* Step = SequenceStep(Next);
	bImpact = false;
	if (Step->Impact > 0.f || Next == EAction::SuperCharge)
	{
		const FSequenceProfile& Boss = Sequences[static_cast<int32>(Kind)];
		const FStrikeZone Zone = SequenceZone(Next, Boss);
		const FVector Origin = Next == EAction::AerialDive
			? AerialLanding - FVector::UpVector * GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : SequenceOrigin;
		const FVector Offset = FRotator(0, SequenceYaw, 0).RotateVector(FVector(Zone.Offset, 0));
		ShowStrikeZone(Origin + Offset, Zone.Extent, SequenceYaw + Zone.Yaw);
	}
	else
	{
		ChargeLight->SetIntensity(4800.f);
	}
}

void AScalebornWorldBoss::TickSequence(ACharacter* Target)
{
	const FSequenceStep& Step = *SequenceStep(Action);
	const bool bAirborne = Action == EAction::AerialRise || Action == EAction::AerialDive;
	if (bAirborne && (!Target || !UpdateAerial(*Target)))
	{
		PlaySequenceStep(EAction::AerialLand);
		return;
	}

	if (!bImpact && Step.Impact > 0.f && Age >= Duration * Step.Impact && Age < Duration)
	{
		bImpact = true;
		StrikeMarker->SetVisibility(false);
		ChargeLight->SetIntensity(bPhaseTwo ? 1350.f : 500.f);
		const FStrikeZone Zone = SequenceZone(Action, Sequences[static_cast<int32>(Kind)]);
		const bool bSuper = Action == EAction::SuperFirst || Action == EAction::SuperFinal;
		ResolveZone(Target, Zone.Extent, SequenceYaw + Zone.Yaw, Zone.Damage * (bPhaseTwo && !bSuper ? 1.15f : 1.f));
	}
	if (Age >= Duration) PlaySequenceStep(Step.Next);
}

bool AScalebornWorldBoss::TryStartAerial(const ACharacter& Target)
{
	const float Height = Sequences[static_cast<int32>(Kind)].AirHeight;
	const UCharacterMovementComponent* Move = GetCharacterMovement();
	if (Height <= 0.f || !Move->IsMovingOnGround() || !HasFullSequence(EAction::AerialRise)) return false;

	const auto* Capsule = GetCapsuleComponent();
	const double HalfHeight = Capsule->GetScaledCapsuleHalfHeight();
	const FVector Start = GetActorLocation();
	const FVector Toward = Target.GetActorLocation() - Start;
	const FVector End = Start + Toward.GetSafeNormal2D() * FMath::Clamp(Toward.Size2D() * .68, 300.0, 635.0);
	FHitResult Floor;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(ScalebornBossFlight), false, this);
	Query.AddIgnoredActor(&Target);
	const FCollisionObjectQueryParams Static(ECC_WorldStatic);
	if (!GetWorld()->LineTraceSingleByObjectType(Floor, End + FVector(0, 0, 100), End - FVector(0, 0, HalfHeight + 155), Static, Query)
		|| !Move->IsWalkable(Floor) || FMath::Abs(Floor.ImpactPoint.Z - (Start.Z - HalfHeight)) > 145.0)
	{
		return false;
	}
	const FVector Landing = Floor.ImpactPoint + FVector(0, 0, HalfHeight + 12);
	const FVector Apex = Start + FVector(0, 0, Height);
	const FCollisionShape Clearance = FCollisionShape::MakeCapsule(Capsule->GetScaledCapsuleRadius(), HalfHeight);
	if (GetWorld()->SweepTestByChannel(Start, Apex, FQuat::Identity, ECC_Pawn, Clearance, Query)
		|| GetWorld()->SweepTestByChannel(Apex, Landing, FQuat::Identity, ECC_Pawn, Clearance, Query))
	{
		return false;
	}

	AerialApex = Apex;
	AerialLanding = Landing;
	AerialCooldown = 17.f;
	StartSequence(Target, EAction::AerialRise);
	return true;
}

bool AScalebornWorldBoss::UpdateAerial(const ACharacter& Target)
{
	const float Progress = FMath::Clamp(Age / Duration, 0.f, 1.f);
	const bool bRising = Action == EAction::AerialRise;
	const FVector Start = bRising
		? SequenceOrigin + FVector::UpVector * GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : AerialApex;
	const FVector End = bRising ? AerialApex : AerialLanding;
	const float Travel = bRising ? FMath::SmoothStep(.32f, 1.f, Progress) : FMath::SmoothStep(.12f, .70f, Progress);
	FHitResult Hit;
	SetActorLocation(FMath::Lerp(Start, End, Travel), true, &Hit);
	// A rider who stands in the landing lane can stop the descent at contact.
	// The marked impact still resolves on its own beat.
	return !Hit.bBlockingHit || (!bRising && Hit.GetActor() == &Target && Progress >= .54f);
}

void AScalebornWorldBoss::ResolveStrike(ACharacter* Target)
{
	bImpact = true;
	StrikeMarker->SetVisibility(false);
	ChargeLight->SetIntensity(1000.f);
	if (!Target || !CanSee(*Target)) return;
	const FBossProfile& Boss = Profile(Kind);
	const FStrike& Strike = StrikeFor(Boss, Action);
	if (Action == EAction::Rush && FVector::DistSquared2D(GetActorLocation(), StrikeCenter) > FMath::Square(Strike.Radius + 130.f)) return;
	const FVector Hit = Target->GetActorLocation() - StrikeCenter;
	if (Hit.SizeSquared2D() <= FMath::Square(StrikeRadius) && Hit.Z > -70.f
		&& Hit.Z < (Action == EAction::Special || Action == EAction::Desperation ? 350.f : 265.f))
	{
		const TSubclassOf<UDamageType> DamageType = Action == EAction::Bite ? UScalebornBiteDamage::StaticClass() : UDamageType::StaticClass();
		bStrikeConnected = UGameplayStatics::ApplyDamage(Target, Strike.Damage * (bPhaseTwo ? 1.20f : 1.f), nullptr, this, DamageType) > 0.f;
	}
}

void AScalebornWorldBoss::ClearStrike()
{
	if (((Action == EAction::Rush && Kind == EScalebornBoss::Infernal)
		|| Action == EAction::AerialRise || Action == EAction::AerialDive) && GetCharacterMovement()->IsFlying())
	{
		GetCharacterMovement()->SetMovementMode(MOVE_Falling);
	}
	StrikeMarker->SetVisibility(false);
	ChargeLight->SetIntensity(bPhaseTwo ? 1350.f : 500.f);
}

bool AScalebornWorldBoss::CanStep(const FVector& Direction, double Distance) const
{
	const auto* Capsule = GetCapsuleComponent();
	const FVector Start = GetActorLocation();
	const double HalfHeight = Capsule->GetScaledCapsuleHalfHeight();
	const FVector End = Start + Direction * Distance;
	const FCollisionQueryParams Query(SCENE_QUERY_STAT(ScalebornBossFootwork), false, this);
	const FCollisionShape Clearance = FCollisionShape::MakeCapsule(Capsule->GetScaledCapsuleRadius() * .90f, HalfHeight * .92f);
	if (GetWorld()->SweepTestByChannel(Start, End, FQuat::Identity, ECC_Pawn, Clearance, Query)) return false;

	FHitResult Floor;
	return GetWorld()->LineTraceSingleByObjectType(Floor, End + FVector(0,0,38), End - FVector(0,0,HalfHeight + 75.f),
		FCollisionObjectQueryParams(ECC_WorldStatic), Query)
		&& Floor.ImpactNormal.Z >= .69 && FMath::Abs(Floor.ImpactPoint.Z - (Start.Z - HalfHeight)) <= 68.f;
}

bool AScalebornWorldBoss::TryCombatFootwork(const ACharacter& Target)
{
	const FVector Offset = Target.GetActorLocation() - GetActorLocation();
	const FBossProfile& Boss = Profile(Kind);
	const double Distance = Offset.Size2D();
	if (AttackDelay <= 0.f || FootworkDelay > 0.f || FMath::Abs(Offset.Z) > 210.f
		|| Distance > Boss.Attack.Reach * 1.37f || !GetCharacterMovement()->IsMovingOnGround() || !CanSee(Target)) return false;

	const FVector Toward = Offset.GetSafeNormal2D();
	if (Toward.IsNearlyZero()) return false;
	const double CrowdRange = Boss.Radius + FMath::Min(Target.GetCapsuleComponent()->GetScaledCapsuleRadius(), 85.f) + 83.f;
	const FVector Right = FVector::CrossProduct(FVector::UpVector, Toward);
	const EAction FirstSide = bNextStrafeLeft ? EAction::StrafeLeft : EAction::StrafeRight;
	const EAction OtherSide = bNextStrafeLeft ? EAction::StrafeRight : EAction::StrafeLeft;
	const FVector Preferred = bNextStrafeLeft ? -Right : Right;
	const auto TryStep = [&](EAction Step, const FVector& Direction)
	{
		if (!HasClip(Step) || !CanStep(Direction, Boss.Speed * .56f)) return false;
		SetActorRotation(Toward.Rotation());
		GetCharacterMovement()->StopMovementImmediately();
		StepDirection = Direction;
		FootworkDelay = bPhaseTwo ? 1.35f : 1.65f;
		Play(Step);
		return true;
	};
	if (Distance < CrowdRange)
	{
		for (float Yaw : {0.f, -28.f, 28.f, -48.f, 48.f})
		{
			if (TryStep(EAction::Backstep, (-Toward).RotateAngleAxis(Yaw, FVector::UpVector))) return true;
		}
	}
	if (TryStep(FirstSide, Preferred) || TryStep(OtherSide, -Preferred))
	{
		bNextStrafeLeft = Action == EAction::StrafeRight;
		return true;
	}
	return false;
}

void AScalebornWorldBoss::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
#if !UE_BUILD_SHIPPING
	DrawEncounterBounds();
#endif
	bool bTargetInsideArena = false;
	ON_SCOPE_EXIT
	{
		AmbientSmoking->Update(DeltaSeconds, Health > 0.f && !bRouteDormant && !bTargetInsideArena && !bEngaged && Action == EAction::Idle);
	};
	if (Health <= 0.f) return;
	APlayerController* Player = GetWorld()->GetFirstPlayerController();
	const auto* ScarlettController = Cast<AScalebornPlayerController>(Player);
	const bool bRouteBlocked = ScarlettController && !ScarlettController->IsOathRouteUnlocked(DefeatId);
	if (bRouteBlocked != bRouteDormant)
	{
		bRouteDormant = bRouteBlocked;
		SetActorHiddenInGame(bRouteBlocked);
		SetActorEnableCollision(!bRouteBlocked);
	}
	if (bRouteBlocked)
	{
		GetCharacterMovement()->StopMovementImmediately();
		ClearStrike();
		bEngaged = false;
		return;
	}
	Age += DeltaSeconds;
	AttackDelay -= DeltaSeconds;
	StaggerDelay -= DeltaSeconds;
	FootworkDelay -= DeltaSeconds;
	RushDelay -= DeltaSeconds;
	GuardDelay -= DeltaSeconds;
	SignatureCooldown -= DeltaSeconds;
	AerialCooldown -= DeltaSeconds;
	TauntCooldown -= DeltaSeconds;
	const FBossProfile& Boss = Profile(Kind);
	ACharacter* Target = Player ? Cast<ACharacter>(Player->GetPawn()) : nullptr;
	const UScalebornRiderActionComponent* Rider = Target ? Target->FindComponentByClass<UScalebornRiderActionComponent>() : nullptr;
	const UScalebornDragonActionComponent* Dragon = Target ? Target->FindComponentByClass<UScalebornDragonActionComponent>() : nullptr;
	const bool bActiveTarget = (Rider && !Rider->IsDefeated()) || (Dragon && !Dragon->IsDowned());
	const FVector ToTarget = bActiveTarget ? Target->GetActorLocation() - GetActorLocation() : FVector::ZeroVector;
	const bool bInsideArena = bActiveTarget && ToTarget.SizeSquared() < FMath::Square(Boss.Aggro)
		&& FVector::DistSquared2D(Home, Target->GetActorLocation()) < FMath::Square(Boss.Aggro * 1.20f);
	bTargetInsideArena = bInsideArena;
	if (SequenceStep(Action))
	{
		// The leash limits pursuit. A committed attack resolves against its marked area.
		TickSequence(bActiveTarget ? Target : nullptr);
		return;
	}
	if (!bInsideArena) Target = nullptr;

	if (IsSignature(Action))
	{
		TickSignature(Target);
		return;
	}
	if (Action == EAction::PivotLeft || Action == EAction::PivotRight)
	{
		const float Turn = FMath::SmoothStep(0.f, 1.f, FMath::Clamp(Age / Duration, 0.f, 1.f));
		SetActorRotation(FRotator(0, PivotStartYaw + PivotDeltaYaw * Turn, 0));
		if (Age < Duration) return;
		Play(EAction::Idle);
	}
	if (Action == EAction::PursuitStop)
	{
		if (Age < Duration) return;
		Play(EAction::Idle);
	}
	if (Action == EAction::Feint)
	{
		// The first tell retracts with no hit. The real strike gets a new visible warning.
		if (!bImpact && Age >= Duration * .46f)
		{
			bImpact = true;
			ClearStrike();
		}
		if (Age < Duration) return;
		if (Target && ToTarget.SizeSquared2D() <= FMath::Square(Boss.FeintStrike.Reach)
			&& FMath::Abs(ToTarget.Z) < 285.f && CanSee(*Target))
		{
			StartStrike(*Target, EAction::FeintStrike);
		}
		else
		{
			AttackDelay = .78f;
			Play(HasClip(EAction::Recover) ? EAction::Recover : EAction::Idle);
		}
		return;
	}

	if (IsStriking(Action))
	{
		const float Progress = Age / Duration;
		const FStrike& Strike = StrikeFor(Boss, Action);
		const bool bLeap = Action == EAction::Special && Boss.Mode == ESpecial::Leap;
		const bool bRush = Action == EAction::Rush;
		const bool bWingRush = bRush && Kind == EScalebornBoss::Infernal;
		const bool bAdvance = (bLeap || bRush) && Progress > (bRush ? .19f : .35f) && Progress < Strike.Impact;
		if (bAdvance || bWingRush)
		{
			const FVector Delta = StrikeCenter - GetActorLocation();
			const double Speed = bRush ? 1420.0 : 980.0;
			const double Advance = bAdvance ? FMath::Min(Speed * DeltaSeconds, Delta.Size2D() - 137.0) : 0.0;
			const FVector Direction = Delta.GetSafeNormal2D();
			FVector Next = GetActorLocation();
			if (Advance > 0.0 && (!bRush || bWingRush || CanStep(Direction, Advance + 28.0))) Next += Direction * Advance;
			if (bWingRush)
			{
				const double Landing = StrikeCenter.Z + GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
				const double EndZ = FMath::Clamp(Landing, WingRushBaseZ - 185.0, WingRushBaseZ + 185.0);
				const double Travel = FMath::Clamp(Progress / Strike.Impact, 0.f, 1.f);
				const double Rise = 128.0 * FMath::Sin(PI * FMath::Clamp(Progress, 0.f, 1.f));
				Next.Z = FMath::Lerp(WingRushBaseZ, EndZ, Travel) + Rise;
			}
			if (!Next.Equals(GetActorLocation())) SetActorLocation(Next, true);
		}
		if (!bImpact && Progress >= Strike.Impact) ResolveStrike(Target);
		if (Age < Duration) return;
		ClearStrike();
		if (bStrikeConnected) MissedStrikes = 0;
		else if (Target) MissedStrikes = FMath::Min(MissedStrikes + 1, 2);
		if (Action == EAction::Attack && bStrikeConnected && Target && HasClip(EAction::FollowUp)
			&& FMath::Abs(ToTarget.Z) < 230.f && ToTarget.SizeSquared2D() <= FMath::Square(Boss.FollowUp.Reach) && CanSee(*Target))
		{
			StartStrike(*Target, EAction::FollowUp);
			return;
		}
		AttackDelay = bPhaseTwo ? .45f : .78f;
		if (!bStrikeConnected && Action != EAction::Attack && HasClip(EAction::Recover))
		{
			Play(EAction::Recover);
			return;
		}
		Play(EAction::Idle);
	}
	if (IsFootwork(Action))
	{
		if (Age < Duration)
		{
			const float Progress = Age / Duration;
			if (Progress >= .09f && Progress <= .80f)
			{
				GetCharacterMovement()->MaxWalkSpeed = Boss.Speed * (Action == EAction::Backstep ? 1.04f : .87f);
				AddMovementInput(StepDirection, 1.f, true);
			}
			return;
		}
		Play(EAction::Idle);
	}
	if (Action == EAction::Guard || Action == EAction::GuardImpact)
	{
		if (Age < Duration) return;
		ClearStrike();
		if (Action == EAction::GuardImpact && Target && HasClip(EAction::Counter)
			&& ToTarget.SizeSquared2D() <= FMath::Square(Boss.Counter.Reach) && FMath::Abs(ToTarget.Z) < 230.f && CanSee(*Target))
		{
			StartStrike(*Target, EAction::Counter);
			return;
		}
		Play(EAction::Idle);
	}
	if (Action == EAction::Intro || Action == EAction::Recover || Action == EAction::SignatureRecover || Action == EAction::Phase
		|| Action == EAction::Challenge || Action == EAction::Taunt || Action == EAction::PhaseThreat || IsSequenceRecovery(Action)
		|| Action == EAction::Hit || Action == EAction::HitRear || Action == EAction::HitLeft
		|| Action == EAction::HitRight || Action == EAction::Stagger || Action == EAction::GuardBreak)
	{
		if (Age < Duration) return;
		ClearStrike();
		if (Action == EAction::Intro && Target && HasClip(EAction::Challenge) && CanSee(*Target))
		{
			Play(EAction::Challenge);
			return;
		}
		if (Action == EAction::Phase && Target && HasClip(EAction::PhaseThreat))
		{
			Play(EAction::PhaseThreat);
			return;
		}
		if ((Action == EAction::Phase || Action == EAction::PhaseThreat) && Target && HasClip(EAction::EnragedIdle))
		{
			AttackDelay = FMath::Max(AttackDelay, .57f);
			Play(EAction::EnragedIdle);
			return;
		}
		Play(EAction::Idle);
	}
	if (Action == EAction::EnragedIdle && Age < .40f && Target) return;
	bEngaged = Target && (bEngaged || CanSee(*Target));
	if (bEngaged && !bIntroduced)
	{
		bIntroduced = true;
		if (HasClip(EAction::Intro))
		{
			GetCharacterMovement()->StopMovementImmediately();
			SetActorRotation(ToTarget.GetSafeNormal2D().Rotation());
			ChargeLight->SetIntensity(3900.f);
			Play(EAction::Intro);
			return;
		}
	}
	if (Target && !bPhaseTwo && Health <= MaximumHealth * .46f)
	{
		bPhaseTwo = true;
		GetCharacterMovement()->StopMovementImmediately();
		ChargeLight->SetIntensity(5300.f);
		Play(EAction::Phase);
		return;
	}
	const double Distance = ToTarget.Size2D();
	const bool bPursuitRange = bEngaged && Strikes > 0 && Distance > Boss.Attack.Reach * 1.60f && FMath::Abs(ToTarget.Z) < 250.f;
	if (IsPursuit(Action) && !bPursuitRange && HasClip(EAction::PursuitStop))
	{
		Play(EAction::PursuitStop);
		return;
	}
	if (bEngaged && MissedStrikes >= 2 && TauntCooldown <= 0.f
		&& Distance > Boss.Attack.Reach * 1.15f && Distance < Boss.Attack.Reach * 1.67f
		&& FMath::Abs(ToTarget.Z) < 210.f && HasClip(EAction::Taunt) && CanSee(*Target))
	{
		MissedStrikes = 0;
		TauntCooldown = 14.f;
		GetCharacterMovement()->StopMovementImmediately();
		SetActorRotation(ToTarget.GetSafeNormal2D().Rotation());
		Play(EAction::Taunt);
		return;
	}

	const bool bCombatReady = bEngaged && AttackDelay <= 0.f && FMath::Abs(ToTarget.Z) < 345.f;
	// The last stand is centered on the boss. Cover still blocks damage at impact.
	if (bCombatReady && bPhaseTwo && !bUsedDesperation && Health <= MaximumHealth * .24f
		&& Distance <= Boss.Desperation.Reach && HasClip(EAction::Desperation))
	{
		bUsedDesperation = true;
		StartStrike(*Target, EAction::Desperation);
		return;
	}
	const bool bWingRush = Kind == EScalebornBoss::Infernal;
	const bool bRushRange = bEngaged && Strikes >= 2 && RushDelay <= 0.f && Distance >= 620.f
		&& Distance <= Boss.Rush.Reach && FMath::Abs(ToTarget.Z) < (bWingRush ? 310.f : 195.f) && HasClip(EAction::Rush);
	const bool bCanAttack = bCombatReady && CanSee(*Target);
	if (bCanAttack)
	{
		const float HealthFraction = Health / MaximumHealth;
		if (bPhaseTwo && !bUsedSuper && HealthFraction <= .34f && (bUsedPhaseStrike || HealthFraction <= .24f)
			&& Distance <= 690.f && HasFullSequence(EAction::SuperCharge))
		{
			bUsedSuper = true;
			StartSequence(*Target, EAction::SuperCharge);
			return;
		}
		const FSignature& Signature = Signatures[static_cast<int32>(Kind)];
		if (bPhaseTwo && Strikes >= 2 && Health > MaximumHealth * .24f && SignatureCooldown <= 0.f && Distance <= Signature.Reach
			&& HasClip(EAction::SignatureWindup) && HasClip(EAction::SignatureRelease) && HasClip(EAction::SignatureRecover))
		{
			StartSignature(*Target);
			return;
		}
		if (bPhaseTwo && !bUsedPhaseStrike && Distance <= 590.f && HasFullSequence(EAction::PhaseStrike))
		{
			bUsedPhaseStrike = true;
			StartSequence(*Target, EAction::PhaseStrike);
			return;
		}
		if (bRushRange && (bWingRush || CanStep(ToTarget.GetSafeNormal2D(), Boss.Speed * .56f)))
		{
			StartStrike(*Target, EAction::Rush);
			return;
		}
		if (Strikes >= 3 && AerialCooldown <= 0.f && Distance >= 640.f && Distance <= 875.f
			&& FMath::Abs(ToTarget.Z) < 185.f && TryStartAerial(*Target))
		{
			return;
		}
		if (Strikes >= 5 && Strikes % 3 == 2 && Distance <= Boss.Attack.Reach
			&& HasClip(EAction::Feint) && HasClip(EAction::FeintStrike))
		{
			StartStrike(*Target, EAction::Feint);
			return;
		}
		if (Strikes >= NextComboStrike && Distance <= Boss.Attack.Reach * 1.22f && HasFullSequence(EAction::ComboOpen))
		{
			NextComboStrike = Strikes + 4;
			StartSequence(*Target, EAction::ComboOpen);
			return;
		}
	}
	if (bCanAttack && Kind == EScalebornBoss::Spider && Distance <= SpiderBite.Reach && Strikes % 3 == 0 && HasClip(EAction::Bite))
	{
		StartStrike(*Target, EAction::Bite);
		return;
	}
	if (bCanAttack && Distance <= Boss.Special.Reach
		&& ((Boss.Mode == ESpecial::Mark && Distance > Boss.Attack.Reach) || Strikes % (bPhaseTwo ? 2 : 3) == 1))
	{
		StartStrike(*Target, EAction::Special);
		return;
	}
	if (bCanAttack && Distance <= Boss.Attack.Reach)
	{
		StartStrike(*Target, EAction::Attack);
		return;
	}

	// Preserve a charge lane while recovering from the last swing. Chasing during
	// that cooldown would close the gap before the rush became available.
	const EAction IdlePose = bEngaged && bPhaseTwo && HasClip(EAction::EnragedIdle) ? EAction::EnragedIdle : EAction::Idle;
	if (bRushRange && AttackDelay > 0.f)
	{
		GetCharacterMovement()->StopMovementImmediately();
		if (IsPursuit(Action) && HasClip(EAction::PursuitStop)) Play(EAction::PursuitStop);
		else if (Action != IdlePose) Play(IdlePose);
		return;
	}
	if (bEngaged && TryCombatFootwork(*Target)) return;

	const FVector Path = bEngaged ? ToTarget : Home - GetActorLocation();
	const FVector Heading = Path.GetSafeNormal2D();
	if (!Heading.IsNearlyZero())
	{
		const FRotator Desired = Heading.Rotation();
		const float YawDelta = FMath::FindDeltaAngleDegrees(GetActorRotation().Yaw, Desired.Yaw);
		const EAction Pivot = YawDelta < 0.f ? EAction::PivotLeft : EAction::PivotRight;
		if (bEngaged && Strikes > 0 && Distance > Boss.Attack.Reach && FMath::Abs(YawDelta) > 108.f
			&& HasClip(Pivot) && GetCharacterMovement()->IsMovingOnGround())
		{
			PivotStartYaw = GetActorRotation().Yaw;
			PivotDeltaYaw = YawDelta;
			GetCharacterMovement()->StopMovementImmediately();
			Play(Pivot);
			return;
		}
		SetActorRotation(FMath::RInterpConstantTo(GetActorRotation(), Desired, DeltaSeconds, 270.f));
	}
	const bool bTravel = Path.SizeSquared2D() > FMath::Square(bEngaged ? Boss.Attack.Reach * .83f : 75.f);
	EAction Next = bTravel ? EAction::Move : IdlePose;
	if (bTravel)
	{
		float Speed = Boss.Speed * (bPhaseTwo ? 1.20f : 1.f);
		if (bPursuitRange && HasClip(EAction::PursuitStart) && HasClip(EAction::PursuitRun) && HasClip(EAction::PursuitStop)
			&& GetCharacterMovement()->IsMovingOnGround())
		{
			Next = Action == EAction::PursuitRun || (Action == EAction::PursuitStart && Age >= Duration)
				? EAction::PursuitRun : EAction::PursuitStart;
			Speed *= Next == EAction::PursuitRun ? 1.62f : 1.22f;
		}
		GetCharacterMovement()->MaxWalkSpeed = Speed;
		AddMovementInput(Heading, 1.f, true);
	}
	if (Action != Next) Play(Next);
}

float AScalebornWorldBoss::TakeDamage(float Damage, const FDamageEvent& Event, AController* DamageInstigator, AActor* Causer)
{
	auto* Player = Cast<AScalebornPlayerController>(GetWorld()->GetFirstPlayerController());
	if (!Player || !Player->IsOathRouteUnlocked(DefeatId) || Health <= 0.f || Damage <= 0.f || DamageInstigator != Player) return 0.f;
	const bool bGuardBreak = Event.DamageTypeClass && Event.DamageTypeClass->IsChildOf(UScalebornGuardBreakDamage::StaticClass());
	float Taken = Super::TakeDamage(Damage, Event, DamageInstigator, Causer);
	if (Taken <= 0.f) return 0.f;
	const bool bHeavy = bGuardBreak || Taken >= 85.f;
	const FVector Source = Causer ? (Causer->GetActorLocation() - GetActorLocation()).GetSafeNormal2D() : FVector::ZeroVector;
	const double Front = FVector::DotProduct(Source, GetActorForwardVector());
	const bool bGuarding = Action == EAction::Guard || Action == EAction::GuardImpact;
	const bool bBlocked = bGuarding && !bHeavy && Front >= .57;
	if (bBlocked) Taken *= .43f;
	else if (!bGuardBreak && Kind == EScalebornBoss::Revenant && Action == EAction::Idle && Front > .5) Taken *= .64f;

	Health = FMath::Max(0.f, Health - Taken);
	bEngaged = true;
	if (!bBlocked) UScalebornFabGameplay::SpawnBlood(*this, Causer);
	if (Health <= 0.f)
	{
		FinishDefeat(*Player, Front < -.51);
		return Taken;
	}
	if (bBlocked)
	{
		if (Action == EAction::Guard && HasClip(EAction::GuardImpact)) Play(EAction::GuardImpact);
		return Taken;
	}
	if (!bGuarding && GuardDelay <= 0.f && StaggerDelay > 0.f && !bHeavy && Front >= .64
		&& Action != EAction::Phase && Action != EAction::Intro && Action != EAction::Recover
		&& Action != EAction::SignatureRecover && !IsSequenceRecovery(Action) && !IsStriking(Action)
		&& HasClip(EAction::Guard) && HasClip(EAction::GuardImpact))
	{
		ClearStrike();
		GetCharacterMovement()->StopMovementImmediately();
		GuardDelay = 7.0f;
		Play(EAction::Guard);
		AttackDelay = Duration + .32f;
		return Taken;
	}
	if ((StaggerDelay <= 0.f || (bHeavy && bGuarding)) && Action != EAction::Phase && (!IsStriking(Action) || bHeavy))
	{
		ClearStrike();
		GetCharacterMovement()->StopMovementImmediately();
		EAction Reaction = EAction::Hit;
		const double Side = FVector::DotProduct(Source, GetActorRightVector());
		if (bHeavy && bGuarding && HasClip(EAction::GuardBreak)) Reaction = EAction::GuardBreak;
		else if (bHeavy && HasClip(EAction::Stagger)) Reaction = EAction::Stagger;
		else if (Front < -.51 && HasClip(EAction::HitRear)) Reaction = EAction::HitRear;
		else if (Side < -.73 && HasClip(EAction::HitLeft)) Reaction = EAction::HitLeft;
		else if (Side > .73 && HasClip(EAction::HitRight)) Reaction = EAction::HitRight;
		Play(Reaction);
		StaggerDelay = FMath::Max(1.70f, Duration + .75f);
		AttackDelay = FMath::Max(.76f, Duration + .14f);
	}
	return Taken;
}

void AScalebornWorldBoss::FinishDefeat(AScalebornPlayerController& Player, bool bFromRear)
{
	DisableHitTargets();
	UCharacterMovementComponent* Move = GetCharacterMovement();
	const bool bAirborne = Move->IsFalling() || Move->IsFlying();
	bEngaged = false;
	ClearStrike();
	ChargeLight->SetVisibility(false);
	SetCanBeDamaged(false);
	if (bAirborne)
	{
		// Keep floor contact for the collapse after a killing blow in flight.
		GetCapsuleComponent()->SetCollisionResponseToAllChannels(ECR_Ignore);
		GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
		Move->StopMovementImmediately();
		Move->SetMovementMode(MOVE_Falling);
	}
	else
	{
		SetActorEnableCollision(false);
		Move->DisableMovement();
	}
	Play(bFromRear && HasClip(EAction::DeathForward) ? EAction::DeathForward : EAction::Death);
	if (ShardIndex != INDEX_NONE) Player.MarkOathBossDefeated(ScalebornOath::GateForShard(ShardIndex));
	else Player.MarkOptionalBossDefeated(DefeatId);
	Player.PlayBossKillCam(*this, TEXT("spine_03"));
	SetLifeSpan(9.f);
	SetActorTickEnabled(false);
}
