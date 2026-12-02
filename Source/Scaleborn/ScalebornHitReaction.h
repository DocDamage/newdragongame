#pragma once

#include "CoreMinimal.h"
#include "Engine/DamageEvents.h"
#include "GameFramework/Actor.h"
#include "ScalebornBiteDamage.h"
#include "ScalebornGuardBreakDamage.h"

namespace ScalebornHitReaction
{
	enum class EKind : uint8 { Front, Left, Right, Heavy, Bite, Count };
	inline constexpr const TCHAR* ClipNames[] = {
		TEXT("A_SuppliedHitFront"), TEXT("A_SuppliedHitLeft"), TEXT("A_SuppliedHitRight"),
		TEXT("A_SuppliedHitHeavy"), TEXT("A_SuppliedHitBite")
	};
	static_assert(UE_ARRAY_COUNT(ClipNames) == static_cast<int32>(EKind::Count));

	inline FVector Incoming(const AActor& Victim, const AActor* Source, const FDamageEvent& Event)
	{
		if (Event.IsOfType(FPointDamageEvent::ClassID))
		{
			const auto& PointDamage = static_cast<const FPointDamageEvent&>(Event);
			const FVector Direction = -FVector(PointDamage.ShotDirection).GetSafeNormal2D();
			if (!Direction.IsNearlyZero()) return Direction;
		}
		return Source ? (Source->GetActorLocation() - Victim.GetActorLocation()).GetSafeNormal2D() : FVector::ZeroVector;
	}

	inline EKind Directional(double Front, double Side)
	{
		if (FMath::Abs(Side) <= FMath::Abs(Front)) return EKind::Front;
		return Side < 0.0 ? EKind::Left : EKind::Right;
	}

	inline EKind Select(EKind Direction, float Damage, const FDamageEvent& Event)
	{
		const TSubclassOf<UDamageType> Type = Event.DamageTypeClass;
		if (Type && Type->IsChildOf(UScalebornBiteDamage::StaticClass())) return EKind::Bite;
		if (Damage >= 32.f || (Type && Type->IsChildOf(UScalebornGuardBreakDamage::StaticClass()))) return EKind::Heavy;
		return Direction;
	}
}
