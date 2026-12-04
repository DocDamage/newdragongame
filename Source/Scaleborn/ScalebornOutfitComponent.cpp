#include "ScalebornOutfitComponent.h"

#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "PhysicsEngine/PhysicsAsset.h"
#include "PhysicsEngine/SkeletalBodySetup.h"
#include "ScalebornRiderAnimationComponent.h"
#include "ScalebornRiderActionComponent.h"
#include "ScalebornKillCamComponent.h"

#if WITH_SCALEBORN_FOOTSTEP_LITE
#include "FSLFootstepComponent.h"
#include "FSLSoundSet.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#endif

namespace
{
	using EField = EScalebornAppearanceField;

	const struct
	{
		EField Field;
		FName Parameter;
	} CreatorColors[] = {
		{EField::SkinColor, TEXT("SkinColour")},
		{EField::EyeColor, TEXT("EyeColour")},
		{EField::LipColor, TEXT("LipColour")},
		{EField::BrowColor, TEXT("BrowColour")}
	};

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

	UMaterialInstanceDynamic* EditableMaterial(USkeletalMeshComponent& Part, int32 Slot, bool bReuse)
	{
		UMaterialInterface* Material = Part.GetMaterial(Slot);
		if (!Material) return nullptr;
		auto* Original = Cast<UMaterialInstanceDynamic>(Material);
		if (bReuse && Original && Original->GetOuter() == &Part) return Original;

		auto* Dye = UMaterialInstanceDynamic::Create(Original ? Original->Parent.Get() : Material, &Part);
		if (!Dye) return nullptr;
		if (Original) Dye->CopyParameterOverrides(Original);
		Part.SetMaterial(Slot, Dye);
		return Dye;
	}

	UMaterialInstanceDynamic* GetDye(USkeletalMeshComponent& Part, int32 Slot, FName Parameter, bool bReuse)
	{
		FLinearColor Unused;
		const auto* Material = Part.GetMaterial(Slot);
		return Material && Material->GetVectorParameterValue(FMaterialParameterInfo(Parameter), Unused)
			? EditableMaterial(Part, Slot, bReuse) : nullptr;
	}

	bool CanDyeImportedSlot(const FSkeletalMaterial& Slot)
	{
		const auto IsCloth = [](FName Name)
		{
			return Name == TEXT("Poncho_poncho") || Name == TEXT("RoyalDress_Dress_Linker")
				|| Name == TEXT("BlueArmor_M_Shirt") || Name == TEXT("BlueArmor_M_Shirt_Tile2")
				|| Name == TEXT("BlueArmor_M_Skirt") || Name == TEXT("BlueArmor_M_Skirt_Tile2");
		};
		return IsCloth(Slot.MaterialSlotName);
	}
}

bool FScalebornAppearanceParts::IsComplete() const
{
	return IsValid(Torso) && IsValid(Hair) && IsValid(Shoulders) && IsValid(Cape) && IsValid(Headwear);
}

