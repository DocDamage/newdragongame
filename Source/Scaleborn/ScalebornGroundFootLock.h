#pragma once

#include "CoreMinimal.h"
#include "UObject/SoftObjectPath.h"

class ACharacter;
class UAnimMontage;
class UAnimSequence;
class UPrimitiveComponent;
class USkeletalMeshComponent;
struct FScalebornGroundClip;

namespace ScalebornGroundMontagePhase
{
	struct FPlayback
	{
		const UAnimMontage& Montage;
		const UAnimSequence& Sequence;
		const FScalebornGroundClip& Clip;
		float TrackSeconds;
		float InstanceRate;
	};

	bool Resolve(const UAnimMontage& Montage, const UAnimSequence& Sequence, const FScalebornGroundClip& Clip,
		float TrackSeconds, float InstanceRate, float& SourceSeconds, float& EffectiveCadence);
	TOptional<float> Transfer(const FPlayback& Outgoing, const FPlayback& Incoming);
}

struct FScalebornGroundLeg
{
	FName Upper;
	FName Lower;
	FName End;
	FName SupportPad = NAME_None;
};

struct FScalebornGroundFootLock
{
	void Reset();
	void RetainFor(const FScalebornGroundClip& From, const FScalebornGroundClip& To, double Until);
	bool IsRetainedFor(const FSoftObjectPath& Sequence, double Now) const;
	void Apply(ACharacter& Character, USkeletalMeshComponent& Mesh, const FScalebornGroundClip& Clip,
		const UAnimMontage& Montage, const UAnimSequence& SequenceAsset, float MontagePosition, float MontageRate,
		TConstArrayView<FScalebornGroundLeg> Legs, bool bDragon,
		float MontageWeight = 1.f, FName EarlySupportFoot = NAME_None);
	static bool IsEnabled(bool bDragon);
	static bool IsStalkEntryEnabled();

private:
	struct FContact
	{
		TWeakObjectPtr<UPrimitiveComponent> Base;
		FVector Anchor = FVector::ZeroVector;
		FVector GroundNormal = FVector::UpVector;
		TOptional<FQuat> EntryRotation;
		float Weight = 0.f;
		bool bLocked = false;
		bool bWaitUntilSwing = false;
	};
	TArray<FContact, TInlineAllocator<4>> Contacts;
	FSoftObjectPath ActiveSequence;
	FSoftObjectPath PendingSequence;
	double PendingUntil = 0.0;
	TOptional<FVector> PreviousPosition;
	FVector PreviousForward = FVector::ZeroVector;
	float StrideScale = 1.f;
	double BodyDrop = 0.0;
	FQuat BodyTilt = FQuat::Identity;
};
