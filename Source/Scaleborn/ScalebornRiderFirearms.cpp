#include "ScalebornRiderActionComponent.h"
#include "ScalebornPlayerSnapshot.h"
#include "ScalebornFabGameplay.h"

#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/PackageName.h"
#include "ScalebornRiderAnimationComponent.h"
#include "ScalebornPlayerController.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

namespace ScalebornFirearm
{
	constexpr int32 PistolCapacity = 6;
	constexpr int32 RifleCapacity = 5;
	constexpr uint8 RightPistol = 1;
	constexpr uint8 LeftPistol = 2;
	constexpr uint8 BothPistols = RightPistol | LeftPistol;

	const TCHAR* HandSuffix(uint8 Hands)
	{
		return Hands == BothPistols ? TEXT("Both") : Hands == RightPistol ? TEXT("Right") : TEXT("Left");
	}
	const TCHAR* const LocomotionSuffixes[] = {TEXT("Fwd"), TEXT("Fwd_Right"), TEXT("Right"), TEXT("Bwd_Right"),
		TEXT("Bwd"), TEXT("Bwd_Left"), TEXT("Left"), TEXT("Fwd_Left")};
	const TCHAR* const GaspDirections[] = {TEXT("Forward"), TEXT("ForwardRight"), TEXT("Right"), TEXT("BackRight"),
		TEXT("Back"), TEXT("BackLeft"), TEXT("Left"), TEXT("ForwardLeft")};
}

void UScalebornRiderActionComponent::LoadAdditionalLoadoutMeshes()
{
	const auto FindLoadout = [](const TCHAR* Name)
	{
		const FString Path = FString::Printf(TEXT("/Game/Scaleborn/Rider/Weapons/Loadouts/%s/SM_%s"), Name, Name);
		return ConstructorHelpers::FObjectFinderOptional<UStaticMesh>(*Path).Get();
	};
	PistolMesh = FindLoadout(TEXT("HandCannon"));
	RifleMesh = FindLoadout(TEXT("LeverRifle"));
	static ConstructorHelpers::FObjectFinderOptional<USoundBase> Shot(
		TEXT("/Game/PIrateIsland/Demo/FPWeapon/Audio/FirstPersonTemplateWeaponFire02"));
	FirearmShotSound = Shot.Get();
	const auto AddModels = [&](TArray<TObjectPtr<UStaticMesh>>& Models, const std::initializer_list<const TCHAR*>& Names)
	{
		for (const TCHAR* Name : Names)
		{
			if (UStaticMesh* Mesh = FindLoadout(Name)) Models.Add(Mesh);
		}
	};
	AddModels(LongswordMeshes, {TEXT("Excalibur"), TEXT("CosmicSword"), TEXT("Rosethorn"), TEXT("SapphireKatana"),
		TEXT("ObsidianFang"), TEXT("KageRyu")});
	AddModels(GreatswordMeshes, {TEXT("AshenOath"), TEXT("Blackthorn"), TEXT("CursedGreatsword"), TEXT("VioletShadow")});
	AddModels(ShieldMeshes, {TEXT("KrakenShield"), TEXT("KnightShield"), TEXT("RoyalShield"), TEXT("EclipseShield")});
	AddModels(AxeMeshes, {TEXT("RoyalGuardGoldenAxe")});
	AddModels(ShurikenMeshes, {TEXT("LeafShuriken"), TEXT("SerratedShuriken")});
	ChainLinkMesh = FindLoadout(TEXT("ScarlettChainLink"));
	if (FPackageName::DoesPackageExist(TEXT("/Game/Scaleborn/Rider/Weapons/Loadouts/ChainKnife/SM_ChainKnife")))
	{
		ChainKnifeMesh = FindLoadout(TEXT("ChainKnife"));
	}
	AddModels(KnifeModels, {TEXT("CurvedDagger")});
	if (KnifeMesh) KnifeModels.Add(KnifeMesh);
	AddModels(HammerModels, {TEXT("RuinbreakerHammer"), TEXT("ForgedDiscMaul")});
	if (HammerMesh) HammerModels.Add(HammerMesh);
	if (PolearmMeshes.Num() > 2) LastStaffIndex = PolearmMeshes.Num();
	AddModels(PolearmMeshes, {TEXT("Arcanexus"), TEXT("Staff_Basic_Wooden_Staff"), TEXT("Staff_Battlemage_Alloy_Staff"),
		TEXT("Staff_Bone_Relic_Staff"), TEXT("Staff_Crystalline_Conduit_Staff"), TEXT("Staff_Forgotten_Relic_Staff"),
		TEXT("Staff_Goblin_Tinker_Staff"), TEXT("Staff_Gravehold"), TEXT("Staff_Hushfall"), TEXT("Staff_Iron_Reinforced_Staff"),
		TEXT("Staff_Lunar_Wizard_Staff"), TEXT("Staff_Nature_Channeling_Staff"), TEXT("Staff_Reinforced_Arcane_Spine_Staff"),
		TEXT("Staff_Reinforced_Battle_Staff"), TEXT("Staff_Small_Crystal_Tip_Staff"), TEXT("Staff_Stillwinter"),
		TEXT("Staff_Thornbound_Root_Staff"), TEXT("Staff_Twisted_Ironwood_Staff"), TEXT("Staff_Twisted_Root_Staff"),
		TEXT("Staff_Undead_Husk_Staff"), TEXT("Staff_Winged_Golden_Staff"), TEXT("Staff_Wing_Spiral_Staff")});
	if (!PolearmMeshes.IsValidIndex(LastStaffIndex)) LastStaffIndex = 2;
	RestoredOathMesh = FindLoadout(TEXT("RestoredShatteredOath"));
	if (!RestoredOathMesh) RestoredOathMesh = FindLoadout(TEXT("ShatteredOath"));
}