TArray<USkeletalMeshComponent*, TInlineAllocator<8>> FScalebornAppearanceParts::ShapeMeshes() const
{
	return {Face, Torso, Legs, Hands, Boots, Belt, Shoulders, Headwear};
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
		if (const UPhysicsAsset* RiderPhysics = Driver->GetPhysicsAsset())
		{
			const int32 PelvisIndex = RiderPhysics->FindBodyIndex(TEXT("pelvis"));
			if (RiderPhysics->SkeletalBodySetups.IsValidIndex(PelvisIndex) && RiderPhysics->SkeletalBodySetups[PelvisIndex])
			{
				// Use the animated pelvis without catching the cape hem on the rider's legs.
				CapePelvisCollision = NewObject<UPhysicsAsset>(this);
				CapePelvisCollision->SkeletalBodySetups.Add(RiderPhysics->SkeletalBodySetups[PelvisIndex]);
				CapePelvisCollision->UpdateBodySetupIndexMap();
				CapePelvisCollision->UpdateBoundsBodiesArray();
				Cape->AddClothCollisionSource(Driver, CapePelvisCollision);
			}
		}
	}
	Headwear = NewObject<USkeletalMeshComponent>(Character, TEXT("ScarlettHeadwear"));
	Headwear->SetupAttachment(Driver);
	Headwear->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Headwear->SetVisibility(false);
	Headwear->RegisterComponent();
	Headwear->SetLeaderPoseComponent(Driver, true);
	Character->AddInstanceComponent(Headwear);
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
		UFSLSoundSet* BaseSounds = LoadObject<UFSLSoundSet>(nullptr,
			TEXT("/Game/Scaleborn/Audio/SurfaceFootsteps/DA_SB_SurfaceFootsteps.DA_SB_SurfaceFootsteps"),
			nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (!BaseSounds) BaseSounds = Footsteps->GetSoundSet();
		if (BaseSounds)
		{
			UFSLSoundSet* Sounds = DuplicateObject<UFSLSoundSet>(BaseSounds, Footsteps);
			const TPair<const TCHAR*, EFSLSurface> Mappings[] = {
				{TEXT("PM_SB_Ash"), EFSLSurface::Dirt},
				{TEXT("PM_SB_WetSand"), EFSLSurface::Mud},
				{TEXT("PM_SB_Stone"), EFSLSurface::Stone},
				{TEXT("PM_SB_Grass"), EFSLSurface::Grass},
				{TEXT("PM_SB_Gravel"), EFSLSurface::Gravel},
				{TEXT("PM_SB_VolcanicSand"), EFSLSurface::Sand},
				{TEXT("PM_SB_BurntSoil"), EFSLSurface::Dirt},
			};
			for (const auto& Mapping : Mappings)
			{
				const FString Path = FString::Printf(TEXT("/Game/Scaleborn/World/ReferenceCoast/SurfacePilot/%s.%s"),
					Mapping.Key, Mapping.Key);
				if (auto* Material = LoadObject<UPhysicalMaterial>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet))
				{
					FFSLSurfaceRule& Rule = Sounds->Rules.InsertDefaulted_GetRef(0);
					Rule.PhysicalMaterial = Material;
					Rule.Surface = Mapping.Value;
				}
			}
			Footsteps->SoundSet = Sounds;
		}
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
		else if (Part->GetFName() == TEXT("Feet")) Boots = Part;
		else if (Part->GetFName() == TEXT("Belt")) Belt = Part;
		else if (Part->GetFName() == TEXT("Hands")) Hands = Part;
		else if (Part->GetFName() == TEXT("Legs")) Legs = Part;
	}
	if (const auto* Character = Cast<ACharacter>(OutfitActor)) Face = Character->GetMesh();
	if (!CanCustomizeAppearance()) return;

	ReadCreatorDefaults(GetAppearanceParts());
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
			Outfit->RefreshPonchoPoseDriver();
			Outfit->AppliedLook = Outfit->RestoringLook;
			if (auto* Actions = Outfit->GetOwner()->FindComponentByClass<UScalebornRiderActionComponent>())
				Actions->RefreshWearableWeaponFit();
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

void UScalebornOutfitComponent::ReadCreatorDefaults(const FScalebornAppearanceParts& Parts)
{
	for (const FScalebornShapeControl& Shape : FScalebornAppearance::ShapeControls())
	{
		for (FName Target : {Shape.Negative, Shape.Positive})
		{
			if (Target.IsNone()) continue;
			for (const auto* Part : Parts.ShapeMeshes())
			{
				const auto* Mesh = Part ? Part->GetSkeletalMeshAsset() : nullptr;
				if (!Mesh || !Mesh->FindMorphTarget(Target)) continue;
				const float Weight = Part->GetMorphTarget(Target);
				float& Original = OriginalMorphs.FindOrAdd(Target);
				if (FMath::Abs(Weight) > FMath::Abs(Original)) Original = Weight;
			}
		}
	}
	if (!Parts.Face) return;
	for (const auto* Material : Parts.Face->GetMaterials())
	{
		if (!Material) continue;
		for (const auto& Color : CreatorColors)
		{
			FLinearColor Value;
			if (!OriginalColors.Contains(Color.Field) && Material->GetVectorParameterValue(FMaterialParameterInfo(Color.Parameter), Value))
				OriginalColors.Add(Color.Field, Value);
		}
		for (const FScalebornShapeControl& Shape : FScalebornAppearance::ShapeControls())
		{
			float Value = 0.f;
			if (!Shape.MaterialScalar.IsNone() && !OriginalDetails.Contains(Shape.Key)
				&& Material->GetScalarParameterValue(FMaterialParameterInfo(Shape.MaterialScalar), Value))
				OriginalDetails.Add(Shape.Key, Value);
		}
	}
}

