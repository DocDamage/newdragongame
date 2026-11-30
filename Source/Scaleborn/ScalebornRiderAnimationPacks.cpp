#include "ScalebornRiderActionComponent.h"

#include "Animation/AnimSequence.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Misc/Paths.h"
#include "ScalebornRiderAnimationComponent.h"

namespace
{
	constexpr TCHAR SpearPrefix[] = TEXT("Weapons/Spear/");
	constexpr TCHAR SpearPropPrefix[] = TEXT("Weapons/SpearProp/");
	constexpr TCHAR DualSwordGroup[] = TEXT("Combat/DualSword");
	constexpr TCHAR SwordGroup[] = TEXT("Combat/Sword");
	constexpr TCHAR SaberGroup[] = TEXT("Combat/Saber");
	const FName SpearPreviewStance(TEXT("Weapons/New/SpearIdle"));

	FString DisplayPackGroup(FName Group)
	{
		FString Label = Group.ToString();
		if (Label.RemoveFromStart(TEXT("Weapons/SpearProp")))
		{
			Label = TEXT("Spear prop") + Label;
		}
		else if (Label.RemoveFromStart(TEXT("Weapons/Spear")))
		{
			Label = TEXT("Mega Spear") + Label;
		}
		else
		{
			Label.RemoveFromStart(TEXT("Combat/"));
			if (Label == TEXT("DualSword"))
			{
				Label = TEXT("Dual Sword");
			}
		}
		Label.ReplaceInline(TEXT("/"), TEXT(" / "));
		return Label;
	}

	bool IsAttackClip(const FString& Path)
	{
		const FString Name = FPaths::GetCleanFilename(Path);
		return Name.Contains(TEXT("attack")) || Name.Contains(TEXT("thrust"))
			|| Name.Contains(TEXT("swing")) || Name.Contains(TEXT("jab"));
	}
}

FName UScalebornRiderActionComponent::GetWeaponPackGroup(FName Clip) const
{
	const FString Name = Clip.ToString();
	if (EquippedWeapon == EScalebornRiderWeapon::Polearm)
	{
		if (Name.StartsWith(SpearPrefix) || Name.StartsWith(SpearPropPrefix))
		{
			return FName(*FPaths::GetPath(Name));
		}
	}
	else if (HasDrawnBlades())
	{
		for (const TCHAR* Group : {DualSwordGroup, SwordGroup, SaberGroup})
		{
			if (Name.StartsWith(FString(Group) + TEXT("/")))
			{
				return FName(Group);
			}
		}
	}
	return NAME_None;
}

FName UScalebornRiderActionComponent::GetSelectedWeaponPackAnimation() const
{
	return GetWeaponPackGroup(WeaponPackSelection).IsNone() ? NAME_None : WeaponPackSelection;
}

FString UScalebornRiderActionComponent::GetWeaponPackPrompt() const
{
	if (!Animation || Animation->IsSeated() || Animation->IsRideTransitionActive()
		|| WeaponPackGroup.IsNone())
	{
		return FString();
	}
	const bool bSpearGroup = WeaponPackGroup.ToString().StartsWith(TEXT("Weapons/Spear"));
	if (bSpearGroup ? EquippedWeapon != EScalebornRiderWeapon::Polearm : !HasDrawnBlades())
	{
		return FString();
	}
	const FName Selection = GetSelectedWeaponPackAnimation();
	FString Label = Selection.IsNone() ? TEXT("Quick combo") : FPaths::GetCleanFilename(Selection.ToString());
	Label.ReplaceInline(TEXT("_"), TEXT(" "));
	return FString::Printf(TEXT("%s  |  %s"), *DisplayPackGroup(WeaponPackGroup), *Label);
}