bool UScalebornRiderActionComponent::HasFirearm() const
{
	return EquippedWeapon == EScalebornRiderWeapon::Pistol || EquippedWeapon == EScalebornRiderWeapon::Rifle
		|| EquippedWeapon == EScalebornRiderWeapon::DualPistols;
}

FName UScalebornRiderActionComponent::GetFirearmClip(const TCHAR* Action) const
{
	const TCHAR* Name = GetGameplayEquipment();
	const FName Clip(FString::Printf(TEXT("Mannequin/%s/MM_%s_%s"), Name, Name, Action));
	return ResolveGameplayAnimation(Clip);
}

FName UScalebornRiderActionComponent::GetFirearmGait(int32 Octant, bool bMoving, bool bRunning, bool bCrouched) const
{
	using namespace ScalebornFirearm;
	const TCHAR* Name = GetGameplayEquipment();
	const FName Aim(FString::Printf(TEXT("Mannequin/%s/MF_%s_Idle_ADS"), Name, Name));
	const TCHAR* Gait = bRunning ? TEXT("Jog") : TEXT("Walk");
	FName Default = bMoving ? FName(FString::Printf(TEXT("Mannequin/%s/%s/MF_%s_%s_%s"), Name, Gait, Name, Gait, LocomotionSuffixes[Octant])) : Aim;
	if (!bFirearmAimHeld)
	{
		const TCHAR* Neutral = bCrouched ? TEXT("Crouch") : bMoving ? bRunning ? TEXT("Run") : TEXT("Walk") : TEXT("Idle");
		const FName Gasp = bMoving ? FName(FString::Printf(TEXT("Weapons/%s/%s%s"), Name, Neutral, GaspDirections[Octant]))
			: FName(FString::Printf(TEXT("Weapons/%s/%s"), Name, bCrouched ? TEXT("CrouchIdle") : TEXT("Idle")));
		if (Animation->GetClipLength(Gasp) > 0.f) return Gasp;
	}
	return Default;
}

