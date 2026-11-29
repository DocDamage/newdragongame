#include "ScalebornCapeFlourish.h"

#include "ChaosCloth/ChaosClothConfig.h"
#include "ChaosCloth/ChaosClothingSimulationInteractor.h"
#include "ClothingAsset.h"
#include "ClothingSimulationInteractor.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/Character.h"

namespace CapeFlourish
{
	const FName CapeComponent(TEXT("ScarlettCape"));   // created by UScalebornOutfitComponent

	constexpr float WhipTime = 0.3f;           // the swirl starts part-way into the backflip
	constexpr float SpinTime = 0.78f;          // the backflip: keep the harder spin reaction this long
	constexpr float WhipFictitiousScale = 2.4f;

	constexpr float SwirlTime = 0.45f;         // a quick sweep: a dismount drop lasts barely a second
	constexpr float SwirlTurnDegrees = 100.f;  // from out at her side round to streaming behind (never across her front)
	constexpr double SwirlPull = 1500.0;       // cm/s^2 of steered "gravity" pulling the cape outward
	// Vertical part of the steered gravity while she falls. She drops at full gravity, so a cape with no downward pull
	// shoots up and piles onto her shoulders; keeping most of gravity lets the back pull stream it out level behind
	// her, lifting a little as it would in the air rushing past.
	constexpr double SwirlLift = -400.0;
	// The cape's painted max distance runs from 0 at the collar to only 7 cm at the hem (and its anim drive holds it to
	// the skinned shape), which is right in the saddle, where nothing collides it with the dragon. In the air the
	// painted profile is scaled up so the hem can swing right out: the collar stays pinned and it can stream.
	constexpr float LooseMaxDistance = 30.f;   // hem 7 cm -> 2.1 m: enough to swing out level behind her

	constexpr float FlareTime = 1.0f;
	constexpr double FlarePull = 1500.0;       // out behind her on landing
	constexpr double FlareLift = 600.0;
}

UChaosClothingInteractor* FScalebornCapeFlourish::FindInteractor(const ACharacter& Rider)
{
	if (!Cape.IsValid())
	{
		TInlineComponentArray<USkeletalMeshComponent*> Meshes(&Rider);
		for (USkeletalMeshComponent* Mesh : Meshes)
		{
			if (Mesh->GetFName() == CapeFlourish::CapeComponent)
			{
				Cape = Mesh;
				break;
			}
		}
	}
	USkeletalMeshComponent* CapeMesh = Cape.Get();
	const USkeletalMesh* Asset = CapeMesh ? CapeMesh->GetSkeletalMeshAsset() : nullptr;
	UClothingSimulationInteractor* Simulation = CapeMesh ? CapeMesh->GetClothingSimulationInteractor() : nullptr;
	if (!Asset || !Simulation || Asset->GetMeshClothingAssets().IsEmpty())
	{
		return nullptr;
	}
	const UClothingAssetCommon* Cloth = Cast<UClothingAssetCommon>(Asset->GetMeshClothingAssets()[0]);
	if (!Cloth)
	{
		return nullptr;
	}
	if (!bHaveDefaults)
	{
		if (const UChaosClothConfig* Config = Cloth->GetClothConfig<UChaosClothConfig>())
		{
			LinearVelocityScale = Config->LinearVelocityScale;
			AngularVelocityScale = Config->AngularVelocityScale;
			FictitiousAngularScale = Config->FictitiousAngularScale;
			GravityScale = Config->GravityScale;
			bGravityOverridden = Config->bUseGravityOverride;
			Gravity = Config->Gravity;
			AnimDriveStiffness = FVector2D(Config->AnimDriveStiffness.Low, Config->AnimDriveStiffness.High);
			AnimDriveDamping = FVector2D(Config->AnimDriveDamping.Low, Config->AnimDriveDamping.High);
			MaxDistanceScale = CapeMesh->GetClothMaxDistanceScale();
			bHaveDefaults = true;
		}
	}
	return Cast<UChaosClothingInteractor>(Simulation->GetClothingInteractor(Cloth->GetFName()));
}

FVector FScalebornCapeFlourish::BodyBack(const ACharacter& Rider) const
{
	// From the body, not the actor: dismount flips carry a mesh rotation, so the actor's facing can point into her.
	const USkeletalMeshComponent* Body = Cape.IsValid() ? Cast<USkeletalMeshComponent>(Cape->GetAttachParent()) : nullptr;
	if (Body && Body->DoesSocketExist(TEXT("clavicle_l")) && Body->DoesSocketExist(TEXT("neck_01")))
	{
		const FVector Right = Body->GetSocketLocation(TEXT("clavicle_r")) - Body->GetSocketLocation(TEXT("clavicle_l"));
		const FVector Up = Body->GetSocketLocation(TEXT("neck_01")) - Body->GetSocketLocation(TEXT("pelvis"));
		const FVector Back = -FVector::CrossProduct(Right, Up).GetSafeNormal2D();
		if (!Back.IsNearlyZero())
		{
			return Back;
		}
	}
	return -Rider.GetActorForwardVector().GetSafeNormal2D();
}

