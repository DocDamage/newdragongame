#include "ScalebornDragonSwimAnimInstance.h"

#include "Animation/AnimNodeBase.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimationPoseData.h"
#include "AnimationRuntime.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HAL/IConsoleManager.h"
#include "CoreGlobals.h"
#include "ScalebornFlightAnimComponent.h"

DEFINE_LOG_CATEGORY_STATIC(LogScalebornShoreLegs, Log, All);

namespace
{
	TAutoConsoleVariable<bool> CVarDragonShoreLegKinematics(TEXT("scaleborn.Dragon.ShoreLegKinematics"), false,
		TEXT("Retain the surface-swim leg inputs during the vertical segment of incremental shoreline clearance."),
		ECVF_Default);
}

namespace ScalebornSwim
{
	FCompactPoseBoneIndex Find(const FCompactPose& Pose, FName Name)
	{
		const FBoneContainer& Bones = Pose.GetBoneContainer();
		const int32 Mesh = Bones.GetPoseBoneIndexForBoneName(Name);
		return Mesh == INDEX_NONE ? FCompactPoseBoneIndex(INDEX_NONE) : Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(Mesh));
	}

	FQuat CSRot(const FCompactPose& Pose, FCompactPoseBoneIndex Index)
	{
		FQuat Q = FQuat::Identity;
		for (FCompactPoseBoneIndex I = Index; I.IsValid(); I = Pose.GetParentBoneIndex(I))
		{
			Q = Pose[I].GetRotation() * Q;
		}
		return Q;
	}

	/** Turn a bone about a component-space axis through its own pivot (its children follow). */
	void Turn(FCompactPose& Pose, FCompactPoseBoneIndex I, const FVector& AxisCS, float Degrees)
	{
		if (!I.IsValid() || FMath::IsNearlyZero(Degrees, 0.01f))
		{
			return;
		}
		const FCompactPoseBoneIndex P = Pose.GetParentBoneIndex(I);
		const FQuat ParentRot = P.IsValid() ? CSRot(Pose, P) : FQuat::Identity;
		const FQuat R(AxisCS, FMath::DegreesToRadians(Degrees));
		Pose[I].SetRotation((ParentRot.Inverse() * R * ParentRot * Pose[I].GetRotation()).GetNormalized());
	}

	FTransform CSXf(const FCompactPose& Pose, FCompactPoseBoneIndex Index)
	{
		FTransform T = Pose[Index];
		for (FCompactPoseBoneIndex P = Pose.GetParentBoneIndex(Index); P.IsValid(); P = Pose.GetParentBoneIndex(P))
		{
			T = T * Pose[P];
		}
		return T;
	}

	/** Swing a bone (about its pivot, children following) so the line to its child turns toward Want, by Weight. */
	void Aim(FCompactPose& Pose, FCompactPoseBoneIndex I, FCompactPoseBoneIndex Child, const FVector& Want, float Weight)
	{
		if (!I.IsValid() || !Child.IsValid() || Weight <= 0.001f)
		{
			return;
		}
		const FVector Cur = (CSXf(Pose, Child).GetLocation() - CSXf(Pose, I).GetLocation()).GetSafeNormal();
		const FVector W = Want.GetSafeNormal();
		if (Cur.IsNearlyZero() || W.IsNearlyZero())
		{
			return;
		}
		const FQuat R = FQuat::Slerp(FQuat::Identity, FQuat::FindBetweenNormals(Cur, W), FMath::Clamp(Weight, 0.f, 1.f));
		const FCompactPoseBoneIndex P = Pose.GetParentBoneIndex(I);
		const FQuat ParentRot = P.IsValid() ? CSRot(Pose, P) : FQuat::Identity;
		Pose[I].SetRotation((ParentRot.Inverse() * R * ParentRot * Pose[I].GetRotation()).GetNormalized());
	}

	float Smooth(float A, float B, float X)
	{
		const float T = FMath::Clamp((X - A) / FMath::Max(B - A, 1e-3f), 0.f, 1.f);
		return T * T * (3.f - 2.f * T);
	}

	const TArray<FName>& Wings()
	{
		static const TArray<FName> Bones = []
		{
			TArray<FName> Out;
			for (const TCHAR* Side : { TEXT("L"), TEXT("R") })
			{
				for (const TCHAR* Part : { TEXT("wing_shoulder"), TEXT("wing_upper"), TEXT("wing_fore"), TEXT("wing_hand"),
				                           TEXT("wing_spur_01"), TEXT("wing_spur_02") })
				{
					Out.Add(FName(*FString::Printf(TEXT("DEF-%s_%s"), Part, Side)));
				}
				for (int32 F = 1; F <= 5; ++F)
				{
					for (int32 G = 1; G <= 4; ++G)
					{
						Out.Add(FName(*FString::Printf(TEXT("DEF-wing_f%d_%02d_%s"), F, G, Side)));
					}
				}
			}
			return Out;
		}();
		return Bones;
	}
}

