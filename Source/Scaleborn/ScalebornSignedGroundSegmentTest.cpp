#include "CoreMinimal.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Misc/AutomationTest.h"
#include "ScalebornGroundMotion.h"
#include "UObject/StrongObjectPtr.h"
#include "UObject/UObjectGlobals.h"

// The runtime helper is deliberately exercised directly; no duplicate phase formula.
namespace ScalebornGroundMontagePhase
{
	bool Resolve(const UAnimMontage& Montage, const UAnimSequence& Sequence, const FScalebornGroundClip& Clip,
		float TrackSeconds, float InstanceRate, float& SourceSeconds, float& EffectiveCadence);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FScalebornSignedGroundSegmentTest, "Scaleborn.Locomotion.SignedGroundSegment",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FScalebornSignedGroundSegmentTest::RunTest(const FString& Parameters)
{
	UAnimSequence* Forward = LoadObject<UAnimSequence>(nullptr,
		TEXT("/Game/Scaleborn/Rider/Retargeted/Sword/WalkF.WalkF"));
	UAnimSequence* Backward = LoadObject<UAnimSequence>(nullptr,
		TEXT("/Game/Scaleborn/Rider/Retargeted/Sword/WalkB.WalkB"));
	if (!TestNotNull(TEXT("Installed forward walk exists"), Forward)
		|| !TestNotNull(TEXT("Installed reverse walk exists"), Backward)) return false;
	if (!TestEqual(TEXT("Original forward asset RateScale"), Forward->RateScale, 1.f, .001f)
		|| !TestEqual(TEXT("Original reverse asset RateScale"), Backward->RateScale, -1.f, .001f)) return false;

	TStrongObjectPtr<UAnimSequence> FasterForward(DuplicateObject<UAnimSequence>(Forward, GetTransientPackage()));
	TStrongObjectPtr<UAnimSequence> FasterBackward(DuplicateObject<UAnimSequence>(Backward, GetTransientPackage()));
	if (!TestTrue(TEXT("Transient duplicate pair exists"), FasterForward.IsValid() && FasterBackward.IsValid())) return false;
	FasterForward->RateScale = 1.25f;
	FasterBackward->RateScale = -1.25f;
	TStrongObjectPtr<UAnimMontage> Montage(UAnimMontage::CreateSlotAnimationAsDynamicMontage(
		Forward, TEXT("DefaultSlot"), 0.f, 0.f));
	if (!TestTrue(TEXT("Dynamic test montage exists"), Montage.IsValid())) return false;
	if (!TestEqual(TEXT("Dynamic test montage slot count"), Montage->SlotAnimTracks.Num(), 1)) return false;
	FSlotAnimationTrack& Slot = Montage->SlotAnimTracks[0];
	if (!TestEqual(TEXT("Dynamic test montage segment count"), Slot.AnimTrack.AnimSegments.Num(), 1)) return false;
	FAnimSegment& Segment = Slot.AnimTrack.AnimSegments[0];

	auto Resolve = [&](UAnimSequence& Asset, float Position, float InstanceRate, float& Actual, float& Cadence)
	{
		FScalebornGroundClip Clip;
		Clip.Sequence = &Asset;
		Clip.Duration = Asset.GetPlayLength();
		return ScalebornGroundMontagePhase::Resolve(*Montage, Asset, Clip, Position, InstanceRate, Actual, Cadence);
	};
	auto SetAsset = [&](UAnimSequence& Asset)
	{
		Segment.SetAnimReference(&Asset, true);
		Segment.LoopingCount = 3;
	};
	auto CheckAgainstNativeSegment = [&](const TCHAR* Label, UAnimSequence& Asset, float Position, float Rate,
		float ExpectedPhase, float ExpectedCadence)
	{
		float EnginePhase = -100.f;
		UAnimSequenceBase* EngineAsset = Segment.GetAnimationData(Position, EnginePhase);
		float Phase = -100.f, Cadence = -100.f;
		const bool bResolved = Resolve(Asset, Position, Rate, Phase, Cadence);
		TestTrue(FString::Printf(TEXT("%s engine segment resolves exact asset"), Label), EngineAsset == &Asset);
		TestTrue(FString::Printf(TEXT("%s contact solver resolves exact segment"), Label), bResolved);
		if (bResolved && EngineAsset == &Asset)
		{
			TestEqual(FString::Printf(TEXT("%s uses UE source time"), Label), Phase, EnginePhase, .0001f);
			TestEqual(FString::Printf(TEXT("%s expected source phase"), Label), Phase, ExpectedPhase, .001f);
			TestEqual(FString::Printf(TEXT("%s effective cadence"), Label), Cadence, ExpectedCadence, .001f);
		}
	};

	// Use a 0.15..0.95 second source subrange and a 0.4 second track offset on real sequences.
	// Values are selected independent of asset duration, whose sufficiency is checked first.
	if (!TestTrue(TEXT("Both original clips cover the chosen subrange"),
		Forward->GetPlayLength() > .95f && Backward->GetPlayLength() > .95f)) return false;
	auto Configure = [&]() { Segment.StartPos = .4f; Segment.AnimStartTime = .15f; Segment.AnimEndTime = .95f; };
	SetAsset(*Forward); Configure();
	CheckAgainstNativeSegment(TEXT("Forward offset"), *Forward, .6f, 1.f, .35f, 1.f);
	CheckAgainstNativeSegment(TEXT("Forward wrap"), *Forward, 1.4f, 1.f, .35f, 1.f);
	SetAsset(*Backward); Configure();
	CheckAgainstNativeSegment(TEXT("Reverse offset"), *Backward, .6f, 1.f, .75f, 1.f);
	CheckAgainstNativeSegment(TEXT("Reverse wrap"), *Backward, 1.4f, 1.f, .75f, 1.f);
	SetAsset(*FasterForward); Configure();
	CheckAgainstNativeSegment(TEXT("Forward 1.25"), *FasterForward, .6f, 1.f, .40f, 1.25f);
	SetAsset(*FasterBackward); Configure();
	CheckAgainstNativeSegment(TEXT("Reverse 1.25"), *FasterBackward, .6f, 1.f, .70f, 1.25f);
	CheckAgainstNativeSegment(TEXT("Reverse 1.25 wrap"), *FasterBackward, 1.24f, 1.f, .70f, 1.25f);
	Montage->RateScale = .8f;
	CheckAgainstNativeSegment(TEXT("Montage and instance cadence"), *FasterBackward, .6f, 1.5f, .70f, 1.5f);
	Montage->RateScale = 1.f;

	float Phase = 0.f, Cadence = 0.f;
	TestFalse(TEXT("Out-of-segment position rejects"), Resolve(*FasterBackward, .1f, 1.f, Phase, Cadence));
	TestFalse(TEXT("Zero playback rate rejects"), Resolve(*FasterBackward, .6f, 0.f, Phase, Cadence));
	Slot.SlotName = TEXT("OtherSlot");
	TestFalse(TEXT("Wrong slot rejects"), Resolve(*FasterBackward, .6f, 1.f, Phase, Cadence));
	Slot.SlotName = TEXT("DefaultSlot");
	const FAnimSegment SecondSegment = Segment;
	Slot.AnimTrack.AnimSegments.Add(SecondSegment);
	TestFalse(TEXT("Ambiguous multiple segments reject"), Resolve(*FasterBackward, .6f, 1.f, Phase, Cadence));
	Slot.AnimTrack.AnimSegments.RemoveAt(1);
	Montage->SlotAnimTracks.AddDefaulted();
	TestFalse(TEXT("Ambiguous multiple slots reject"), Resolve(*FasterBackward, .6f, 1.f, Phase, Cadence));
	Montage->SlotAnimTracks.RemoveAt(1);
	FScalebornGroundClip WrongClip;
	WrongClip.Sequence = Forward;
	WrongClip.Duration = Forward->GetPlayLength();
	TestFalse(TEXT("Sequence/metadata identity mismatch rejects"),
		ScalebornGroundMontagePhase::Resolve(*Montage, *FasterBackward, WrongClip, .6f, 1.f, Phase, Cadence));
	TestEqual(TEXT("Forward source RateScale unchanged"), Forward->RateScale, 1.f, .001f);
	TestEqual(TEXT("Reverse source RateScale unchanged"), Backward->RateScale, -1.f, .001f);
	return true;
}

#endif
