#include "ScalebornGroundMotion.h"

#include "Algo/AllOf.h"
#include "Algo/BinarySearch.h"
#include "Algo/IsSorted.h"
#include "Animation/AnimClassInterface.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimSequence.h"
#include "Animation/BlendSpace.h"
#include "Animation/Skeleton.h"
#include "AnimNodes/AnimNode_BlendSpacePlayer.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HAL/IConsoleManager.h"
#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#endif
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#endif

namespace
{
	TAutoConsoleVariable<bool> RiderCorrection(TEXT("scaleborn.Locomotion.RiderRate"), false,
		TEXT("Calibrate explicitly registered Scarlett ground loops using the baked stride profile."));
	TAutoConsoleVariable<bool> DragonCorrection(TEXT("scaleborn.Locomotion.DragonRate"), false,
		TEXT("Calibrate explicitly registered dragon ground loops using the baked quadruped profile."));
	TAutoConsoleVariable<bool> DragonSpeedCalibration(TEXT("scaleborn.Locomotion.DragonCalibratedSpeed"), false,
		TEXT("Use the measured movement speed for the dragon's stalk and reverse postures."));
	TAutoConsoleVariable<bool> TemplateBlendCalibration(TEXT("scaleborn.Locomotion.TemplateBlend"), false,
		TEXT("Use calibrated local copies of the unarmed and dragon ground blendspaces."));
	TAutoConsoleVariable<bool> RifleStopCalibration(TEXT("scaleborn.Locomotion.RifleWalkStop"), false,
		TEXT("Match the forward rifle walk stop rate to observed capsule braking distance."));

	const TCHAR* OriginalBlendPaths[] = {
		TEXT("/Game/Characters/Mannequins/Anims/Unarmed/BS_Idle_Walk_Run.BS_Idle_Walk_Run"),
		TEXT("/Game/Dragon/Animations/BS_Dragon_Locomotion.BS_Dragon_Locomotion")
	};
	const TCHAR* CalibratedBlendPaths[] = {
		TEXT("/Game/Scaleborn/Rider/Locomotion/BS_CalibratedUnarmed.BS_CalibratedUnarmed"),
		TEXT("/Game/Scaleborn/Rider/Locomotion/BS_CalibratedDragonGround.BS_CalibratedDragonGround")
	};

	struct FFootPlantEvent
	{
		float Time;
		FName Marker;
	};

	TArray<FFootPlantEvent, TInlineAllocator<16>> CollectFootPlantEvents(const FScalebornGroundClip& Clip)
	{
		TArray<FFootPlantEvent, TInlineAllocator<16>> Events;
		for (const FScalebornFootContactTrack& Track : Clip.Contacts)
		{
			if (Track.PlantMarker.IsNone()) continue;
			for (float Time : Track.PlantTimes)
				if (FMath::IsFinite(Time) && Time >= 0.f && Time < Clip.Duration) Events.Add({Time, Track.PlantMarker});
		}
		Events.Sort([](const FFootPlantEvent& Left, const FFootPlantEvent& Right) { return Left.Time < Right.Time; });
		return Events;
	}
}

