// Flight effects for UScalebornFlightAnimComponent:
//  - vapour trails streaming from the wingtips in fast flight, hard banks, tricks and stoops;
//  - a spray wake when skimming low over the sea, and spray blown out by the wings when hovering low over it;
//  - dust kicked up by the wings near the ground (hovering, taking off, flaring to land) and a burst on push-off
//    and touchdown;
//  - bubbles underwater, and a burst of them when plunging in.
// Trails, dust and bubbles are soft coloured puffs (instanced spheres, M_SB_Puff); water uses the spray droplets.

#include "ScalebornFlightAnimComponent.h"

#include "Components/CapsuleComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Materials/MaterialInterface.h"

namespace
{
	float Smooth01(float X) { X = FMath::Clamp(X, 0.f, 1.f); return X * X * (3.f - 2.f * X); }
	const FLinearColor TrailColor(0.92f, 0.95f, 1.f);
	const FLinearColor BubbleColor(0.8f, 0.92f, 1.f);
}

void UScalebornFlightAnimComponent::AddPuff(const FVector& Pos, const FVector& Vel, float Life, float Size, float Grow, float Alpha,
	const FLinearColor& Color, float Drag, float Rise, bool bBubble)
{
	if (Puffs.Num() >= MaxPuffs)
	{
		return;
	}
	FPuff& P = Puffs.AddDefaulted_GetRef();
	P.Pos = Pos;
	P.Vel = Vel;
	P.Life = Life;
	P.Size = Size;
	P.Grow = Grow;
	P.Alpha = Alpha;
	P.Color = Color;
	P.Drag = Drag;
	P.Rise = Rise;
	P.bBubble = bBubble;
}

void UScalebornFlightAnimComponent::EmitDust(const FVector& Centre, float Radius, int32 Count, float Strength)
{
	// Sand blown outwards along the ground by the wings, billowing up and spreading as it slows.
	for (int32 i = 0; i < Count; ++i)
	{
		const float Angle = FMath::FRandRange(0.f, 2.f * PI);
		const FVector Out(FMath::Cos(Angle), FMath::Sin(Angle), 0.f);
		const float R = Radius * FMath::Sqrt(FMath::FRand());
		const FVector Vel = Out * FMath::FRandRange(250.f, 700.f) * Strength + FVector(0.f, 0.f, FMath::FRandRange(40.f, 180.f));
		AddPuff(Centre + Out * R + FVector(0.f, 0.f, 25.f), Vel, FMath::FRandRange(1.6f, 2.8f), FMath::FRandRange(0.5f, 1.1f),
			FMath::FRandRange(0.6f, 1.1f), 0.32f * FMath::Clamp(Strength, 0.3f, 1.f), DustColor * FMath::FRandRange(0.88f, 1.08f), 1.3f, 30.f);
	}
}

void UScalebornFlightAnimComponent::EmitBubbles(const FVector& Centre, float Radius, int32 Count)
{
	for (int32 i = 0; i < Count; ++i)
	{
		const FVector Pos = Centre + FMath::VRand() * Radius * FMath::Sqrt(FMath::FRand());
		AddPuff(Pos, FVector(0.f, 0.f, FMath::FRandRange(80.f, 220.f)) + FMath::VRand() * 60.f, FMath::FRandRange(2.5f, 5.f),
			FMath::FRandRange(0.04f, 0.13f), 0.03f, 0.55f, BubbleColor, 0.8f, 160.f, true);
	}
}