void UScalebornDragonSwimAnimInstance::NativeInitializeAnimation()
{
	Super::NativeInitializeAnimation();
	SwimFoldSeq = WingFoldPose.LoadSynchronous();
}

FAnimInstanceProxy* UScalebornDragonSwimAnimInstance::CreateAnimInstanceProxy()
{
	return new FScalebornDragonSwimAnimProxy(this);
}

void UScalebornDragonSwimAnimInstance::DestroyAnimInstanceProxy(FAnimInstanceProxy* InProxy)
{
	delete static_cast<FScalebornDragonSwimAnimProxy*>(InProxy);
}

void FScalebornDragonSwimAnimProxy::Initialize(UAnimInstance* InAnimInstance)
{
	FScalebornDragonAnimProxy::Initialize(InAnimInstance);
	LegInputs = {Alpha, Speed01, TurnRate};
	ShoreEntryLegInputs = {};
	LastSurfaceSwimFrame = 0;
	ShoreLegGeneration = 0;
}

void FScalebornDragonSwimAnimProxy::PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds)
{
	FScalebornDragonAnimProxy::PreUpdate(InAnimInstance, DeltaSeconds);
	const UScalebornDragonSwimAnimInstance* A = CastChecked<UScalebornDragonSwimAnimInstance>(InAnimInstance);
	FoldPose = A->SwimFoldSeq;
	const AActor* Dragon = A->GetOwningActor();
	const UScalebornFlightAnimComponent* Flight = Dragon ? Dragon->FindComponentByClass<UScalebornFlightAnimComponent>() : nullptr;
	const bool bAuthoredTransition = Flight && Flight->IsTraversalAnimationPlaying();
	TransitionAlpha = FMath::FInterpTo(TransitionAlpha, bAuthoredTransition ? 1.f : 0.f, DeltaSeconds, 16.f);
	Alpha = FMath::Clamp(A->SwimAlpha, 0.f, 1.f) * (1.f - TransitionAlpha);
	Speed01 = FMath::Clamp(A->SwimSpeed01, 0.f, 1.2f);
	TurnRate = FMath::Clamp(A->SwimTurnRate, -240.f, 240.f);
	Underwater = FMath::Clamp(A->SwimUnderwater, 0.f, 1.f);
	Pitch = FMath::Clamp(A->SwimPitch, -60.f, 60.f);
	WaveFreq = A->WaveFrequency;
	PaddleFreq = A->PaddleFrequency;
	Tuck = A->TuckSpeed;
	TailBend = A->TailBendDeg; Idle = A->IdleWave; TurnBend = A->TurnBendDeg;
	Swing = A->PaddleSwingDeg; HindTuck = A->HindTuckDeg; FrontTuck = A->FrontTuckDeg;
	TurnSign = A->TurnBendSign; SwingSign = A->LegSwingSign; KneeSgn = A->KneeSign; ElbowSgn = A->ElbowSign;
	UpdateShoreLegInputs(*A, Flight, bAuthoredTransition);
}

