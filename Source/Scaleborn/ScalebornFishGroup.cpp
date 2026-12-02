#include "ScalebornFishGroup.h"

#include "Animation/AnimSequence.h"
#include "Components/BoxComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/Volume.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HAL/PlatformTime.h"
#include "Materials/MaterialInterface.h"
#include "ScalebornFishAnimInstance.h"

namespace
{
	const TCHAR* StateName(EScalebornFishState S)
	{
		switch (S)
		{
		case EScalebornFishState::Swim: return TEXT("Swim");
		case EScalebornFishState::Turn: return TEXT("Turn");
		case EScalebornFishState::Gulp: return TEXT("Gulp");
		case EScalebornFishState::Jump: return TEXT("Jump");
		case EScalebornFishState::Forage: return TEXT("Forage");
		case EScalebornFishState::Hooked: return TEXT("Hooked");
		case EScalebornFishState::Landed: return TEXT("Landed");
		}
		return TEXT("?");
	}

	float YawOf(const FVector& V) { return FMath::RadiansToDegrees(FMath::Atan2(V.Y, V.X)); }
}

AScalebornFishGroup::AScalebornFishGroup()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PrePhysics;
	HomeVolume = CreateDefaultSubobject<UBoxComponent>(TEXT("HomeVolume"));
	HomeVolume->SetBoxExtent(FVector(600.f, 600.f, 150.f));
	HomeVolume->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	HomeVolume->SetHiddenInGame(true);
	HomeVolume->ShapeColor = FColor(60, 220, 160);
	RootComponent = HomeVolume;

	Droplets = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Droplets"));
	Droplets->SetupAttachment(HomeVolume);
	Droplets->SetUsingAbsoluteLocation(true);
	Droplets->SetUsingAbsoluteRotation(true);
	Droplets->SetUsingAbsoluteScale(true);
	Droplets->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Droplets->SetCastShadow(false);
	Droplets->SetCanEverAffectNavigation(false);
	Droplets->NumCustomDataFloats = 1;
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere"));
	if (Sphere.Succeeded())
	{
		Droplets->SetStaticMesh(Sphere.Object);
	}
}

