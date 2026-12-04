#include "ScalebornPracticeTarget.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "UObject/ConstructorHelpers.h"

AScalebornPracticeTarget::AScalebornPracticeTarget()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	Tags.Add(TEXT("ScalebornDamageable"));
	TargetMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PracticeTarget"));
	SetRootComponent(TargetMesh);
	TargetMesh->SetCollisionProfileName(TEXT("BlockAllDynamic"));
	TargetMesh->SetMobility(EComponentMobility::Movable);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Model(TEXT("/Game/LevelPrototyping/Interactable/Target/Assets/SM_TargetBaseMesh"));
	TargetMesh->SetStaticMesh(Model.Object);
}

float AScalebornPracticeTarget::TakeDamage(float Damage, const FDamageEvent& Event, AController* EventInstigator, AActor* Causer)
{
	const float Taken = Super::TakeDamage(Damage, Event, EventInstigator, Causer);
	if (Taken > 0.f)
	{
	#if UE_BUILD_DEVELOPMENT && PLATFORM_WINDOWS
		LastDamageInstigator = EventInstigator;
		LastDamageCauser = Causer;
	#endif
		++Hits;
		Health = FMath::Max(0.f, Health - Taken);
		ReactionTime = 0.f;
		SetActorTickEnabled(true);
	}
	return Taken;
}

void AScalebornPracticeTarget::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	ReactionTime += DeltaTime;
	const float Angle = 16.f * FMath::Sin(ReactionTime * 16.f) * FMath::Exp(-ReactionTime * 5.f);
	TargetMesh->SetRelativeRotation(FRotator(Angle, 0, 0));
	if (ReactionTime >= 1.25f)
	{
		TargetMesh->SetRelativeRotation(FRotator::ZeroRotator);
		if (Health <= 0.f)
		{
			Health = 100.f;
		}
		SetActorTickEnabled(false);
	}
}
