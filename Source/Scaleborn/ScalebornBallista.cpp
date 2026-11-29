#include "ScalebornBallista.h"

#include "Components/BoxComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "ScalebornArrow.h"
#include "ScalebornBeachSentry.h"
#include "ScalebornDragonActionComponent.h"
#include "ScalebornRiderActionComponent.h"
#include "UObject/ConstructorHelpers.h"

namespace ScalebornSiegeWeapon
{
	constexpr float BoltSpeedScale = 1.28f;
	constexpr float BoltSizeScale = 2.35f;
	constexpr float WindupDuration = 1.16f;
	constexpr float ReloadDuration = 3.6f;
	constexpr double Range = 4400.0;
	const FVector MuzzleOffset(208.0, 0.0, 8.0);
}

AScalebornBallista::AScalebornBallista()
{
	PrimaryActorTick.bCanEverTick = false;
	Tags.Add(TEXT("ScalebornDamageable"));
	Footprint = CreateDefaultSubobject<UBoxComponent>(TEXT("BallistaFootprint"));
	SetRootComponent(Footprint);
	Footprint->SetBoxExtent(FVector(65.0, 62.0, 38.0));
	Footprint->SetCollisionProfileName(TEXT("BlockAllDynamic"));
	BaseMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BallistaBase"));
	BaseMesh->SetupAttachment(Footprint);
	BaseMesh->SetRelativeLocation(FVector(0, 0, -38.0));
	BaseMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	AimPivot = CreateDefaultSubobject<USceneComponent>(TEXT("BallistaAimPivot"));
	AimPivot->SetupAttachment(BaseMesh);
	AimPivot->SetRelativeLocation(FVector(0, 0, 79.2));
	LauncherMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BallistaLauncher"));
	LauncherMesh->SetupAttachment(AimPivot);
	LauncherMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	WarningLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("BallistaWarning"));
	WarningLight->SetupAttachment(AimPivot);
	WarningLight->SetRelativeLocation(FVector(104, 0, 25));
	WarningLight->SetLightColor(FLinearColor(1.f, .24f, .055f));
	WarningLight->SetAttenuationRadius(355.f);
	WarningLight->SetVisibility(false);

	static ConstructorHelpers::FObjectFinderOptional<UStaticMesh> Base(TEXT("/Game/Scaleborn/Rider/Weapons/Loadouts/BallistaBase/SM_BallistaBase"));
	static ConstructorHelpers::FObjectFinderOptional<UStaticMesh> Launcher(TEXT("/Game/Scaleborn/Rider/Weapons/Loadouts/BallistaLauncher/SM_BallistaLauncher"));
	static ConstructorHelpers::FObjectFinderOptional<UStaticMesh> Bolt(TEXT("/Game/Scaleborn/Rider/Weapons/WoodArrow/historic_medieval_weapon_arrow_wood_03_xjsjfcp_high/StaticMeshes/SM_WoodArrow"));
	BaseMesh->SetStaticMesh(Base.Get());
	LauncherMesh->SetStaticMesh(Launcher.Get());
	BoltMesh = Bolt.Get();
}

bool AScalebornBallista::HasValidMeshes() const
{
	return BaseMesh->GetStaticMesh() && LauncherMesh->GetStaticMesh() && BoltMesh;
}

void AScalebornBallista::SetGunner(AScalebornBeachSentry* NewGunner)
{
	if (Gunner == NewGunner) return;
	Gunner = NewGunner;
	ResetAim();
}

FRotator AScalebornBallista::GetLauncherFacing() const
{
	return AimPivot->GetComponentRotation();
}

FVector AScalebornBallista::GetMuzzle() const
{
	return AimPivot->GetComponentTransform().TransformPosition(ScalebornSiegeWeapon::MuzzleOffset);
}

void AScalebornBallista::ResetAim()
{
	TrackedTarget.Reset();
	Windup = 0.f;
	WarningLight->SetVisibility(false);
}

