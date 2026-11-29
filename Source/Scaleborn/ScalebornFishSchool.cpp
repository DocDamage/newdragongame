#include "ScalebornFishSchool.h"
#include "ScalebornFishGroup.h"

#include "Components/BoxComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/Volume.h"
#include "GameFramework/PlayerController.h"
#include "HAL/PlatformTime.h"
#include "Materials/MaterialInterface.h"

AScalebornFishSchool::AScalebornFishSchool()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PrePhysics;

	HomeVolume = CreateDefaultSubobject<UBoxComponent>(TEXT("HomeVolume"));
	HomeVolume->SetBoxExtent(FVector(1000.f, 1000.f, 300.f));
	HomeVolume->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	HomeVolume->SetGenerateOverlapEvents(false);
	HomeVolume->SetHiddenInGame(true);
	HomeVolume->ShapeColor = FColor(40, 160, 255);
	RootComponent = HomeVolume;

	FishInstances = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("FishInstances"));
	FishInstances->SetupAttachment(HomeVolume);
	FishInstances->SetUsingAbsoluteLocation(true);
	FishInstances->SetUsingAbsoluteRotation(true);
	FishInstances->SetUsingAbsoluteScale(true);
	FishInstances->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	FishInstances->SetGenerateOverlapEvents(false);
	FishInstances->SetCanEverAffectNavigation(false);
	FishInstances->SetCastShadow(false);
	FishInstances->SetMobility(EComponentMobility::Movable);
	FishInstances->NumCustomDataFloats = 2;
}

void AScalebornFishSchool::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	FishInstances->SetStaticMesh(FishMesh);
	if (FishMaterial)
	{
		FishInstances->SetMaterial(0, FishMaterial);
	}
	FishInstances->SetCullDistances(FMath::RoundToInt(CullDistance * 0.85f), FMath::RoundToInt(CullDistance));
}

void AScalebornFishSchool::BeginPlay()
{
	Super::BeginPlay();
	if (FishInstances->GetStaticMesh() != FishMesh)
	{
		FishInstances->SetStaticMesh(FishMesh);
	}
	if (FishMaterial && FishInstances->GetMaterial(0) != FishMaterial)
	{
		FishInstances->SetMaterial(0, FishMaterial);
	}
	Rng.Initialize((int32)(GetActorLocation().X * 7.0 + GetActorLocation().Y * 13.0) ^ 0x5F15);
	const FVector E = HomeVolume->GetScaledBoxExtent();
	const FVector C = HomeVolume->GetComponentLocation();
	HomeBox = FBox(C - E, C + E);
	// Never above the water line, whatever the box says.
	HomeBox.Max.Z = FMath::Min(HomeBox.Max.Z, WaterSurfaceZ - SurfaceMargin);
	BuildFloorGrid();
	SpawnFish();
	PickGoal();
	PushInstances();
}

FVector AScalebornFishSchool::RandomPointInHome(FRandomStream& R) const
{
	for (int32 Try = 0; Try < 24; ++Try)
	{
		FVector P(R.FRandRange(HomeBox.Min.X, HomeBox.Max.X), R.FRandRange(HomeBox.Min.Y, HomeBox.Max.Y), 0.f);
		const float Lo = FMath::Max(HomeBox.Min.Z, FloorZAt(P) + FloorMargin + 40.f);
		const float Hi = HomeBox.Max.Z - 30.f;
		if (Hi > Lo + MinWaterRoom)
		{
			P.Z = R.FRandRange(Lo, Hi);
			return P;
		}
	}
	return FVector(HomeBox.GetCenter().X, HomeBox.GetCenter().Y, HomeBox.Max.Z - 60.f);
}