void FScalebornCapeFlourish::Loosen(UChaosClothingInteractor& Cloth, float Amount) const
{
	Cloth.SetAnimDrive(AnimDriveStiffness * (1.f - Amount), AnimDriveDamping * (1.f - Amount));
	if (USkeletalMeshComponent* CapeMesh = Cape.Get())
	{
		CapeMesh->SetClothMaxDistanceScale(FMath::Lerp(MaxDistanceScale, MaxDistanceScale * CapeFlourish::LooseMaxDistance, Amount));
	}
}

void FScalebornCapeFlourish::Restore(UChaosClothingInteractor& Cloth) const
{
	Cloth.SetVelocityScale(LinearVelocityScale, AngularVelocityScale, FictitiousAngularScale);
	Cloth.SetGravity(GravityScale, bGravityOverridden, Gravity);
	Loosen(Cloth, 0.f);
}

void FScalebornCapeFlourish::Start(ACharacter& Rider, EStage NewStage)
{
	UChaosClothingInteractor* Cloth = FindInteractor(Rider);
	if (!Cloth || NewStage == EStage::None || !bHaveDefaults)
	{
		Stop();
		return;
	}
	Stage = NewStage;
	Elapsed = 0.f;
	StartForward = Rider.GetActorForwardVector().GetSafeNormal2D();
	Restore(*Cloth);
	if (Stage == EStage::Whip || Stage == EStage::Swirl)
	{
		// The backflip is still turning when the swirl takes over: keep the harder spin reaction until it ends.
		Cloth->SetVelocityScale(LinearVelocityScale, FMath::Max(AngularVelocityScale, 1.f), CapeFlourish::WhipFictitiousScale);
		Loosen(*Cloth, 1.f);
	}
	Tick(Rider, 0.f);
}

void FScalebornCapeFlourish::Tick(const ACharacter& Rider, float DeltaTime)
{
	if (Stage == EStage::None)
	{
		return;
	}
	UChaosClothingInteractor* Cloth = FindInteractor(Rider);
	if (!Cloth)
	{
		Stage = EStage::None;
		return;
	}
	Elapsed += DeltaTime;
	if (Stage == EStage::Whip)
	{
		if (Elapsed >= CapeFlourish::WhipTime)
		{
			Start(const_cast<ACharacter&>(Rider), EStage::Swirl);
		}
		return;
	}
	const FVector Back = BodyBack(Rider);
	if (Stage == EStage::Swirl)
	{
		// Pull the cape out to her side and sweep that pull round to behind her, then hold it
		// streaming out behind and up while she falls.
		const float Turn = FMath::SmoothStep(0.f, 1.f, FMath::Clamp(Elapsed / CapeFlourish::SwirlTime, 0.f, 1.f));
		const FVector Out = Back.RotateAngleAxis(-CapeFlourish::SwirlTurnDegrees * (1.f - Turn), FVector::UpVector);
		const FVector Pull = Out * CapeFlourish::SwirlPull + FVector::UpVector * CapeFlourish::SwirlLift;
		if (Elapsed - DeltaTime < CapeFlourish::SpinTime - CapeFlourish::WhipTime && Elapsed >= CapeFlourish::SpinTime - CapeFlourish::WhipTime)
		{
			Cloth->SetVelocityScale(LinearVelocityScale, AngularVelocityScale, FictitiousAngularScale);
		}
		Loosen(*Cloth, 1.f);
		Cloth->SetGravity(1.f, true, Pull);
		return;
	}
	// Flare: the cape billows out behind her as she lands, then the pull dies away and gravity takes it back down.
	const float Fade = 1.f - FMath::SmoothStep(0.3f, 1.f, Elapsed / CapeFlourish::FlareTime);
	if (Fade <= 0.f)
	{
		Stop();
		return;
	}
	const FVector Pull = (Back * CapeFlourish::FlarePull + FVector::UpVector * CapeFlourish::FlareLift) * Fade
		+ FVector(0.0, 0.0, -980.665) * (1.f - Fade);
	Loosen(*Cloth, Fade);
	Cloth->SetGravity(1.f, true, Pull);
}

void FScalebornCapeFlourish::Stop()
{
	if (USkeletalMeshComponent* CapeMesh = Cape.Get(); CapeMesh && bHaveDefaults)
	{
		if (UClothingSimulationInteractor* Simulation = CapeMesh->GetClothingSimulationInteractor())
		{
			const USkeletalMesh* Asset = CapeMesh->GetSkeletalMeshAsset();
			if (Asset && !Asset->GetMeshClothingAssets().IsEmpty())
			{
				if (UChaosClothingInteractor* Cloth = Cast<UChaosClothingInteractor>(
					Simulation->GetClothingInteractor(Asset->GetMeshClothingAssets()[0]->GetFName())))
				{
					Restore(*Cloth);
				}
			}
		}
	}
	Stage = EStage::None;
}
