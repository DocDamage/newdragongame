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
	// Pre-physics, after the flight component (which adds the dive / rise input) and before the character movement
	// (which uses it): see HookTickOrder.
	PrimaryComponentTick.TickGroup = TG_PrePhysics;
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
	HookTickOrder(*Dragon, Flight);
	const bool bSwimming = Move->IsSwimming();
	const bool bUnder = bSwimming && Flight && Flight->IsUnderwater();
	if (bUnder)
	{
		ShapeDiveInput(*Dragon, *Flight);
	}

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

	// Nose along the path underwater. The flight component pitches the mesh itself only above 200 cm/s across the
	// ground, so add what it leaves out (measured from the mesh's actual forward axis, so nothing is doubled).
	float WantPitch = 0.f;
	if (bUnder && Move->Velocity.Size() > 40.f)
	{
		const float Path = FMath::RadiansToDegrees(FMath::Atan2(Move->Velocity.Z, FMath::Max(Move->Velocity.Size2D(), 1.f)));
		const FVector MeshFwd = Dragon->GetMesh()->GetComponentTransform().GetUnitAxis(EAxis::Y);   // the mesh faces +Y
		const float Have = FMath::RadiansToDegrees(FMath::Asin(FMath::Clamp(MeshFwd.Z, -1.f, 1.f)));
		WantPitch = FMath::Clamp(Path * (Path > 0.f ? ClimbPitchShare : PathPitchShare) - Have, -50.f, 50.f);
	}
	Pitch = FMath::FInterpTo(Pitch, WantPitch, DeltaTime, 2.5f);

	if (UScalebornDragonSwimAnimInstance* Anim = Dragon->GetMesh() ? Cast<UScalebornDragonSwimAnimInstance>(Dragon->GetMesh()->GetAnimInstance()) : nullptr)
	{
		Anim->SwimAlpha = Alpha;
		Anim->SwimSpeed01 = Speed01;
		Anim->SwimTurnRate = TurnRate;
		Anim->SwimUnderwater = Underwater;
		Anim->SwimPitch = Pitch;
	}
}

void UScalebornDragonSwimComponent::HookTickOrder(ACharacter& Dragon, UScalebornFlightAnimComponent* Flight)
{
	if (Flight && HookedFlight.Get() != Flight)
	{
		PrimaryComponentTick.AddPrerequisite(Flight, Flight->PrimaryComponentTick);
		HookedFlight = Flight;
	}
	if (!bHookedMove)
	{
		Dragon.GetCharacterMovement()->PrimaryComponentTick.AddPrerequisite(this, PrimaryComponentTick);
		bHookedMove = true;
	}
}

void UScalebornDragonSwimComponent::ShapeDiveInput(ACharacter& Dragon, const UScalebornFlightAnimComponent& Flight)
{
	// The flight component turns the dive / rise keys into straight down / up input on top of the steering. Re-aim that
	// as a glide: keep the steering's heading (or the dragon's own when only the key is held) and tilt it to a fixed
	// angle, so it swims down and up like a crocodile or seal rather than sinking or bobbing vertically.
	const FVector In = Dragon.GetPendingMovementInputVector();
	if (FMath::Abs(In.Z) < 0.2f)
	{
		return;
	}
	FVector Heading = FVector(In.X, In.Y, 0.f);
	float Amount = Heading.Size();
	if (Amount < 0.25f)
	{
		Heading = Dragon.GetActorForwardVector();
		Heading.Z = 0.f;
		Amount = GlideInput;
	}
	Heading.Normalize();
	const float Angle = FMath::DegreesToRadians(In.Z < 0.f ? -DiveAngleDeg : RiseAngleDeg);
	const FVector Glide = Heading * FMath::Cos(Angle) + FVector::UpVector * FMath::Sin(Angle);
	Dragon.ConsumeMovementInputVector();
	Dragon.AddMovementInput(Glide, FMath::Clamp(FMath::Max(Amount, FMath::Abs(In.Z)), 0.f, 1.f));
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