void AScalebornFishSchool::BuildFloorGrid()
{
	const int32 N = FloorGridCells;
	FloorGrid.SetNumUninitialized(N * N);
	UWorld* W = GetWorld();
	FCollisionQueryParams Q(SCENE_QUERY_STAT(FishFloor), true, this);
	// Water bodies and the swim PhysicsVolume must not count as floor: trace static geometry only.
	FCollisionObjectQueryParams Obj;
	Obj.AddObjectTypesToQuery(ECC_WorldStatic);
	for (int32 iy = 0; iy < N; ++iy)
	{
		for (int32 ix = 0; ix < N; ++ix)
		{
			const float X = FMath::Lerp(HomeBox.Min.X, HomeBox.Max.X, (ix + 0.5f) / N);
			const float Y = FMath::Lerp(HomeBox.Min.Y, HomeBox.Max.Y, (iy + 0.5f) / N);
			float Floor = HomeBox.Min.Z - 10000.f;
			TArray<FHitResult> Hits;
			// From above the water: rocks and the beach count as floor at their top. Pier decks do too (fish keep
			// out from under them), which is safer than tracing from under the surface, where a trace starting
			// inside a rock with only complex collision would miss it and let fish swim through.
			if (W && W->LineTraceMultiByObjectType(Hits, FVector(X, Y, WaterSurfaceZ + 3000.f), FVector(X, Y, HomeBox.Min.Z - 5000.f), Obj, Q))
			{
				for (const FHitResult& H : Hits)
				{
					const UPrimitiveComponent* Comp = H.GetComponent();
					if (!Comp || Cast<AVolume>(Comp->GetOwner()) || (Comp->GetOwner() && Comp->GetOwner()->GetClass()->GetName().Contains(TEXT("Water")))
						|| Comp->GetCollisionResponseToChannel(ECC_Pawn) != ECR_Block)
					{
						continue;     // volumes, water surfaces and other non-solid things are not the floor
					}
					Floor = H.ImpactPoint.Z;
					break;
				}
			}
			FloorGrid[iy * N + ix] = Floor;
		}
	}
	// Each cell keeps the highest floor of itself and its neighbours, so fish between samples stay clear of humps.
	TArray<float> Src = FloorGrid;
	for (int32 iy = 0; iy < N; ++iy)
	{
		for (int32 ix = 0; ix < N; ++ix)
		{
			float M = Src[iy * N + ix];
			for (int32 dy = -1; dy <= 1; ++dy)
			{
				for (int32 dx = -1; dx <= 1; ++dx)
				{
					const int32 jx = ix + dx, jy = iy + dy;
					if (jx >= 0 && jy >= 0 && jx < N && jy < N)
					{
						M = FMath::Max(M, Src[jy * N + jx]);
					}
				}
			}
			FloorGrid[iy * N + ix] = M;
		}
	}
}

float AScalebornFishSchool::FloorZAt(const FVector& P) const
{
	const int32 N = FloorGridCells;
	if (FloorGrid.Num() != N * N)
	{
		return -1e6f;
	}
	const FVector S = HomeBox.GetSize();
	const float Fx = FMath::Clamp((P.X - HomeBox.Min.X) / FMath::Max(S.X, 1.f) * N - 0.5f, 0.f, N - 1.001f);
	const float Fy = FMath::Clamp((P.Y - HomeBox.Min.Y) / FMath::Max(S.Y, 1.f) * N - 0.5f, 0.f, N - 1.001f);
	const int32 X0 = FMath::FloorToInt(Fx), Y0 = FMath::FloorToInt(Fy);
	const int32 X1 = FMath::Min(X0 + 1, N - 1), Y1 = FMath::Min(Y0 + 1, N - 1);
	const float Ax = Fx - X0, Ay = Fy - Y0;
	const float A = FMath::Lerp(FloorGrid[Y0 * N + X0], FloorGrid[Y0 * N + X1], Ax);
	const float B = FMath::Lerp(FloorGrid[Y1 * N + X0], FloorGrid[Y1 * N + X1], Ax);
	return FMath::Lerp(A, B, Ay);
}