UAnimSequence* AScalebornFishGroup::ClipNamed(const TCHAR* Name)
{
	if (TObjectPtr<UAnimSequence>* Found = Clips.Find(Name))
	{
		return *Found;
	}
	UAnimSequence* S = LoadObject<UAnimSequence>(nullptr, *(ClipPrefix + Name), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (S && S->GetPlayLength() <= UE_SMALL_NUMBER)
	{
		S = nullptr;
	}
	Clips.Add(Name, S);
	return S;
}

float AScalebornFishGroup::NominalSpeed(UAnimSequence* Clip) const
{
	// cm/s of root travel at play rate 1, for a fish of this species at scale 1
	if (!Clip || Clip->GetPlayLength() <= 0.f)
	{
		return 1.f;
	}
	const FTransform T = Clip->ExtractRootMotionFromRange(0.0, Clip->GetPlayLength(), FAnimExtractContext());
	return FMath::Max(1.f, T.GetTranslation().Size() / Clip->GetPlayLength() * ClipScale);
}

void AScalebornFishGroup::BeginPlay()
{
	Super::BeginPlay();
	Rng.Initialize((int32)(GetActorLocation().X * 3.0 + GetActorLocation().Y * 11.0) ^ 0x2F1);
	const FVector E = HomeVolume->GetScaledBoxExtent();
	const FVector C = HomeVolume->GetComponentLocation();
	HomeBox = FBox(C - E, C + E);
	BuildFloorGrid();
	if (SplashMaterial)
	{
		Droplets->SetMaterial(0, SplashMaterial);
	}
	if (!FishMesh)
	{
		return;
	}
	const FBoxSphereBounds B = FishMesh->GetBounds();
	BodyLength = FMath::Max(1.f, B.BoxExtent.Y * 2.f);     // the fish lie along mesh Y
	ClipScale = ClipBodyLength > 0.f ? BodyLength / ClipBodyLength : 1.f;

	for (const TCHAR* N : { TEXT("Swim_RM"), TEXT("Swim_Slow_RM"), TEXT("Swim_Fast_RM"), TEXT("Turn_L_RM"), TEXT("Turn_R_RM"),
		TEXT("Turn180_RM"), TEXT("Idle"), TEXT("Air_Gulp"), TEXT("Jump"), TEXT("Caught"), TEXT("Caught_Loop"), TEXT("Landed_Flop") })
	{
		ClipNamed(N);
	}
	UAnimSequence* InitialSwim = ClipNamed(TEXT("Swim_RM"));
	if (!InitialSwim) InitialSwim = ClipNamed(TEXT("Swim_Slow_RM"));
	if (!InitialSwim) InitialSwim = ClipNamed(TEXT("Swim_Fast_RM"));
	if (!InitialSwim)
	{
		UE_LOG(LogTemp, Warning, TEXT("%s has no swim animation at %s. Using procedural swimming."), *GetName(), *ClipPrefix);
		InitialSwim = ClipNamed(TEXT("Idle"));
	}

	const FVector Start = RandomPoint();
	Fish.SetNum(FishCount);
	for (int32 i = 0; i < FishCount; ++i)
	{
		FFish& F = Fish[i];
		const bool bTogether = Behaviour == EScalebornFishBehaviour::School || Behaviour == EScalebornFishBehaviour::Shoal;
		F.Pos = bTogether ? Start + FVector(Rng.FRandRange(-1, 1), Rng.FRandRange(-1, 1), Rng.FRandRange(-0.3f, 0.3f)) * BodyLength * 3.f : RandomPoint();
		F.Pos.Z = FMath::Clamp(F.Pos.Z, FloorZAt(F.Pos) + FloorMargin + BodyLength * 0.3f, CeilingZ() - BodyLength * 0.2f);
		F.Rot = FRotator(0.f, Rng.FRandRange(-180.f, 180.f), 0.f).Quaternion();
		F.Scale = Rng.FRandRange(ScaleRange.X, ScaleRange.Y);
		F.Wander = RandomPoint();
		F.NextGulp = AirGulpInterval.Y > 0.f ? Rng.FRandRange(AirGulpInterval.X * 0.3f, AirGulpInterval.Y) : 0.f;
		F.NextJump = JumpInterval.Y > 0.f ? Rng.FRandRange(JumpInterval.X * 0.3f, JumpInterval.Y) : 0.f;
		F.NextForage = Rng.FRandRange(2.f, 8.f);

		USkeletalMeshComponent* M = NewObject<USkeletalMeshComponent>(this, NAME_None, RF_Transient);
		M->SetUsingAbsoluteLocation(true);
		M->SetUsingAbsoluteRotation(true);
		M->SetUsingAbsoluteScale(true);
		M->SetupAttachment(HomeVolume);
		M->SetSkeletalMesh(FishMesh);
		M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		M->SetGenerateOverlapEvents(false);
		M->SetCanEverAffectNavigation(false);
		M->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
		M->bEnableUpdateRateOptimizations = true;
		M->SetAnimationMode(EAnimationMode::AnimationBlueprint);
		M->SetAnimInstanceClass(UScalebornFishAnimInstance::StaticClass());
		M->RegisterComponent();
		Meshes.Add(M);
		Play(F, i, InitialSwim, 0.f, true);
		F.ClipTime = Rng.FRandRange(0.f, F.Clip ? F.Clip->GetPlayLength() : 1.f);
	}
}

FVector AScalebornFishGroup::RandomPoint()
{
	for (int32 t = 0; t < 24; ++t)
	{
		FVector P(Rng.FRandRange(HomeBox.Min.X, HomeBox.Max.X), Rng.FRandRange(HomeBox.Min.Y, HomeBox.Max.Y), 0.f);
		const float Lo = FMath::Max(HomeBox.Min.Z, FloorZAt(P) + FloorMargin + BodyLength * 0.4f);
		const float Hi = CeilingZ() - BodyLength * 0.3f;
		if (Hi > Lo + BodyLength * 0.8f)
		{
			P.Z = FMath::Lerp(Hi, Lo, FMath::Clamp(PreferredDepth + Rng.FRandRange(-0.2f, 0.2f), 0.f, 1.f));
			return P;
		}
	}
	return FVector(HomeBox.GetCenter().X, HomeBox.GetCenter().Y, CeilingZ() - BodyLength);
}

void AScalebornFishGroup::BuildFloorGrid()
{
	const int32 N = FloorCells;
	FloorGrid.SetNumUninitialized(N * N);
	UWorld* W = GetWorld();
	FCollisionQueryParams Q(SCENE_QUERY_STAT(FishGroupFloor), true, this);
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
}

float AScalebornFishGroup::FloorZAt(const FVector& P) const
{
	const int32 N = FloorCells;
	if (FloorGrid.Num() != N * N)
	{
		return -1e6f;
	}
	const FVector S = HomeBox.GetSize();
	const float Fx = FMath::Clamp((P.X - HomeBox.Min.X) / FMath::Max(S.X, 1.f) * N - 0.5f, 0.f, N - 1.001f);
	const float Fy = FMath::Clamp((P.Y - HomeBox.Min.Y) / FMath::Max(S.Y, 1.f) * N - 0.5f, 0.f, N - 1.001f);
	const int32 X0 = FMath::FloorToInt(Fx), Y0 = FMath::FloorToInt(Fy);
	const int32 X1 = FMath::Min(X0 + 1, N - 1), Y1 = FMath::Min(Y0 + 1, N - 1);
	const float A = FMath::Lerp(FloorGrid[Y0 * N + X0], FloorGrid[Y0 * N + X1], Fx - X0);
	const float B = FMath::Lerp(FloorGrid[Y1 * N + X0], FloorGrid[Y1 * N + X1], Fx - X0);
	return FMath::Lerp(A, B, Fy - Y0);
}

void AScalebornFishGroup::Play(FFish& F, int32 I, UAnimSequence* Clip, float Blend, bool bLoop, float Rate)
{
	if (!Clip)
	{
		return;
	}
	if (F.Clip != Clip)
	{
		F.Clip = Clip;
		F.ClipTime = 0.f;
		F.TurnYawDone = 0.f;
	}
	F.bLoop = bLoop;
	F.ClipRate = Rate;
	if (UScalebornFishAnimInstance* A = Meshes.IsValidIndex(I) ? Cast<UScalebornFishAnimInstance>(Meshes[I]->GetAnimInstance()) : nullptr)
	{
		// The group places and turns every fish itself (root motion is read from the *_RM clips and applied by the
		// group; jumps, the hook and landing are procedural), so the root bone is held at rest on every clip.
		A->SetClip(Clip, F.ClipTime, Blend, true);
	}
}

void AScalebornFishGroup::Advance(FFish& F, int32 I, float Dt, FTransform& OutRootDelta)
{
	OutRootDelta = FTransform::Identity;
	if (!F.Clip)
	{
		return;
	}
	const float Len = F.Clip->GetPlayLength();
	const float T0 = F.ClipTime;
	float T1 = T0 + Dt * F.ClipRate;
	const bool bRM = F.Clip->GetName().EndsWith(TEXT("_RM"));
	if (F.bLoop)
	{
		if (T1 >= Len)
		{
			if (bRM)
			{
				const FTransform A = F.Clip->ExtractRootMotionFromRange(T0, Len, FAnimExtractContext());
				const FTransform B = F.Clip->ExtractRootMotionFromRange(0.0, T1 - Len, FAnimExtractContext());
				OutRootDelta = B * A;
			}
			T1 = FMath::Fmod(T1, Len);
		}
		else if (bRM)
		{
			OutRootDelta = F.Clip->ExtractRootMotionFromRange(T0, T1, FAnimExtractContext());
		}
	}
	else
	{
		T1 = FMath::Min(T1, Len);
		if (bRM)
		{
			OutRootDelta = F.Clip->ExtractRootMotionFromRange(T0, T1, FAnimExtractContext());
		}
	}
	F.ClipTime = T1;
	if (UScalebornFishAnimInstance* A = Cast<UScalebornFishAnimInstance>(Meshes[I]->GetAnimInstance()))
	{
		A->SetTime(T1);
		A->TickBlend(Dt);
	}
}

void AScalebornFishGroup::GatherPredators(const UWorld* World, const FVector& Location, float Radius, TArray<FVector4>& Out)
{
	if (!World)
	{
		return;
	}
	for (TActorIterator<AScalebornFishGroup> It(const_cast<UWorld*>(World)); It; ++It)
	{
		if (!It->bIsPredator)
		{
			continue;
		}
		const float R = It->BodyLength * It->PredatorScareBodyLengths;
		for (const FFish& F : It->Fish)
		{
			if (F.State == EScalebornFishState::Landed || F.State == EScalebornFishState::Hooked)
			{
				continue;
			}
			if (FVector::DistSquared(F.Pos, Location) < FMath::Square(Radius + R))
			{
				Out.Add(FVector4(F.Pos, R));
			}
		}
	}
}

bool AScalebornFishGroup::SteerSwim(FFish& F, int32 I, float Dt, const TArray<FVector4>& Threats)
{
	const float BL = BodyLength * F.Scale;
	const float Ceil = CeilingZ() - BL * 0.15f;
	const float FloorHere = FloorZAt(F.Pos) + FloorMargin + BL * 0.2f;
	FVector Fwd = F.Rot.GetForwardVector();
	FVector Want = Fwd;
	float WantSpeed = CruiseBLps * BodyLength * F.Scale;

	// --- threats: flee
	for (const FVector4& T : Threats)
	{
		const FVector D = F.Pos - FVector(T);
		const float Dist = D.Size();
		if (Dist < T.W)
		{
			const float P = FMath::Clamp(1.2f - Dist / T.W, 0.f, 1.f);
			if (P > F.Panic)
			{
				F.Flee = FVector(D.X, D.Y, D.Z * 0.3f).GetSafeNormal();
			}
			F.Panic = FMath::Max(F.Panic, P);
		}
	}
	F.Panic = FMath::Max(0.f, F.Panic - Dt / 3.f);

	// --- where this fish wants to go
	FVector Goal = F.Wander;
	F.WanderTimer -= Dt;
	if (F.WanderTimer <= 0.f || FVector::DistSquared(F.Pos, F.Wander) < FMath::Square(BL * 2.f))
	{
		F.Wander = RandomPoint();
		F.WanderTimer = Rng.FRandRange(6.f, 14.f);
	}
	const bool bGroup = Behaviour == EScalebornFishBehaviour::School || Behaviour == EScalebornFishBehaviour::Shoal || Behaviour == EScalebornFishBehaviour::PondCruiser;
	FVector Steer = (Goal - F.Pos).GetSafeNormal();
	if (bGroup && Fish.Num() > 1)
	{
		const float NR = BL * (Behaviour == EScalebornFishBehaviour::School ? 4.f : 7.f);
		const float SR = BL * (Behaviour == EScalebornFishBehaviour::School ? 1.0f : 1.6f);
		FVector Coh = FVector::ZeroVector, Ali = FVector::ZeroVector, Sep = FVector::ZeroVector;
		int32 Cnt = 0;
		for (int32 j = 0; j < Fish.Num(); ++j)
		{
			if (j == I || Fish[j].State == EScalebornFishState::Hooked || Fish[j].State == EScalebornFishState::Landed)
			{
				continue;
			}
			const FVector D = Fish[j].Pos - F.Pos;
			const float D2 = D.SizeSquared();
			if (D2 < NR * NR)
			{
				Coh += Fish[j].Pos; Ali += Fish[j].Rot.GetForwardVector(); ++Cnt;
				if (D2 < SR * SR && D2 > 1e-4f) { Sep -= D / FMath::Sqrt(D2); }
			}
		}
		// the group roams together: everyone shares fish 0's wander goal
		const FVector Shared = (Fish[0].Wander - F.Pos).GetSafeNormal();
		const float WAli = Behaviour == EScalebornFishBehaviour::School ? 1.6f : 0.6f;
		const float WCoh = Behaviour == EScalebornFishBehaviour::School ? 1.0f : 0.5f;
		Steer = Shared * 0.8f;
		if (Cnt > 0)
		{
			Steer += (Coh / Cnt - F.Pos).GetSafeNormal() * WCoh + Ali.GetSafeNormal() * WAli;
		}
		Steer += Sep * 1.8f;
		if (Behaviour == EScalebornFishBehaviour::Shoal)
		{
			// guppies dart: small random jinks
			Steer += FVector(Rng.FRandRange(-1, 1), Rng.FRandRange(-1, 1), 0.f) * 0.6f;
		}
	}

	// koi come to someone standing at the water's edge (they are fed by people): the nearest person on dry ground
	// close to the pond
	F.BegTarget = FVector::ZeroVector;
	if (Behaviour == EScalebornFishBehaviour::PondCruiser && F.Panic < 0.25f)
	{
		const APawn* Best = nullptr;
		float BestD = BegRadius;
		for (TActorIterator<APawn> It(GetWorld()); It; ++It)
		{
			const FVector L = It->GetActorLocation();
			const ACharacter* Ch = Cast<ACharacter>(*It);
			if (L.Z < WaterSurfaceZ + 20.f || L.Z > WaterSurfaceZ + 600.f || (Ch && Ch->GetCharacterMovement() && Ch->GetCharacterMovement()->IsSwimming()))
			{
				continue;     // in the water, or up on a cliff: no begging
			}
			const float D = FMath::Sqrt(HomeBox.ComputeSquaredDistanceToPoint(FVector(L.X, L.Y, HomeBox.GetCenter().Z)));
			if (D < BestD)
			{
				BestD = D; Best = *It;
			}
		}
		if (Best)
		{
			// the spot of water nearest them that is deep enough for the fish: walk in from them towards the middle
			const FVector L = Best->GetActorLocation();
			FVector Edge = FVector(L.X, L.Y, Ceil);
			const FVector Mid = HomeBox.GetCenter();
			const FVector Step = (FVector(Mid.X, Mid.Y, Ceil) - Edge).GetSafeNormal2D() * FMath::Max(BL * 0.5f, 25.f);
			for (int32 k = 0; k < 200 && CeilingZ() - (FloorZAt(Edge) + FloorMargin) < BL * 0.8f; ++k)
			{
				Edge += Step;
			}
			const FVector To = FVector(Edge.X, Edge.Y, Ceil) - F.Pos;
			F.BegTarget = FVector(Edge.X, Edge.Y, Ceil);
			Steer = To.GetSafeNormal() * 2.f;
			// koi hurry over when someone may feed them, then hang about mouthing at the surface
			WantSpeed = To.Size() < BL * 3.f ? WantSpeed * 0.35f : FMath::Max(WantSpeed, BL * 1.1f);
		}
	}

	// sharks: curious about swimmers, circle them at a distance
	if (CuriosityRadius > 0.f && F.Panic < 0.05f)
	{
		for (TActorIterator<APawn> It(GetWorld()); It; ++It)
		{
			if (It->ActorHasTag(TEXT("ScalebornDragon")))
			{
				continue;
			}
			const FVector L = It->GetActorLocation();
			if (L.Z > WaterSurfaceZ + 150.f || FVector::Dist(L, F.Pos) > CuriosityRadius)
			{
				continue;
			}
			FVector Rad = F.Pos - L; Rad.Z = 0.f;
			const float R = Rad.Size();
			const FVector Tan = FVector::CrossProduct(FVector::UpVector, Rad.GetSafeNormal());
			const float Ring = CuriosityMinDistance * 1.6f;
			Steer = Tan + Rad.GetSafeNormal() * FMath::Clamp((Ring - R) / Ring, -1.f, 1.f) * 1.5f;
			break;
		}
	}

	// depth preference and limits
	const float PrefZ = FMath::Lerp(Ceil, FloorHere, PreferredDepth);
	Steer.Z += FMath::Clamp((PrefZ - F.Pos.Z) / (BL * 4.f), -1.f, 1.f) * DepthWeight;
	const float Band = BL * 1.5f;
	Steer.Z += FMath::Clamp((FloorHere + Band - F.Pos.Z) / Band, 0.f, 2.f) * 2.f;
	Steer.Z -= FMath::Clamp((F.Pos.Z - (Ceil - Band)) / Band, 0.f, 2.f) * 2.f;
	// home box
	const float M = FMath::Max(BL * 4.f, 150.f);
	auto Push = [&](float Over) { return FMath::Clamp(Over / M, 0.f, 2.f) * 2.f; };
	Steer.X += Push(HomeBox.Min.X + M - F.Pos.X) - Push(F.Pos.X - (HomeBox.Max.X - M));
	Steer.Y += Push(HomeBox.Min.Y + M - F.Pos.Y) - Push(F.Pos.Y - (HomeBox.Max.Y - M));

	if (F.Panic > 0.05f && !F.Flee.IsNearlyZero())
	{
		Steer = FMath::Lerp(Steer.GetSafeNormal(), F.Flee, FMath::Clamp(F.Panic * 1.5f, 0.f, 1.f));
		WantSpeed = FMath::Lerp(WantSpeed, FleeBLps * BodyLength * F.Scale, F.Panic);
	}
	Want = Steer.GetSafeNormal();
	if (Want.IsNearlyZero())
	{
		Want = Fwd;
	}

	// hard turn: play a turn clip and let its root motion do the turning
	const float YawErr = FMath::FindDeltaAngleDegrees(YawOf(Fwd), YawOf(Want));
	if (F.State == EScalebornFishState::Swim && F.Panic < 0.2f && FMath::Abs(YawErr) > 120.f && F.StateTime > 2.f)
	{
		if (UAnimSequence* Turn = ClipNamed(YawErr > 0.f ? TEXT("Turn_R_RM") : TEXT("Turn_L_RM")))
		{
			F.State = EScalebornFishState::Turn; F.StateTime = 0.f;
			F.TurnSign = YawErr > 0.f ? 1.f : -1.f;     // always turn towards the goal, whatever the clip's own handedness
			F.TurnTotal = FMath::Clamp(FMath::Abs(YawErr), 45.f, 100.f);
			Play(F, I, Turn, 0.2f, false, 1.2f);
			return true;
		}
	}

	// smooth steering (yaw and a limited pitch)
	const float MaxStep = FMath::DegreesToRadians(TurnRateDeg * (1.f + F.Panic * 2.f)) * Dt;
	FRotator Cur = F.Rot.Rotator();
	const FRotator Tgt = Want.Rotation();
	Cur.Yaw += FMath::Clamp(FMath::FindDeltaAngleDegrees(Cur.Yaw, Tgt.Yaw), -FMath::RadiansToDegrees(MaxStep), FMath::RadiansToDegrees(MaxStep));
	Cur.Pitch = FMath::FInterpTo(Cur.Pitch, FMath::Clamp(Tgt.Pitch, -30.f, 30.f), Dt, 2.f);
	Cur.Roll = FMath::FInterpTo(Cur.Roll, FMath::Clamp(-YawErr * 0.3f, -25.f, 25.f), Dt, 3.f);
	F.Rot = Cur.Quaternion();

	// pick the swim clip and its rate for the wanted speed (rate stays in a natural range)
	F.WantSpeed = WantSpeed;
	UAnimSequence* Slow = ClipNamed(TEXT("Swim_Slow_RM"));
	UAnimSequence* Norm = ClipNamed(TEXT("Swim_RM"));
	UAnimSequence* Fast = ClipNamed(TEXT("Swim_Fast_RM"));
	if (!Norm) Norm = Slow ? Slow : Fast;
	if (!Norm)
	{
		Play(F, I, ClipNamed(TEXT("Idle")), 0.3f, true);
		return false;
	}
	if (!Slow) Slow = Norm;
	if (!Fast) Fast = Norm;
	const float VS = NominalSpeed(Slow) * F.Scale, VN = NominalSpeed(Norm) * F.Scale, VF = NominalSpeed(Fast) * F.Scale;
	UAnimSequence* Pick = WantSpeed < (VS + VN) * 0.5f ? Slow : (WantSpeed > (VN + VF) * 0.5f ? Fast : Norm);
	const float V = Pick == Slow ? VS : (Pick == Fast ? VF : VN);
	// tail beat speeds up with swimming speed (fleeing, hurrying to be fed): up to 3x the clip
	Play(F, I, Pick, 0.3f, true, FMath::Clamp(WantSpeed / FMath::Max(V, 1.f), 0.5f, 3.0f));
	return true;
}

void AScalebornFishGroup::Splash(const FVector& At, float Size, int32 Count)
{
	for (int32 i = 0; i < Count; ++i)
	{
		const float A = Rng.FRandRange(0.f, 2.f * PI);
		const float Out = Rng.FRandRange(0.2f, 1.f);
		FDrop D;
		D.P = FVector(At.X, At.Y, WaterSurfaceZ + 2.f);
		D.V = FVector(FMath::Cos(A) * Out, FMath::Sin(A) * Out, Rng.FRandRange(1.2f, 2.4f)) * Size * 2.2f;
		D.Age = 0.f;
		D.Life = Rng.FRandRange(0.5f, 1.0f);
		D.Size = FMath::Clamp(Size * Rng.FRandRange(0.006f, 0.018f), 0.4f, 4.f);
		Drops.Add(D);
	}
}

void AScalebornFishGroup::TickDrops(float Dt)
{
	for (int32 i = Drops.Num() - 1; i >= 0; --i)
	{
		FDrop& D = Drops[i];
		D.Age += Dt;
		D.V.Z -= 980.f * Dt;
		D.P += D.V * Dt;
		if (D.Age > D.Life || D.P.Z < WaterSurfaceZ - 5.f)
		{
			Drops.RemoveAtSwap(i);
		}
	}
	const int32 N = Drops.Num();
	if (Droplets->GetInstanceCount() != N)
	{
		Droplets->ClearInstances();
		TArray<FTransform> X; X.Init(FTransform::Identity, N);
		Droplets->AddInstances(X, false, true);
		Droplets->SetNumCustomDataFloats(1);
	}
	if (N == 0)
	{
		return;
	}
	DropXf.SetNum(N);
	DropData.SetNum(N);
	for (int32 i = 0; i < N; ++i)
	{
		const FDrop& D = Drops[i];
		DropXf[i] = FTransform(FQuat::Identity, D.P, FVector(D.Size / 50.f));
		DropData[i] = FMath::Clamp(1.f - D.Age / D.Life, 0.f, 1.f) * 0.45f;
	}
	Droplets->BatchUpdateInstancesTransforms(0, DropXf, true, false, false);
	Droplets->SetCustomData(0, N - 1, DropData, false);
}

void AScalebornFishGroup::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (Fish.Num() == 0 || DeltaTime <= 0.f)
	{
		return;
	}
	const double T0 = FPlatformTime::Seconds();
	const float Dt = FMath::Min(DeltaTime, 0.1f);
	UWorld* W = GetWorld();

	// threats: pawns in or splashing into the water, and predator fish (not for predators themselves)
	TArray<FVector4> Threats;
	const FVector C = HomeBox.GetCenter();
	const float Reach = HomeBox.GetExtent().Size() + 3000.f;
	for (TActorIterator<APawn> It(W); It; ++It)
	{
		APawn* P = *It;
		const FVector L = P->GetActorLocation();
		if (FVector::DistSquared2D(L, C) > Reach * Reach)
		{
			continue;
		}
		const bool bDragon = P->ActorHasTag(TEXT("ScalebornDragon"));
		const float* Prev = PrevPawnZ.Find(P);
		const float Vz = Prev ? (L.Z - *Prev) / Dt : 0.f;
		PrevPawnZ.Add(P, L.Z);
		const ACharacter* Ch = Cast<ACharacter>(P);
		const bool bSwimming = Ch && Ch->GetCharacterMovement() && Ch->GetCharacterMovement()->IsSwimming();
		// in the water = swimming in it (or under it); standing on the bank isn't
		const bool bInWater = (bSwimming && L.Z < WaterSurfaceZ + 250.f) || L.Z < WaterSurfaceZ - 50.f;
		// a body hitting the water fast; a jump of thousands of cm/s is a teleport, not a splash
		// a splash = a body going through the water surface fast (not a fall onto the bank or a teleport)
		const float Line = WaterSurfaceZ + 40.f;
		const bool bCrossed = Prev && (*Prev - Line) * (L.Z - Line) <= 0.f;
		const bool bSplash = bCrossed && FMath::Abs(Vz) > 450.f && FMath::Abs(Vz) < 4000.f;
		if (bIsPredator && !bDragon)
		{
			continue;     // sharks don't run from swimmers
		}
		if (bInWater || bSplash)
		{
			const float R = (bDragon ? 2.f : 1.f) * ScareRadius * (bSplash ? 2.f : 1.f);
			Threats.Add(FVector4(FVector(L.X, L.Y, FMath::Min(L.Z, WaterSurfaceZ - 40.f)), R));
		}
	}
	if (!bIsPredator)
	{
		GatherPredators(W, C, HomeBox.GetExtent().Size(), Threats);
	}

	const FQuat MeshFix(FVector::UpVector, FMath::DegreesToRadians(MeshYawOffset));
	for (int32 i = 0; i < Fish.Num(); ++i)
	{
		FFish& F = Fish[i];
		F.StateTime += Dt;
		const float BL = BodyLength * F.Scale;
		const FVector PrevPos = F.Pos;
		FTransform RootDelta;

		switch (F.State)
		{
		case EScalebornFishState::Swim:
		case EScalebornFishState::Turn:
		case EScalebornFishState::Forage:
		{
			bool bProceduralSwim = false;
			if (F.State == EScalebornFishState::Swim)
			{
				bProceduralSwim = !SteerSwim(F, i, Dt, Threats);
				// habits on timers (only when calm)
				if (F.Panic < 0.05f)
				{
					if (AirGulpInterval.Y > 0.f && (F.NextGulp -= Dt) <= 0.f) { F.State = EScalebornFishState::Gulp; F.StateTime = 0.f; }
					else if (JumpInterval.Y > 0.f && (F.NextJump -= Dt) <= 0.f) { JumpNow(i); }
					else if (Behaviour == EScalebornFishBehaviour::BottomForager && (F.NextForage -= Dt) <= 0.f
						&& F.Pos.Z - FloorZAt(F.Pos) < BL * 2.5f)
					{
						F.State = EScalebornFishState::Forage; F.StateTime = 0.f;
						Play(F, i, ClipNamed(TEXT("Idle")), 0.4f, true, 1.4f);
					}
				}
			}
			Advance(F, i, Dt, RootDelta);
			if (F.State == EScalebornFishState::Turn)
			{
				// the clip's turn, whatever axis the root bone turns about; left/right from the clip
				// the turn clip bends the body; the heading swings by the error it was started for, over the clip
				const float TurnLength = F.Clip ? F.Clip->GetPlayLength() : 0.f;
				if (TurnLength > UE_SMALL_NUMBER)
				{
					const float Frac = Dt * F.ClipRate / TurnLength;
					F.Rot = FQuat(FVector::UpVector, FMath::DegreesToRadians(F.TurnSign * F.TurnTotal * Frac)) * F.Rot;
				}
				if (TurnLength <= UE_SMALL_NUMBER || F.ClipTime >= TurnLength - 1e-3f)
				{
					F.State = EScalebornFishState::Swim; F.StateTime = 0.f;
				}
			}
			if (F.State == EScalebornFishState::Forage)
			{
				// nose down into the substrate, rooting about, then carry on
				FRotator R = F.Rot.Rotator();
				R.Pitch = FMath::FInterpTo(R.Pitch, -40.f, Dt, 2.f);
				F.Rot = R.Quaternion();
				F.Pos.Z = FMath::FInterpTo(F.Pos.Z, FloorZAt(F.Pos) + FloorMargin + BL * 0.35f, Dt, 1.5f);
				if (F.StateTime > Rng.FRandRange(1.5f, 3.f) || F.Panic > 0.05f)
				{
					F.State = EScalebornFishState::Swim; F.StateTime = 0.f; F.NextForage = Rng.FRandRange(4.f, 10.f);
				}
				break;
			}
			// root motion: the clip's own travel, in fish space, scaled to this fish
			// the clip's root travel, whatever the root bone's axes: its length moves the fish along its heading
			const float Travel = bProceduralSwim && F.State == EScalebornFishState::Swim
				? F.WantSpeed * Dt : RootDelta.GetTranslation().Size() * ClipScale * F.Scale;
			const FVector Move = F.Rot.GetForwardVector() * Travel;
			F.Pos += Move;
			F.Speed = Move.Size() / Dt;
			break;
		}
		case EScalebornFishState::Gulp:
		{
			// air breather: up to the surface, gulp, back down
			const float Top = WaterSurfaceZ - BL * 0.12f;
			UAnimSequence* Gulp = ClipNamed(TEXT("Air_Gulp"));
			const auto FinishGulp = [&]()
			{
				F.State = EScalebornFishState::Swim; F.StateTime = 0.f;
				F.NextGulp = Rng.FRandRange(AirGulpInterval.X, AirGulpInterval.Y);
				FRotator R = F.Rot.Rotator(); R.Pitch = -25.f; F.Rot = R.Quaternion();
			};
			if (!Gulp || F.Clip != Gulp)
			{
				FRotator R = F.Rot.Rotator();
				R.Pitch = FMath::FInterpTo(R.Pitch, 35.f, Dt, 2.f);
				F.Rot = R.Quaternion();
				Play(F, i, ClipNamed(TEXT("Swim_Slow_RM")), 0.3f, true, 1.f);
				Advance(F, i, Dt, RootDelta);
				F.Pos += F.Rot.GetForwardVector() * RootDelta.GetTranslation().Size() * ClipScale * F.Scale;
				F.Pos.Z = FMath::FInterpTo(F.Pos.Z, Top, Dt, 0.8f);
				if (F.Pos.Z > Top - BL * 0.2f || F.StateTime > 12.f)
				{
					Splash(F.Pos + F.Rot.GetForwardVector() * BL * 0.4f, BL * 0.5f, 40);
					if (Gulp) Play(F, i, Gulp, 0.3f, false, 1.f);
					else FinishGulp();
				}
			}
			else
			{
				Advance(F, i, Dt, RootDelta);
				FRotator R = F.Rot.Rotator();
				R.Pitch = FMath::FInterpTo(R.Pitch, 10.f, Dt, 2.f);
				F.Rot = R.Quaternion();
				F.Pos.Z = FMath::FInterpTo(F.Pos.Z, Top, Dt, 2.f);
				if (F.ClipTime >= Gulp->GetPlayLength() - 1e-3f)
				{
					FinishGulp();
				}
			}
			break;
		}
		case EScalebornFishState::Jump:
		{
			// arc out of the water and back (as the pack's ArapaimaJump), splashing through the surface
			const float Tn = FMath::Clamp(F.StateTime / F.JumpDur, 0.f, 1.f);
			const float StartDepth = WaterSurfaceZ - F.JumpStart.Z;
			const float Rise = JumpHeightBL * BL + StartDepth;
			const float Len = JumpLengthBL * BL;
			const FVector Surface(F.JumpStart.X, F.JumpStart.Y, WaterSurfaceZ);
			const FVector Mid = Surface + F.JumpDir * Len * 0.5f;
			const FVector P = Mid + F.JumpDir * (Len * (Tn - 0.5f)) + FVector::UpVector * (4.f * Rise * Tn * (1.f - Tn) - StartDepth);
			const FVector V = P - F.Pos;
			if (V.SizeSquared() > 1e-6f)
			{
				F.Rot = V.Rotation().Quaternion();
			}
			const bool bWasAbove = F.bAboveWater;
			F.bAboveWater = P.Z > WaterSurfaceZ;
			if (bWasAbove != F.bAboveWater)
			{
				Splash(P, BL, F.bAboveWater ? 70 : 90);
			}
			F.Pos = P;
			Advance(F, i, Dt, RootDelta);
			if (Tn >= 1.f)
			{
				F.State = EScalebornFishState::Swim; F.StateTime = 0.f; F.bAboveWater = false;
				F.NextJump = JumpInterval.Y > 0.f ? Rng.FRandRange(JumpInterval.X, JumpInterval.Y) : 0.f;
				FRotator R = F.Rot.Rotator(); R.Pitch = 0.f; F.Rot = R.Quaternion();
			}
			break;
		}
		case EScalebornFishState::Hooked:
		{
			Advance(F, i, Dt, RootDelta);
			if (F.Clip && F.Clip->GetName().EndsWith(TEXT("Caught")) && F.ClipTime >= F.Clip->GetPlayLength() - 1e-3f)
			{
				Play(F, i, ClipNamed(TEXT("Caught_Loop")), 0.2f, true, 1.f);
			}
			USceneComponent* L = F.Line.Get();
			if (!L)
			{
				ReleaseFish(i);
				break;
			}
			const FVector End = L->GetComponentLocation();
			const FVector Mouth = F.Pos + F.Rot.GetForwardVector() * BL * 0.5f;
			const FVector ToEnd = End - Mouth;
			if (End.Z > WaterSurfaceZ + BL * 0.2f && F.Pos.Z > WaterSurfaceZ - BL * 0.3f)
			{
				// out of the water: hangs from the hook, head up, thrashing
				F.Pos = End - FVector::UpVector * BL * 0.5f;
				const float Thrash = FMath::Sin(F.StateTime * 11.f) * 25.f;
				F.Rot = FRotator(80.f, F.Rot.Rotator().Yaw + Thrash * Dt * 4.f, Thrash).Quaternion();
			}
			else
			{
				// in the water: fights away from the line but is dragged in
				const FVector Away = (-ToEnd).GetSafeNormal2D();
				const FVector Fight = (Away + FVector(Rng.FRandRange(-0.6f, 0.6f), Rng.FRandRange(-0.6f, 0.6f), 0.f)).GetSafeNormal();
				F.Rot = FQuat::Slerp(F.Rot, Fight.Rotation().Quaternion(), FMath::Clamp(Dt * 4.f, 0.f, 1.f));
				const float Slack = BL * 0.7f;
				if (ToEnd.Size() > Slack)
				{
					F.Pos += ToEnd.GetSafeNormal() * (ToEnd.Size() - Slack) * FMath::Clamp(Dt * 6.f, 0.f, 1.f);
				}
				F.Pos += Fight * BL * 0.8f * Dt;
				F.Pos.Z = FMath::Min(F.Pos.Z, WaterSurfaceZ - BL * 0.1f + FMath::Max(0.f, End.Z - WaterSurfaceZ));
				if (FMath::Abs(F.Pos.Z - WaterSurfaceZ) < BL * 0.3f && Rng.FRand() < Dt * 3.f)
				{
					Splash(F.Pos, BL * 0.6f, 8);
				}
			}
			break;
		}
		case EScalebornFishState::Landed:
		{
			Advance(F, i, Dt, RootDelta);
			// fall to the ground, then flop on its side
			FHitResult H;
			FCollisionQueryParams Q(SCENE_QUERY_STAT(FishLand), true, this);
			const float Ground = W->LineTraceSingleByChannel(H, F.Pos + FVector(0, 0, BL), F.Pos - FVector(0, 0, 5000.f), ECC_Visibility, Q)
				? H.ImpactPoint.Z : F.Pos.Z;
			const float Rest = Ground + BL * 0.12f;
			if (F.Pos.Z > Rest)
			{
				F.LandVz -= 980.f * Dt;
				F.Pos.Z = FMath::Max(Rest, F.Pos.Z + F.LandVz * Dt);
			}
			else
			{
				F.LandVz = 0.f;
				F.Pos.Z = Rest;
			}
			if (Ground < WaterSurfaceZ - BL * 0.3f && F.Pos.Z < WaterSurfaceZ)
			{
				// it flopped back into the water
				F.State = EScalebornFishState::Swim; F.StateTime = 0.f;
				break;
			}
			const float Flop = FMath::Sin(F.StateTime * 9.f) * 15.f;
			F.Rot = FRotator(Flop * 0.5f, F.Rot.Rotator().Yaw, 85.f + Flop).Quaternion();
			break;
		}
		}

		// hard limits in the water (not while jumping, hooked out of the water, or landed)
		if (F.State == EScalebornFishState::Swim || F.State == EScalebornFishState::Turn || F.State == EScalebornFishState::Forage || F.State == EScalebornFishState::Gulp)
		{
			// too shallow for this fish here (the basin's edge, a bank): don't go in, turn back to open water
			const float Room = CeilingZ() - (FloorZAt(F.Pos) + FloorMargin);
			if (Room < BL * 0.6f && FloorZAt(F.Pos) > FloorZAt(PrevPos))
			{
				F.Pos.X = PrevPos.X; F.Pos.Y = PrevPos.Y;
				const FVector Back = (HomeBox.GetCenter() - F.Pos).GetSafeNormal2D();
				FRotator R = F.Rot.Rotator();
				R.Yaw = FMath::FInterpTo(R.Yaw, R.Yaw + FMath::FindDeltaAngleDegrees(R.Yaw, YawOf(Back)), Dt, 3.f);
				F.Rot = R.Quaternion();
				F.Wander = RandomPoint();
			}
			const float HalfH = BL * 0.25f;
			// gulping: the snout breaks the surface, so the limit is the water line itself
			const float Ceil = F.State == EScalebornFishState::Gulp ? WaterSurfaceZ - BL * 0.08f : CeilingZ() - HalfH;
			const float Flr = FloorZAt(F.Pos) + FloorMargin + HalfH;
			F.Pos.Z = FMath::Clamp(F.Pos.Z, FMath::Min(Flr, Ceil), Ceil);
			const FBox Outer = HomeBox.ExpandBy(FVector(BL * 4.f, BL * 4.f, 0.f));
			F.Pos.X = FMath::Clamp(F.Pos.X, Outer.Min.X, Outer.Max.X);
			F.Pos.Y = FMath::Clamp(F.Pos.Y, Outer.Min.Y, Outer.Max.Y);
			MaxTopZSeen = FMath::Max(MaxTopZSeen, F.Pos.Z + HalfH);
			MinFloorClearanceSeen = FMath::Min(MinFloorClearanceSeen, F.Pos.Z - HalfH - FloorZAt(F.Pos));
		}
		Meshes[i]->SetWorldLocationAndRotation(F.Pos, F.Rot * MeshFix);
		Meshes[i]->SetWorldScale3D(FVector(F.Scale));
		if (F.EatenUntil > 0.0 && F.EatenUntil <= W->GetTimeSeconds())
		{
			F.EatenUntil = 0.0;
			Meshes[i]->SetVisibility(true);
		}
	}
	TickDrops(Dt);

	TickMsAcc += (FPlatformTime::Seconds() - T0) * 1000.0; ++TickMsN; TickMsWin += DeltaTime;
	if (TickMsWin >= 1.f)
	{
		AvgTickMs = (float)(TickMsAcc / FMath::Max(TickMsN, 1)); TickMsAcc = 0.0; TickMsN = 0; TickMsWin = 0.f;
	}
}