bool AScalebornBallista::UpdateAim(ACharacter* Target, float DeltaTime)
{
	using namespace ScalebornSiegeWeapon;
	Cooldown = FMath::Max(0.f, Cooldown - DeltaTime);
	const auto* Rider = Target ? Target->FindComponentByClass<UScalebornRiderActionComponent>() : nullptr;
	const auto* Dragon = Target ? Target->FindComponentByClass<UScalebornDragonActionComponent>() : nullptr;
	if (!IsOperational() || !Gunner.IsValid() || !Target || (!Rider && !Dragon)
		|| (Rider && Rider->IsDefeated()) || (Dragon && Dragon->IsDowned()) || Cooldown > 0.f)
	{
		ResetAim();
		return false;
	}
	FVector Aim = Target->GetActorLocation() + FVector::UpVector * (Dragon ? 40.0 : 20.0);
	const FVector From = GetMuzzle();
	const FVector Line = Aim - From;
	if (Line.SizeSquared() > FMath::Square(Range) || Line.SizeSquared() < FMath::Square(270.0))
	{
		ResetAim();
		return false;
	}
	const double Travel = Line.Size() / (AScalebornArrow::Speed * BoltSpeedScale);
	Aim += Target->GetVelocity() * FMath::Min(Travel * .72, .24);
	Aim.Z -= .5 * GetWorld()->GetGravityZ() * AScalebornArrow::GravityScale * FMath::Square(Travel);
	const FVector ShotDirection = (Aim - From).GetSafeNormal();
	const FRotator Direction = ShotDirection.Rotation();
	const float Yaw = FMath::FindDeltaAngleDegrees(GetActorRotation().Yaw, Direction.Yaw);
	const float Pitch = Direction.Pitch;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(BallistaSight), false, this);
	Query.AddIgnoredActor(Gunner.Get());
	FHitResult Hit;
	const FVector Sight = Target->GetActorLocation() + FVector::UpVector * (Dragon ? 40.0 : 20.0);
	if (FMath::Abs(Yaw) > 79.f || Pitch < -19.f || Pitch > 48.f
		|| (GetWorld()->LineTraceSingleByChannel(Hit, From, Sight, ECC_Visibility, Query) && Hit.GetActor() != Target))
	{
		ResetAim();
		return false;
	}
	AimPivot->SetRelativeRotation(FMath::RInterpConstantTo(AimPivot->GetRelativeRotation(), FRotator(Pitch, Yaw, 0.f), DeltaTime, 78.f));
	if (TrackedTarget != Target)
	{
		TrackedTarget = Target;
		Windup = 0.f;
	}
	Windup += DeltaTime;
	WarningLight->SetVisibility(true);
	WarningLight->SetIntensity(900.f + 3900.f * FMath::Clamp(Windup / WindupDuration, 0.f, 1.f));
	if (Windup >= WindupDuration && FVector::DotProduct(AimPivot->GetForwardVector(), ShotDirection) > .99)
	{
		LaunchBolt(ShotDirection);
		Cooldown = ReloadDuration;
		ResetAim();
	}
	return true;
}

void AScalebornBallista::LaunchBolt(const FVector& Direction)
{
	using namespace ScalebornSiegeWeapon;
	FActorSpawnParameters Spawn;
	Spawn.Owner = this;
	Spawn.Instigator = Gunner.Get();
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	const FVector Origin = GetMuzzle() + Direction * 12.f;
	if (AScalebornArrow* Bolt = GetWorld()->SpawnActor<AScalebornArrow>(Origin, Direction.Rotation(), Spawn))
	{
		Bolt->Tags.Add(TEXT("ScalebornBallistaBolt"));
		Bolt->Launch(BoltMesh, Direction, Gunner.Get(), 108.f, BoltSpeedScale, BoltSizeScale);
		for (TActorIterator<AScalebornBeachSentry> Ally(GetWorld()); Ally; ++Ally) Bolt->IgnoreActor(*Ally);
		++ShotsFired;
	}
}

float AScalebornBallista::TakeDamage(float Damage, const FDamageEvent& DamageEvent, AController* DamageInstigator, AActor* Causer)
{
	const float Taken = Super::TakeDamage(Damage, DamageEvent, DamageInstigator, Causer);
	if (IsOperational() && Taken > 0.f)
	{
		Health = FMath::Max(Health - Taken, 0.f);
		if (Health <= 0.f)
		{
			SetCanBeDamaged(false);
			SetGunner(nullptr);
			AimPivot->SetRelativeRotation(FRotator(-19.f, AimPivot->GetRelativeRotation().Yaw, 12.f));
		}
	}
	return Taken;
}
