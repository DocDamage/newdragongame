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
		bool bReplacesBoots = false;
		bool bCoversHair = false;
		bool bReplacesHands = false;
	};

	const FChoice Outfit[] = {
		{TEXT("Warrior"), LOCTEXT("Warrior", "Warrior")},
		{TEXT("Ranger"), LOCTEXT("Ranger", "Ranger"), FLinearColor::Transparent,
			TEXT("/Game/Scaleborn/Rider/Appearance/SK_ScarlettRangerTorso.SK_ScarlettRangerTorso")},
		{TEXT("RoyalDress"), LOCTEXT("RoyalDress", "Royal Dress"), FLinearColor::Transparent,
			TEXT("/Game/Scaleborn/Rider/Appearance/Armor/SK_RoyalDress.SK_RoyalDress"), false, false, true},
		{TEXT("Poncho"), LOCTEXT("Poncho", "Poncho"), FLinearColor::Transparent,
			TEXT("/Game/Scaleborn/Rider/Appearance/Armor/SK_Poncho.SK_Poncho"), false, false, true},
		{TEXT("BlueArmor"), LOCTEXT("BlueArmor", "Blue Armor"), FLinearColor::Transparent,
			TEXT("/Game/Scaleborn/Rider/Appearance/Armor/SK_BlueArmor.SK_BlueArmor"), true, false, true},
		{TEXT("FemaleArmor"), LOCTEXT("FemaleArmor", "Plate Armor"), FLinearColor::Transparent,
			TEXT("/Game/Scaleborn/Rider/Appearance/Armor/SK_PlateArmor.SK_PlateArmor"), true, false, true},
		{TEXT("VikingArmor"), LOCTEXT("VikingArmor", "Viking Set"), FLinearColor::Transparent,
			TEXT("/Game/Scaleborn/Rider/Appearance/Armor/SK_VikingSet.SK_VikingSet"), true},
		{TEXT("Constellation_Cape"), LOCTEXT("CampConstellation_Cape", "Constellation Cape"), FLinearColor::Transparent,
			TEXT("/Game/Scaleborn/World/CampArmory/Constellation_Cape/SK_Fitted.SK_Fitted"), true, false, true},
		{TEXT("Crimson_Nomad_Regalia"), LOCTEXT("CampCrimson_Nomad_Regalia", "Crimson Nomad Regalia"), FLinearColor::Transparent,
			TEXT("/Game/Scaleborn/World/CampArmory/Crimson_Nomad_Regalia/SK_Fitted.SK_Fitted"), true, false, true},
		{TEXT("Crusader_s_Crest_Armo"), LOCTEXT("CampCrusader_s_Crest_Armo", "Crusader's Crest Armor"), FLinearColor::Transparent,
			TEXT("/Game/Scaleborn/World/CampArmory/Crusader_s_Crest_Armo/SK_Fitted.SK_Fitted"), true, false, true},
		{TEXT("Cyber_Pulse_Gauntlets"), LOCTEXT("CampCyber_Pulse_Gauntlets", "Cyber Pulse Gauntlets"), FLinearColor::Transparent,
			TEXT("/Game/Scaleborn/World/CampArmory/Cyber_Pulse_Gauntlets/SK_Fitted.SK_Fitted"), true, false, true},
		{TEXT("Dark_Crusader_Vestmen"), LOCTEXT("CampDark_Crusader_Vestmen", "Dark Crusader Vestments"), FLinearColor::Transparent,
			TEXT("/Game/Scaleborn/World/CampArmory/Dark_Crusader_Vestmen/SK_Fitted.SK_Fitted"), true, false, true},
		{TEXT("Explorer_s_Outfit"), LOCTEXT("CampExplorer_s_Outfit", "Explorer's Outfit"), FLinearColor::Transparent,
			TEXT("/Game/Scaleborn/World/CampArmory/Explorer_s_Outfit/SK_Fitted.SK_Fitted"), true, false, true},
		{TEXT("Gilded_Arcane_Legplat"), LOCTEXT("CampGilded_Arcane_Legplat", "Gilded Arcane Legplates"), FLinearColor::Transparent,
			TEXT("/Game/Scaleborn/World/CampArmory/Gilded_Arcane_Legplat/SK_Fitted.SK_Fitted"), true, false, true},
		{TEXT("Gilded_Filigree_Cuira"), LOCTEXT("CampGilded_Filigree_Cuira", "Gilded Filigree Cuirass"), FLinearColor::Transparent,
			TEXT("/Game/Scaleborn/World/CampArmory/Gilded_Filigree_Cuira/SK_Fitted.SK_Fitted"), true, false, true},
		{TEXT("Gilded_Ivory_Cloak"), LOCTEXT("CampGilded_Ivory_Cloak", "Gilded Ivory Cloak"), FLinearColor::Transparent,
			TEXT("/Game/Scaleborn/World/CampArmory/Gilded_Ivory_Cloak/SK_Fitted.SK_Fitted"), true, false, true},
		{TEXT("Gilded_Pearl_Gauntlet"), LOCTEXT("CampGilded_Pearl_Gauntlet", "Gilded Pearl Gauntlet"), FLinearColor::Transparent,
			TEXT("/Game/Scaleborn/World/CampArmory/Gilded_Pearl_Gauntlet/SK_Fitted.SK_Fitted"), true, false, true},
		{TEXT("Guardian_s_Armor"), LOCTEXT("CampGuardian_s_Armor", "Guardian's Armor"), FLinearColor::Transparent,
			TEXT("/Game/Scaleborn/World/CampArmory/Guardian_s_Armor/SK_Fitted.SK_Fitted"), true, false, true},
		{TEXT("Ironbound_Duster"), LOCTEXT("CampIronbound_Duster", "Ironbound Duster"), FLinearColor::Transparent,
			TEXT("/Game/Scaleborn/World/CampArmory/Ironbound_Duster/SK_Fitted.SK_Fitted"), true, false, true},
		{TEXT("Knight_s_Valor"), LOCTEXT("CampKnight_s_Valor", "Knight's Valor"), FLinearColor::Transparent,
			TEXT("/Game/Scaleborn/World/CampArmory/Knight_s_Valor/SK_Fitted.SK_Fitted"), true, false, true},
		{TEXT("Lioncrest_Battle_Armo"), LOCTEXT("CampLioncrest_Battle_Armo", "Lioncrest Battle Armor"), FLinearColor::Transparent,
			TEXT("/Game/Scaleborn/World/CampArmory/Lioncrest_Battle_Armo/SK_Fitted.SK_Fitted"), true, false, true},
		{TEXT("Medieval_Ensemble_Tes"), LOCTEXT("CampMedieval_Ensemble_Tes", "Medieval Ensemble"), FLinearColor::Transparent,
			TEXT("/Game/Scaleborn/World/CampArmory/Medieval_Ensemble_Tes/SK_Fitted.SK_Fitted"), true, false, true},
		{TEXT("Radiant_Aegis_Armor"), LOCTEXT("CampRadiant_Aegis_Armor", "Radiant Aegis Armor"), FLinearColor::Transparent,
			TEXT("/Game/Scaleborn/World/CampArmory/Radiant_Aegis_Armor/SK_Fitted.SK_Fitted"), true, false, true},
		{TEXT("Raven_Feather_Pauldron_Armor"), LOCTEXT("CampRaven_Feather_Pauldron_Armor", "Raven Feather Pauldron Armor"), FLinearColor::Transparent,
			TEXT("/Game/Scaleborn/World/CampArmory/Raven_Feather_Pauldron_Armor/SK_Fitted.SK_Fitted"), true, false, true},
		{TEXT("Raven_Leather_Vest"), LOCTEXT("CampRaven_Leather_Vest", "Raven Leather Vest"), FLinearColor::Transparent,
			TEXT("/Game/Scaleborn/World/CampArmory/Raven_Leather_Vest/SK_Fitted.SK_Fitted"), true, false, true},
		{TEXT("Regal_Warrior_Attire"), LOCTEXT("CampRegal_Warrior_Attire", "Regal Warrior Attire"), FLinearColor::Transparent,
			TEXT("/Game/Scaleborn/World/CampArmory/Regal_Warrior_Attire/SK_Fitted.SK_Fitted"), true, false, true},
		{TEXT("Sanctified_Plate_Armor"), LOCTEXT("CampSanctified_Plate_Armor", "Sanctified Plate Armor"), FLinearColor::Transparent,
			TEXT("/Game/Scaleborn/World/CampArmory/Sanctified_Plate_Armor/SK_Fitted.SK_Fitted"), true, false, true},
		{TEXT("Shadowed_Lava_Armor"), LOCTEXT("CampShadowed_Lava_Armor", "Shadowed Lava Armor"), FLinearColor::Transparent,
			TEXT("/Game/Scaleborn/World/CampArmory/Shadowed_Lava_Armor/SK_Fitted.SK_Fitted"), true, false, true},
		{TEXT("Skull_Armor_Boot"), LOCTEXT("CampSkull_Armor_Boot", "Skull Armor Boot"), FLinearColor::Transparent,
			TEXT("/Game/Scaleborn/World/CampArmory/Skull_Armor_Boot/SK_Fitted.SK_Fitted"), true, false, true},
		{TEXT("Winter_Warrior_Armor"), LOCTEXT("CampWinter_Warrior_Armor", "Winter Warrior Armor"), FLinearColor::Transparent,
			TEXT("/Game/Scaleborn/World/CampArmory/Winter_Warrior_Armor/SK_Fitted.SK_Fitted"), true, false, true},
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

	const FChoice Headwear[] = {
		{TEXT("None"), LOCTEXT("NoHeadwear", "None")},
		{TEXT("ShogunMask"), LOCTEXT("ShogunMask", "Oni Mask"), FLinearColor::Transparent,
			TEXT("/Game/Scaleborn/Rider/Appearance/Armor/SK_ShogunMask.SK_ShogunMask")},
		{TEXT("Jingasa"), LOCTEXT("Jingasa", "Jingasa"), FLinearColor::Transparent,
			TEXT("/Game/Scaleborn/Rider/Appearance/Armor/SK_Jingasa.SK_Jingasa"), false, true},
		{TEXT("FantasyHelmet"), LOCTEXT("FantasyHelmet", "Fantasy Helmet"), FLinearColor::Transparent,
			TEXT("/Game/Scaleborn/Rider/Appearance/Armor/SK_FantasyHelmet.SK_FantasyHelmet"), false, true},
		{TEXT("BlueCrown"), LOCTEXT("BlueCrown", "Blue Crown"), FLinearColor::Transparent,
			TEXT("/Game/Scaleborn/Rider/Appearance/Armor/SK_BlueCrown.SK_BlueCrown"), false, true},
		{TEXT("Skull_Gladiator_Helmet"), LOCTEXT("CampSkull_Gladiator_Helmet", "Skull Gladiator Helmet"), FLinearColor::Transparent,
			TEXT("/Game/Scaleborn/World/CampArmory/Skull_Gladiator_Helmet/SK_Fitted.SK_Fitted"), false, true, false},
		{TEXT("Spartan_Bronze_Helmet"), LOCTEXT("CampSpartan_Bronze_Helmet", "Spartan Bronze Helmet"), FLinearColor::Transparent,
			TEXT("/Game/Scaleborn/World/CampArmory/Spartan_Bronze_Helmet/SK_Fitted.SK_Fitted"), false, true, false},
		{TEXT("Winged_Golden_Helm"), LOCTEXT("CampWinged_Golden_Helm", "Winged Golden Helm"), FLinearColor::Transparent,
			TEXT("/Game/Scaleborn/World/CampArmory/Winged_Golden_Helm/SK_Fitted.SK_Fitted"), false, true, false},
		{TEXT("Wolf_Demon_Mask"), LOCTEXT("CampWolf_Demon_Mask", "Wolf Demon Mask"), FLinearColor::Transparent,
			TEXT("/Game/Scaleborn/World/CampArmory/Wolf_Demon_Mask/SK_Fitted.SK_Fitted"), false, false, false},
	};

	const FChoice SkinColor[] = {
		{TEXT("Original"), LOCTEXT("OriginalSkin", "Original"), FLinearColor(FColor(250, 230, 223))},
		{TEXT("Fair"), LOCTEXT("FairSkin", "Fair"), FLinearColor(FColor(244, 221, 208))},
		{TEXT("Warm"), LOCTEXT("WarmSkin", "Warm"), FLinearColor(FColor(221, 183, 155))},
		{TEXT("Olive"), LOCTEXT("OliveSkin", "Olive"), FLinearColor(FColor(185, 153, 118))},
		{TEXT("Deep"), LOCTEXT("DeepSkin", "Deep"), FLinearColor(FColor(136, 97, 82))}
	};

	const FChoice EyeColor[] = {
		{TEXT("Original"), LOCTEXT("OriginalEyes", "Original"), FLinearColor(FColor(173, 196, 211))},
		{TEXT("Blue"), LOCTEXT("BlueEyes", "Blue"), FLinearColor(FColor(102, 164, 223))},
		{TEXT("Green"), LOCTEXT("GreenEyes", "Green"), FLinearColor(FColor(113, 162, 92))},
		{TEXT("Hazel"), LOCTEXT("HazelEyes", "Hazel"), FLinearColor(FColor(161, 127, 67))},
		{TEXT("Brown"), LOCTEXT("BrownEyes", "Brown"), FLinearColor(FColor(101, 64, 41))}
	};

	const FChoice LipColor[] = {
		{TEXT("Original"), LOCTEXT("OriginalLips", "Original"), FLinearColor(FColor(241, 154, 169))},
		{TEXT("Rose"), LOCTEXT("RoseLips", "Rose"), FLinearColor(FColor(223, 124, 139))},
		{TEXT("Berry"), LOCTEXT("BerryLips", "Berry"), FLinearColor(FColor(155, 60, 93))},
		{TEXT("Plum"), LOCTEXT("PlumLips", "Plum"), FLinearColor(FColor(129, 71, 105))}
	};

	const FChoice BrowColor[] = {
		{TEXT("Original"), LOCTEXT("OriginalBrows", "Original"), FLinearColor(FColor(165, 96, 96))},
		{TEXT("Auburn"), LOCTEXT("AuburnBrows", "Auburn"), FLinearColor(FColor(145, 78, 63))},
		{TEXT("Brown"), LOCTEXT("BrownBrows", "Brown"), FLinearColor(FColor(99, 65, 51))},
		{TEXT("Black"), LOCTEXT("BlackBrows", "Black"), FLinearColor(FColor(49, 40, 42))}
	};

	const FScalebornShapeControl CreatorShapes[] = {
		{TEXT("Weight"), LOCTEXT("WeightShape", "Body fullness"), true, TEXT("Body_WeightNeg"), TEXT("Body_WeightPos")},
		{TEXT("Athletic"), LOCTEXT("AthleticShape", "Muscle definition"), true, NAME_None, TEXT("Body_Athletic")},
		{TEXT("Chest"), LOCTEXT("ChestShape", "Chest"), true, TEXT("Body_ChestSizeNeg"), TEXT("Body_ChestSizePos")},
		{TEXT("Waist"), LOCTEXT("WaistShape", "Waist"), true, NAME_None, TEXT("Body_WaistSizePos")},
		{TEXT("Hips"), LOCTEXT("HipsShape", "Hips"), true, TEXT("Body_HipSizeNeg"), TEXT("Body_HipsBigger")},
		{TEXT("Seat"), LOCTEXT("SeatShape", "Glutes"), true, TEXT("Body_ButtSizeNeg"), TEXT("Body_ButtSizePos")},
		{TEXT("Arms"), LOCTEXT("ArmShape", "Arm size"), true, NAME_None, TEXT("Body_ArmSizePos")},
		{TEXT("Legs"), LOCTEXT("LegShape", "Leg size"), true, NAME_None, TEXT("Body_LegSizePos")},
		{TEXT("EyeSize"), LOCTEXT("EyeSizeShape", "Eye size"), false, TEXT("EyeSizeNeg"), TEXT("EyeSizePos")},
		{TEXT("EyeHeight"), LOCTEXT("EyeHeightShape", "Eye height"), false, TEXT("EyeHeightNeg"), TEXT("EyeHeightPos")},
		{TEXT("EyeSpacing"), LOCTEXT("EyeSpacingShape", "Eye spacing"), false, TEXT("EyeSeperateNeg"), TEXT("EyeSeperatePos")},
		{TEXT("Cheeks"), LOCTEXT("CheekShape", "Cheek fullness"), false, TEXT("CheekBulgeNeg"), TEXT("CheekBulgePos")},
		{TEXT("Cheekbones"), LOCTEXT("CheekboneShape", "Cheekbones"), false, TEXT("CheekboneSizeNeg"), TEXT("CheekboneSizePos")},
		{TEXT("Jaw"), LOCTEXT("JawShape", "Jaw width"), false, TEXT("JawWidthNeg"), TEXT("JawWidthPos")},
		{TEXT("Chin"), LOCTEXT("ChinShape", "Chin height"), false, TEXT("ChinHeightNeg"), TEXT("ChinHeightPos")},
		{TEXT("Nose"), LOCTEXT("NoseShape", "Nose size"), false, TEXT("NoseSizeNeg"), TEXT("NoseSizePos")},
		{TEXT("NoseWidth"), LOCTEXT("NoseWidthShape", "Nose width"), false, TEXT("NoseWidthNeg"), TEXT("NoseWidthPos")},
		{TEXT("NoseTip"), LOCTEXT("NoseTipShape", "Nose tip height"), false, TEXT("NoseTipHeightNeg"), TEXT("NoseTipHeightPos")},
		{TEXT("UpperLip"), LOCTEXT("UpperLipShape", "Upper lip"), false, TEXT("LipUpperSizeNeg"), TEXT("LipUpperSIzePos")},
		{TEXT("LowerLip"), LOCTEXT("LowerLipShape", "Lower lip"), false, TEXT("LipLowerSizeNeg"), TEXT("LipLowerSizePos")},
		{TEXT("LipCurve"), LOCTEXT("LipCurveShape", "Lip curve"), false, TEXT("LipCurveDown"), TEXT("LipCurveUp")},
		{TEXT("Ears"), LOCTEXT("EarShape", "Elf ears"), false, NAME_None, TEXT("ElfEarsLong")},
		{TEXT("Freckles"), LOCTEXT("Freckles", "Freckles"), false, NAME_None, NAME_None, TEXT("FrecklesAmount")},
		{TEXT("Blush"), LOCTEXT("Blush", "Blush"), false, NAME_None, NAME_None, TEXT("BlushAmount")},
		{TEXT("EyeMakeup"), LOCTEXT("EyeMakeup", "Eye makeup"), false, NAME_None, NAME_None, TEXT("EyeMakeupAmount")},
		{TEXT("Lipstick"), LOCTEXT("Lipstick", "Lipstick"), false, NAME_None, NAME_None, TEXT("LipstickAmount")}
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
		{TEXT("Cape"), LOCTEXT("Cape", "Cape"), Cape},
		{TEXT("Headwear"), LOCTEXT("Headwear", "Headwear"), Headwear},
		{TEXT("SkinColor"), LOCTEXT("SkinColor", "Skin tone"), SkinColor},
		{TEXT("EyeColor"), LOCTEXT("EyeColor", "Eye color"), EyeColor},
		{TEXT("LipColor"), LOCTEXT("LipColor", "Lip color"), LipColor},
		{TEXT("BrowColor"), LOCTEXT("BrowColor", "Brow color"), BrowColor},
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
		{EField::Cape, TEXT("/Game/Scaleborn/Rider/Appearance/CO_ScarlettCape.CO_ScarlettCape"), TEXT("Cape mesh")},
		{EField::Headwear, TEXT("/Game/Scaleborn/Rider/Appearance/CO_ScarlettHeadwear.CO_ScarlettHeadwear"), TEXT("Headwear mesh")},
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
	return Field == EField::OutfitDye || Field == EField::HairColor || Field == EField::Cape
		|| (Field >= EField::SkinColor && Field < EField::Count);
}

TConstArrayView<FScalebornShapeControl> FScalebornAppearance::ShapeControls()
{
	return CreatorShapes;
}

TOptional<float> FScalebornAppearance::GetShape(FName Key) const
{
	if (const float* Value = Shapes.Find(Key)) return *Value;
	return {};
}

void FScalebornAppearance::SetShape(FName Key, float Value)
{
	const auto* Control = ShapeControls().FindByPredicate([Key](const FScalebornShapeControl& Shape) { return Shape.Key == Key; });
	if (Control && FMath::IsFinite(Value))
		Shapes.Add(Key, FMath::Clamp(Value, Control->Negative.IsNone() ? 0.f : -1.f, 1.f));
}

void FScalebornAppearance::ResetShapes(bool bBody)
{
	for (const auto& Shape : ShapeControls())
		if (Shape.bBody == bBody) Shapes.Remove(Shape.Key);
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
		&& Get(EField::Cape) == Other.Get(EField::Cape) && Get(EField::Headwear) == Other.Get(EField::Headwear);
}

bool FScalebornAppearance::OutfitReplacesBoots() const
{
	return Outfit[Get(EField::Outfit)].bReplacesBoots;
}

bool FScalebornAppearance::OutfitReplacesHands() const
{
	return Outfit[Get(EField::Outfit)].bReplacesHands;
}

bool FScalebornAppearance::HeadwearCoversHair() const
{
	return Headwear[Get(EField::Headwear)].bCoversHair;
}

bool FScalebornAppearance::operator==(const FScalebornAppearance& Other) const
{
	for (int32 Index = 0; Index < FieldCount; ++Index)
	{
		if (Choices[Index] != Other.Choices[Index] || CustomColors[Index] != Other.CustomColors[Index]) return false;
	}
	return Shapes.OrderIndependentCompareEqual(Other.Shapes);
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
	for (const auto& Shape : ShapeControls())
	{
		float Value = 0.f;
		if (GConfig->GetFloat(Section, *(Prefix + TEXT("Shape.") + Shape.Key.ToString()), Value, GGameUserSettingsIni))
			Result.SetShape(Shape.Key, Value);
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
	for (const auto& Shape : ShapeControls())
	{
		const FString Key = Prefix + TEXT("Shape.") + Shape.Key.ToString();
		if (const float* Value = Shapes.Find(Shape.Key)) GConfig->SetFloat(Section, *Key, *Value, GGameUserSettingsIni);
		else GConfig->RemoveKey(Section, *Key, GGameUserSettingsIni);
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
	USkeletalMesh* Defaults[] = {DefaultTorso, DefaultHair, DefaultCape, nullptr};
	for (int32 Index = 0; Index < PartCount; ++Index)
	{
		const auto Field = Parts[Index].Field;
		const TCHAR* Path = Fields[static_cast<int32>(Field)].Options[Appearance.Get(Field)].Mesh;
		Sources.Add(Path ? LoadObject<USkeletalMesh>(nullptr, Path) : Defaults[Index]);
		if (Path && !Sources.Last())
		{
			Finish(false);
			return;
		}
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
	if (Index == Headwear && !Sources[Index])
	{
		Generated.Add(nullptr);
		Finish(true);
		return;
	}
	if ((Index == Torso || Index == Headwear) && Sources[Index]
		&& (!Sources[Index]->GetMorphTargets().IsEmpty() || Sources[Index]->GetFName()==TEXT("SK_Fitted")))
	{
		// The selector graph only swaps meshes, and its generated copies omit these authored morphs.
		Generated.Add(Sources[Index]);
		BuildNextPart();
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