void UScalebornFlightAnimComponent::TickEffects(float DeltaTime)
{
	ACharacter* Dragon = Cast<ACharacter>(GetOwner());
	const UCharacterMovementComponent* Move = Dragon->GetCharacterMovement();
	USkeletalMeshComponent* Mesh = Dragon->GetMesh();
	if (!PuffISM)
	{
		PuffISM = NewObject<UInstancedStaticMeshComponent>(Dragon, TEXT("FlightPuffs"));
		PuffISM->SetStaticMesh(SprayMesh.LoadSynchronous());
		PuffISM->SetMaterial(0, PuffMaterial.LoadSynchronous());
		PuffISM->NumCustomDataFloats = 4;
		PuffISM->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		PuffISM->SetCastShadow(false);
		PuffISM->SetCanEverAffectNavigation(false);
		PuffISM->SetMobility(EComponentMobility::Movable);
		PuffISM->SetupAttachment(Dragon->GetRootComponent());
		PuffISM->SetUsingAbsoluteLocation(true);
		PuffISM->SetUsingAbsoluteRotation(true);
		PuffISM->SetUsingAbsoluteScale(true);
		PuffISM->RegisterComponent();
		PuffISM->SetWorldTransform(FTransform::Identity);
		Dragon->AddInstanceComponent(PuffISM);
		// The wingtips: on each side, the outermost finger tip.
		for (const TCHAR* Side : { TEXT("l"), TEXT("r") })
		{
			FName BestTip;
			float BestDist = -1.f;
			for (int32 Finger = 1; Finger <= 5; ++Finger)
			{
				const FName Bone(*FString::Printf(TEXT("DEF-wing_f%d_04_%s"), Finger, Side));
				if (Mesh->GetBoneIndex(Bone) == INDEX_NONE)
				{
					continue;
				}
				const float Dist = FVector::Dist(Mesh->GetBoneLocation(Bone), Mesh->GetBoneLocation(TEXT("DEF-pelvis")));
				if (Dist > BestDist)
				{
					BestDist = Dist;
					BestTip = Bone;
				}
			}
			if (!BestTip.IsNone())
			{
				WingTips.Add(BestTip);
				WingTipPrev.Add(Mesh->GetBoneLocation(BestTip));
			}
		}
	}

	const bool bFlying = Move->IsFlying();
	const FVector Vel = Move->Velocity;
	const float Speed = Vel.Size();
	const float Flat = FVector(Vel.X, Vel.Y, 0.f).Size();

	// Wingtip vapour trails: a thin white streak behind each tip, laid down continuously along its path.
	const bool bTrails = (bFlying || Phase == EPhase::Trick)
		&& (Speed > TrailSpeed || bDiving || (Speed > 1500.f && (FMath::Abs(BankAngle) > 30.f || Phase == EPhase::Trick)));
	for (int32 i = 0; i < WingTips.Num(); ++i)
	{
		const FVector Tip = Mesh->GetBoneLocation(WingTips[i]);
		if (bTrails)
		{
			const float K = FMath::Clamp((Speed - 1500.f) / 3000.f, 0.35f, 1.f);
			const int32 Steps = FMath::Clamp(FMath::CeilToInt(FVector::Dist(Tip, WingTipPrev[i]) / 60.f), 1, 12);
			for (int32 s = 1; s <= Steps; ++s)
			{
				AddPuff(FMath::Lerp(WingTipPrev[i], Tip, float(s) / Steps), FVector::ZeroVector, 0.75f, 0.09f, 0.35f, 0.38f * K, TrailColor, 0.f, 0.f);
			}
		}
		WingTipPrev[i] = Tip;
	}

	// Near the ground or the sea: dust, wake and downwash spray.
	const FVector Loc = Dragon->GetActorLocation();
	const float Bottom = Loc.Z - Dragon->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	float Height = 0.f;
	bool bOverWater = false;
	const bool bAirborne = bFlying || Phase == EPhase::LandClimb;
	if (bAirborne && HeightAboveSurface(Height, bOverWater) && Height < FMath::Max(SkimHeight, DownwashHeight))
	{
		const FVector Below(Loc.X, Loc.Y, Bottom - Height);
		const float Near = FMath::Clamp(1.f - Height / DownwashHeight, 0.f, 1.f);
		if (bOverWater)
		{
			SurfaceZ = Below.Z;
			if (Height < SkimHeight && Flat > 800.f)
			{
				// Skimming: a wake of spray thrown up and out from under the body, falling behind it.
				WakeCarry += Flat * 0.22f * (1.f - Height / SkimHeight) * DeltaTime;
				const FVector Side = FVector::CrossProduct(FVector::UpVector, Vel.GetSafeNormal2D());
				for (; WakeCarry >= 1.f; WakeCarry -= 1.f)
				{
					const float Lateral = FMath::FRandRange(-350.f, 350.f);
					const FVector Pos = Below + Side * Lateral - Vel.GetSafeNormal2D() * FMath::FRandRange(0.f, 300.f);
					const FVector Out = Side * FMath::Sign(Lateral) * FMath::FRandRange(200.f, 600.f);
					AddDrop(Pos, Out + FVector(0.f, 0.f, FMath::FRandRange(300.f, 950.f)) + Vel * 0.15f, FMath::FRand() < 0.08f);
				}
			}
			else if (Flat < 800.f && Height < DownwashHeight)
			{
				// Hovering low: the wing beats blow a ring of spray off the water.
				WakeCarry += 160.f * Near * DeltaTime;
				for (; WakeCarry >= 1.f; WakeCarry -= 1.f)
				{
					const float Angle = FMath::FRandRange(0.f, 2.f * PI);
					const FVector Out(FMath::Cos(Angle), FMath::Sin(Angle), 0.f);
					AddDrop(Below + Out * FMath::FRandRange(250.f, 700.f), Out * FMath::FRandRange(400.f, 900.f) + FVector(0.f, 0.f, FMath::FRandRange(80.f, 400.f)),
						FMath::FRand() < 0.15f);
				}
			}
		}
		else if (Height < DownwashHeight && (Flat < 1200.f || bGroundFlare || Phase == EPhase::LandClimb))
		{
			// Hovering, taking off or flaring low over land: the downwash raises dust.
			DustCarry += 26.f * Near * DeltaTime;
			const int32 Count = FMath::FloorToInt(DustCarry);
			if (Count > 0)
			{
				DustCarry -= Count;
				EmitDust(Below, 450.f, Count, 0.4f + 0.6f * Near);
			}
		}
	}

	// Push-off on a ground take-off: a burst of dust as the legs drive off.
	if (Phase == EPhase::LandWindup && PhaseTime > 0.55f && !bTakeOffDust)
	{
		bTakeOffDust = true;
		float GroundZ = 0.f;
		if (GroundBelow(Loc, GroundZ))
		{
			EmitDust(FVector(Loc.X, Loc.Y, GroundZ), 300.f, 90, 1.f);
		}
	}

	// Underwater: a stream of bubbles from the mouth and off the body, more when swimming hard.
	if (Move->IsSwimming() && bSubmerged)
	{
		BubbleCarry += (12.f + Speed * 0.04f) * DeltaTime;
		const int32 Count = FMath::FloorToInt(BubbleCarry);
		if (Count > 0)
		{
			BubbleCarry -= Count;
			const FVector Head = Mesh->GetBoneLocation(TEXT("DEF-head"));
			for (int32 i = 0; i < Count; ++i)
			{
				const FVector From = (FMath::FRand() < 0.4f || FlingBones.IsEmpty()) ? Head
					: Mesh->GetBoneLocation(FlingBones[FMath::RandHelper(FlingBones.Num())]);
				EmitBubbles(From, 40.f, 1);
			}
		}
	}

	TickPuffs(DeltaTime);
}

