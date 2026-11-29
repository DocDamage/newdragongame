#include "ScalebornDragonSwimComponent.h"

#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "ScalebornDragonSwimAnimInstance.h"
#include "ScalebornFlightAnimComponent.h"

namespace
{
	const FName DragonTag(TEXT("ScalebornDragon"));
}

UScalebornDragonSwimComponent::UScalebornDragonSwimComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;     // after this frame's movement
}

bool UScalebornDragonSwimComponent::HasSwimLayer() const
{
	const ACharacter* Dragon = Cast<ACharacter>(GetOwner());
	return Dragon && Dragon->GetMesh() && Cast<UScalebornDragonSwimAnimInstance>(Dragon->GetMesh()->GetAnimInstance());
}

void UScalebornDragonSwimComponent::BeginPlay()
{
	Super::BeginPlay();
	if (const ACharacter* Dragon = Cast<ACharacter>(GetOwner()))
	{
		SurfaceSpeed = Dragon->GetCharacterMovement()->MaxSwimSpeed;
		if (UScalebornFlightAnimComponent* Flight = Dragon->FindComponentByClass<UScalebornFlightAnimComponent>())
		{
			Flight->UnderwaterSwimSpeed = SurfaceSpeed * UnderwaterSpeedShare;
		}
	}
}

void UScalebornDragonSwimComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	ACharacter* Dragon = Cast<ACharacter>(GetOwner());
	if (!Dragon || DeltaTime <= 0.f)
	{
		return;
	}
	const UCharacterMovementComponent* Move = Dragon->GetCharacterMovement();
	// The flight component may be added after BeginPlay (the controller adds it on possess): keep its speed in step.
	UScalebornFlightAnimComponent* Flight = Dragon->FindComponentByClass<UScalebornFlightAnimComponent>();
	if (Flight && SurfaceSpeed > 0.f && !FMath::IsNearlyEqual(Flight->UnderwaterSwimSpeed, SurfaceSpeed * UnderwaterSpeedShare))
	{
		Flight->UnderwaterSwimSpeed = SurfaceSpeed * UnderwaterSpeedShare;
	}
	const bool bSwimming = Move->IsSwimming();
	const bool bUnder = bSwimming && Flight && Flight->IsUnderwater();

	Alpha = FMath::FInterpConstantTo(Alpha, bSwimming ? 1.f : 0.f, DeltaTime, BlendRate);
	Underwater = FMath::FInterpConstantTo(Underwater, bUnder ? 1.f : 0.f, DeltaTime, 1.5f);
	const float Top = FMath::Max(Move->MaxSwimSpeed, 1.f);
	const float Horizontal = bUnder ? Move->Velocity.Size() : Move->Velocity.Size2D();
	Speed01 = FMath::FInterpTo(Speed01, FMath::Clamp(Horizontal / Top, 0.f, 1.2f), DeltaTime, 4.f);

	const float Yaw = Dragon->GetActorRotation().Yaw;
	if (bHaveYaw)
	{
		const float Rate = FMath::FindDeltaAngleDegrees(LastYaw, Yaw) / DeltaTime;
		TurnRate = FMath::FInterpTo(TurnRate, Rate, DeltaTime, 3.f);
	}
	LastYaw = Yaw;
	bHaveYaw = true;

	if (UScalebornDragonSwimAnimInstance* Anim = Dragon->GetMesh() ? Cast<UScalebornDragonSwimAnimInstance>(Dragon->GetMesh()->GetAnimInstance()) : nullptr)
	{
		Anim->SwimAlpha = Alpha;
		Anim->SwimSpeed01 = Speed01;
		Anim->SwimTurnRate = TurnRate;
		Anim->SwimUnderwater = Underwater;
	}
}

// ------------------------------------------------------------------------------------------------ subsystem

bool UScalebornDragonSwimSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	const UWorld* World = Cast<UWorld>(Outer);
	return World && World->IsGameWorld();
}

void UScalebornDragonSwimSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	for (TActorIterator<ACharacter> It(&InWorld); It; ++It)
	{
		Equip(*It);
	}
	SpawnHandle = InWorld.AddOnActorSpawnedHandler(FOnActorSpawned::FDelegate::CreateUObject(this, &UScalebornDragonSwimSubsystem::Equip));
}

void UScalebornDragonSwimSubsystem::Deinitialize()
{
	if (UWorld* World = GetWorld())
	{
		World->RemoveOnActorSpawnedHandler(SpawnHandle);
	}
	Super::Deinitialize();
}

void UScalebornDragonSwimSubsystem::Equip(AActor* Actor)
{
	ACharacter* Dragon = Cast<ACharacter>(Actor);
	if (!Dragon || !Dragon->ActorHasTag(DragonTag) || Dragon->FindComponentByClass<UScalebornDragonSwimComponent>())
	{
		return;
	}
	UScalebornDragonSwimComponent* Swim = NewObject<UScalebornDragonSwimComponent>(Dragon, TEXT("ScalebornDragonSwim"));
	Swim->RegisterComponent();
	Dragon->AddInstanceComponent(Swim);
}