void FScalebornDragonSwimAnimProxy::UpdateShoreLegInputs(const UScalebornDragonSwimAnimInstance& Anim,
	const UScalebornFlightAnimComponent* Flight, bool bAuthoredTransition)
{
	const FSwimLegInputs PreviousLegInputs = LegInputs;
	LegInputs = {Alpha, Speed01, TurnRate};
	float RiseProgress = 0.f;
	const bool bPilot = Flight && CVarDragonShoreLegKinematics.GetValueOnGameThread();
	const uint32 Generation = bPilot ? Flight->GetIncrementalShoreRiseProgress(RiseProgress) : 0;
	if (Generation != 0 && !bAuthoredTransition)
	{
		if (Generation != ShoreLegGeneration && LastSurfaceSwimFrame != 0 && LastSurfaceSwimFrame + 1 == GFrameCounter)
		{
			ShoreEntryLegInputs = PreviousLegInputs;
			ShoreLegGeneration = Generation;
		}
		if (Generation == ShoreLegGeneration)
		{
			// The collision owner zeroes velocity on the entry tick. Preserve the existing swim tuck while
			// the capsule clears the lip, then let the legs rejoin the ordinary pose before the wade preview.
			const float Hold = 1.f - ScalebornSwim::Smooth(0.62f, 1.f, RiseProgress);
			LegInputs.Alpha = FMath::Lerp(Alpha, ShoreEntryLegInputs.Alpha, Hold);
			LegInputs.Speed01 = FMath::Lerp(Speed01, ShoreEntryLegInputs.Speed01, Hold);
			LegInputs.TurnRate = FMath::Lerp(TurnRate, ShoreEntryLegInputs.TurnRate, Hold);
			UE_LOG(LogScalebornShoreLegs, Verbose,
				TEXT("Rise generation=%u progress=%.4f hold=%.4f speed=%.4f stock_speed=%.4f alpha=%.4f stock_alpha=%.4f"),
				Generation, RiseProgress, Hold, LegInputs.Speed01, Speed01, LegInputs.Alpha, Alpha);
		}
		LastSurfaceSwimFrame = 0;
		return;
	}

	ShoreLegGeneration = 0;
	LastSurfaceSwimFrame = 0;
	if (bPilot && !bAuthoredTransition && !Flight->IsUnderwater() && Alpha > 0.001f)
	{
		const ACharacter* Dragon = Cast<ACharacter>(Anim.GetOwningActor());
		if (const UCharacterMovementComponent* Move = Dragon ? Dragon->GetCharacterMovement() : nullptr;
			Move && Move->IsSwimming())
		{
			LastSurfaceSwimFrame = GFrameCounter;
		}
	}
}

void FScalebornDragonSwimAnimProxy::Update(float DeltaSeconds)
{
	FScalebornDragonAnimProxy::Update(DeltaSeconds);
	const float S = FMath::Clamp(Speed01, 0.f, 1.f);
	WavePhase = FMath::Fmod(WavePhase + UE_TWO_PI * FMath::Lerp(WaveFreq.X, WaveFreq.Y, S) * DeltaSeconds, UE_TWO_PI * 64.f);
	LegPhase = FMath::Fmod(LegPhase + UE_TWO_PI * FMath::Lerp(PaddleFreq.X, PaddleFreq.Y, S) * DeltaSeconds, UE_TWO_PI * 64.f);
}

bool FScalebornDragonSwimAnimProxy::Evaluate_WithRoot(FPoseContext& Output, FAnimNode_Base* InRootNode)
{
	FScalebornDragonAnimProxy::Evaluate_WithRoot(Output, InRootNode);
	if (InRootNode == GetRootNode() && !Output.ExpectsAdditivePose() && (Alpha > 0.001f || LegInputs.Alpha > 0.001f))
	{
		if (Alpha > 0.001f)
		{
			ApplySwimBody(Output);
		}
		if (LegInputs.Alpha > 0.001f)
		{
			ApplySwimLegs(Output, LegInputs);
		}
		Output.Pose.NormalizeRotations();
	}
	return true;
}

