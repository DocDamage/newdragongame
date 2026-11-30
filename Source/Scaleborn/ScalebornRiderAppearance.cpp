#include "ScalebornRiderAppearance.h"

#include "Engine/SkeletalMesh.h"
#include "Misc/ConfigCacheIni.h"
#include "MuCO/CustomizableObject.h"
#include "MuCO/CustomizableObjectInstance.h"

#define LOCTEXT_NAMESPACE "ScalebornRiderAppearance"

namespace
{
	using EField = EScalebornAppearanceField;

	const TCHAR* const Settings = TEXT("Scaleborn.Appearance");
	const TCHAR* const SavedLooksSettings = TEXT("Scaleborn.SavedLooks");
	const TCHAR* const SavedLookNames = TEXT("Names");

	struct FChoice
	{
		const TCHAR* Id;
		FText Name;
		FLinearColor Swatch = FLinearColor::Transparent;
		const TCHAR* Mesh = nullptr;
	};

	const FChoice Outfit[] = {
		{TEXT("Warrior"), LOCTEXT("Warrior", "Warrior")},
		{TEXT("Ranger"), LOCTEXT("Ranger", "Ranger"), FLinearColor::Transparent,
			TEXT("/Game/Scaleborn/Rider/Appearance/SK_ScarlettRangerTorso.SK_ScarlettRangerTorso")}
	};

	const FChoice OutfitDye[] = {
		{TEXT("Original"), LOCTEXT("OriginalDye", "Original"), FLinearColor(.23f, .33f, .35f)},
		{TEXT("Oxblood"), LOCTEXT("Oxblood", "Oxblood"), FLinearColor(.49f, .044f, .055f)},
		{TEXT("Pine"), LOCTEXT("PineDye", "Pine"), FLinearColor(.075f, .31f, .17f)},
		{TEXT("Storm"), LOCTEXT("Storm", "Storm Blue"), FLinearColor(.082f, .23f, .54f)}
	};

	const FChoice Hair[] = {
		{TEXT("ShoulderLength"), LOCTEXT("ShoulderLength", "Shoulder-length")},
		{TEXT("Short"), LOCTEXT("ShortHair", "Short"), FLinearColor::Transparent,
			TEXT("/Game/Scaleborn/Rider/Appearance/SK_ScarlettHairShort.SK_ScarlettHairShort")}
	};

	const FChoice HairColor[] = {
		{TEXT("Natural"), LOCTEXT("Natural", "Natural"), FLinearColor(.39f, .084f, .055f)},
		{TEXT("Copper"), LOCTEXT("Copper", "Copper"), FLinearColor(.36f, .085f, .026f)},
		{TEXT("Black"), LOCTEXT("Black", "Raven Black"), FLinearColor(.012f, .014f, .023f)},
		{TEXT("Silver"), LOCTEXT("Silver", "Silver"), FLinearColor(.53f, .55f, .60f)}
	};

	const FChoice Cape[] = {
		{TEXT("Crimson"), LOCTEXT("Crimson", "Crimson"), FLinearColor(.50f, .045f, .066f)},
		{TEXT("Midnight"), LOCTEXT("Midnight", "Midnight"), FLinearColor(.085f, .19f, .46f),
			TEXT("/Game/Scaleborn/Rider/Appearance/SK_CapeMidnight.SK_CapeMidnight")},
		{TEXT("Pine"), LOCTEXT("PineCape", "Pine"), FLinearColor(.15f, .35f, .18f),
			TEXT("/Game/Scaleborn/Rider/Appearance/SK_CapePine.SK_CapePine")}
	};

	const struct
	{
		const TCHAR* Key;
		FText Name;
		TConstArrayView<FChoice> Options;
	} Fields[] = {
		{TEXT("Outfit"), LOCTEXT("Outfit", "Outfit"), Outfit},
		{TEXT("OutfitDye"), LOCTEXT("OutfitDye", "Outfit dye"), OutfitDye},
		{TEXT("Hair"), LOCTEXT("Hair", "Hairstyle"), Hair},
		{TEXT("HairColor"), LOCTEXT("HairColor", "Hair color"), HairColor},
		{TEXT("Cape"), LOCTEXT("Cape", "Cape"), Cape}
	};
	static_assert(UE_ARRAY_COUNT(Fields) == FScalebornAppearance::FieldCount);

	const struct
	{
		EField Field;
		const TCHAR* Graph;
		const TCHAR* Parameter;
	} Parts[] = {
		{EField::Outfit, TEXT("/Game/Scaleborn/Rider/Appearance/CO_ScarlettTorso.CO_ScarlettTorso"), TEXT("Torso mesh")},
		{EField::Hair, TEXT("/Game/Scaleborn/Rider/Appearance/CO_ScarlettHair.CO_ScarlettHair"), TEXT("Hair mesh")},
		{EField::Cape, TEXT("/Game/Scaleborn/Rider/Appearance/CO_ScarlettCape.CO_ScarlettCape"), TEXT("Cape mesh")}
	};
	static_assert(UE_ARRAY_COUNT(Parts) == UScalebornRiderLook::PartCount);
}