TOptional<FVector2f> UScalebornOutfitComponent::GetShapeRange(const FScalebornShapeControl& Shape) const
{
	if (OriginalDetails.Contains(Shape.Key)) return FVector2f(0.f, 1.f);
	const bool bNegative = OriginalMorphs.Contains(Shape.Negative);
	const bool bPositive = OriginalMorphs.Contains(Shape.Positive);
	if (!bNegative && !bPositive) return {};
	return FVector2f(bNegative ? -1.f : 0.f, bPositive ? 1.f : 0.f);
}

float UScalebornOutfitComponent::GetOriginalShape(const FScalebornShapeControl& Shape) const
{
	if (const float* Detail = OriginalDetails.Find(Shape.Key)) return *Detail;
	return OriginalMorphs.FindRef(Shape.Positive) - OriginalMorphs.FindRef(Shape.Negative);
}

FVector2f UScalebornOutfitComponent::GetWeaponCarryClearance() const
{
	// Centimeters of outward movement sampled around the hip and back of Scarlett's reference meshes.
	const struct { FName Shape; FVector2f HipAndBack; } Carry[] = {
		{TEXT("Weight"), {5.f, 4.8f}}, {TEXT("Hips"), {3.f, .9f}}, {TEXT("Waist"), {.5f, 1.1f}},
		{TEXT("Athletic"), {.7f, 1.f}}, {TEXT("Arms"), {.3f, .1f}}, {TEXT("Legs"), {.25f, 0.f}},
		{TEXT("Seat"), {1.f, .15f}}
	};
	FVector2f Clearance = FVector2f::ZeroVector;
	for (const auto& Anchor : Carry)
	{
		if (const auto Value = Appearance.GetShape(Anchor.Shape))
			Clearance += Anchor.HipAndBack * FMath::Max(0.f, *Value);
	}
	return Clearance;
}

