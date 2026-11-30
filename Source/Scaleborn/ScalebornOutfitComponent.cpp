#include "ScalebornOutfitComponent.h"

#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ScalebornRiderAnimationComponent.h"
#include "ScalebornRiderActionComponent.h"
#include "ScalebornKillCamComponent.h"

#if WITH_SCALEBORN_FOOTSTEP_LITE
#include "FSLFootstepComponent.h"
#endif

namespace
{
	using EField = EScalebornAppearanceField;

	void ReplaceMesh(USkeletalMeshComponent& Part, USkeletalMesh* Mesh)
	{
		if (Mesh != Part.GetSkeletalMeshAsset()) Part.SetSkeletalMeshAsset(Mesh);
	}

	void RestoreMaterials(USkeletalMeshComponent& Part, const TArray<TObjectPtr<UMaterialInterface>>& Originals, int32 FirstOriginalSlot)
	{
		Part.EmptyOverrideMaterials();
		for (int32 Slot = FirstOriginalSlot; Slot < Originals.Num(); ++Slot)
		{
			Part.SetMaterial(Slot, Originals[Slot]);
		}
	}

	UMaterialInstanceDynamic* GetDye(USkeletalMeshComponent& Part, int32 Slot, FName Parameter, bool bReuse)
	{
		UMaterialInterface* Material = Part.GetMaterial(Slot);
		auto* Original = Cast<UMaterialInstanceDynamic>(Material);
		if (bReuse && Original) return Original;

		FLinearColor Unused;
		if (!Material || !Material->GetVectorParameterValue(FMaterialParameterInfo(Parameter), Unused)) return nullptr;

		auto* Dye = UMaterialInstanceDynamic::Create(Original ? Original->Parent.Get() : Material, &Part);
		if (!Dye) return nullptr;
		if (Original) Dye->CopyParameterOverrides(Original);
		Part.SetMaterial(Slot, Dye);
		return Dye;
	}
}

bool FScalebornAppearanceParts::IsComplete() const
{
	return IsValid(Torso) && IsValid(Hair) && IsValid(Shoulders) && IsValid(Cape);
}

UScalebornOutfitComponent::UScalebornOutfitComponent()
{
	PrimaryComponentTick.bCanEverTick = false;

	DriverMesh = TSoftObjectPtr<USkeletalMesh>(FSoftObjectPath(TEXT("/Game/Characters/Scarlett/Scarlett.Scarlett")));
	OutfitClass = TSoftClassPtr<AActor>(FSoftObjectPath(TEXT("/Game/XANDRA/Characters/F3/Fantasy/Warriors/BP_Scarlett_Warrior_B.BP_Scarlett_Warrior_B_C")));
	// BP_Scarlett_Warrior_B's body mesh sits 97 cm below its capsule, yawed 270: undo that so it lines up with the driver.
	OutfitOffset = FTransform(FRotator(0.f, 90.f, 0.f), FVector(0.f, 0.f, 97.f));
	CapeMesh = TSoftObjectPtr<USkeletalMesh>(FSoftObjectPath(TEXT("/Game/ScalebornPhysicsReview/SK_ScarlettCapeWarriorB.SK_ScarlettCapeWarriorB")));
	// Codex's spine_05 attach transform, re-centred between the clavicles for a standing pose (see Scripts/place_on_beach.py).
	CapeOffset = FTransform(FRotator(-88.9f, -110.5f, 55.6f), FVector(-52.12f, 22.21f, 4.47f));
}

