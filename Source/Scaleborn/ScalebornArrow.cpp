#include "ScalebornArrow.h"

#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/DamageType.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "ScalebornCollision.h"
#include "ScalebornWorldBoss.h"

AScalebornArrow::AScalebornArrow()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	InitialLifeSpan = 8.f;
	Collision = CreateDefaultSubobject<USphereComponent>(TEXT("ArrowTip"));
	Collision->InitSphereRadius(2.f);
	Collision->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Collision->SetCollisionResponseToAllChannels(ECR_Ignore);
	for (const ECollisionChannel Channel : {ECC_WorldStatic, ECC_WorldDynamic, ECC_Pawn, ECC_PhysicsBody})
	{
		Collision->SetCollisionResponseToChannel(Channel, ECR_Block);
	}
	SetRootComponent(Collision);
	ArrowMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ArrowMesh"));
	ArrowMesh->SetupAttachment(Collision);
	ArrowMesh->SetRelativeLocation(FVector(-HalfLength, 0.f, -MeshHeight));
	ArrowMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Movement = CreateDefaultSubobject<UProjectileMovementComponent>(TEXT("ArrowFlight"));
	Movement->SetUpdatedComponent(Collision);
	Movement->ProjectileGravityScale = GravityScale;
	Movement->bRotationFollowsVelocity = true;
	Movement->OnProjectileStop.AddDynamic(this, &AScalebornArrow::OnArrowStopped);
}

void AScalebornArrow::Launch(UStaticMesh* Model, const FVector& Direction, AActor* Mount, float InDamage, float SpeedScale, float SizeScale)
{
	Damage = InDamage;
	if (AScalebornWorldBoss::IsSkeletalHitTargetPilotEnabled())
		Collision->SetCollisionObjectType(ScalebornCollision::Projectile);
	Collision->IgnoreActorWhenMoving(GetOwner(), true);
	if (Mount)
	{
		Collision->IgnoreActorWhenMoving(Mount, true);
	}
	ArrowMesh->SetStaticMesh(Model);
	Collision->SetSphereRadius(2.f * SizeScale);
	ArrowMesh->SetRelativeScale3D(FVector(SizeScale));
	ArrowMesh->SetRelativeLocation(FVector(-HalfLength * SizeScale, 0.f, -MeshHeight * SizeScale));
	Movement->Velocity = Direction * (Speed * SpeedScale);
}

void AScalebornArrow::LaunchShuriken(UStaticMesh* Model, const FVector& Direction)
{
	Launch(Model, Direction, nullptr, 20.f, .65f);
	bSpinning = true;
	Tags.Add(TEXT("ScalebornShuriken"));
	ArrowMesh->SetRelativeLocation(FVector::ZeroVector);
	Collision->SetSphereRadius(8.f);
	Movement->ProjectileGravityScale = .15f;
	SetLifeSpan(2.4f);
	SetActorTickEnabled(true);
}

void AScalebornArrow::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	ArrowMesh->AddLocalRotation(FRotator(0.f, DeltaTime * 2100.f, 0.f));
}

void AScalebornArrow::OnArrowStopped(const FHitResult& Hit)
{
	Collision->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	AActor* Target = Hit.GetActor();
	const auto* Boss = Cast<AScalebornWorldBoss>(Target);
	if (Target && Target->CanBeDamaged() && (!Boss || Boss->AcceptsHitComponent(Hit.GetComponent()))
		&& (Target->IsA<APawn>() || Target->ActorHasTag(TEXT("ScalebornDamageable"))))
	{
		UGameplayStatics::ApplyPointDamage(Target, Damage, GetActorForwardVector(), Hit,
			GetInstigatorController(), this, UDamageType::StaticClass());
	}
	if (bSpinning)
	{
		Destroy();
		return;
	}
	if (UPrimitiveComponent* Surface = Hit.GetComponent(); IsValid(Surface) && Surface->Mobility == EComponentMobility::Movable)
	{
		AttachToComponent(Surface, FAttachmentTransformRules::KeepWorldTransform, Hit.BoneName);
	}
}

void AScalebornArrow::IgnoreActor(AActor* Actor)
{
	if (Actor)
	{
		Collision->IgnoreActorWhenMoving(Actor, true);
	}
}