int32 UScalebornRiderActionComponent::GetLoadedRounds() const
{
	return EquippedWeapon == EScalebornRiderWeapon::Rifle ? RifleRounds : HasFirearm() ? PistolRounds : 0;
}

void UScalebornRiderActionComponent::ResupplyFirearms()
{
	PistolRounds = ScalebornFirearm::PistolCapacity;
	OffHandRounds = ScalebornFirearm::PistolCapacity;
	bUseLeftPistol = false;
	RifleRounds = ScalebornFirearm::RifleCapacity;
	PistolReserve = 30;
	RifleReserve = 25;
}

void UScalebornRiderActionComponent::CaptureFirearms(FScalebornFirearmSnapshot& Out) const
{
	Out.RightHand = PistolRounds;
	Out.LeftHand = OffHandRounds;
	Out.Rifle = RifleRounds;
	Out.PistolReserve = PistolReserve;
	Out.RifleReserve = RifleReserve;
	Out.bNextShotLeft = bUseLeftPistol;
}

void UScalebornRiderActionComponent::RestoreFirearms(const FScalebornFirearmSnapshot& Saved)
{
	PistolRounds = FMath::Clamp(Saved.RightHand, 0, ScalebornFirearm::PistolCapacity);
	OffHandRounds = FMath::Clamp(Saved.LeftHand, 0, ScalebornFirearm::PistolCapacity);
	RifleRounds = FMath::Clamp(Saved.Rifle, 0, ScalebornFirearm::RifleCapacity);
	PistolReserve = FMath::Clamp(Saved.PistolReserve, 0, 30);
	RifleReserve = FMath::Clamp(Saved.RifleReserve, 0, 25);
	bUseLeftPistol = Saved.bNextShotLeft;
	PendingPistolHands = 0;
	QueuedPistolVolley.Reset();
}

FString UScalebornRiderActionComponent::GetFirearmAmmoPrompt() const
{
	if (!HasFirearm()) return FString();
	if (EquippedWeapon == EScalebornRiderWeapon::DualPistols)
	{
		return FString::Printf(TEXT("Twin handguns   Right %d/%d  Left %d/%d   Reserve %d   R Reload   Alt Volley"),
			PistolRounds, ScalebornFirearm::PistolCapacity, OffHandRounds, ScalebornFirearm::PistolCapacity, PistolReserve);
	}
	return FString::Printf(TEXT("%s   %d / %d   R Reload"), GetGameplayEquipment(), GetLoadedRounds(),
		EquippedWeapon == EScalebornRiderWeapon::Pistol ? PistolReserve : RifleReserve);
}

void UScalebornRiderActionComponent::RequestFirearmShot(bool bVolley)
{
	using namespace ScalebornFirearm;
	if (!CanUseActions() || (!IsOnFoot() && !CanUseSaddleEquipment()) || FishingPhase != EScalebornFishingPhase::Idle) return;
	if (EquippedWeapon == EScalebornRiderWeapon::DualPistols)
	{
		if (CombatAction == ECombatAction::GunFire)
		{
			QueuedPistolVolley = bVolley;
			return;
		}
		if (CombatAction != ECombatAction::None) return;
		const uint8 Loaded = (PistolRounds > 0 ? RightPistol : 0) | (OffHandRounds > 0 ? LeftPistol : 0);
		const uint8 Preferred = bUseLeftPistol ? LeftPistol : RightPistol;
		const uint8 Hands = (bVolley && Loaded == BothPistols) ? BothPistols
			: (!Loaded || (Loaded & Preferred)) ? Preferred : Loaded;
		const TCHAR* Posture = bSneakHeld ? (bFirearmAimHeld ? TEXT("CrouchAim") : TEXT("Crouch"))
			: bFirearmAimHeld ? TEXT("Aim") : TEXT("");
		const FName Default = GetDualWieldClip(*FString::Printf(TEXT("%s%s%s"), Loaded ? TEXT("Fire") : TEXT("Dry"), HandSuffix(Hands), Posture));
		const FVector AimForward = FRotator(0.f, GetRiderCombatController()->GetControlRotation().Yaw, 0.f).Vector();
		const bool bAdvancing = Hands == BothPistols && !bSneakHeld && FVector::DotProduct(Rider->GetVelocity(), AimForward) > 105.f;
		const FName Clip = bAdvancing ? PreferRiderClip(GetDualWieldClip(TEXT("FireAdvance")), Default) : Default;
		if (BeginCombat(Loaded ? ECombatAction::GunFire : ECombatAction::GunDryFire, Clip, false, 1.f, true))
		{
			PendingPistolHands = Loaded ? Hands : 0;
			if (IsOnFoot()) Rider->SetActorRotation(AimForward.Rotation());
			if (Clip != Default) Rider->GetCharacterMovement()->StopMovementImmediately();
		}
		return;
	}
	if (CombatAction != ECombatAction::None) return;
	const bool bLoaded = GetLoadedRounds() > 0;
	const FName Clip = GetFirearmClip(bLoaded ? TEXT("Fire") : TEXT("DryFire"));
	if (BeginCombat(bLoaded ? ECombatAction::GunFire : ECombatAction::GunDryFire, Clip, false, 1.2f, true))
	{
		if (IsOnFoot()) Rider->SetActorRotation(FRotator(0, Rider->GetControlRotation().Yaw, 0));
	}
}

