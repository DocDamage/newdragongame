#include "CoreMinimal.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Misc/AutomationTest.h"
#include "ScalebornGroundFootLock.h"
#include "ScalebornGroundMotion.h"
#include "UObject/StrongObjectPtr.h"
#include "UObject/UObjectGlobals.h"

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
	FScalebornGroundClip WrongClip;
	WrongClip.Sequence = Forward;
	WrongClip.Duration = Forward->GetPlayLength();
	TestFalse(TEXT("Sequence/metadata identity mismatch rejects"),
		ScalebornGroundMontagePhase::Resolve(*Montage, *FasterBackward, WrongClip, .6f, 1.f, Phase, Cadence));

	TStrongObjectPtr<UAnimMontage> Incoming(UAnimMontage::CreateSlotAnimationAsDynamicMontage(
		Forward, TEXT("DefaultSlot"), 0.f, 0.f, 1.f, 3));
	if (!TestTrue(TEXT("Incoming test montage exists"), Incoming.IsValid())) return false;
	FAnimSegment& IncomingSegment = Incoming->SlotAnimTracks[0].AnimTrack.AnimSegments[0];
	FScalebornGroundClip From, To;
	From.Contacts.SetNum(2);
	To.Contacts.SetNum(2);
	From.Contacts[0].PlantMarker = To.Contacts[0].PlantMarker = TEXT("LeftPlant");
	From.Contacts[1].PlantMarker = To.Contacts[1].PlantMarker = TEXT("RightPlant");
	From.Contacts[0].PlantTimes = {.2f};
	From.Contacts[1].PlantTimes = {.7f};
	To.Contacts[0].PlantTimes = {.25f};
	To.Contacts[1].PlantTimes = {.75f};
	const auto ConfigureTransfer = [&](UAnimSequence& Old, UAnimSequence& New)
	{
		SetAsset(Old);
		Configure();
		IncomingSegment.SetAnimReference(&New, true);
		IncomingSegment.LoopingCount = 3;
		IncomingSegment.StartPos = .17f;
		IncomingSegment.AnimStartTime = .22f;
		IncomingSegment.AnimEndTime = .92f;
		From.Sequence = &Old;
		To.Sequence = &New;
		From.Duration = Old.GetPlayLength();
		To.Duration = New.GetPlayLength();
	};
	const auto CheckTransfer = [&](const TCHAR* Label, UAnimSequence& Old, UAnimSequence& New,
		float PreviousTrack, float ExpectedSource, float ExpectedIncomingSource)
	{
		float OldSource = 0.f;
		TestTrue(FString::Printf(TEXT("%s outgoing engine source"), Label),
			Segment.GetAnimationData(PreviousTrack, OldSource) == &Old);
		TestEqual(FString::Printf(TEXT("%s outgoing source pose"), Label), OldSource, ExpectedSource, .001f);
		const auto Track = ScalebornGroundMontagePhase::Transfer(
			{*Montage, Old, From, PreviousTrack, 1.f}, {*Incoming, New, To, .45f, 1.f});
		if (TestTrue(FString::Printf(TEXT("%s transfers anchors"), Label), Track.IsSet()))
		{
			float Source = 0.f;
			TestTrue(FString::Printf(TEXT("%s incoming engine source"), Label),
				IncomingSegment.GetAnimationData(*Track, Source) == &New);
			TestEqual(FString::Printf(TEXT("%s incoming marker phase"), Label), Source, ExpectedIncomingSource, .001f);
		}
	};
	ConfigureTransfer(*FasterForward, *FasterBackward);
	CheckTransfer(TEXT("Forward to reverse rate-scaled offsets"), *FasterForward, *FasterBackward, .6f, .4f, .45f);
	ConfigureTransfer(*FasterBackward, *FasterForward);
	CheckTransfer(TEXT("Reverse to forward after loop wrap"), *FasterBackward, *FasterForward, 1.48f, .4f, .45f);
	ConfigureTransfer(*FasterBackward, *FasterBackward);
	CheckTransfer(TEXT("Reverse to reverse offsets"), *FasterBackward, *FasterBackward, .84f, .4f, .45f);
	To.Contacts[0].PlantTimes = {.22f};
	CheckTransfer(TEXT("Reverse incoming repeated segment endpoint"), *FasterBackward, *FasterBackward, 1.f, .2f, .22f);

	To.Direction = -From.Direction;
	const auto TransferReverse = [&]()
	{
		return ScalebornGroundMontagePhase::Transfer(
			{*Montage, *FasterBackward, From, .84f, 1.f}, {*Incoming, *FasterBackward, To, .45f, 1.f}).IsSet();
	};
	TestFalse(TEXT("Opposite travel rejects handoff"), TransferReverse());
	To.Direction = From.Direction;
	IncomingSegment.AnimPlayRate = -1.f;
	TestFalse(TEXT("Same source playback reversal rejects handoff"), TransferReverse());
	IncomingSegment.AnimPlayRate = 1.f;
	TestFalse(TEXT("From invalid track position rejects handoff"), ScalebornGroundMontagePhase::Transfer(
		{*Montage, *FasterBackward, From, .1f, 1.f}, {*Incoming, *FasterBackward, To, .45f, 1.f}).IsSet());
	const FAnimSegment ExtraIncomingSegment = IncomingSegment;
	Incoming->SlotAnimTracks[0].AnimTrack.AnimSegments.Add(ExtraIncomingSegment);
	TestFalse(TEXT("Multiple incoming segments reject handoff"), TransferReverse());
	Montage->SlotAnimTracks.AddDefaulted();
	TestFalse(TEXT("Ambiguous multiple slots reject"), Resolve(*FasterBackward, .6f, 1.f, Phase, Cadence));
	TestEqual(TEXT("Forward source RateScale unchanged"), Forward->RateScale, 1.f, .001f);
	TestEqual(TEXT("Reverse source RateScale unchanged"), Backward->RateScale, -1.f, .001f);
	return true;
}

#endif