void FScalebornDragonSwimAnimProxy::ApplySwimBody(FPoseContext& Output) const
{
	using namespace ScalebornSwim;
	FCompactPose& Pose = Output.Pose;
	// Component space of this rig: +Y is forward (head), +Z up, +X the dragon's left.
	const FVector Up = FVector::UpVector;
	const FVector Side = FVector(1.f, 0.f, 0.f);
	const float S = FMath::Clamp(Speed01, 0.f, 1.f);

	// --- wings folded tight on the back
	if (FoldPose)
	{
		FPoseContext Folded(Output);
		FAnimationPoseData FoldedData(Folded);
		FoldPose->GetAnimationPose(FoldedData, FAnimExtractContext(0.0, false));
		for (const FName& Bone : Wings())
		{
			const FCompactPoseBoneIndex I = Find(Pose, Bone);
			if (I.IsValid())
			{
				Pose[I].BlendWith(Folded.Pose[I], Alpha);
			}
		}
	}

	// --- body: a wave travelling from the chest to the tail tip, plus a C-bend into turns.
	// s runs 0 (chest) .. 1 (tail tip); a bone's bend is the body's curvature there. The spine bones point forward from
	// the hips and the tail bones backward, so the same curvature is the opposite turn on the two chains.
	const float WaveScale = Alpha * (Idle + (1.f - Idle) * S) * (1.f + 0.15f * Underwater);
	const float TurnK = Alpha * TurnSign * TurnBend * FMath::Clamp(TurnRate / 90.f, -1.6f, 1.6f);
	auto Curvature = [&](float Sx)
	{
		const float Amp = TailBend * (0.06f + 0.94f * FMath::Pow(Sx, 1.5f));
		return Amp * WaveScale * FMath::Sin(WavePhase - UE_TWO_PI * 0.85f * Sx) + TurnK * (0.4f + 0.6f * Sx);
	};
	struct FLink { const TCHAR* Name; float S; float Dir; };
	static const FLink Body[] = {
		{ TEXT("DEF-spine_01"), 0.20f, -1.f }, { TEXT("DEF-spine_02"), 0.12f, -1.f }, { TEXT("DEF-chest"), 0.04f, -1.f },
		{ TEXT("DEF-tail_01"), 0.30f, 1.f }, { TEXT("DEF-tail_02"), 0.37f, 1.f }, { TEXT("DEF-tail_03"), 0.44f, 1.f },
		{ TEXT("DEF-tail_04"), 0.51f, 1.f }, { TEXT("DEF-tail_05"), 0.58f, 1.f }, { TEXT("DEF-tail_06"), 0.66f, 1.f },
		{ TEXT("DEF-tail_07"), 0.74f, 1.f }, { TEXT("DEF-tail_08"), 0.82f, 1.f }, { TEXT("DEF-tail_09"), 0.91f, 1.f },
		{ TEXT("DEF-tail_10"), 1.00f, 1.f } };
	// streamline first: the swim clips curl the body (most of all underwater); pull the spine and tail back toward the
	// straight rest pose so it swims long and low like a crocodile, then lay the wave on top
	const float Straighten = Alpha * FMath::Lerp(0.35f, 0.85f, Underwater);
	{
		const FCompactPoseBoneIndex Pel = Find(Pose, TEXT("DEF-pelvis"));
		if (Pel.IsValid())
		{
			Pose[Pel].SetRotation(FQuat::Slerp(Pose[Pel].GetRotation(), Pose.GetRefPose(Pel).GetRotation(), Straighten).GetNormalized());
		}
		for (const FLink& L : Body)
		{
			const FCompactPoseBoneIndex I = Find(Pose, L.Name);
			if (I.IsValid())
			{
				Pose[I].SetRotation(FQuat::Slerp(Pose[I].GetRotation(), Pose.GetRefPose(I).GetRotation(), Straighten).GetNormalized());
			}
		}
	}
	// nose along the swim path: tip the whole body at the hips (positive turns the head up about the dragon's left)
	Turn(Pose, Find(Pose, TEXT("DEF-pelvis")), Side, Pitch * Alpha);
	float FrontTurn = 0.f;
	for (const FLink& L : Body)
	{
		const float Deg = L.Dir * Curvature(L.S);
		Turn(Pose, Find(Pose, L.Name), Up, Deg);
		if (L.Dir < 0.f)
		{
			FrontTurn += Deg;
		}
	}
	// the neck takes the body's swing back out, so the head keeps looking ahead
	Turn(Pose, Find(Pose, TEXT("DEF-neck_01")), Up, -0.55f * FrontTurn);
	Turn(Pose, Find(Pose, TEXT("DEF-neck_02")), Up, -0.35f * FrontTurn);
}