void FScalebornAppearance::Step(EScalebornAppearanceField Field, int32 Direction)
{
	const int32 Index = static_cast<int32>(Field);
	const int32 Count = Fields[Index].Options.Num();
	Choices[Index] = (Choices[Index] + Direction + Count) % Count;
	CustomColors[Index].Reset();
}

bool FScalebornAppearance::IsColorField(EScalebornAppearanceField Field)
{
	return Field == EField::OutfitDye || Field == EField::HairColor || Field == EField::Cape;
}

void FScalebornAppearance::SetCustomColor(EScalebornAppearanceField Field, FColor Color)
{
	check(IsColorField(Field));
	Color.A = 255;
	CustomColors[static_cast<int32>(Field)] = Color;
}

TOptional<FColor> FScalebornAppearance::ParseColor(FString Hex)
{
	Hex.TrimStartAndEndInline();
	Hex.RemoveFromStart(TEXT("#"));
	if (Hex.Len() != 6) return {};
	for (const TCHAR Digit : Hex)
	{
		if (!FChar::IsHexDigit(Digit)) return {};
	}
	return FColor::FromHex(Hex);
}

FString FScalebornAppearance::FormatColor(FColor Color)
{
	return TEXT("#") + Color.ToHex().Left(6);
}

bool FScalebornAppearance::HasSameMeshes(const FScalebornAppearance& Other) const
{
	return Get(EField::Outfit) == Other.Get(EField::Outfit) && Get(EField::Hair) == Other.Get(EField::Hair)
		&& Get(EField::Cape) == Other.Get(EField::Cape);
}

bool FScalebornAppearance::operator==(const FScalebornAppearance& Other) const
{
	for (int32 Index = 0; Index < FieldCount; ++Index)
	{
		if (Choices[Index] != Other.Choices[Index] || CustomColors[Index] != Other.CustomColors[Index]) return false;
	}
	return true;
}

FText FScalebornAppearance::FieldName(EScalebornAppearanceField Field)
{
	return Fields[static_cast<int32>(Field)].Name;
}

FText FScalebornAppearance::ChoiceName(EScalebornAppearanceField Field) const
{
	if (const auto& Color = CustomColors[static_cast<int32>(Field)]; Color.IsSet())
	{
		return FText::AsCultureInvariant(FormatColor(Color.GetValue()));
	}
	return Fields[static_cast<int32>(Field)].Options[Get(Field)].Name;
}

FLinearColor FScalebornAppearance::Swatch(EScalebornAppearanceField Field) const
{
	if (const auto& Color = CustomColors[static_cast<int32>(Field)]; Color.IsSet())
	{
		return FLinearColor::FromSRGBColor(Color.GetValue());
	}
	return Fields[static_cast<int32>(Field)].Options[Get(Field)].Swatch;
}

FScalebornAppearance FScalebornAppearance::Load()
{
	return ReadSettings(Settings, {});
}

void FScalebornAppearance::Save() const
{
	if (!GConfig) return;
	WriteSettings(Settings, {});
	GConfig->Flush(false, GGameUserSettingsIni);
}

FScalebornAppearance FScalebornAppearance::ReadSettings(const TCHAR* Section, const FString& Prefix)
{
	FScalebornAppearance Result;
	if (!GConfig) return Result;
	for (int32 Index = 0; Index < FieldCount; ++Index)
	{
		const auto& Field = Fields[Index];
		const FString Key = Prefix + Field.Key;
		FString Id;
		if (GConfig->GetString(Section, *Key, Id, GGameUserSettingsIni))
		{
			const int32 Choice = Field.Options.IndexOfByPredicate([&Id](const FChoice& Option) { return Id == Option.Id; });
			if (Choice != INDEX_NONE) Result.Choices[Index] = Choice;
		}
		else if (Index == static_cast<int32>(EField::Cape))
		{
			int32 LegacyCape = 0;
			if (GConfig->GetInt(Section, *(Prefix + TEXT("CapeStyle")), LegacyCape, GGameUserSettingsIni)
				&& Field.Options.IsValidIndex(LegacyCape))
			{
				Result.Choices[Index] = LegacyCape;
			}
		}
		if (IsColorField(static_cast<EField>(Index)))
		{
			FString Hex;
			if (GConfig->GetString(Section, *(Key + TEXT("Hex")), Hex, GGameUserSettingsIni))
			{
				Result.CustomColors[Index] = ParseColor(MoveTemp(Hex));
			}
		}
	}
	return Result;
}