bool UScalebornRiderActionComponent::ReloadFirearm()
{
	if (!HasFirearm()) return false;
	if (!CanUseActions() || (!IsOnFoot() && !CanUseSaddleEquipment()) || CombatAction != ECombatAction::None) return true;
	using namespace ScalebornFirearm;
	if (EquippedWeapon == EScalebornRiderWeapon::DualPistols)
	{
		const uint8 Hands = (PistolRounds < PistolCapacity ? RightPistol : 0) | (OffHandRounds < PistolCapacity ? LeftPistol : 0);
		if (Hands != 0 && PistolReserve > 0 && BeginCombat(ECombatAction::GunReload,
			GetDualWieldClip(*FString::Printf(TEXT("Reload%s%s"), HandSuffix(Hands), bSneakHeld ? TEXT("Crouch") : TEXT(""))),
			false, 1.f, true))
		{
			PendingPistolHands = Hands;
			bImpactApplied = Hands == BothPistols;
		}
		return true;
	}
	const bool bPistol = EquippedWeapon == EScalebornRiderWeapon::Pistol;
	const int32 Capacity = bPistol ? ScalebornFirearm::PistolCapacity : ScalebornFirearm::RifleCapacity;
	const int32 Reserve = bPistol ? PistolReserve : RifleReserve;
	if (Reserve > 0 && GetLoadedRounds() < Capacity)
	{
		BeginCombat(ECombatAction::GunReload, GetFirearmClip(TEXT("Reload")), false, 1.f, true);
	}
	return true;
}