void AScalebornFishSchool::SpawnFish()
{
	Fish.SetNum(FishCount);
	// Start as one loose school round a point, all heading roughly the same way.
	const FVector Start = RandomPointInHome(Rng);
	const float Heading = Rng.FRandRange(0.f, 2.f * PI);
	const FVector Dir(FMath::Cos(Heading), FMath::Sin(Heading), 0.f);
	for (FFish& F : Fish)
	{
		F.Pos = Start;
		for (int32 Try = 0; Try < 12; ++Try)
		{
			const FVector P = Start + FVector(Rng.FRandRange(-1.f, 1.f), Rng.FRandRange(-1.f, 1.f), Rng.FRandRange(-0.3f, 0.3f)) * 300.f;
			if (FloorZAt(P) + FloorMargin < HomeBox.Max.Z - MinWaterRoom)
			{
				F.Pos = P;
				break;
			}
		}
		F.FleeBias = FVector(Rng.FRandRange(-1.f, 1.f), Rng.FRandRange(-1.f, 1.f), Rng.FRandRange(-0.4f, 0.4f)).GetSafeNormal();
		F.Pos.Z = FMath::Clamp(F.Pos.Z, FloorZAt(F.Pos) + FloorMargin + 20.f, HomeBox.Max.Z - 20.f);
		F.Scale = Rng.FRandRange(ScaleRange.X, ScaleRange.Y);
		F.SpeedBias = Rng.FRandRange(0.88f, 1.12f);
		F.Vel = (Dir + FVector(Rng.FRandRange(-0.2f, 0.2f), Rng.FRandRange(-0.2f, 0.2f), 0.f)).GetSafeNormal() * CruiseSpeed * F.SpeedBias;
		F.Phase = Rng.FRandRange(0.f, 2.f * PI);
		F.Rot = F.Vel.ToOrientationQuat();
	}
	InstanceXf.SetNum(Fish.Num());
	InstanceData.SetNumZeroed(Fish.Num() * 2);
	FishInstances->ClearInstances();
	FishInstances->SetNumCustomDataFloats(2);
	TArray<FTransform> Xf;
	Xf.Init(FTransform::Identity, Fish.Num());
	for (int32 i = 0; i < Fish.Num(); ++i)
	{
		Xf[i] = FTransform(FQuat::Identity, Fish[i].Pos, FVector(Fish[i].Scale));
	}
	FishInstances->AddInstances(Xf, false, true);
}

void AScalebornFishSchool::PickGoal()
{
	Goal = RandomPointInHome(Rng);
	GoalTimer = GoalChangeTime * Rng.FRandRange(0.7f, 1.3f);
}

void AScalebornFishSchool::StartleAt(FVector Location, float Radius, float Strength)
{
	for (FFish& F : Fish)
	{
		const FVector D = F.Pos - Location;
		const float Dist = D.Size();
		if (Dist < Radius)
		{
			const float P = FMath::Clamp(Strength * (1.2f - Dist / Radius), 0.f, 1.f);
			if (P > F.Panic)
			{
				F.Panic = P;
				FVector Away = FVector(D.X, D.Y, D.Z * 0.3f).GetSafeNormal();
				if (Away.IsNearlyZero())
				{
					Away = F.Vel.GetSafeNormal();
				}
				F.Flee = Away;
			}
		}
	}
}

void AScalebornFishSchool::StartleAllSchools(const UObject* WorldContext, FVector Location, float Radius, float Strength)
{
	UWorld* W = WorldContext ? WorldContext->GetWorld() : nullptr;
	if (!W)
	{
		return;
	}
	for (TActorIterator<AScalebornFishSchool> It(W); It; ++It)
	{
		It->StartleAt(Location, Radius, Strength);
	}
}

void AScalebornFishSchool::GatherThreats(float DeltaTime)
{
	UWorld* W = GetWorld();
	CandidateTimer -= DeltaTime;
	if (CandidateTimer <= 0.f)
	{
		CandidateTimer = 1.f;
		ThreatCandidates.Reset();
		for (TActorIterator<APawn> It(W); It; ++It)
		{
			ThreatCandidates.Add(*It);
		}
	}
	Threats.Reset();
	const float SafeDt = FMath::Max(DeltaTime, 1e-3f);
	for (const TWeakObjectPtr<APawn>& Wp : ThreatCandidates)
	{
		APawn* P = Wp.Get();
		if (!P || P->IsHidden())
		{
			continue;
		}
		const FVector L = P->GetActorLocation();
		const bool bDragon = P->ActorHasTag(TEXT("ScalebornDragon"));
		float Radius = ScareRadius * (bDragon ? DragonScareScale : 1.f);
		// Cheap reject: far from the home box.
		if (FVector::DistSquared2D(L, HomeBox.GetClosestPointTo(L)) > FMath::Square(Radius + SplashRadius))
		{
			PrevThreatZ.Remove(Wp);
			continue;
		}
		const float* PrevZ = PrevThreatZ.Find(Wp);
		const float Vz = PrevZ ? (L.Z - *PrevZ) / SafeDt : 0.f;
		PrevThreatZ.Add(Wp, L.Z);
		const bool bInWater = L.Z < WaterSurfaceZ + ThreatHeightAboveSurface;
		const bool bSplash = FMath::Abs(Vz) > SplashSpeed && L.Z < WaterSurfaceZ + ThreatHeightAboveSurface + 400.f;
		if (bSplash)
		{
			// A splash startles everything around it at once, not just the fish it passes.
			StartleAt(FVector(L.X, L.Y, FMath::Min(L.Z, WaterSurfaceZ)), SplashRadius * (bDragon ? 1.3f : 1.f), 1.f);
		}
		if (!bInWater && !bSplash)
		{
			continue;
		}
		FVector Vel = P->GetVelocity();
		// The pawn's body reaches into the water from above: treat it as sitting just under the surface.
		Threats.Add({ FVector(L.X, L.Y, FMath::Min(L.Z, WaterSurfaceZ - 40.f)), Vel, Radius });
	}
	// Predator fish (sharks in AScalebornFishGroup with bIsPredator) scare the school too.
	TArray<FVector4> Predators;
	AScalebornFishGroup::GatherPredators(W, HomeBox.GetCenter(), HomeBox.GetExtent().Size(), Predators);
	for (const FVector4& Pr : Predators)
	{
		Threats.Add({ FVector(Pr), FVector::ZeroVector, (float)Pr.W });
	}
}