int32 AScalebornFishGroup::FindCatchableFish(const FVector& Location, float& InOutDistanceSquared) const
{
	int32 Best = INDEX_NONE;
	const double Now = GetWorld()->GetTimeSeconds();
	for (int32 Index = 0; Index < Fish.Num(); ++Index)
	{
		const FFish& F = Fish[Index];
		if (F.EatenUntil > Now || F.State == EScalebornFishState::Hooked || F.State == EScalebornFishState::Landed)
		{
			continue;
		}
		const float DistanceSquared = FVector::DistSquared(F.Pos, Location);
		if (DistanceSquared < InOutDistanceSquared)
		{
			InOutDistanceSquared = DistanceSquared;
			Best = Index;
		}
	}
	return Best;
}

bool AScalebornFishGroup::CatchFishForDragon(int32 Index)
{
	if (!Fish.IsValidIndex(Index) || !Meshes.IsValidIndex(Index))
	{
		return false;
	}
	FFish& F = Fish[Index];
	const double Now = GetWorld()->GetTimeSeconds();
	if (F.EatenUntil > Now || F.State == EScalebornFishState::Hooked || F.State == EScalebornFishState::Landed)
	{
		return false;
	}
	F.EatenUntil = Now + 20.0;
	Meshes[Index]->SetVisibility(false);
	return true;
}