void UScalebornOutfitComponent::BeginPlay()
{
	Super::BeginPlay();

	ACharacter* Character = Cast<ACharacter>(GetOwner());
	USkeletalMeshComponent* Driver = Character ? Character->GetMesh() : nullptr;
	if (!Driver)
	{
		UE_LOG(LogTemp, Warning, TEXT("ScalebornOutfit: owner %s has no character mesh"), *GetNameSafe(GetOwner()));
		return;
	}

	if (USkeletalMesh* Mesh = DriverMesh.LoadSynchronous())
	{
		Driver->SetSkeletalMeshAsset(Mesh);
	}
	// The driver only provides the pose; the outfit renders. Keep it animating while invisible.
	Driver->SetVisibility(false, false);
	Driver->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;

	if (UClass* Cls = OutfitClass.LoadSynchronous())
	{
		// Deferred spawn so auto-possession can be switched off first: the FAB character blueprint is set to
		// auto-possess player 0 and would otherwise take the controls away from this character.
		OutfitActor = GetWorld()->SpawnActorDeferred<AActor>(Cls, Driver->GetComponentTransform(), Character, nullptr,
			ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		if (APawn* OutfitPawn = Cast<APawn>(OutfitActor))
		{
			OutfitPawn->AutoPossessPlayer = EAutoReceiveInput::Disabled;
			OutfitPawn->AutoPossessAI = EAutoPossessAI::Disabled;
		}
		if (OutfitActor)
		{
			OutfitActor->FinishSpawning(Driver->GetComponentTransform());
			// The outfit blueprint is a Character in its own right: no collision, no movement, no gravity.
			OutfitActor->SetActorEnableCollision(false);
			if (ACharacter* OutfitCharacter = Cast<ACharacter>(OutfitActor))
			{
				OutfitCharacter->GetCharacterMovement()->DisableMovement();
				OutfitCharacter->GetCharacterMovement()->SetComponentTickEnabled(false);
			}
			OutfitActor->AttachToComponent(Driver, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
			OutfitActor->SetActorRelativeTransform(OutfitOffset);

			TInlineComponentArray<USkeletalMeshComponent*> Parts(OutfitActor);
			for (USkeletalMeshComponent* Part : Parts)
			{
				Part->SetLeaderPoseComponent(Driver, true);
			}
		}
	}

	if (USkeletalMesh* Mesh = CapeMesh.LoadSynchronous())
	{
		Cape = NewObject<USkeletalMeshComponent>(Character, TEXT("ScarlettCape"));
		Cape->SetSkeletalMeshAsset(Mesh);
		Cape->SetAnimationMode(EAnimationMode::AnimationSingleNode);   // reference pose; cloth does the draping
		Cape->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Cape->SetupAttachment(Driver, CapeSocket);
		Cape->SetRelativeTransform(CapeOffset);
		Cape->RegisterComponent();
		Character->AddInstanceComponent(Cape);
	}
	InitializeAppearance();

	if (!Character->FindComponentByClass<UScalebornRiderAnimationComponent>())
	{
		UScalebornRiderAnimationComponent* RiderAnimation = NewObject<UScalebornRiderAnimationComponent>(Character, TEXT("RiderAnimation"));
		Character->AddInstanceComponent(RiderAnimation);
		RiderAnimation->RegisterComponent();
	}
	if (!Character->FindComponentByClass<UScalebornRiderActionComponent>())
	{
		UScalebornRiderActionComponent* RiderActions = NewObject<UScalebornRiderActionComponent>(Character, TEXT("RiderActions"));
		Character->AddInstanceComponent(RiderActions);
		RiderActions->RegisterComponent();
	}
	if (!Character->FindComponentByClass<UScalebornKillCamComponent>())
	{
		auto* KillCam = NewObject<UScalebornKillCamComponent>(Character, TEXT("ExecutionKillCam"));
		Character->AddInstanceComponent(KillCam);
		KillCam->RegisterComponent();
	}
#if WITH_SCALEBORN_FOOTSTEP_LITE
	if (!Character->FindComponentByClass<UFSLFootstepComponent>())
	{
		UFSLFootstepComponent* Footsteps = NewObject<UFSLFootstepComponent>(Character, TEXT("ScarlettFootsteps"));
		Footsteps->SetMesh(Driver);
		Footsteps->AddTickPrerequisiteComponent(Driver);
		Character->AddInstanceComponent(Footsteps);
		Footsteps->RegisterComponent();
	}
#endif
}

void UScalebornOutfitComponent::InitializeAppearance()
{
	if (!OutfitActor || !Cape) return;
	for (USkeletalMeshComponent* Part : TInlineComponentArray<USkeletalMeshComponent*>(OutfitActor))
	{
		if (Part->GetFName() == TEXT("Torso")) Torso = Part;
		else if (Part->GetFName() == TEXT("Hair")) Hair = Part;
		else if (Part->GetFName() == TEXT("Accessory_A")) Shoulders = Part;
	}
	if (!CanCustomizeAppearance()) return;

	BaseTorso = Torso->GetSkeletalMeshAsset();
	BaseHair = Hair->GetSkeletalMeshAsset();
	for (auto* Material : Torso->GetMaterials()) BaseTorsoMaterials.Add(Material);
	for (auto* Material : Hair->GetMaterials()) BaseHairMaterials.Add(Material);
	const FScalebornAppearance Saved = FScalebornAppearance::Load();
	if (Saved == Appearance) return;

	Appearance = Saved;
	RestoringLook = NewObject<UScalebornRiderLook>(this);
	BuildAppearance(*RestoringLook, Saved, [WeakThis = TWeakObjectPtr<UScalebornOutfitComponent>(this), Saved](bool bSuccess)
	{
		auto* Outfit = WeakThis.Get();
		if (!Outfit || !Outfit->RestoringLook) return;
		if (bSuccess && Outfit->CanCustomizeAppearance())
		{
			Outfit->PaintAppearance(Outfit->GetAppearanceParts(), *Outfit->RestoringLook, Saved);
			Outfit->AppliedLook = Outfit->RestoringLook;
		}
		else Outfit->Appearance = {};
		Outfit->RestoringLook = nullptr;
	});
}

void UScalebornOutfitComponent::BuildAppearance(UScalebornRiderLook& Look, const FScalebornAppearance& Choices,
	TFunction<void(bool)> OnFinished) const
{
	Look.Build(Choices, BaseTorso, BaseHair, CapeMesh.Get(), MoveTemp(OnFinished));
}

void UScalebornOutfitComponent::PaintAppearance(const FScalebornAppearanceParts& Parts, const UScalebornRiderLook& Look,
	const FScalebornAppearance& Choices, const FScalebornAppearance* Previous) const
{
	const bool bRanger = Choices.Get(EField::Outfit) != 0;
	if (!Previous || !Previous->HasSameMeshes(Choices))
	{
		ReplaceMesh(*Parts.Torso, Look.GetMesh(UScalebornRiderLook::Torso));
		ReplaceMesh(*Parts.Hair, Look.GetMesh(UScalebornRiderLook::Hair));
		ReplaceMesh(*Parts.Cape, Look.GetMesh(UScalebornRiderLook::Cape));
		Parts.Shoulders->SetVisibility(!bRanger);
		RestoreMaterials(*Parts.Torso, BaseTorsoMaterials, bRanger ? 1 : 0);
		RestoreMaterials(*Parts.Hair, BaseHairMaterials, 0);
		Parts.Cape->EmptyOverrideMaterials();
		Previous = nullptr;
	}

	const auto HasDye = [](const FScalebornAppearance& Look, EField Field)
	{
		return Look.Get(Field) != 0 || Look.HasCustomColor(Field);
	};
	const bool bHadOutfitDye = Previous && HasDye(*Previous, EField::OutfitDye);
	if (HasDye(Choices, EField::OutfitDye))
	{
		const FLinearColor Color = Choices.Swatch(EField::OutfitDye);
		if (auto* Dye = GetDye(*Parts.Torso, 0, TEXT("ClothColourA"), bHadOutfitDye))
		{
			Dye->SetVectorParameterValue(TEXT("ClothColourA"), Color);
			Dye->SetVectorParameterValue(TEXT("ClothColourB"), Color * .65f);
			Dye->SetVectorParameterValue(TEXT("ClothColourC"), Color * .42f);
		}
	}
	else if (bHadOutfitDye)
	{
		RestoreMaterials(*Parts.Torso, BaseTorsoMaterials, bRanger ? 1 : 0);
	}

	const bool bHadHairDye = Previous && HasDye(*Previous, EField::HairColor);
	if (HasDye(Choices, EField::HairColor))
	{
		const FLinearColor Color = Choices.Swatch(EField::HairColor);
		if (auto* Dye = GetDye(*Parts.Hair, 0, TEXT("HairBaseColour"), bHadHairDye))
		{
			Dye->SetVectorParameterValue(TEXT("HairBaseColour"), Color);
			Dye->SetVectorParameterValue(TEXT("HairHighlightColour"), Color * 1.35f);
		}
	}
	else if (bHadHairDye)
	{
		RestoreMaterials(*Parts.Hair, BaseHairMaterials, 0);
	}

	const bool bHadCapeDye = Previous && Previous->HasCustomColor(EField::Cape);
	if (Choices.HasCustomColor(EField::Cape))
	{
		if (auto* Dye = GetDye(*Parts.Cape, 0, TEXT("Tint"), bHadCapeDye))
		{
			Dye->SetVectorParameterValue(TEXT("Tint"), Choices.Swatch(EField::Cape));
			Dye->SetScalarParameterValue(TEXT("TintAmount"), 1.f);
		}
	}
	else if (bHadCapeDye)
	{
		Parts.Cape->EmptyOverrideMaterials();
	}
}

bool UScalebornOutfitComponent::CommitAppearance(UScalebornRiderLook& Look, const FScalebornAppearance& Choices)
{
	if (!CanCustomizeAppearance() || !Look.IsReady()) return false;
	RestoringLook = nullptr;
	PaintAppearance(GetAppearanceParts(), Look, Choices);
	AppliedLook = &Look;
	Appearance = Choices;
	Appearance.Save();
	return true;
}

void UScalebornOutfitComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (OutfitActor)
	{
		OutfitActor->Destroy();
		OutfitActor = nullptr;
	}
	RestoringLook = nullptr;
	AppliedLook = nullptr;
	Super::EndPlay(EndPlayReason);
}