void UScalebornRiderActionComponent::CycleWeaponPackAnimation(bool bGroup, bool bReverse)
{
	bMixamoBrowserVisible = false;
	if (!CanUseActions() || !IsOnFoot() || CombatAction != ECombatAction::None || FishingPhase != EScalebornFishingPhase::Idle)
	{
		return;
	}
	const TArray<FName> Available = Animation->GetRiderAnimationIds();
	TArray<FName> Groups;
	for (const FName Clip : Available)
	{
		const FName Group = GetWeaponPackGroup(Clip);
		if (!Group.IsNone())
		{
			Groups.AddUnique(Group);
		}
	}
	if (Groups.IsEmpty())
	{
		return;
	}

	const int32 Current = Groups.IndexOfByKey(WeaponPackGroup);
	const bool bNewGroup = bGroup || Current == INDEX_NONE;
	if (bNewGroup)
	{
		const int32 NextGroup = Current == INDEX_NONE ? (bReverse ? Groups.Num() - 1 : 0)
			: (Current + (bReverse ? Groups.Num() - 1 : 1)) % Groups.Num();
		WeaponPackGroup = Groups[NextGroup];
	}

	TArray<FName> Clips = {NAME_None};
	for (const FName Clip : Available)
	{
		if (GetWeaponPackGroup(Clip) == WeaponPackGroup)
		{
			Clips.Add(Clip);
		}
	}
	const int32 Index = bNewGroup ? 0 : FMath::Max(0, Clips.IndexOfByKey(WeaponPackSelection));
	WeaponPackSelection = Clips[(Index + (bReverse && !bGroup ? Clips.Num() - 1 : 1)) % Clips.Num()];
}

bool UScalebornRiderActionComponent::PlaySelectedWeaponPackAnimation(const FVector& Facing)
{
	const FName Selected = GetSelectedWeaponPackAnimation();
	if (Selected.IsNone())
	{
		return false;
	}

	const FString Name = Selected.ToString();
	const float Length = Animation->GetClipLength(Selected);
	if (Length <= 0.f)
	{
		return false;
	}
	const float Rate = FMath::Min(1.f, Length / 0.35f);
	if (Name.StartsWith(SpearPropPrefix))
	{
		return PlaySpearPropAnimation(Selected, Rate);
	}

	const bool bSpear = Name.StartsWith(SpearPrefix);
	bool bStarted;
	if (IsAttackClip(Name))
	{
		WeaponPackStrike = {Selected, Rate, 0.42f, 0.86f, bSpear ? 285.f : 220.f, bSpear ? 29.f : 25.f};
		bStarted = BeginStrike(WeaponPackStrike, 0, Facing);
	}
	else
	{
		Rider->GetCharacterMovement()->StopMovementImmediately();
		bStarted = BeginCombat(ECombatAction::WeaponPackMotion, Selected, false, Rate);
	}
	if (!bStarted)
	{
		return false;
	}
	if (SpearAnimationPreview && SpearAnimationPreview->IsVisible())
	{
		SpearAnimationPreview->Stop();
		SpearAnimationPreview->SetVisibility(false);
		if (HeldWeapon)
		{
			HeldWeapon->SetVisibility(bSpear);
		}
	}
	bPackOneHandedSpear = Name.StartsWith(TEXT("Weapons/Spear/1Hand/"));
	if (!bSpear && !Name.StartsWith(TEXT("Combat/DualSword/")) && RightBlade && LeftBlade)
	{
		UseRightHandKatana();
	}
	else if (HasDrawnBlades())
	{
		SetBladeStyle(BladeStyle);
	}
	return true;
}

bool UScalebornRiderActionComponent::PlaySpearPropAnimation(FName Clip, float PlayRate, ECombatAction Action)
{
	UAnimSequence* Sequence = Animation->GetSpearPropClip(Clip);
	if (!Sequence || !SpearAnimationMesh || !BeginCombat(Action, SpearPreviewStance, true))
	{
		return false;
	}
	Rider->GetCharacterMovement()->StopMovementImmediately();
	ShowSpearAnimation(*Sequence, PlayRate);
	PhaseLength = Sequence->GetPlayLength() / PlayRate;
	return true;
}