void UScalebornRiderActionComponent::TickDualPistolAction(float Progress, float DeltaTime)
{
	using namespace ScalebornFirearm;
	const bool bAdvancing = ActionClip == GetDualWieldClip(TEXT("FireAdvance"));
	if (bAdvancing)
	{
		const float Previous = (Elapsed - DeltaTime) / FMath::Max(PhaseLength, .01f);
		const float Distance = 90.f * (FMath::SmoothStep(.02f, .96f, Progress) - FMath::SmoothStep(.02f, .96f, Previous));
		Rider->AddActorWorldOffset(Rider->GetActorForwardVector() * Distance, true);
	}
	if (CombatAction == ECombatAction::GunFire && PendingPistolHands != 0 && Progress >= (bAdvancing ? .43f : .24f))
	{
		UpdateFirearmGrip();
		const uint8 Firing = PendingPistolHands;
		PendingPistolHands = 0;
		if (Firing & RightPistol) FireRound();
		if (Firing & LeftPistol) FireRound(true);
		if (Firing != BothPistols) bUseLeftPistol = Firing == RightPistol;
	}
	if (CombatAction == ECombatAction::GunReload)
	{
		for (uint8 Hand : {RightPistol, LeftPistol})
		{
			const bool bLeft = Hand == LeftPistol;
			const float Ready = bLeft ? (bImpactApplied ? .78f : .55f) : .54f;
			if (!(PendingPistolHands & Hand) || Progress < Ready) continue;
			int32& Loaded = bLeft ? OffHandRounds : PistolRounds;
			const int32 Transfer = FMath::Min(PistolCapacity - Loaded, PistolReserve);
			Loaded += Transfer;
			PistolReserve -= Transfer;
			PendingPistolHands &= ~Hand;
			if (Transfer > 0)
				if (auto* Player = Cast<AScalebornPlayerController>(GetRiderCombatController())) Player->MarkPlayerResourcesChanged();
		}
	}
	if (Progress >= 1.f)
	{
		const TOptional<bool> FollowUp = QueuedPistolVolley;
		CombatAction = ECombatAction::None;
		ClearCombo();
		if (FollowUp.IsSet()) RequestFirearmShot(FollowUp.GetValue());
	}
}

void UScalebornRiderActionComponent::TickFirearmAction(float Progress, float DeltaTime)
{
	if (EquippedWeapon == EScalebornRiderWeapon::DualPistols)
	{
		TickDualPistolAction(Progress, DeltaTime);
		return;
	}
	if (!bImpactApplied && CombatAction == ECombatAction::GunFire && Progress >= 0.08f)
	{
		bImpactApplied = true;
		FireRound();
	}
	if (CombatAction == ECombatAction::GunFire && bImpactApplied && Progress >= .62f && UsePendingQuickSwap()) return;
	if (!bImpactApplied && CombatAction == ECombatAction::GunReload && Progress >= 0.78f)
	{
		bImpactApplied = true;
		const bool bPistol = EquippedWeapon == EScalebornRiderWeapon::Pistol;
		int32& Loaded = bPistol ? PistolRounds : RifleRounds;
		int32& Reserve = bPistol ? PistolReserve : RifleReserve;
		const int32 Capacity = bPistol ? ScalebornFirearm::PistolCapacity : ScalebornFirearm::RifleCapacity;
		const int32 Transfer = FMath::Min(Capacity - Loaded, Reserve);
		Loaded += Transfer;
		Reserve -= Transfer;
		if (Transfer > 0)
			if (auto* Player = Cast<AScalebornPlayerController>(GetRiderCombatController())) Player->MarkPlayerResourcesChanged();
	}
	if (Progress >= 1.f)
	{
		CombatAction = ECombatAction::None;
		ClearCombo();
	}
}