void UScalebornFlightAnimComponent::TickPuffs(float DeltaTime)
{
	if (!PuffISM || (Puffs.IsEmpty() && PuffISM->GetInstanceCount() == 0))
	{
		return;
	}
	// Bubbles pop at the surface.
	float WaterZ = 0.f;
	const bool bWater = WaterSurfaceBelow(GetOwner()->GetActorLocation(), WaterZ);
	for (int32 i = Puffs.Num() - 1; i >= 0; --i)
	{
		FPuff& P = Puffs[i];
		P.Age += DeltaTime;
		P.Vel.Z += P.Rise * DeltaTime;
		P.Vel *= FMath::Max(0.f, 1.f - P.Drag * DeltaTime);
		FVector Step = P.Vel * DeltaTime;
		if (P.bBubble)
		{
			// Bubbles wobble as they rise.
			Step += FVector(FMath::Sin(P.Age * 9.f + i), FMath::Cos(P.Age * 7.f + i), 0.f) * 18.f * DeltaTime;
		}
		P.Pos += Step;
		if (P.Age >= P.Life || (P.bBubble && bWater && P.Pos.Z >= WaterZ))
		{
			Puffs.RemoveAtSwap(i, EAllowShrinking::No);
		}
	}
	TArray<FTransform> Xf;
	Xf.Reserve(Puffs.Num());
	for (const FPuff& P : Puffs)
	{
		Xf.Emplace(FQuat::Identity, P.Pos, FVector(P.Size + P.Grow * P.Age));
	}
	PuffISM->ClearInstances();
	if (Xf.Num() > 0)
	{
		PuffISM->AddInstances(Xf, false, true);
		for (int32 i = 0; i < Puffs.Num(); ++i)
		{
			const FPuff& P = Puffs[i];
			const float T = P.Age / P.Life;
			const float A = P.Alpha * FMath::Clamp(T / 0.08f, 0.f, 1.f) * (1.f - Smooth01((T - 0.45f) / 0.55f));
			PuffISM->SetCustomDataValue(i, 0, A, false);
			PuffISM->SetCustomDataValue(i, 1, P.Color.R, false);
			PuffISM->SetCustomDataValue(i, 2, P.Color.G, false);
			PuffISM->SetCustomDataValue(i, 3, P.Color.B, false);
		}
		PuffISM->MarkRenderStateDirty();
	}
}
