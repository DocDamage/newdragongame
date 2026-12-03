#include "ScalebornRiderActionComponent.h"

#include "Components/CapsuleComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "ScalebornRiderAnimationComponent.h"

namespace
{
	constexpr double AuthoredSeatDepth = 48.5;
	constexpr double AuthoredSeatHeight = 45.0;
	constexpr double FurnitureInteractionReach = 185.0;
	const TCHAR* SitDown = TEXT("Mixamo/Seated_And_Floor/Stand_To_Sit");
	const TCHAR* SeatHold = TEXT("Mixamo/Seated_And_Floor/Seat_Hold");
	const TCHAR* FurnitureStandUp = TEXT("Mixamo/Seated_And_Floor/Seat_Stand");

	struct FFurnitureProfile
	{
		FName Mesh;
		float Height;
		float Yaw;
		float HalfWidth = 0.f;
		const TCHAR* Pack = nullptr;
	};

	// Seat surfaces measured in the prop's local space. Benches have usable
	// length on both sides. Chair backs determine the only approach direction.
	const FFurnitureProfile Furniture[] = {
		{TEXT("SM_WoodenChair_01"), 21.f, 180.f},
		{TEXT("SM_WoodChair_01a"), 45.f, 90.f},
		{TEXT("SM_HighBackChair"), 49.f, 90.f},
		{TEXT("SM_PB_Chair_B"), 46.f, 0.f},
		{TEXT("SM_Chair_Wooden"), 49.f, 0.f},
		{TEXT("SM_chair"), 53.f, 0.f, 0.f, TEXT("/Game/Demonic_Village/")},
		{TEXT("SM_Chair"), 59.f, 90.f, 0.f, TEXT("/Game/CastleTown/")},
		{TEXT("SM_Bench"), 40.f, 90.f, 77.f, TEXT("/Game/Gladiator_Arena/")},
		{TEXT("SM_Bench"), 48.f, 90.f, 84.f, TEXT("/Game/CastleTown/")},
		{TEXT("SM_Bench_01"), 57.f, 90.f, 103.f, TEXT("/Game/CastleTown/")},
		{TEXT("SM_bench_01"), 57.f, 90.f, 118.f, TEXT("/Game/Medieval_Megapack/")},
		{TEXT("SM_bench"), 44.f, 0.f, 73.f, TEXT("/Game/Demonic_Village/")},
		{TEXT("SM_WoodBench_01a"), 57.f, 90.f, 80.f},
	};

	const FFurnitureProfile* FindProfile(const UStaticMesh& Mesh)
	{
		for (const FFurnitureProfile& Profile : Furniture)
		{
			if (Profile.Mesh == Mesh.GetFName() && (!Profile.Pack || Mesh.GetPathName().StartsWith(Profile.Pack)))
				return &Profile;
		}
		return nullptr;
	}

	enum EFurnitureStage : int32 { Lowering, Holding, Rising };
}

TOptional<UScalebornRiderActionComponent::FFurnitureSeat> UScalebornRiderActionComponent::FindFurnitureSeat() const
{
	if (!CanUseFabEquipment() || bSneakHeld || EquippedWeapon != EScalebornRiderWeapon::None || HasDrawnBlades())
		return {};
	const FVector At = Rider->GetActorLocation();
	const FVector Look = FRotator(0, Rider->GetControlRotation().Yaw, 0).Vector();
	const FVector Eyes = At + FVector::UpVector * 42;
	TArray<FOverlapResult> Overlaps;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(NearbyFurniture), false, Rider);
	const FCollisionObjectQueryParams Objects(ECC_TO_BITFIELD(ECC_WorldStatic) | ECC_TO_BITFIELD(ECC_WorldDynamic) | ECC_TO_BITFIELD(ECC_PhysicsBody));
	GetWorld()->OverlapMultiByObjectType(Overlaps, At, FQuat::Identity, Objects, FCollisionShape::MakeSphere(FurnitureInteractionReach), Query);

	double Nearest = FMath::Square(FurnitureInteractionReach);
	TOptional<FFurnitureSeat> Result;
	for (const FOverlapResult& Overlap : Overlaps)
	{
		auto* Component = Cast<UStaticMeshComponent>(Overlap.GetComponent());
		const UStaticMesh* Mesh = Component ? Component->GetStaticMesh() : nullptr;
		const FFurnitureProfile* Profile = Mesh && Component->IsVisible() && !Component->GetOwner()->IsHidden()
			? FindProfile(*Mesh) : nullptr;
		if (!Profile) continue;

		FTransform Transform = Component->GetComponentTransform();
		if (const auto* Instances = Cast<UInstancedStaticMeshComponent>(Component);
			Instances && !Instances->GetInstanceTransform(Overlap.ItemIndex, Transform, true)) continue;
		if (Transform.GetUnitAxis(EAxis::Z).Z < .90) continue;

		FVector Axis = FRotator(0, Profile->Yaw, 0).Vector();
		const bool bBench = Profile->HalfWidth > 0;
		const FVector LocalRider = Transform.InverseTransformPosition(At);
		if (bBench && FVector::DotProduct(Axis, LocalRider) < 0) Axis *= -1;
		const FVector Side = FVector::CrossProduct(FVector::UpVector, Axis);
		const double Along = bBench ? FMath::Clamp(FVector::DotProduct(Side, LocalRider),
			-static_cast<double>(Profile->HalfWidth), static_cast<double>(Profile->HalfWidth)) : 0.0;
		const FVector Surface = Transform.TransformPosition(FVector::UpVector * Profile->Height + Side * Along);
		const FVector Facing = Transform.TransformVector(Axis).GetSafeNormal2D();
		const FVector Toward = Surface - At;
		const double Distance = Toward.SizeSquared();
		if (Distance >= Nearest || FVector::DotProduct(Facing, -Toward.GetSafeNormal2D()) < .25
			|| FVector::DotProduct(Look, Toward.GetSafeNormal2D()) < .58) continue;

		FCollisionQueryParams Sight = Query;
		Sight.AddIgnoredComponent(Component);
		if (GetWorld()->LineTraceTestByChannel(Eyes, Surface + FVector::UpVector * 30, ECC_Visibility, Sight))
			continue;

		Result = FFurnitureSeat{Component, Surface, Facing, bBench};
		Nearest = Distance;
	}
	return Result;
}