int32 AScalebornFishGroup::FindNearestFish(FVector Location) const
{
	int32 Best = -1; float BestD = TNumericLimits<float>::Max();
	const double Now = GetWorld()->GetTimeSeconds();
	for (int32 i = 0; i < Fish.Num(); ++i)
	{
		const FFish& F = Fish[i];
		if (F.EatenUntil > Now)
		{
			continue;
		}
		const float D = FVector::DistSquared(F.Pos, Location);
		if (D < BestD) { BestD = D; Best = i; }
	}
	return Best;
}

void AScalebornFishGroup::HookFish(int32 Index, USceneComponent* LineEnd)
{
	if (!Fish.IsValidIndex(Index) || !LineEnd || Fish[Index].EatenUntil > GetWorld()->GetTimeSeconds())
	{
		return;
	}
	FFish& F = Fish[Index];
	F.Line = LineEnd;
	F.State = EScalebornFishState::Hooked; F.StateTime = 0.f;
	Play(F, Index, ClipNamed(TEXT("Caught")), 0.15f, false, 1.f);
	Splash(F.Pos, BodyLength * F.Scale * 0.7f, 14);
}

void AScalebornFishGroup::ReleaseFish(int32 Index)
{
	if (!Fish.IsValidIndex(Index))
	{
		return;
	}
	FFish& F = Fish[Index];
	F.Line.Reset();
	if (F.Pos.Z > WaterSurfaceZ)
	{
		LandFish(Index, F.Pos);
	}
	else
	{
		F.State = EScalebornFishState::Swim; F.StateTime = 0.f; F.Panic = 1.f; F.Flee = -F.Rot.GetForwardVector();
	}
}