void AScalebornFishSchool::Simulate(float Dt)
{
	const int32 N = Fish.Num();
	const float NR2 = NeighbourRadius * NeighbourRadius;
	const float SR2 = SeparationRadius * SeparationRadius;
	const float Ceiling = HomeBox.Max.Z;

	GoalTimer -= Dt;
	FVector Center = GetSchoolCenter();
	if (GoalTimer <= 0.f || FVector::DistSquared(Center, Goal) < FMath::Square(250.f))
	{
		PickGoal();
	}

	// Threat proximity per fish: panic and a flee direction.
	for (FFish& F : Fish)
	{
		for (const FThreat& T : Threats)
		{
			const FVector D = F.Pos - T.Pos;
			const float Dist = D.Size();
			if (Dist < T.Radius)
			{
				const float P = FMath::Clamp(1.25f - Dist / T.Radius, 0.f, 1.f);
				// Away from the threat, and away from where it is heading.
				FVector Away = FVector(D.X, D.Y, D.Z * 0.25f).GetSafeNormal() + T.Vel.GetSafeNormal2D() * 0.35f * P;
				Away = Away.GetSafeNormal();
				if (P >= F.Panic - 0.05f)
				{
					F.Flee = Away;
				}
				F.Panic = FMath::Max(F.Panic, P);
			}
		}
	}

	for (int32 i = 0; i < N; ++i)
	{
		FFish& F = Fish[i];
		FVector Coh = FVector::ZeroVector, Ali = FVector::ZeroVector, Sep = FVector::ZeroVector;
		int32 Count = 0;
		for (int32 j = 0; j < N; ++j)
		{
			if (i == j)
			{
				continue;
			}
			const FFish& O = Fish[j];
			const FVector D = O.Pos - F.Pos;
			const float D2 = D.SizeSquared();
			if (D2 < NR2)
			{
				Coh += O.Pos;
				Ali += O.Vel;
				++Count;
				// Panic spreads through the school a little: a fleeing neighbour makes this one nervous.
				if (O.Panic > F.Panic + 0.25f && D2 < SR2 * 4.f)
				{
					F.Panic = FMath::Max(F.Panic, O.Panic * 0.6f);
					if (F.Flee.IsNearlyZero())
					{
						F.Flee = O.Flee;
					}
				}
				if (D2 < SR2 && D2 > 1.f)
				{
					Sep -= D / D2 * SeparationRadius;   // 1/d falloff
				}
			}
		}
		const float Calm = 1.f - F.Panic;
		const float Cruise = CruiseSpeed * F.SpeedBias;
		FVector Acc = FVector::ZeroVector;
		if (Count > 0)
		{
			Coh = (Coh / Count - F.Pos);
			Acc += Coh.GetClampedToMaxSize(NeighbourRadius) / NeighbourRadius * MaxAccel * CohesionWeight * (0.15f + 0.85f * Calm);
			const FVector AvgV = Ali / Count;
			Acc += (AvgV - F.Vel).GetClampedToMaxSize(Cruise) / Cruise * MaxAccel * AlignmentWeight * (0.2f + 0.8f * Calm);
		}
		Acc += Sep.GetClampedToMaxSize(4.f) * 0.25f * MaxAccel * SeparationWeight;

		// The roaming goal turns the whole school together; loners far from the centre head back to the school.
		const FVector ToGoal = Goal - F.Pos;
		Acc += ToGoal.GetSafeNormal() * MaxAccel * GoalWeight * Calm;
		const FVector ToCenter = Center - F.Pos;
		if (ToCenter.SizeSquared() > FMath::Square(NeighbourRadius * 1.5f))
		{
			Acc += ToCenter.GetSafeNormal() * MaxAccel * RegroupWeight * Calm;
		}

		// Keep cruising speed and stay mostly level.
		const float Speed = F.Vel.Size();
		const FVector Fwd = Speed > 1.f ? F.Vel / Speed : F.Rot.GetForwardVector();
		Acc += Fwd * (Cruise - Speed) * 1.5f * Calm;
		Acc.Z -= F.Vel.Z * 0.8f;

		// Flee.
		if (F.Panic > 0.01f && !F.Flee.IsNearlyZero())
		{
			// Each fish breaks off at its own angle, so the school bursts apart instead of fleeing as one block.
			Acc += (F.Flee + F.FleeBias * FleeSpread).GetSafeNormal() * PanicAccel * F.Panic;
		}

		// Home volume (soft), surface and floor (stiff).
		const float Margin = 250.f;
		const FVector P = F.Pos;
		auto Push = [&](float Over, float Axis) { return FMath::Clamp(Over / Margin, 0.f, 3.f) * MaxAccel * 2.f * Axis; };
		Acc.X += Push(HomeBox.Min.X + Margin - P.X, 1.f) + Push(P.X - (HomeBox.Max.X - Margin), -1.f);
		Acc.Y += Push(HomeBox.Min.Y + Margin - P.Y, 1.f) + Push(P.Y - (HomeBox.Max.Y - Margin), -1.f);
		const float Floor = FloorZAt(P) + FloorMargin;
		const float Lo = FMath::Max(Floor, HomeBox.Min.Z);
		const float Band = 120.f;
		Acc.Z += FMath::Clamp((Lo + Band - P.Z) / Band, 0.f, 3.f) * MaxAccel * 3.f;
		Acc.Z -= FMath::Clamp((P.Z - (Ceiling - Band)) / Band, 0.f, 3.f) * MaxAccel * 3.f;
		// Shallow ground ahead: steer back towards deeper water at the goal.
		const FVector Ahead = P + Fwd * 300.f;
		if (FloorZAt(Ahead) + FloorMargin > Ceiling - MinWaterRoom)
		{
			Acc += (Goal - P).GetSafeNormal2D() * MaxAccel * 3.f;
		}

		const float AccLimit = FMath::Lerp(MaxAccel * 3.f, PanicAccel * 1.5f, F.Panic);
		Acc = Acc.GetClampedToMaxSize(AccLimit);
		const FVector PrevFwd = Fwd;
		F.Vel += Acc * Dt;
		const float Top = FMath::Lerp(MaxSpeed * F.SpeedBias, PanicSpeed, F.Panic);
		float NewSpeed = F.Vel.Size();
		if (NewSpeed > Top)
		{
			F.Vel *= Top / NewSpeed;
		}
		else if (NewSpeed < MinSpeed)
		{
			F.Vel = (NewSpeed > 1.f ? F.Vel / NewSpeed : Fwd) * MinSpeed;
		}
		// Keep the climb angle shallow (fish don't swim straight up).
		const float H = F.Vel.Size2D();
		F.Vel.Z = FMath::Clamp(F.Vel.Z, -H * 0.5f, H * 0.5f);
		const FVector OldPos = F.Pos;
		F.Pos += F.Vel * Dt;
		// Water too shallow here (a sand bar or the beach inside the box): don't go in, turn back towards the goal.
		const float NewFloor = FloorZAt(F.Pos);
		if (NewFloor + FloorMargin > Ceiling - MinWaterRoom * 0.5f && NewFloor > FloorZAt(OldPos))   // shallower and too shallow
		{
			F.Pos.X = OldPos.X;
			F.Pos.Y = OldPos.Y;
			const FVector Back = (Goal - OldPos).GetSafeNormal2D();
			F.Vel = (Back * 0.7f + F.Vel.GetSafeNormal2D() * -0.3f).GetSafeNormal() * F.Vel.Size();
		}

		// Hard limits: never break the surface or go into the sand.
		const float HalfH = 12.f * F.Scale;
		const float FloorHere = FloorZAt(F.Pos) + FloorMargin + HalfH;
		const float CeilHere = Ceiling - HalfH;
		if (F.Pos.Z > CeilHere)
		{
			F.Pos.Z = CeilHere;
			F.Vel.Z = FMath::Min(F.Vel.Z, 0.f);
		}
		if (F.Pos.Z < FloorHere)
		{
			F.Pos.Z = FMath::Min(FloorHere, CeilHere);
			F.Vel.Z = FMath::Max(F.Vel.Z, 0.f);
		}
		const FBox Outer = HomeBox.ExpandBy(FVector(Margin * 2.f, Margin * 2.f, 0.f));
		F.Pos.X = FMath::Clamp(F.Pos.X, Outer.Min.X, Outer.Max.X);
		F.Pos.Y = FMath::Clamp(F.Pos.Y, Outer.Min.Y, Outer.Max.Y);
		MaxTopZSeen = FMath::Max(MaxTopZSeen, F.Pos.Z + HalfH);
		MinFloorClearanceSeen = FMath::Min(MinFloorClearanceSeen, F.Pos.Z - HalfH - FloorZAt(F.Pos));

		// Orientation: face the velocity, bank into turns; tail beats faster with speed and while turning.
		const FVector NewFwd = F.Vel.GetSafeNormal();
		const float TurnRate = FMath::Atan2(FVector::CrossProduct(PrevFwd, NewFwd).Z, FVector::DotProduct(PrevFwd, NewFwd)) / FMath::Max(Dt, 1e-3f);
		F.Roll = FMath::FInterpTo(F.Roll, FMath::Clamp(TurnRate * 18.f, -35.f, 35.f), Dt, 4.f);
		const FQuat Target = NewFwd.ToOrientationQuat() * FQuat(FVector::ForwardVector, FMath::DegreesToRadians(F.Roll));
		F.Rot = FQuat::Slerp(F.Rot, Target, FMath::Clamp(Dt * 8.f, 0.f, 1.f));
		const float SpeedRatio = F.Vel.Size() / FMath::Max(CruiseSpeed, 1.f);
		F.Phase = FMath::Fmod(F.Phase + 2.f * PI * TailBeatHz * FMath::Clamp(SpeedRatio, 0.6f, 3.5f) * Dt, 2.f * PI * 64.f);
		F.TailAmp = FMath::FInterpTo(F.TailAmp, FMath::Clamp(0.8f + FMath::Abs(TurnRate) * 0.35f + F.Panic * 0.5f, 0.8f, 1.6f), Dt, 6.f);

		F.Panic = FMath::Max(0.f, F.Panic - Dt / FMath::Max(PanicFadeTime, 0.1f));
		if (F.Panic <= 0.f)
		{
			F.Flee = FVector::ZeroVector;
		}
	}
	++SimSteps;
}

