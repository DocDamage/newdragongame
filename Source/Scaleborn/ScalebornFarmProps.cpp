#include "ScalebornRiderInteractable.h"

#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"

void AScalebornRiderInteractable::RefreshFarmVisual()
{
	Visual->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, IsCow()
		? TEXT("/Game/Scaleborn/World/Farm/SM_DairyCow.SM_DairyCow")
		: TEXT("/Game/DragonCave/Meshes/SM_WheelBarrow01.SM_WheelBarrow01")));
	if (const UStaticMesh* Body = Visual->GetStaticMesh())
	{
		const FBox Bounds = Body->GetBoundingBox();
		if (IsCow())
		{
			Visual->SetRelativeLocation(FVector(0, 0, -Bounds.Min.Z));
			Visual->SetCollisionProfileName(TEXT("BlockAllDynamic"));
			if (UStaticMesh* Pail = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/CastleTown/Static_Mesh/Props/SM_Bucket_01.SM_Bucket_01")))
			{
				const FBox PailBounds = Pail->GetBoundingBox();
				const double Scale = 30.0 / FMath::Max(1.0, PailBounds.GetSize().Z);
				Base->SetStaticMesh(Pail);
				Base->SetRelativeTransform(FTransform(FQuat::Identity, FVector(-43.0, 54.0, -PailBounds.Min.Z * Scale), FVector(Scale)));
				Base->SetVisibility(true);
			}
		}
		else
		{
			// Normalize the source mesh so the handles are behind local X and its wheel sits on the floor.
			const FVector Span = Bounds.GetSize();
			const double Scale = 140.0 / FMath::Max3(Span.X, Span.Y, 1.0);
			const FRotator Yaw(0.0, Span.Y > Span.X ? 90.0 : 0.0, 0.0);
			const FVector Center(Bounds.GetCenter().X, Bounds.GetCenter().Y, Bounds.Min.Z);
			Visual->SetRelativeTransform(FTransform(Yaw, -Yaw.RotateVector(Center * Scale), FVector(Scale)));
		}
	}
}

bool AScalebornRiderInteractable::CanMilk() const
{
	return IsCow() && GetWorld()->GetTimeSeconds() >= MilkReadyTime;
}

void AScalebornRiderInteractable::SetBarrowPusher(AActor* Pusher)
{
	SetOwner(Pusher);
	bActivated = Pusher != nullptr;
}

bool AScalebornRiderInteractable::MoveBarrow(FVector Location, FRotator Facing, const AActor& Pusher)
{
	UWorld* World = GetWorld();
	FCollisionQueryParams Query(SCENE_QUERY_STAT(RiderPushBarrow), false, this);
	Query.AddIgnoredActor(&Pusher);
	if (BarrowCargo.IsValid()) Query.AddIgnoredActor(BarrowCargo.Get());
	FHitResult Ground;
	if (!World->LineTraceSingleByObjectType(Ground, Location + FVector::UpVector * 90.0, Location - FVector::UpVector * 100.0,
		FCollisionObjectQueryParams(ECC_WorldStatic), Query) || Ground.ImpactNormal.Z < 0.68)
	{
		UE_LOG(LogTemp, VeryVerbose, TEXT("Wheelbarrow floor check at %s: %s, normal %s"), *Location.ToString(),
			*GetNameSafe(Ground.GetActor()), *Ground.ImpactNormal.ToString());
		return false;
	}
	Location.Z = Ground.ImpactPoint.Z + 2.0;
	const FCollisionObjectQueryParams Obstacles(FCollisionObjectQueryParams::AllStaticObjects);
	const FVector BodyOffset = FVector::UpVector * 68.0;
	Query.bFindInitialOverlaps = false;
	FHitResult Obstruction;
	if (World->SweepSingleByObjectType(Obstruction, GetActorLocation() + BodyOffset, Location + BodyOffset,
		FQuat::Identity, Obstacles, FCollisionShape::MakeSphere(24.0), Query))
	{
		UE_LOG(LogTemp, VeryVerbose, TEXT("Wheelbarrow blocked by %s at %s"), *GetNameSafe(Obstruction.GetActor()),
			*Obstruction.ImpactPoint.ToString());
		return false;
	}
	SetActorLocationAndRotation(Location, Facing);
	return true;
}

bool AScalebornRiderInteractable::LoadBarrow(AScalebornRiderInteractable& Crate)
{
	if (!IsWheelbarrow() || !Crate.IsCrate() || BarrowCargo.IsValid() || BarrowDumpTime > 0.f) return false;
	Crate.Visual->SetSimulatePhysics(false);
	Crate.Visual->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Crate.Visual->AttachToComponent(Crate.Pivot, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
	Crate.AttachToComponent(Pivot, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
	Crate.SetActorRelativeLocation(FVector(12.0, 0.0, 49.0));
	Crate.SetOwner(this);
	BarrowCargo = &Crate;
	return true;
}

bool AScalebornRiderInteractable::DumpBarrow()
{
	AScalebornRiderInteractable* Cargo = BarrowCargo.Get();
	if (!IsWheelbarrow() || !Cargo) return false;
	Cargo->ReleaseCrate(GetActorForwardVector() * 170.0 + FVector::UpVector * 75.0);
	BarrowCargo.Reset();
	BarrowDumpTime = 0.55f;
	SetActorTickEnabled(true);
	return true;
}

void AScalebornRiderInteractable::TickBarrow(float DeltaTime)
{
	BarrowDumpTime = FMath::Max(0.f, BarrowDumpTime - DeltaTime);
	const float Desired = BarrowDumpTime > 0.f ? -45.f : 0.f;
	const float Pitch = FMath::FInterpConstantTo(Pivot->GetRelativeRotation().Pitch, Desired, DeltaTime, 180.f);
	Pivot->SetRelativeRotation(FRotator(Pitch, 0.f, 0.f));
	if (BarrowDumpTime <= 0.f && FMath::IsNearlyZero(Pitch)) SetActorTickEnabled(false);
}
