#include "ScalebornSandSlide.h"

#include "Components/DecalComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Math/RotationMatrix.h"
#include "ScalebornGroundSurface.h"
#include "ScalebornSandRenderPatch.h"

#if WITH_SCALEBORN_FOOTSTEP_LITE
#include "FSLFootstepComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "ScalebornFootstepBridge.h"
#endif

namespace
{
	using ESurface = EScalebornGroundSurface;
	const FName SurveyGround(TEXT("ScalebornReferenceTerrain"));
	constexpr int32 MaxContactMarks = 80;
	constexpr float VisibleSeconds = 18.f;
	constexpr float FadeSeconds = 9.f;

	bool CanMark(ESurface Surface, const AActor* Ground, const FVector& Normal)
	{
		return (Surface == ESurface::DrySand || Surface == ESurface::Ash || Surface == ESurface::VolcanicSand)
			&& Ground && Ground->ActorHasTag(SurveyGround) && Normal.Z >= .52;
	}

	FVector MarkForward(const ACharacter& Character)
	{
		const FVector Velocity = Character.GetVelocity();
		return Velocity.SizeSquared2D() > FMath::Square(30.f)
			? Velocity.GetSafeNormal2D() : Character.GetActorForwardVector().GetSafeNormal2D();
	}
}

void UScalebornSandSlideComponent::InitializeContactMarks()
{
	const TCHAR* Path = TEXT("/Game/Scaleborn/World/ReferenceCoast/SurfacePilot/M_SB_SandContact.M_SB_SandContact");
	UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!Base) return;
	for (const FLinearColor Tint : {FLinearColor(.58f, .37f, .20f), FLinearColor(.26f, .215f, .19f)})
	{
		for (int32 Kind = 0; Kind < 3; ++Kind)
		{
			auto* Mark = UMaterialInstanceDynamic::Create(Base, this);
			Mark->SetVectorParameterValue(TEXT("TrackTint"), Tint);
			Mark->SetScalarParameterValue(TEXT("Mirror"), Kind == 1 ? 1.f : 0.f);
			Mark->SetScalarParameterValue(TEXT("Groove"), Kind == 2 ? 1.f : 0.f);
			ContactMaterials.Add(Mark);
		}
	}
	if (ACharacter* Character = Cast<ACharacter>(GetOwner()))
	{
		BindFootstepMarks(*Character);
	}
}

void UScalebornSandSlideComponent::BindFootstepMarks(ACharacter& Character)
{
#if WITH_SCALEBORN_FOOTSTEP_LITE
	if (ScalebornFootstepBridge::IsConnected(FootstepListener.Get())) return;
	if (UFSLFootstepComponent* Footsteps = Character.FindComponentByClass<UFSLFootstepComponent>())
	{
		DisconnectFootstepMarks();
		FootstepListener = ScalebornFootstepBridge::Connect(*this, *Footsteps,
			[WeakThis = TWeakObjectPtr<UScalebornSandSlideComponent>(this)](const ScalebornFootstepBridge::FPlantedFootstep& Step)
			{
				if (UScalebornSandSlideComponent* Component = WeakThis.Get()) Component->ReceiveFootstep(Step);
			});
	}
#endif
}

void UScalebornSandSlideComponent::DisconnectFootstepMarks()
{
#if WITH_SCALEBORN_FOOTSTEP_LITE
	ScalebornFootstepBridge::Disconnect(FootstepListener.Get());
	FootstepListener = nullptr;
#endif
}

#if WITH_SCALEBORN_FOOTSTEP_LITE
void UScalebornSandSlideComponent::ReceiveFootstep(const ScalebornFootstepBridge::FPlantedFootstep& Step)
{
	const ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (!Character || ContactMaterials.Num() != 6) return;
	const UCharacterMovementComponent* Move = Character->GetCharacterMovement();
	if (ReadSliding() && Move && Move->IsMovingOnGround()) return;
	const ESurface Surface = ScalebornGroundSurface::Classify(this, Step.PhysicalMaterial, Step.GroundActor, Step.Location);
	if (CanMark(Surface, Step.GroundActor, Step.Normal))
	{
		const int32 Kind = Step.bRightFoot ? 1 : 0;
		const FVector Direction = MarkForward(*Character);
#if UE_BUILD_DEVELOPMENT && PLATFORM_WINDOWS
		if (Surface == ESurface::DrySand && RenderedTrackPatch
			&& RenderedTrackPatch->Stamp(Step.GroundActor, Kind, Step.Location, Direction)) return;
#endif
		StampContactMark(Surface, Kind, Step.Location, Step.Normal, Direction);
	}
}
#endif

void UScalebornSandSlideComponent::UpdateContactMarks(ACharacter& Character, ESurface SlideSurface, const FHitResult& Ground)
{
	if (ContactMaterials.Num() != 6) return;
	BindFootstepMarks(Character);
	if (!bSliding || !CanMark(SlideSurface, Ground.GetActor(), Ground.ImpactNormal))
	{
		bHasGroove = false;
		return;
	}
	if (!bHasGroove || FVector::DistSquared2D(LastGroove, Ground.ImpactPoint) > FMath::Square(40.f))
	{
		LastGroove = Ground.ImpactPoint;
		bHasGroove = true;
		StampContactMark(SlideSurface, 2, LastGroove, Ground.ImpactNormal, MarkForward(Character));
	}
}

void UScalebornSandSlideComponent::StampContactMark(ESurface Surface, int32 Kind, const FVector& Position,
	const FVector& Normal, const FVector& Direction)
{
	ContactMarks.RemoveAll([](const TObjectPtr<UDecalComponent>& Mark) { return !IsValid(Mark); });
	if (ContactMarks.Num() >= MaxContactMarks)
	{
		ContactMarks[0]->DestroyComponent();
		ContactMarks.RemoveAt(0);
	}
	const int32 MaterialIndex = (Surface == ESurface::DrySand ? 0 : 3) + Kind;
	const FVector Size = Kind == 2 ? FVector(7.f, 19.f, 32.f) : FVector(5.f, 7.2f, 14.f);
	const FRotator Rotation = FRotationMatrix::MakeFromXZ(-Normal, Direction).Rotator();
	auto* Mark = UGameplayStatics::SpawnDecalAtLocation(this, ContactMaterials[MaterialIndex], Size, Position, Rotation);
	if (!Mark) return;
	Mark->SetFadeScreenSize(.0006f);
	Mark->SetFadeOut(VisibleSeconds, FadeSeconds, false);
	Mark->SetLifeSpan(VisibleSeconds + FadeSeconds + 1.f);
	ContactMarks.Add(Mark);
}