void AScalebornFishGroup::LandFish(int32 Index, FVector Location)
{
	if (!Fish.IsValidIndex(Index))
	{
		return;
	}
	FFish& F = Fish[Index];
	F.Line.Reset();
	F.Pos = Location;
	F.LandVz = 0.f;
	F.State = EScalebornFishState::Landed; F.StateTime = 0.f;
	Play(F, Index, ClipNamed(TEXT("Landed_Flop")), 0.2f, true, 1.f);
}

void AScalebornFishGroup::JumpNow(int32 Index)
{
	if (!Fish.IsValidIndex(Index))
	{
		return;
	}
	FFish& F = Fish[Index];
	const float BL = BodyLength * F.Scale;
	F.JumpDir = F.Rot.GetForwardVector().GetSafeNormal2D();
	if (F.JumpDir.IsNearlyZero()) { F.JumpDir = FVector::ForwardVector; }
	F.JumpStart = FVector(F.Pos.X, F.Pos.Y, FMath::Min(F.Pos.Z, WaterSurfaceZ - BL * 0.6f));
	F.JumpDur = FMath::Max(0.6f, FMath::Sqrt(JumpHeightBL * BL / 490.f) * 2.f + 0.3f);   // airtime from the height
	F.State = EScalebornFishState::Jump; F.StateTime = 0.f; F.bAboveWater = false;
	UAnimSequence* J = ClipNamed(TEXT("Jump"));
	Play(F, Index, J, 0.15f, false, J ? J->GetPlayLength() / F.JumpDur : 1.f);
}

