// Talons for UScalebornFlightAnimComponent: in flight, T (gamepad left stick press) grabs the nearest small object below
// the feet like a bird of prey and carries it in the hind feet (legs hanging down gripping); pressing again drops it,
// and it falls away with the dragon's speed. Landing, splashing down or plunging lets go of it.

#include "ScalebornFlightAnimComponent.h"

#include "Components/PrimitiveComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PhysicsVolume.h"
#include "GameFramework/PlayerController.h"
#include "ScalebornDragonActionComponent.h"

namespace
{
	const FName TalonBone = TEXT("DEF-pelvis");

	FVector FeetMid(const USkeletalMeshComponent* Mesh)
	{
		return (Mesh->GetBoneLocation(TEXT("DEF-toe_L")) + Mesh->GetBoneLocation(TEXT("DEF-toe_R"))) * 0.5f;
	}
}

bool UScalebornFlightAnimComponent::ToggleTalons()
{
	if (HeldActor.IsValid())
	{
		DropHeld(true);
		return true;
	}
	const ACharacter* Dragon = Cast<ACharacter>(GetOwner());
	if (!Dragon->GetCharacterMovement()->IsFlying())
	{
		return false;
	}
	return GrabNearest();
}

bool UScalebornFlightAnimComponent::GrabNearest()
{
	ACharacter* Dragon = Cast<ACharacter>(GetOwner());
	USkeletalMeshComponent* Mesh = Dragon->GetMesh();
	const FVector Feet = FeetMid(Mesh);

	FCollisionQueryParams Query(SCENE_QUERY_STAT(ScalebornTalons), false, Dragon);
	TArray<AActor*> Riding;
	Dragon->GetAttachedActors(Riding, true, true);   // never the rider or her gear
	Query.AddIgnoredActors(Riding);
	FCollisionObjectQueryParams Objects;
	Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
	Objects.AddObjectTypesToQuery(ECC_PhysicsBody);
	Objects.AddObjectTypesToQuery(ECC_Pawn);
	Objects.AddObjectTypesToQuery(ECC_WorldStatic);
	TArray<FOverlapResult> Hits;
	GetWorld()->OverlapMultiByObjectType(Hits, Feet - FVector(0.f, 0.f, GrabReach * 0.5f), FQuat::Identity, Objects,
		FCollisionShape::MakeSphere(GrabReach), Query);

	AActor* Best = nullptr;
	float BestDist = TNumericLimits<float>::Max();
	for (const FOverlapResult& Hit : Hits)
	{
		AActor* Actor = Hit.GetActor();
		UPrimitiveComponent* Root = Actor ? Cast<UPrimitiveComponent>(Actor->GetRootComponent()) : nullptr;
		// (The ground and the sea are far too big to pass the size check below.)
		if (!Root || Actor == Dragon || Actor->IsA<APhysicsVolume>() || Actor->FindComponentByClass<UScalebornFlightAnimComponent>())
		{
			continue;
		}
		FVector Origin, Extent;
		Actor->GetActorBounds(true, Origin, Extent);
		if (Extent.Size() > GrabMaxRadius)
		{
			continue;   // too big to carry (buildings, ships, cliffs)
		}
		const float Dist = FVector::Dist(Origin, Feet);
		if (Dist < BestDist)
		{
			BestDist = Dist;
			Best = Actor;
		}
	}
	if (!Best)
	{
		return false;
	}

	// Take it: no physics or collision while carried (so it can't knock the dragon about), held under the feet.
	UPrimitiveComponent* Root = Cast<UPrimitiveComponent>(Best->GetRootComponent());
	if (Root->Mobility != EComponentMobility::Movable)
	{
		Root->SetMobility(EComponentMobility::Movable);
	}
	bHeldWasSimulating = Root->IsSimulatingPhysics();
	if (bHeldWasSimulating)
	{
		Root->SetSimulatePhysics(false);
	}
	if (ACharacter* Character = Cast<ACharacter>(Best))
	{
		Character->GetCharacterMovement()->DisableMovement();
	}
	Best->SetActorEnableCollision(false);
	Best->AttachToComponent(Mesh, FAttachmentTransformRules::KeepWorldTransform, TalonBone);

	// Where it should end up, relative to the hips: its top just inside the closed talons.
	FVector Origin, Extent;
	Best->GetActorBounds(true, Origin, Extent);
	const FVector Want = Feet - FVector(0.f, 0.f, Extent.Z * 0.8f) + (Best->GetActorLocation() - Origin);
	const FTransform Hips = Mesh->GetSocketTransform(TalonBone);
	HeldOffset = Hips.InverseTransformPosition(Want);
	HeldActor = Best;
	ActiveClip = -1;   // switch to the carrying clips
	return true;
}

void UScalebornFlightAnimComponent::DropHeld(bool bThrow)
{
	AActor* Actor = HeldActor.Get();
	HeldActor.Reset();
	ActiveClip = -1;
	if (!Actor)
	{
		return;
	}
	const ACharacter* Dragon = Cast<ACharacter>(GetOwner());
	const FVector Velocity = bThrow ? Dragon->GetCharacterMovement()->Velocity : FVector::ZeroVector;
	if (bThrow)
	{
		// Let go in the air: the talons open (hovering) or fling it away (flying).
		if (UScalebornDragonActionComponent* Actions = GetOwner()->FindComponentByClass<UScalebornDragonActionComponent>())
		{
			Actions->OnTalonsReleased(Velocity.Size() > FlySpeed);
		}
	}
	Actor->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	Actor->SetActorEnableCollision(true);
	if (ACharacter* Character = Cast<ACharacter>(Actor))
	{
		Character->GetCharacterMovement()->SetMovementMode(MOVE_Falling);
		Character->GetCharacterMovement()->Velocity = Velocity;
		return;
	}
	// Let it fall: physics on (it had it, or it's a plain mesh that can have it), carrying the dragon's speed.
	UPrimitiveComponent* Root = Cast<UPrimitiveComponent>(Actor->GetRootComponent());
	if (Root && (bHeldWasSimulating || Root->IsA<UStaticMeshComponent>()))
	{
		Root->SetSimulatePhysics(true);
		if (Root->IsSimulatingPhysics())
		{
			Root->SetPhysicsLinearVelocity(Velocity);
		}
	}
}

void UScalebornFlightAnimComponent::TickTalons(float DeltaTime)
{
	ACharacter* Dragon = Cast<ACharacter>(GetOwner());
	const UCharacterMovementComponent* Move = Dragon->GetCharacterMovement();
	const APlayerController* PC = Cast<APlayerController>(Dragon->GetController());
	if (PC && Phase == EPhase::None && Move->IsFlying()
		&& (PC->WasInputKeyJustPressed(EKeys::T) || PC->WasInputKeyJustPressed(EKeys::Gamepad_LeftThumbstick)))
	{
		ToggleTalons();
	}

	AActor* Actor = HeldActor.Get();
	if (!Actor)
	{
		return;
	}
	if (!Move->IsFlying() && Phase != EPhase::Trick)
	{
		DropHeld(false);   // landed, splashed down or plunged in: let go
		return;
	}
	// Draw it up into the talons, then hold it there.
	const FVector Now = Actor->GetRootComponent()->GetRelativeLocation();
	Actor->SetActorRelativeLocation(FMath::VInterpTo(Now, HeldOffset, DeltaTime, 8.f));
}