void UScalebornOutfitComponent::PaintCreator(const FScalebornAppearanceParts& Parts,
	const FScalebornAppearance& Choices, const FScalebornAppearance* Previous) const
{
	const auto Controls = FScalebornAppearance::ShapeControls();
	for (auto* Part : Parts.ShapeMeshes())
	{
		const auto* Mesh = Part ? Part->GetSkeletalMeshAsset() : nullptr;
		if (!Mesh) continue;
		bool bMorphChanged = false;
		for (const FScalebornShapeControl& Shape : Controls)
		{
			const auto Value = Choices.GetShape(Shape.Key);
			if (Previous && Previous->GetShape(Shape.Key) == Value) continue;
			for (const FName Target : {Shape.Negative, Shape.Positive})
			{
				if (Target.IsNone() || !Mesh->FindMorphTarget(Target)) continue;
				const float Sign = Target == Shape.Negative ? -1.f : 1.f;
				const float Weight = Value ? FMath::Max(0.f, Sign * *Value) : OriginalMorphs.FindRef(Target);
				if (FMath::IsNearlyEqual(Weight, Part->GetMorphTarget(Target))) continue;
				Part->SetMorphTarget(Target, Weight);
				bMorphChanged = true;
			}
		}
		if (bMorphChanged)
		{
			Part->UpdateFollowerComponent();
			Part->MarkRenderDynamicDataDirty();
		}
		for (int32 Slot = 0; Slot < Part->GetNumMaterials(); ++Slot)
		{
			const auto* Material = Part->GetMaterial(Slot);
			if (!Material) continue;
			for (const auto& Color : CreatorColors)
			{
				if (Color.Field != EField::SkinColor && Part != Parts.Face) continue;
				const auto* Original = OriginalColors.Find(Color.Field);
				FLinearColor Current;
				if (!Original || !Material->GetVectorParameterValue(FMaterialParameterInfo(Color.Parameter), Current)) continue;
				const bool bCustom = Choices.Get(Color.Field) != 0 || Choices.HasCustomColor(Color.Field);
				FLinearColor Desired = bCustom ? Choices.Swatch(Color.Field) : *Original;
				Desired.A = Current.A;
				if (Current.Equals(Desired)) continue;
				if (auto* MID = EditableMaterial(*Part, Slot, true)) MID->SetVectorParameterValue(Color.Parameter, Desired);
			}
			if (Part != Parts.Face) continue;
			for (const FScalebornShapeControl& Shape : Controls)
			{
				const auto* Original = OriginalDetails.Find(Shape.Key);
				float Current = 0.f;
				if (!Original || !Material->GetScalarParameterValue(FMaterialParameterInfo(Shape.MaterialScalar), Current)) continue;
				const float Desired = Choices.GetShape(Shape.Key).Get(*Original);
				if (FMath::IsNearlyEqual(Current, Desired)) continue;
				if (auto* MID = EditableMaterial(*Part, Slot, true)) MID->SetScalarParameterValue(Shape.MaterialScalar, Desired);
			}
		}
	}
}