void AScalebornFishGroup::GulpNow(int32 Index)
{
	if (Fish.IsValidIndex(Index))
	{
		Fish[Index].State = EScalebornFishState::Gulp; Fish[Index].StateTime = 0.f;
	}
}

FVector AScalebornFishGroup::GetFishLocation(int32 Index) const
{
	return Fish.IsValidIndex(Index) ? Fish[Index].Pos : FVector::ZeroVector;
}

FString AScalebornFishGroup::GetFishStateName(int32 Index) const
{
	return Fish.IsValidIndex(Index) ? StateName(Fish[Index].State) : FString();
}

FString AScalebornFishGroup::GetFishClipName(int32 Index) const
{
	return Fish.IsValidIndex(Index) && Fish[Index].Clip ? Fish[Index].Clip->GetName() : FString();
}

FVector AScalebornFishGroup::GetFishBegTarget(int32 Index) const
{
	return Fish.IsValidIndex(Index) ? Fish[Index].BegTarget : FVector::ZeroVector;
}

FVector AScalebornFishGroup::GetGroupCenter() const
{
	FVector C = FVector::ZeroVector;
	for (const FFish& F : Fish) { C += F.Pos; }
	return Fish.Num() ? C / Fish.Num() : GetActorLocation();
}

float AScalebornFishGroup::GetGroupRadius() const
{
	const FVector C = GetGroupCenter();
	TArray<float> D;
	for (const FFish& F : Fish) { D.Add(FVector::Dist(F.Pos, C)); }
	D.Sort();
	return D.Num() ? D[FMath::Min(D.Num() - 1, FMath::FloorToInt(D.Num() * 0.9f))] : 0.f;
}

float AScalebornFishGroup::GetAveragePanic() const
{
	float P = 0.f;
	for (const FFish& F : Fish) { P += F.Panic; }
	return Fish.Num() ? P / Fish.Num() : 0.f;
}