void UScalebornRiderActionComponent::FireRound(bool bLeft)
{
	APlayerController* Controller = GetRiderCombatController();
	const UStaticMeshComponent* Weapon = bLeft ? OffHandWeapon.Get() : HeldWeapon.Get();
	const bool bPistol = EquippedWeapon != EScalebornRiderWeapon::Rifle;
	int32& Rounds = bLeft ? OffHandRounds : bPistol ? PistolRounds : RifleRounds;
	if (!Controller || !Weapon || !Weapon->GetStaticMesh() || !HasFirearm() || Rounds <= 0) return;
	--Rounds;
	if (auto* Player = Cast<AScalebornPlayerController>(Controller)) Player->MarkPlayerResourcesChanged();

	FVector View;
	FRotator Look;
	Controller->GetPlayerViewPoint(View, Look);
	const double Reach = bPistol ? 3500.0 : 7200.0;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(ScarlettFirearm), true, Rider);
	TArray<AActor*> Attached;
	Rider->GetAttachedActors(Attached);
	Query.AddIgnoredActors(Attached);
	if (AActor* Mount = Rider->GetAttachParentActor()) Query.AddIgnoredActor(Mount);
	FHitResult AimResult;
	const FVector AimEnd = View + Look.Vector() * Reach;
	const FVector AimPoint = GetWorld()->LineTraceSingleByChannel(AimResult, View, AimEnd, ECC_Visibility, Query) ? AimResult.ImpactPoint : AimEnd;
	FHitResult Impact;
	const FBox Bounds = Weapon->GetStaticMesh()->GetBoundingBox();
	const FVector Muzzle = Weapon->GetComponentTransform().TransformPosition(FVector(Bounds.Max.X, 0.0, Bounds.Max.Z * 0.55));
	if (FirearmShotSound)
	{
		UGameplayStatics::PlaySoundAtLocation(Rider, FirearmShotSound, Muzzle, 0.85f, bPistol ? 1.08f : 0.84f);
	}
	const FVector Direction = (AimPoint - Muzzle).GetSafeNormal();
	if (!GetWorld()->LineTraceSingleByChannel(Impact, Muzzle, AimPoint + Direction * 6.0, ECC_Visibility, Query)) return;

	AActor* Target = Impact.GetActor();
	if (Target && (Target->IsA<APawn>() || Target->ActorHasTag(TEXT("ScalebornDamageable"))))
	{
		const float Damage = UScalebornFabGameplay::ScaleRiderDamage(Controller, EScalebornRiderDamage::Ranged, bPistol ? 28.f : 45.f);
		UGameplayStatics::ApplyPointDamage(Target, Damage, Direction, Impact, Controller, Rider, nullptr);
	}
}

void UScalebornRiderActionComponent::UpdateFirearmGrip()
{
	const auto* Controller = GetRiderCombatController();
	if (!HasFirearm() || !HeldWeapon || !Rider || !Rider->GetMesh() || !Controller) return;
	if (EquippedWeapon == EScalebornRiderWeapon::DualPistols)
	{
		using namespace ScalebornFirearm;
		// These offsets match the authored wrist bases in build_dual_wield.py.
		const FQuat GunFacing(FRotator(0.f, 90.f, 0.f));
		const FQuat RightWrist(-.085560, -.171019, .564604, -.802904);
		const FQuat LeftWrist(.802901, .564616, .171004, -.085534);
		for (uint8 Side : {RightPistol, LeftPistol})
		{
			const bool bLeft = Side == LeftPistol;
			UStaticMeshComponent* Weapon = bLeft ? OffHandWeapon.Get() : HeldWeapon.Get();
			if (!Weapon) continue;
			const FTransform Hand = Rider->GetMesh()->GetSocketTransform(bLeft ? TEXT("hand_l") : TEXT("hand_r"));
			FRotator Aim = Controller->GetControlRotation();
			const bool bFiring = CombatAction == ECombatAction::GunFire && (PendingPistolHands & Side);
			FQuat Rotation = (bLeft ? LeftWrist : RightWrist).Inverse() * GunFacing;
			if (bFiring || (bFirearmAimHeld && CombatAction == ECombatAction::None))
			{
				Rotation = Hand.GetRotation().Inverse() * Aim.Quaternion();
			}
			Weapon->SetRelativeTransform(FTransform(Rotation, bLeft ? FVector(6.56, .58, -.13) : FVector(-6.56, -.58, .13)));
		}
		return;
	}
	if (CombatAction == ECombatAction::GunReload || CombatAction == ECombatAction::EquipmentDraw) return;
	const FTransform Hand = Rider->GetMesh()->GetSocketTransform(TEXT("hand_r"));
	FRotator Aim = Controller->GetControlRotation();
	if (!bFirearmAimHeld && CombatAction != ECombatAction::GunFire && CombatAction != ECombatAction::GunDryFire)
	{
		Aim = FRotator(-22.f, Rider->GetActorRotation().Yaw, 0.f);
	}
	const FQuat Relative = Hand.GetRotation().Inverse() * Aim.Quaternion();
	HeldWeapon->SetRelativeTransform(FTransform(Relative, FVector(-6.56, -0.58, 0.13)));
}