void UScalebornGroundMotion::LoadLibrary()
{
	if (!bSearched)
	{
		bSearched = true;
		Library = LoadObject<UScalebornGroundMotionLibrary>(nullptr,
			TEXT("/Game/Scaleborn/Rider/Locomotion/DA_GroundMotion.DA_GroundMotion"), nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (Library && Library->SchemaVersion == 1)
			for (int32 I = 0; I < Library->Clips.Num(); ++I) ClipIndices.Add(Library->Clips[I].Sequence.ToSoftObjectPath(), I);
	}
}

const FScalebornGroundClip* UScalebornGroundMotion::FindClip(const UAnimSequence& Sequence)
{
	LoadLibrary();
	const FSoftObjectPath Path(&Sequence);
	const FScalebornGroundClip* Found = nullptr;
#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
	Found = BladePreviewAliases.Find(Path);
#endif
	if (!Found)
	{
		const int32* Index = ClipIndices.Find(Path);
		if (!Index)
		{
			if (!MissingClips.Contains(Path))
			{
				MissingClips.Add(Path);
				UE_LOG(LogTemp, Verbose, TEXT("No ground motion metadata for %s. Using original playback."), *Path.ToString());
			}
			return nullptr;
		}
		Found = &Library->Clips[*Index];
	}
	const FScalebornGroundClip& Clip = *Found;
	if (FSoftObjectPath(Sequence.GetSkeleton()) != Clip.Skeleton || Clip.Fingerprint.IsEmpty()
		|| !FMath::IsNearlyEqual(Sequence.GetPlayLength(), Clip.Duration, 0.002f)
		|| !FMath::IsFinite(Clip.AuthoredSpeed) || Clip.AuthoredSpeed < 10.f || Clip.Confidence < 0.50f
		|| Sequence.HasRootMotion() != Clip.bSourceRootMotion)
		return nullptr;
	return &Clip;
}

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
bool UScalebornGroundMotion::RegisterBladePreviewAliases(TConstArrayView<UAnimSequence*> Originals,
	TConstArrayView<UAnimSequence*> Previews, const FString& PreviewRoot)
{
	FString Slot, MetadataOptIn;
	if (!IsInGameThread() || !GetWorld() || GetWorld()->WorldType != EWorldType::PIE || !GetWorld()->HasBegunPlay()
		|| !FParse::Param(FCommandLine::Get(), TEXT("nop4"))
		|| !FParse::Value(FCommandLine::Get(), TEXT("ScalebornFixtureSlot="), Slot)
		|| !FParse::Value(FCommandLine::Get(), TEXT("ScalebornBladePreviewMetadata="), MetadataOptIn)
		|| Slot != MetadataOptIn || !Slot.StartsWith(TEXT("PlanPilot_")) || Slot.Len() != 18
		|| PreviewRoot != FString::Printf(TEXT("/Game/Scaleborn/Verification/BladeFootPreview_%s"), *Slot.Right(8))
		|| Originals.Num() != 2 || Previews.Num() != 2 || !BladePreviewAliases.IsEmpty()) return false;
	for (const TCHAR Character : Slot.Right(8))
		if (!FChar::IsDigit(Character) && (Character < TEXT('a') || Character > TEXT('f'))) return false;
	static const TCHAR* const Names[] = { TEXT("WalkF"), TEXT("WalkB") };
	static const TCHAR* const ExpectedFingerprints[] = {
		TEXT("60e7abe9378e39ad378216ef84962d5ccc9f54d5ce38de3bb8e077f6218d10ba"),
		TEXT("e08df44fc23c75a01a42fa9e5f41f214b48a8b0eaffa9d3ea0c78651d98ddef9") };
	LoadLibrary();
	TArray<FScalebornGroundClip, TInlineAllocator<2>> Verified;
	for (int32 Index = 0; Index < 2; ++Index)
	{
		UAnimSequence* Original = Originals[Index];
		UAnimSequence* Preview = Previews[Index];
		const FString OriginalPath = FString::Printf(TEXT("/Game/Scaleborn/Rider/Retargeted/Sword/%s.%s"), Names[Index], Names[Index]);
		const FString PreviewPath = FString::Printf(TEXT("%s/%s.%s"), *PreviewRoot, Names[Index], Names[Index]);
		const float ExpectedRate = Index == 0 ? 1.f : -1.f;
		if (!Original || !Preview || Original == Preview || Original->GetPathName() != OriginalPath
			|| Preview->GetPathName() != PreviewPath || !FMath::IsNearlyEqual(Original->RateScale, ExpectedRate, .001f)
			|| !FMath::IsNearlyEqual(Preview->RateScale, ExpectedRate, .001f)
			|| Preview->GetSkeleton() != Original->GetSkeleton() || Preview->HasRootMotion() != Original->HasRootMotion()
			|| !FMath::IsNearlyEqual(Preview->GetPlayLength(), Original->GetPlayLength(), .002f)
			|| ClipIndices.Contains(FSoftObjectPath(Preview))) return false;
		const FScalebornGroundClip* OriginalClip = FindClip(*Original);
		if (!OriginalClip || !OriginalClip->Fingerprint.Equals(ExpectedFingerprints[Index], ESearchCase::IgnoreCase)
			|| !FMath::IsFinite(OriginalClip->Confidence) || OriginalClip->Confidence < .5f
			|| OriginalClip->Contacts.Num() != 2) return false;
		for (const FName Bone : { FName(TEXT("foot_l")), FName(TEXT("foot_r")) })
		{
			const FScalebornFootContactTrack* Track = OriginalClip->Contacts.FindByPredicate(
				[Bone](const FScalebornFootContactTrack& Value) { return Value.Bone == Bone; });
			if (!Track || Track->Samples.Num() < 2 || Track->PlantTimes.IsEmpty() || Track->PlantMarker.IsNone()
				|| !Algo::AllOf(Track->Samples, [](float Value) { return FMath::IsFinite(Value) && Value >= 0.f && Value <= 1.f; })
				|| !Algo::AllOf(Track->PlantTimes, [OriginalClip](float Value) { return FMath::IsFinite(Value) && Value >= 0.f && Value < OriginalClip->Duration; })) return false;
		}
		FScalebornGroundClip Copy = *OriginalClip;
		Copy.Sequence = Preview; // Metadata is copied in memory; DA_GroundMotion is never edited.
		Verified.Add(MoveTemp(Copy));
	}
	for (int32 Index = 0; Index < 2; ++Index) BladePreviewAliases.Add(FSoftObjectPath(Previews[Index]), MoveTemp(Verified[Index]));
	if (BladePreviewAliases.Num() == 2) return true;
	BladePreviewAliases.Reset();
	return false;
}

bool UScalebornGroundMotion::ClearBladePreviewAliases()
{
	if (!IsInGameThread()) return false;
	BladePreviewAliases.Reset();
	return BladePreviewAliases.IsEmpty();
}
#endif

bool UScalebornGroundMotion::IsRiderCorrectionEnabled() { return RiderCorrection.GetValueOnGameThread(); }
bool UScalebornGroundMotion::IsDragonCorrectionEnabled() { return DragonCorrection.GetValueOnGameThread(); }
bool UScalebornGroundMotion::IsDragonSpeedCalibrationEnabled() { return DragonSpeedCalibration.GetValueOnGameThread(); }
bool UScalebornGroundMotion::IsRifleStopCalibrationEnabled() { return RifleStopCalibration.GetValueOnGameThread(); }

const FScalebornGroundStopCurve* UScalebornGroundMotion::FindGroundStop(const UAnimSequence& Sequence)
{
	LoadLibrary();
	if (!Library || Library->SchemaVersion != 1) return nullptr;
	const FSoftObjectPath Path(&Sequence);
	for (const FScalebornGroundStopCurve& Curve : Library->GroundStops)
	{
		if (Curve.Sequence.ToSoftObjectPath() == Path && Curve.DistanceSamples.Num() > 2 && Curve.SampleSeconds > 0.f
			&& FMath::IsNearlyEqual((Curve.DistanceSamples.Num() - 1) * Curve.SampleSeconds, Sequence.GetPlayLength(), .002f)
			&& Curve.DistanceSamples[0] == 0.f && Curve.DistanceSamples.Last() >= 20.f
			&& Algo::AllOf(Curve.DistanceSamples, [](float Distance) { return FMath::IsFinite(Distance); })
			&& Algo::IsSorted(Curve.DistanceSamples)) return &Curve;
	}
	return nullptr;
}

float FScalebornGroundStopCurve::TimeAtDistance(float Distance) const
{
	if (Distance <= 0.f) return 0.f;
	// On a plateau, choose the first frame that reaches the distance. A stop
	// must finish its travelling phase before the authored standing hold.
	Distance = FMath::Min(Distance, DistanceSamples.Last());
	const int32 Next = FMath::Clamp(Algo::LowerBound(DistanceSamples, Distance), 1, DistanceSamples.Num() - 1);
	const float Previous = DistanceSamples[Next - 1];
	const float Step = DistanceSamples[Next] - Previous;
	return (Next - 1 + (Step > UE_SMALL_NUMBER ? (Distance - Previous) / Step : 0.f)) * SampleSeconds;
}

void UScalebornGroundMotion::SelectTemplateBlendSpace(UAnimInstance& Animation, bool bDragon, bool bGrounded)
{
	const int32 Profile = bDragon ? 1 : 0;
	const bool bCalibrate = bGrounded && TemplateBlendCalibration.GetValueOnGameThread();
	if (!bCalibrate && !bSearchedBlendSpace[Profile]) return;
	if (!bSearchedBlendSpace[Profile])
	{
		bSearchedBlendSpace[Profile] = true;
		OriginalBlendSpaces.SetNum(UE_ARRAY_COUNT(OriginalBlendPaths));
		CalibratedBlendSpaces.SetNum(UE_ARRAY_COUNT(CalibratedBlendPaths));
		OriginalBlendSpaces[Profile] = LoadObject<UBlendSpace>(nullptr, OriginalBlendPaths[Profile], nullptr, LOAD_NoWarn | LOAD_Quiet);
		CalibratedBlendSpaces[Profile] = LoadObject<UBlendSpace>(nullptr, CalibratedBlendPaths[Profile], nullptr, LOAD_NoWarn | LOAD_Quiet);
	}
	auto* Original = OriginalBlendSpaces[Profile].Get();
	auto* Calibrated = CalibratedBlendSpaces[Profile].Get();
	const auto* Graph = IAnimClassInterface::GetFromClass(Animation.GetClass());
	if (!Original || !Calibrated || !Graph || Original->GetSkeleton() != Calibrated->GetSkeleton()) return;
	auto* From = bCalibrate ? Original : Calibrated;
	auto* To = bCalibrate ? Calibrated : Original;
	// Bone finalization runs after the animation task. Change only the player's instance,
	// leaving its graph, input axes, graph transitions and montage slots in place.
	for (const FStructProperty* Property : Graph->GetAnimNodeProperties())
	{
		if (Property->Struct != FAnimNode_BlendSpacePlayer::StaticStruct()) continue;
		auto* Player = Property->ContainerPtrToValuePtr<FAnimNode_BlendSpacePlayer>(&Animation);
		if (Player->GetBlendSpace() == From)
		{
			Player->SetBlendSpace(To);
			if (bCalibrate && !bReportedBlendSpace[Profile])
			{
				bReportedBlendSpace[Profile] = true;
				UE_LOG(LogTemp, Display, TEXT("Scaleborn ground template uses %s on %s"), *To->GetName(), *Animation.GetName());
			}
		}
	}
}

float UScalebornGroundMotion::GroundSpeed(const ACharacter& Character)
{
	// CMC Velocity is already based-relative on ground. Imparted base velocity
	// is added on leaving the base, which is excluded by the grounded caller.
	return Character.GetCharacterMovement()->Velocity.Size2D();
}

float UScalebornGroundMotion::CorrectRate(float Legacy, float Previous, float Speed, float AuthoredSpeed, float DeltaTime)
{
	if (!FMath::IsFinite(Speed) || !FMath::IsFinite(AuthoredSpeed) || AuthoredSpeed < 10.f) return Legacy;
	const float Target = Speed < 20.f ? Legacy
		: FMath::Clamp(Speed / AuthoredSpeed, Legacy * 0.8f, Legacy * 1.25f);
	return FMath::Lerp(Previous, Target, 1.f - FMath::Exp(-16.f * FMath::Max(0.f, DeltaTime)));
}

float UScalebornGroundMotion::TransferPhase(const FScalebornGroundClip& From, const FScalebornGroundClip& To,
	float Position, float Fallback, bool* bMatchedMarkers)
{
	if (bMatchedMarkers) *bMatchedMarkers = false;
	const double DirectionMatch = FVector::DotProduct(From.Direction, To.Direction);
	if (!FMath::IsFinite(From.Duration) || !FMath::IsFinite(To.Duration)
		|| !FMath::IsFinite(Position) || !FMath::IsFinite(Fallback) || !FMath::IsFinite(DirectionMatch)
		|| From.Duration <= UE_SMALL_NUMBER || To.Duration <= UE_SMALL_NUMBER || DirectionMatch < 0.7) return Fallback;
	const auto A = CollectFootPlantEvents(From);
	const auto B = CollectFootPlantEvents(To);
	if (A.Num() < 2 || B.Num() < 2) return Fallback;
	const float Phase = FMath::Fmod(FMath::Max(0.f, Position), From.Duration);
	int32 Prev = A.Num() - 1;
	for (int32 I = 0; I < A.Num() && A[I].Time <= Phase; ++I) Prev = I;
	const int32 Next = (Prev + 1) % A.Num();
	const auto Wrap = [](float Value, float Length) { return FMath::Fmod(Value + Length, Length); };
	const float Span = Wrap(A[Next].Time - A[Prev].Time, From.Duration);
	if (Span <= UE_SMALL_NUMBER) return Fallback;
	const float Alpha = Wrap(Phase - A[Prev].Time, From.Duration) / Span;
	float Result = Fallback;
	float Error = To.Duration;
	for (int32 I = 0; I < B.Num(); ++I)
	{
		const int32 J = (I + 1) % B.Num();
		if (B[I].Marker != A[Prev].Marker || B[J].Marker != A[Next].Marker) continue;
		const float Interval = Wrap(B[J].Time - B[I].Time, To.Duration);
		if (Interval <= UE_SMALL_NUMBER) continue;
		const float Candidate = Wrap(B[I].Time + Alpha * Interval, To.Duration);
		const float Difference = FMath::Abs(Candidate - Fallback);
		const float Distance = FMath::Min(Difference, To.Duration - Difference);
		if (Distance < Error)
		{
			Error = Distance;
			Result = Candidate;
			if (bMatchedMarkers) *bMatchedMarkers = true;
		}
	}
	return Result;
}

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FScalebornGroundStopDistanceTest, "Scaleborn.Locomotion.StopDistance",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FScalebornGroundStopDistanceTest::RunTest(const FString& Parameters)
{
	FScalebornGroundStopCurve Curve;
	Curve.SampleSeconds = .1f;
	Curve.DistanceSamples = {0.f, 4.f, 7.f, 9.f, 9.f, 9.f};
	TestEqual(TEXT("Subsample distance interpolates in the moving interval"), Curve.TimeAtDistance(5.5f), .15f, .001f);
	TestEqual(TEXT("End of travel selects the beginning of the hold"), Curve.TimeAtDistance(9.f), .3f, .001f);
	TestEqual(TEXT("Excess distance clamps to the end of travel"), Curve.TimeAtDistance(14.f), .3f, .001f);
	TestEqual(TEXT("Negative distance clamps to the first pose"), Curve.TimeAtDistance(-2.f), 0.f, .001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FScalebornGroundContactPhaseTest, "Scaleborn.Locomotion.ContactPhase",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FScalebornGroundContactPhaseTest::RunTest(const FString& Parameters)
{
	FScalebornGroundClip Slow, Fast;
	Slow.Duration = 1.f;
	Fast.Duration = .6f;
	for (FScalebornGroundClip* Clip : {&Slow, &Fast})
	{
		Clip->Contacts.SetNum(2);
		Clip->Contacts[0].PlantMarker = TEXT("LeftPlant");
		Clip->Contacts[1].PlantMarker = TEXT("RightPlant");
	}
	Slow.Contacts[0].PlantTimes = {.2f};
	Slow.Contacts[1].PlantTimes = {.7f};
	Fast.Contacts[0].PlantTimes = {.1f};
	Fast.Contacts[1].PlantTimes = {.5f};
	bool bMatched = false;
	const float AcrossSeam = UScalebornGroundMotion::TransferPhase(Slow, Fast, .95f, .57f, &bMatched);
	TestTrue(TEXT("The right-to-left interval matches across the loop seam"), bMatched);
	TestEqual(TEXT("The middle of the right-to-left interval maps to the loop seam"),
		FMath::Min(AcrossSeam, Fast.Duration - AcrossSeam), 0.f, .001f);
	Fast.Direction = -FVector::ForwardVector;
	const float Reverse = UScalebornGroundMotion::TransferPhase(Slow, Fast, .95f, .57f, &bMatched);
	TestFalse(TEXT("Reversals release the old contact phase"), bMatched);
	TestEqual(TEXT("Reversals use the caller's fallback phase"), Reverse, .57f, .001f);
	Fast.Direction = Slow.Direction;
	Fast.Duration = -.6f;
	TestEqual(TEXT("Invalid contact metadata keeps the fallback"),
		UScalebornGroundMotion::TransferPhase(Slow, Fast, .95f, .57f, &bMatched), .57f, .001f);
	TestFalse(TEXT("Invalid metadata cannot retain anchors"), bMatched);
	return true;
}
#endif