void UScalebornRiderActionComponent::ShowSpearAnimation(UAnimSequence& Sequence, float PlayRate)
{
	if (!SpearAnimationPreview)
	{
		SpearAnimationPreview = NewObject<USkeletalMeshComponent>(Rider, TEXT("SpearAnimationPreview"));
		SpearAnimationPreview->SetSkeletalMeshAsset(SpearAnimationMesh);
		SpearAnimationPreview->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		SpearAnimationPreview->SetCanEverAffectNavigation(false);
		SpearAnimationPreview->SetupAttachment(Rider->GetMesh());
		Rider->AddInstanceComponent(SpearAnimationPreview);
		SpearAnimationPreview->RegisterComponent();
	}
	if (HeldWeapon)
	{
		HeldWeapon->SetVisibility(false);
	}
	SpearAnimationPreview->SetVisibility(true);
	SpearAnimationPreview->PlayAnimation(&Sequence, false);
	SpearAnimationPreview->SetPlayRate(PlayRate);
}

void UScalebornRiderActionComponent::UseRightHandKatana()
{
	if (!RightBlade || !LeftBlade) return;
	RightHandKatanaClip = ActionClip;
	RightBlade->SetVisibility(true);
	LeftBlade->SetVisibility(false);
}

void UScalebornRiderActionComponent::UpdateWeaponPackPreview()
{
	const bool bMatchingClip = Animation && Animation->GetActiveRiderAnimation() == ActionClip;
	if (!RightHandKatanaClip.IsNone() && (!bMatchingClip || RightHandKatanaClip != ActionClip || CombatAction == ECombatAction::None))
	{
		SetBladeStyle(BladeStyle);
	}
	const bool bPackActive = bMatchingClip && (CombatAction == ECombatAction::WeaponPackMotion
		|| (CombatAction == ECombatAction::CatalogMotion && ActionClip == SpearPreviewStance)
		|| CombatAction == ECombatAction::SpearGripChange
		|| (CombatAction == ECombatAction::Attack && ActiveMove == &WeaponPackStrike));
	if (bPackActive)
	{
		return;
	}
	bPackOneHandedSpear = false;
	if (SpearAnimationPreview && SpearAnimationPreview->IsVisible())
	{
		SpearAnimationPreview->Stop();
		SpearAnimationPreview->SetVisibility(false);
		if (HeldWeapon)
		{
			HeldWeapon->SetVisibility(EquippedWeapon != EScalebornRiderWeapon::None);
		}
	}
}

void UScalebornRiderActionComponent::PlaySpearCompanion(FName BodyClip, float PlayRate)
{
	const FString Id = BodyClip.ToString();
	if (!SpearAnimationMesh || !Id.StartsWith(TEXT("Weapons/Spear/"))) return;
	TArray<FString> Parts;
	Id.ParseIntoArray(Parts, TEXT("/"));
	if (Parts.Num() != 5 || !Parts[3].StartsWith(TEXT("Pose"))) return;
	const FString& BodyName = Parts[4];
	const TCHAR* Action = BodyName.Contains(TEXT("_Jab_")) ? TEXT("Jab")
		: BodyName.Contains(TEXT("_Thrust_")) ? TEXT("Thrust")
		: BodyName.Contains(TEXT("_Swing_VerticalUp")) ? TEXT("SwingUp")
		: BodyName.Contains(TEXT("_Swing_VerticalDown")) ? TEXT("SwingDown")
		: BodyName.Contains(TEXT("_Swing_")) ? TEXT("SwingHoz") : nullptr;
	if (!Action) return;

	const bool bOneHand = Parts[2] == TEXT("1Hand");
	const FString Pose = Parts[3].RightChop(4);
	const FString Folder = FString::Printf(TEXT("Weapons/SpearProp/%s/%s/"), *Parts[2], *Parts[3]);
	const FString Stem = FString::Printf(TEXT("%sA_SpearIK_%s%s_"), *Folder, bOneHand ? TEXT("1H") : TEXT("2H"), *Pose);
	UAnimSequence* Sequence = Animation->GetSpearPropClip(FName(Stem + Action));
	if (!Sequence && FCString::Stricmp(Action, TEXT("SwingHoz")) == 0)
	{
		Sequence = Animation->GetSpearPropClip(FName(Stem + TEXT("HozSwing")));
	}
	if (Sequence)
	{
		const float BodyLength = Animation->GetClipLength(BodyClip);
		ShowSpearAnimation(*Sequence, PlayRate * Sequence->GetPlayLength() / FMath::Max(0.01f, BodyLength));
	}
}
