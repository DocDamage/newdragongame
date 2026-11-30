#include "ScalebornRiderActionComponent.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "ScalebornRiderAnimationComponent.h"

namespace ScalebornStairs
{
	bool IsStairFloor(const FHitResult& Hit)
	{
		if (const AActor* Actor = Hit.GetActor(); Actor && Actor->ActorHasTag(TEXT("ScalebornStairs"))) return true;
		const auto* Component = Cast<UStaticMeshComponent>(Hit.GetComponent());
		const UStaticMesh* Mesh = Component ? Component->GetStaticMesh() : nullptr;
		return Mesh && Mesh->GetFName().ToString().Contains(TEXT("Stair"));
	}
}

bool UScalebornRiderActionComponent::TickStairLocomotion(const FVector& Input, float LookYaw, float DeltaTime)
{
	using namespace ScalebornStairs;

	const UCharacterMovementComponent* Movement = Rider->GetCharacterMovement();
	const FHitResult& Floor = Movement->CurrentFloor.HitResult;
	if (Input.IsNearlyZero() || !IsStairFloor(Floor) || IsCrawling() || IsPushingWheelbarrow() || CarriedCrate.IsValid())
	{
		PreviousStairPosition.Reset();
		PreviousStairInput = FVector::ZeroVector;
		StairDirection = 0;
		return false;
	}

	const FVector Position = Rider->GetActorLocation();
	const bool bChangedDirection = FVector::DotProduct(Input, PreviousStairInput) < -.35;
	const FVector Delta = Position - PreviousStairPosition.Get(Position);
	PreviousStairPosition = Position;
	PreviousStairInput = Input;
	if (bChangedDirection) StairDirection = -StairDirection;

	if (!bChangedDirection && FMath::Abs(Delta.Z) >= 1.25
		&& FVector::DotProduct(Delta.GetSafeNormal2D(), Input) > .30)
	{
		StairDirection = Delta.Z > 0.0 ? 1 : -1;
	}
	if (StairDirection == 0)
	{
		const FVector Ahead(Position.X + Input.X * 95.0, Position.Y + Input.Y * 95.0, Floor.ImpactPoint.Z);
		FHitResult Next;
		const FCollisionQueryParams Query(SCENE_QUERY_STAT(ScarlettStairDirection), false, Rider);
		if (GetWorld()->LineTraceSingleByObjectType(Next, Ahead + FVector::UpVector * 105, Ahead - FVector::UpVector * 105,
			FCollisionObjectQueryParams(ECC_WorldStatic), Query) && IsStairFloor(Next)
			&& FMath::Abs(Next.ImpactPoint.Z - Floor.ImpactPoint.Z) > 5.0)
		{
			StairDirection = Next.ImpactPoint.Z > Floor.ImpactPoint.Z ? 1 : -1;
		}
	}

	if (StairDirection == 0) return false;
	const bool bRunning = bSprintHeld && !bSneakHeld;
	FName Clip;
	if (StairDirection > 0)
	{
		Clip = bRunning ? TEXT("Mixamo/Stairs/Running_Up_Stairs") : TEXT("Mixamo/Stairs/Ascending_Stairs");
	}
	else
	{
		Clip = bRunning ? TEXT("Mixamo/Stairs/Descending_Stairs_Fast") : TEXT("Mixamo/Stairs/Descending_Stairs");
	}
	if (Animation->GetActiveRiderAnimation() != Clip && !Animation->PlayRiderAnimation(Clip, true, 1.f, true, true))
	{
		return false;
	}

	SetParagonMovement(bSneakHeld ? 135.f : bRunning ? 335.f : 205.f, false, LookYaw, DeltaTime);
	LocomotionClip = Clip;
	BackJogPhase = EBackJogPhase::None;
	bIdleTurnInitialized = false;
	return true;
}