void AScalebornFishSchool::PushInstances()
{
	const double Now = GetWorld()->GetTimeSeconds();
	const FQuat MeshFix(FVector::UpVector, FMath::DegreesToRadians(MeshYawOffset));
	for (int32 i = 0; i < Fish.Num(); ++i)
	{
		const FFish& F = Fish[i];
		InstanceXf[i] = FTransform(F.Rot * MeshFix, F.Pos, FVector(F.EatenUntil > Now ? 0.f : F.Scale));
		InstanceData[i * 2 + 0] = F.Phase;
		InstanceData[i * 2 + 1] = F.TailAmp;
	}
	FishInstances->BatchUpdateInstancesTransforms(0, InstanceXf, true, false, false);
	// The ISM instance-data manager picks up per-instance changes; no render-state rebuild needed.
	FishInstances->SetCustomData(0, Fish.Num() - 1, InstanceData, false);
}

int32 AScalebornFishSchool::FindCatchableFish(const FVector& Location, float& InOutDistanceSquared) const
{
	int32 Best = INDEX_NONE;
	const double Now = GetWorld()->GetTimeSeconds();
	for (int32 Index = 0; Index < Fish.Num(); ++Index)
	{
		const FFish& F = Fish[Index];
		const float DistanceSquared = FVector::DistSquared(F.Pos, Location);
		if (F.EatenUntil <= Now && DistanceSquared < InOutDistanceSquared)
		{
			InOutDistanceSquared = DistanceSquared;
			Best = Index;
		}
	}
	return Best;
}