void FScalebornAppearance::WriteSettings(const TCHAR* Section, const FString& Prefix) const
{
	for (int32 Index = 0; Index < FieldCount; ++Index)
	{
		const FString Key = Prefix + Fields[Index].Key;
		GConfig->SetString(Section, *Key, Fields[Index].Options[Choices[Index]].Id, GGameUserSettingsIni);
		if (!IsColorField(static_cast<EField>(Index))) continue;
		const FString ColorKey = Key + TEXT("Hex");
		if (CustomColors[Index].IsSet())
		{
			GConfig->SetString(Section, *ColorKey, *FormatColor(CustomColors[Index].GetValue()), GGameUserSettingsIni);
		}
		else GConfig->RemoveKey(Section, *ColorKey, GGameUserSettingsIni);
	}
}

TArray<FScalebornSavedLook> FScalebornSavedLook::LoadAll()
{
	TArray<FScalebornSavedLook> Looks;
	if (!GConfig) return Looks;
	TArray<FString> Names;
	GConfig->GetArray(SavedLooksSettings, SavedLookNames, Names, GGameUserSettingsIni);
	Looks.Reserve(Names.Num());
	for (int32 Index = 0; Index < Names.Num(); ++Index)
	{
		const FString Prefix = FString::Printf(TEXT("Look%d."), Index);
		Looks.Add({MoveTemp(Names[Index]), FScalebornAppearance::ReadSettings(SavedLooksSettings, Prefix)});
	}
	return Looks;
}

bool FScalebornSavedLook::SaveAll(TConstArrayView<FScalebornSavedLook> Looks)
{
	if (!GConfig) return false;
	TArray<FString> Names;
	Names.Reserve(Looks.Num());
	for (int32 Index = 0; Index < Looks.Num(); ++Index)
	{
		const FScalebornSavedLook& Look = Looks[Index];
		Names.Add(Look.Name);
		const FString Prefix = FString::Printf(TEXT("Look%d."), Index);
		Look.Appearance.WriteSettings(SavedLooksSettings, Prefix);
	}
	GConfig->SetArray(SavedLooksSettings, SavedLookNames, Names, GGameUserSettingsIni);
	GConfig->Flush(false, GGameUserSettingsIni);
	return true;
}

void UScalebornRiderLook::Build(const FScalebornAppearance& Appearance, USkeletalMesh* DefaultTorso, USkeletalMesh* DefaultHair,
	USkeletalMesh* DefaultCape, TFunction<void(bool)> OnFinished)
{
	Completion = MoveTemp(OnFinished);
	USkeletalMesh* Defaults[] = {DefaultTorso, DefaultHair, DefaultCape};
	for (int32 Index = 0; Index < PartCount; ++Index)
	{
		const auto Field = Parts[Index].Field;
		const TCHAR* Path = Fields[static_cast<int32>(Field)].Options[Appearance.Get(Field)].Mesh;
		Sources.Add(Path ? LoadObject<USkeletalMesh>(nullptr, Path) : Defaults[Index]);
	}
	BuildNextPart();
}

void UScalebornRiderLook::BuildNextPart()
{
	const int32 Index = Generated.Num();
	if (Index == PartCount)
	{
		Finish(true);
		return;
	}

	const auto& Part = Parts[Index];
	UCustomizableObject* Graph = LoadObject<UCustomizableObject>(nullptr, Part.Graph);
#if WITH_EDITOR
	if (Graph && !Graph->IsCompiled())
	{
		FCompileParams Options;
		Options.bAsync = false;
		Graph->Compile(Options);
	}
#endif
	if (Graph && Graph->IsCompiled() && Sources[Index] && Graph->GetComponentCount() == 1)
	{
		Instance = Graph->CreateInstance();
		if (Instance && Instance->ContainsSkeletalMeshParameter(Part.Parameter))
		{
			const FName Component = Graph->GetComponentName(0);
			Instance->SetSkeletalMeshParameterSelectedOption(Part.Parameter, Sources[Index]);
			FInstanceUpdateNativeDelegate Updated;
			Updated.AddWeakLambda(this, [this, Component](const FUpdateContext& Context)
			{
				if (Context.UpdateResult == EUpdateResult::Success || Context.UpdateResult == EUpdateResult::Warning)
				{
					if (USkeletalMesh* Mesh = Instance->GetSkeletalMeshComponentSkeletalMesh(Component))
					{
						Generated.Add(Mesh);
						BuildNextPart();
						return;
					}
				}
				Finish(false);
			});
			Instance->UpdateSkeletalMeshAsyncResult(MoveTemp(Updated), true, true);
			return;
		}
	}
	UE_LOG(LogTemp, Warning, TEXT("Scaleborn appearance could not load Mutable part %s"), Part.Parameter);
	Finish(false);
}

void UScalebornRiderLook::Finish(bool bSuccess)
{
	Instance = nullptr;
	auto OnFinished = MoveTemp(Completion);
	OnFinished(bSuccess);
}

#undef LOCTEXT_NAMESPACE