bool UScalebornRiderActionComponent::BeginFurnitureRest(const FFurnitureSeat& Seat)
{
	if (!Seat.Mesh.IsValid() || Animation->GetClipLength(SeatHold) <= 0.f || Animation->GetClipLength(FurnitureStandUp) <= 0.f)
		return false;

	const UCapsuleComponent* Capsule = Rider->GetCapsuleComponent();
	const double Half = Capsule->GetScaledCapsuleHalfHeight();
	UCharacterMovementComponent* Move = Rider->GetCharacterMovement();
	const FVector From = Rider->GetActorLocation();
	const FCollisionObjectQueryParams GroundObjects(ECC_TO_BITFIELD(ECC_WorldStatic) | ECC_TO_BITFIELD(ECC_WorldDynamic));
	FCollisionQueryParams Query(SCENE_QUERY_STAT(FurnitureStandingRoom), false, Rider);
	Query.AddIgnoredComponent(Seat.Mesh.Get());
	for (const double Depth : {60.0, 70.0, 80.0, 90.0})
	{
		const FVector Front = Seat.Surface + Seat.Facing * Depth;
		FHitResult Floor;
		if (!GetWorld()->LineTraceSingleByObjectType(Floor, Front + FVector::UpVector * 21,
			Front - FVector::UpVector * 105, GroundObjects, Query) || !Move->IsWalkable(Floor)) continue;
		const double SeatHeight = Seat.Surface.Z - Floor.ImpactPoint.Z;
		const FVector StandingSpot = Floor.ImpactPoint + FVector::UpVector * (Half + 2.2);
		if (SeatHeight < 30.0 || SeatHeight > 66.0 || FVector::DistSquared(From, StandingSpot) > FMath::Square(125.0)
			|| !TraversalCapsuleFits(StandingSpot) || !TraversalPathClear(From, StandingSpot)) continue;

		if (!StartTechnique(ETechniqueAction::FurnitureRest, SitDown, 1.45f)) return false;
		FHitResult Hit;
		Rider->SetActorLocationAndRotation(StandingSpot, Seat.Facing.Rotation(), true, &Hit);
		if (Hit.bBlockingHit || Hit.bStartPenetrating)
		{
			FinishTechnique();
			return false;
		}
		SeatedFurniture = Seat.Mesh;
		FurnitureStandingSpot = Rider->GetActorLocation();
		FurnitureMeshOrigin = Rider->GetMesh()->GetRelativeLocation();
		FurniturePoseOffset = FVector(AuthoredSeatDepth - Depth, 0, SeatHeight - AuthoredSeatHeight);
		bFurnitureMeshOffset = true;
		return true;
	}
	return false;
}

bool UScalebornRiderActionComponent::TryStandFromFurniture()
{
	if (TechniqueAction != ETechniqueAction::FurnitureRest) return false;
	bFurnitureStandRequested = true;
	return true;
}

void UScalebornRiderActionComponent::TickFurnitureRest(float Progress, bool bMoveRequested)
{
	if (!IsOnFoot() || !SeatedFurniture.IsValid()
		|| FVector::DistSquared2D(Rider->GetActorLocation(), FurnitureStandingSpot) > FMath::Square(12.0))
	{
		FinishTechnique();
		return;
	}

	bFurnitureStandRequested |= bMoveRequested;
	if (TechniqueStage == Lowering)
	{
		const double Weight = FMath::SmoothStep(.20, .74, static_cast<double>(Progress));
		Rider->GetMesh()->SetRelativeLocation(FurnitureMeshOrigin + FurniturePoseOffset * Weight);
		if (Progress >= .94f) NextTechniqueClip(SeatHold, true);
	}
	else if (TechniqueStage == Holding && bFurnitureStandRequested)
	{
		NextTechniqueClip(FurnitureStandUp, false, 1.65f);
	}
	else if (TechniqueStage == Rising)
	{
		const double Weight = 1.0 - FMath::SmoothStep(.24, .86, static_cast<double>(Progress));
		Rider->GetMesh()->SetRelativeLocation(FurnitureMeshOrigin + FurniturePoseOffset * Weight);
		if (Progress >= .96f) FinishTechnique();
	}
}

void UScalebornRiderActionComponent::ClearFurnitureRest()
{
	if (bFurnitureMeshOffset) Rider->GetMesh()->SetRelativeLocation(FurnitureMeshOrigin);
	bFurnitureMeshOffset = false;
	bFurnitureStandRequested = false;
	SeatedFurniture.Reset();
}