void UScalebornOutfitComponent::PaintAppearance(const FScalebornAppearanceParts& Parts, const UScalebornRiderLook& Look,
	const FScalebornAppearance& Choices, const FScalebornAppearance* Previous) const
{
	const bool bWarrior = Choices.Get(EField::Outfit) == 0;
	const bool bImported = Choices.UsesImportedOutfit();
	const auto ResetOutfitMaterials = [&]
	{
		if (bImported) Parts.Torso->EmptyOverrideMaterials();
		else RestoreMaterials(*Parts.Torso, BaseTorsoMaterials, bWarrior ? 0 : 1);
	};
	if (!Previous || !Previous->HasSameMeshes(Choices))
	{
		ReplaceMesh(*Parts.Torso, Look.GetMesh(UScalebornRiderLook::Torso));
		ReplaceMesh(*Parts.Hair, Look.GetMesh(UScalebornRiderLook::Hair));
		ReplaceMesh(*Parts.Cape, Look.GetMesh(UScalebornRiderLook::Cape));
		USkeletalMesh* HeadwearMesh = Look.GetMesh(UScalebornRiderLook::Headwear);
		ReplaceMesh(*Parts.Headwear, HeadwearMesh);
		Parts.Headwear->EmptyOverrideMaterials();
		Parts.Headwear->SetVisibility(HeadwearMesh != nullptr);
		Parts.Hair->SetVisibility(!Choices.HeadwearCoversHair());
		Parts.Shoulders->SetVisibility(bWarrior);
		Parts.Cape->SetVisibility(!(Look.GetMesh(UScalebornRiderLook::Torso) && Look.GetMesh(UScalebornRiderLook::Torso)->GetFName()==TEXT("SK_Fitted")));
		if (Parts.Boots) Parts.Boots->SetVisibility(!Choices.OutfitReplacesBoots());
		if (Parts.Legs) Parts.Legs->SetVisibility(!Choices.OutfitReplacesBoots());
		if (Parts.Belt) Parts.Belt->SetVisibility(!bImported);
		if (Parts.Hands) Parts.Hands->SetVisibility(!Choices.OutfitReplacesHands());
		ResetOutfitMaterials();
		RestoreMaterials(*Parts.Hair, BaseHairMaterials, 0);
		Parts.Cape->EmptyOverrideMaterials();
		Previous = nullptr;
	}

	const auto HasDye = [](const FScalebornAppearance& Look, EField Field)
	{
		return Look.Get(Field) != 0 || Look.HasCustomColor(Field);
	};
	const bool bHadOutfitDye = Previous && HasDye(*Previous, EField::OutfitDye);
	const USkeletalMesh* ImportedOutfit = bImported ? Parts.Torso->GetSkeletalMeshAsset() : nullptr;
	if (HasDye(Choices, EField::OutfitDye))
	{
		const FLinearColor Color = Choices.Swatch(EField::OutfitDye);
		const int32 DyeSlots = ImportedOutfit ? ImportedOutfit->GetMaterials().Num() : 1;
		for (int32 Slot = 0; Slot < DyeSlots; ++Slot)
		{
			if (bImported && (!ImportedOutfit || !CanDyeImportedSlot(ImportedOutfit->GetMaterials()[Slot]))) continue;
			if (auto* Dye = GetDye(*Parts.Torso, Slot, TEXT("ClothColourA"), bHadOutfitDye))
			{
				Dye->SetVectorParameterValue(TEXT("ClothColourA"), Color);
				if (!bImported)
				{
					Dye->SetVectorParameterValue(TEXT("ClothColourB"), Color * .65f);
					Dye->SetVectorParameterValue(TEXT("ClothColourC"), Color * .42f);
				}
			}
		}
	}
	else if (bHadOutfitDye)
	{
		if (ImportedOutfit)
		{
			const auto& Materials = ImportedOutfit->GetMaterials();
			for (int32 Slot = 0; Slot < Materials.Num(); ++Slot)
				if (CanDyeImportedSlot(Materials[Slot])) Parts.Torso->SetMaterial(Slot, nullptr);
		}
		else if (!bImported) ResetOutfitMaterials();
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
	PaintCreator(Parts, Choices, Previous);
}

void UScalebornOutfitComponent::RefreshPonchoPoseDriver()
{
	const auto* Character = Cast<ACharacter>(GetOwner());
	auto* Driver = Character ? Character->GetMesh() : nullptr;
	if (!Driver) return;

	const USkeletalMesh* Garment = Torso ? Torso->GetSkeletalMeshAsset() : nullptr;
	const bool bPoncho = Garment && Garment->FindMorphTarget(TEXT("Poncho_Forearm_L"));
	if (bPoncho && !PonchoPoseHandle.IsValid())
	{
		PonchoPoseHandle = Driver->RegisterOnBoneTransformsFinalizedDelegate(
			FOnBoneTransformsFinalizedMultiCast::FDelegate::CreateUObject(this, &UScalebornOutfitComponent::FitPonchoToPose));
	}
	else if (!bPoncho && PonchoPoseHandle.IsValid())
	{
		Driver->UnregisterOnBoneTransformsFinalizedDelegate(PonchoPoseHandle);
		PonchoPoseHandle.Reset();
	}
	if (bPoncho) FitPonchoToPose();
}

void UScalebornOutfitComponent::FitPonchoToPose()
{
	const auto* Character = Cast<ACharacter>(GetOwner());
	const auto* Driver = Character ? Character->GetMesh() : nullptr;
	if (!Torso || !Driver || Torso->LeaderPoseComponent.Get() != Driver) return;

	const auto Bone = [Driver](FName Name) { return Driver->GetSocketTransform(Name, RTS_Component).GetLocation(); };
	const FVector Chest = Bone(TEXT("spine_05"));
	const FVector Up = (Chest - Bone(TEXT("spine_03"))).GetSafeNormal();
	const FVector ShoulderLine = Bone(TEXT("upperarm_r")) - Bone(TEXT("upperarm_l"));
	const double ShoulderWidth = ShoulderLine.Length();
	if (ShoulderWidth < UE_KINDA_SMALL_NUMBER) return;
	const FVector Forward = FVector::CrossProduct(ShoulderLine, Up).GetSafeNormal();
	const FVector Right = FVector::CrossProduct(Up, Forward);

	// Measure the forearm near the elbow in chest space. Arms at the sides or
	// extended above the garment leave the hanging cloth in its resting shape.
	const auto Reach = [&](FName Elbow, FName Wrist)
	{
		const FVector Arm = (FMath::Lerp(Bone(Elbow), Bone(Wrist), .27) - Chest) / ShoulderWidth;
		const double Ahead = FVector::DotProduct(Arm, Forward);
		const double Across = FMath::Abs(FVector::DotProduct(Arm, Right));
		const double Height = FVector::DotProduct(Arm, Up);
		return static_cast<float>(FMath::SmoothStep(.31, .74, Ahead)
			* (1. - FMath::SmoothStep(.64, 1.03, Across))
			* (1. - FMath::SmoothStep(-.20, .35, Height)));
	};
	const FName LeftTarget(TEXT("Poncho_Forearm_L"));
	const FName RightTarget(TEXT("Poncho_Forearm_R"));
	const float Left = Reach(TEXT("lowerarm_l"), TEXT("hand_l"));
	const float RightWeight = Reach(TEXT("lowerarm_r"), TEXT("hand_r"));
	if (FMath::IsNearlyEqual(Left, Torso->GetMorphTarget(LeftTarget), .002f)
		&& FMath::IsNearlyEqual(RightWeight, Torso->GetMorphTarget(RightTarget), .002f)) return;
	Torso->SetMorphTarget(LeftTarget, Left);
	Torso->SetMorphTarget(RightTarget, RightWeight);
	Torso->UpdateFollowerComponent();
}

bool UScalebornOutfitComponent::WearRecoveredPiece(bool bHeadwear, int32 Choice)
{
	if (!CanCustomizeAppearance()) return false;
	auto Choices = Appearance;
	Choices.Choices[static_cast<int32>(bHeadwear ? EScalebornAppearanceField::Headwear : EScalebornAppearanceField::Outfit)] = Choice;
	auto* Look = NewObject<UScalebornRiderLook>(this);
	PendingRecoveredLook = Look;
	BuildAppearance(*Look, Choices, [Weak = TWeakObjectPtr<UScalebornOutfitComponent>(this), Look, Choices](bool bReady)
	{
		if (auto* Self = Weak.Get(); Self && Self->PendingRecoveredLook == Look)
		{
			if (bReady) Self->CommitAppearance(*Look, Choices);
			Self->PendingRecoveredLook = nullptr;
		}
	});
	return true;
}

bool UScalebornOutfitComponent::CommitAppearance(UScalebornRiderLook& Look, const FScalebornAppearance& Choices)
{
	if (!CanCustomizeAppearance() || !Look.IsReady()) return false;
	RestoringLook = nullptr;
	PaintAppearance(GetAppearanceParts(), Look, Choices, AppliedLook ? &Appearance : nullptr);
	RefreshPonchoPoseDriver();
	AppliedLook = &Look;
	Appearance = Choices;
	if (auto* Actions = GetOwner()->FindComponentByClass<UScalebornRiderActionComponent>())
		Actions->RefreshWearableWeaponFit();
	Appearance.Save();
	return true;
}

void UScalebornOutfitComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (Cape && CapePelvisCollision)
	{
		if (const auto* Character = Cast<ACharacter>(GetOwner()); Character && Character->GetMesh())
			Cape->RemoveClothCollisionSources(Character->GetMesh());
		CapePelvisCollision = nullptr;
	}
	if (PonchoPoseHandle.IsValid())
	{
		if (const auto* Character = Cast<ACharacter>(GetOwner()); Character && Character->GetMesh())
			Character->GetMesh()->UnregisterOnBoneTransformsFinalizedDelegate(PonchoPoseHandle);
		PonchoPoseHandle.Reset();
	}
	if (OutfitActor)
	{
		OutfitActor->Destroy();
		OutfitActor = nullptr;
	}
	RestoringLook = nullptr;
	AppliedLook = nullptr;
	Super::EndPlay(EndPlayReason);
}