bool AScalebornFishSchool::CatchFishForDragon(int32 Index)
{
	if (!Fish.IsValidIndex(Index))
	{
		return false;
	}
	FFish& F = Fish[Index];
	const double Now = GetWorld()->GetTimeSeconds();
	if (F.EatenUntil > Now)
	{
		return false;
	}
	F.EatenUntil = Now + 20.0;
	FishInstances->UpdateInstanceTransform(Index, FTransform(FQuat::Identity, F.Pos, FVector::ZeroVector), true, true);
	return true;
}

void AScalebornFishSchool::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (Fish.Num() == 0 || DeltaTime <= 0.f)
	{
		return;
	}
	const double T0 = FPlatformTime::Seconds();
	GatherThreats(DeltaTime);

	// Nobody is looking and nothing is near: tick slowly. Shadows only while a camera is close.
	float ViewDist2 = TNumericLimits<float>::Max();
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		const APlayerController* PC = It->Get();
		FVector ViewLoc; FRotator ViewRot;
		if (PC)
		{
			PC->GetPlayerViewPoint(ViewLoc, ViewRot);
			ViewDist2 = FMath::Min(ViewDist2, (float)FVector::DistSquared(ViewLoc, HomeBox.GetClosestPointTo(ViewLoc)));
		}
	}
	const bool bWantShadows = ShadowDistance > 0.f && ViewDist2 < FMath::Square(ShadowDistance);
	if (bWantShadows != bShadowsOn)
	{
		bShadowsOn = bWantShadows;
		FishInstances->SetCastShadow(bShadowsOn);
	}
	const bool bNear = Threats.Num() > 0 || ViewDist2 < FMath::Square(WakeDistance);
	const bool bSeen = FishInstances->WasRecentlyRendered(SleepAfterUnseen);
	float Step = DeltaTime;
	if (!bNear && !bSeen)
	{
		LowRateAccum += DeltaTime;
		if (LowRateAccum < 1.f / FMath::Max(LowRateHz, 0.5f))
		{
			return;
		}
		Step = LowRateAccum;
		LowRateAccum = 0.f;
	}
	// Big steps (hitches, low rate) are split so the boids stay stable.
	const int32 Sub = FMath::Clamp(FMath::CeilToInt(Step / (1.f / 30.f)), 1, 8);
	for (int32 s = 0; s < Sub; ++s)
	{
		Simulate(Step / Sub);
	}
	PushInstances();

	TickMsAccum += (FPlatformTime::Seconds() - T0) * 1000.0;
	++TickMsCount;
	TickMsWindow += DeltaTime;
	if (TickMsWindow >= 1.f)
	{
		AvgTickMs = (float)(TickMsAccum / FMath::Max(TickMsCount, 1));
		TickMsAccum = 0.0;
		TickMsCount = 0;
		TickMsWindow = 0.f;
	}
}

FVector AScalebornFishSchool::GetSchoolCenter() const
{
	FVector C = FVector::ZeroVector;
	for (const FFish& F : Fish)
	{
		C += F.Pos;
	}
	return Fish.Num() ? C / Fish.Num() : GetActorLocation();
}

float AScalebornFishSchool::GetAveragePanic() const
{
	float P = 0.f;
	for (const FFish& F : Fish)
	{
		P += F.Panic;
	}
	return Fish.Num() ? P / Fish.Num() : 0.f;
}

float AScalebornFishSchool::GetSchoolRadius() const
{
	if (Fish.Num() == 0)
	{
		return 0.f;
	}
	const FVector C = GetSchoolCenter();
	TArray<float> D;
	D.Reserve(Fish.Num());
	for (const FFish& F : Fish)
	{
		D.Add(FVector::Dist(F.Pos, C));
	}
	D.Sort();
	return D[FMath::Min(D.Num() - 1, FMath::FloorToInt(D.Num() * 0.9f))];
}

FVector AScalebornFishSchool::GetAverageHeading() const
{
	FVector H = FVector::ZeroVector;
	for (const FFish& F : Fish)
	{
		H += F.Vel.GetSafeNormal();
	}
	return H.GetSafeNormal();
}
