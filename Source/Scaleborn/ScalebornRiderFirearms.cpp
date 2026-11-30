#include "ScalebornRiderActionComponent.h"

#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/PackageName.h"
#include "ScalebornRiderAnimationComponent.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

namespace ScalebornFirearm
{
	constexpr int32 PistolCapacity = 6;
	constexpr int32 RifleCapacity = 5;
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
	OathHiltMesh = FindLoadout(TEXT("ShatteredHilt"));
	RestoredOathMesh = FindLoadout(TEXT("RestoredShatteredOath"));
	if (!RestoredOathMesh) RestoredOathMesh = FindLoadout(TEXT("ShatteredOath"));
}

bool UScalebornRiderActionComponent::HasFirearm() const
{
	return EquippedWeapon == EScalebornRiderWeapon::Pistol || EquippedWeapon == EScalebornRiderWeapon::Rifle;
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
	return EquippedWeapon == EScalebornRiderWeapon::Pistol ? PistolRounds : EquippedWeapon == EScalebornRiderWeapon::Rifle ? RifleRounds : 0;
}

void UScalebornRiderActionComponent::ResupplyFirearms()
{
	PistolRounds = ScalebornFirearm::PistolCapacity;
	RifleRounds = ScalebornFirearm::RifleCapacity;
	PistolReserve = 30;
	RifleReserve = 25;
}

FString UScalebornRiderActionComponent::GetFirearmAmmoPrompt() const
{
	if (!HasFirearm()) return FString();
	return FString::Printf(TEXT("%s   %d / %d   R Reload"), GetGameplayEquipment(), GetLoadedRounds(),
		EquippedWeapon == EScalebornRiderWeapon::Pistol ? PistolReserve : RifleReserve);
}

void UScalebornRiderActionComponent::RequestFirearmShot()
{
	if (!CanUseActions() || !IsOnFoot() || CombatAction != ECombatAction::None || FishingPhase != EScalebornFishingPhase::Idle) return;
	const bool bLoaded = GetLoadedRounds() > 0;
	const FName Clip = GetFirearmClip(bLoaded ? TEXT("Fire") : TEXT("DryFire"));
	if (BeginCombat(bLoaded ? ECombatAction::GunFire : ECombatAction::GunDryFire, Clip, false, 1.2f, true))
	{
		Rider->SetActorRotation(FRotator(0, Rider->GetController()->GetControlRotation().Yaw, 0));
	}
}

bool UScalebornRiderActionComponent::ReloadFirearm()
{
	if (!HasFirearm()) return false;
	if (!CanUseActions() || !IsOnFoot() || CombatAction != ECombatAction::None) return true;
	const bool bPistol = EquippedWeapon == EScalebornRiderWeapon::Pistol;
	const int32 Capacity = bPistol ? ScalebornFirearm::PistolCapacity : ScalebornFirearm::RifleCapacity;
	const int32 Reserve = bPistol ? PistolReserve : RifleReserve;
	if (Reserve > 0 && GetLoadedRounds() < Capacity)
	{
		BeginCombat(ECombatAction::GunReload, GetFirearmClip(TEXT("Reload")), false, 1.f, true);
	}
	return true;
}

void UScalebornRiderActionComponent::TickFirearmAction(float Progress)
{
	if (!bImpactApplied && CombatAction == ECombatAction::GunFire && Progress >= 0.08f)
	{
		bImpactApplied = true;
		FireRound();
	}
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
	}
	if (Progress >= 1.f)
	{
		CombatAction = ECombatAction::None;
		ClearCombo();
	}
}

void UScalebornRiderActionComponent::FireRound()
{
	APlayerController* Controller = Cast<APlayerController>(Rider->GetController());
	if (!Controller || !HeldWeapon || !HasFirearm() || GetLoadedRounds() <= 0) return;
	const bool bPistol = EquippedWeapon == EScalebornRiderWeapon::Pistol;
	--(bPistol ? PistolRounds : RifleRounds);

	FVector View;
	FRotator Look;
	Controller->GetPlayerViewPoint(View, Look);
	const double Reach = bPistol ? 3500.0 : 7200.0;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(ScarlettFirearm), true, Rider);
	TArray<AActor*> Attached;
	Rider->GetAttachedActors(Attached);
	Query.AddIgnoredActors(Attached);
	FHitResult AimResult;
	const FVector AimEnd = View + Look.Vector() * Reach;
	const FVector AimPoint = GetWorld()->LineTraceSingleByChannel(AimResult, View, AimEnd, ECC_Visibility, Query) ? AimResult.ImpactPoint : AimEnd;
	FHitResult Impact;
	const FBox Bounds = HeldWeapon->GetStaticMesh()->GetBoundingBox();
	const FVector Muzzle = HeldWeapon->GetComponentTransform().TransformPosition(FVector(Bounds.Max.X, 0.0, Bounds.Max.Z * 0.55));
	if (FirearmShotSound)
	{
		UGameplayStatics::PlaySoundAtLocation(Rider, FirearmShotSound, Muzzle, 0.85f, bPistol ? 1.08f : 0.84f);
	}
	const FVector Direction = (AimPoint - Muzzle).GetSafeNormal();
	if (!GetWorld()->LineTraceSingleByChannel(Impact, Muzzle, AimPoint + Direction * 6.0, ECC_Visibility, Query)) return;

	AActor* Target = Impact.GetActor();
	if (Target && (Target->IsA<APawn>() || Target->ActorHasTag(TEXT("ScalebornDamageable"))))
	{
		UGameplayStatics::ApplyPointDamage(Target, bPistol ? 28.f : 45.f, Direction, Impact, Controller, Rider, nullptr);
	}
}

void UScalebornRiderActionComponent::UpdateFirearmGrip()
{
	if (!HasFirearm() || !HeldWeapon || !Rider || !Rider->GetMesh() || !Rider->GetController()) return;
	if (CombatAction == ECombatAction::GunReload || CombatAction == ECombatAction::EquipmentDraw) return;
	const FTransform Hand = Rider->GetMesh()->GetSocketTransform(TEXT("hand_r"));
	FRotator Aim = Rider->GetController()->GetControlRotation();
	if (!bFirearmAimHeld && CombatAction != ECombatAction::GunFire && CombatAction != ECombatAction::GunDryFire)
	{
		Aim = FRotator(-22.f, Rider->GetActorRotation().Yaw, 0.f);
	}
	const FQuat Relative = Hand.GetRotation().Inverse() * Aim.Quaternion();
	HeldWeapon->SetRelativeTransform(FTransform(Relative, FVector(-6.56, -0.58, 0.13)));
}
