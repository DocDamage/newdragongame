#include "ScalebornWorldBoss.h"

#if !UE_BUILD_SHIPPING
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"

namespace
{
	TAutoConsoleVariable<bool> EncounterBounds(TEXT("scaleborn.Boss.Bounds"), false,
		TEXT("Draw nearby boss movement capsule in cyan, pilot damage regions in green, mesh in orange and strike footprint in red."));
}

void AScalebornWorldBoss::DrawEncounterBounds() const
{
	if (!EncounterBounds.GetValueOnGameThread() || IsHidden() || Health <= 0.f) return;
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	const APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	if (!Pawn || FVector::DistSquared(Pawn->GetActorLocation(), GetActorLocation()) > FMath::Square(3500.0)) return;

	const UCapsuleComponent* Capsule = GetCapsuleComponent();
	DrawDebugCapsule(GetWorld(), Capsule->GetComponentLocation(), Capsule->GetScaledCapsuleHalfHeight(),
		Capsule->GetScaledCapsuleRadius(), Capsule->GetComponentQuat(), FColor::Cyan);
	for (const UCapsuleComponent* Target : HitTargets)
	{
		if (Target->IsQueryCollisionEnabled()) DrawDebugCapsule(GetWorld(), Target->GetComponentLocation(),
			Target->GetScaledCapsuleHalfHeight(), Target->GetScaledCapsuleRadius(), Target->GetComponentQuat(), FColor::Green);
	}
	const FBoxSphereBounds MeshBounds = GetMesh()->Bounds;
	DrawDebugBox(GetWorld(), MeshBounds.Origin, MeshBounds.BoxExtent, FColor::Orange);
	if (StrikeMarker && StrikeMarker->IsVisible())
	{
		const FVector Extent = StrikeMarker->Bounds.BoxExtent;
		const FVector Center = StrikeMarker->GetComponentLocation() + FVector::UpVector * 5.0;
		const FQuat Facing = StrikeMarker->GetComponentQuat();
		const FVector LocalHalf = StrikeMarker->GetComponentScale().GetAbs() * 50.0;
		DrawDebugBox(GetWorld(), Center, FVector(LocalHalf.X, LocalHalf.Y, FMath::Max(5.0, Extent.Z)),
			Facing, FColor::Red);
	}
}
#endif