void FScalebornDragonSwimAnimProxy::ApplySwimLegs(FPoseContext& Output, const FSwimLegInputs& Inputs) const
{
	using namespace ScalebornSwim;
	FCompactPose& Pose = Output.Pose;
	const FVector Side = FVector(1.f, 0.f, 0.f);
	const float S = FMath::Clamp(Inputs.Speed01, 0.f, 1.f);

	// --- legs: paddle slow and in turns, tucked back along the body at speed. Each segment is aimed at an angle in the
	// body's own frame (down / forward / back), so it works whatever pose the swim clip has the body in.
	const FCompactPoseBoneIndex Pelvis = Find(Pose, TEXT("DEF-pelvis"));
	const FCompactPoseBoneIndex Chest = Find(Pose, TEXT("DEF-chest"));
	if (!Pelvis.IsValid() || !Chest.IsValid())
	{
		return;
	}
	const FVector Back = (CSXf(Pose, Pelvis).GetLocation() - CSXf(Pose, Chest).GetLocation()).GetSafeNormal();
	const FVector Fwd = -Back;
	FVector Lat = (Side - Back * FVector::DotProduct(Side, Back)).GetSafeNormal();     // the dragon's left
	FVector Down = FVector::CrossProduct(Back, Lat).GetSafeNormal();
	if (Down.Z > 0.f)
	{
		Down = -Down;
	}
	// a direction in the body's side plane: 0 deg = straight down, + toward the head, - toward the tail
	auto Dir = [&](float Deg, float Out)
	{
		const float R = FMath::DegreesToRadians(Deg);
		return (Down * FMath::Cos(R) + Fwd * FMath::Sin(R) + Lat * Out).GetSafeNormal();
	};
	const float TurnShare = FMath::Clamp(FMath::Abs(Inputs.TurnRate) / 120.f, 0.f, 0.8f);
	const float TuckW = Smooth(Tuck.X, Tuck.Y, S) * (1.f - 0.75f * TurnShare);
	struct FLeg { const TCHAR* Upper; const TCHAR* Mid; const TCHAR* End; float Phase; bool bFront; float LatSign; };
	static const FLeg Legs[] = {
		{ TEXT("DEF-thigh_L"), TEXT("DEF-shin_L"), TEXT("DEF-foot_L"), 0.f, false, 1.f },
		{ TEXT("DEF-thigh_R"), TEXT("DEF-shin_R"), TEXT("DEF-foot_R"), UE_PI, false, -1.f },
		{ TEXT("DEF-upper_arm_L"), TEXT("DEF-forearm_L"), TEXT("DEF-hand_L"), UE_PI, true, 1.f },
		{ TEXT("DEF-upper_arm_R"), TEXT("DEF-forearm_R"), TEXT("DEF-hand_R"), 0.f, true, -1.f } };
	for (const FLeg& L : Legs)
	{
		const float Ph = LegPhase + L.Phase;
		const float Stroke = FMath::Sin(Ph);                  // + reaching forward, - the power stroke back
		const float Recover = 0.5f + 0.5f * FMath::Cos(Ph);   // the limb folds while it comes forward again
		// paddling angles (rest pose: thigh ~20 deg forward of down, shin ~80 back; upper arm ~-10, forearm ~+35)
		float UpperP, MidP, UpperT, MidT;
		if (L.bFront)
		{
			UpperP = -10.f + Swing * 0.85f * Stroke;
			MidP = UpperP + 45.f - 45.f * Recover * ElbowSgn * -1.f;
			UpperT = -FrontTuck;                   // back and down along the chest
			MidT = -100.f;                         // forearm laid back under the body
		}
		else
		{
			UpperP = 20.f + Swing * Stroke;
			MidP = UpperP - 100.f - 25.f * Recover * KneeSgn * -1.f;
			UpperT = -HindTuck;
			MidT = -88.f;                          // the shin trails straight back
		}
		const float UpperDeg = FMath::Lerp(UpperP, UpperT, TuckW) * SwingSign;
		const float MidDeg = FMath::Lerp(MidP, MidT, TuckW) * SwingSign;
		const float Out = L.LatSign * FMath::Lerp(0.22f, 0.05f, TuckW);   // paddles splay out, tucked legs hug the body
		const FCompactPoseBoneIndex U = Find(Pose, L.Upper), M = Find(Pose, L.Mid), E = Find(Pose, L.End);
		Aim(Pose, U, M, Dir(UpperDeg, Out), Inputs.Alpha);
		Aim(Pose, M, E, Dir(MidDeg, Out * 0.5f), Inputs.Alpha);
	}
}
