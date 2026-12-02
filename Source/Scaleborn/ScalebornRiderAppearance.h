#pragma once

#include "CoreMinimal.h"
#include "ScalebornRiderAppearance.generated.h"

class UCustomizableObjectInstance;
class USkeletalMesh;

enum class EScalebornAppearanceField : uint8
{
	Outfit,
	OutfitDye,
	Hair,
	HairColor,
	Cape,
	Headwear,
	SkinColor,
	EyeColor,
	LipColor,
	BrowColor,
	Count
};

struct FScalebornShapeControl
{
	FName Key;
	FText Name;
	bool bBody;
	FName Negative;
	FName Positive;
	FName MaterialScalar;
};

struct FScalebornAppearance
{
	static constexpr int32 FieldCount = static_cast<int32>(EScalebornAppearanceField::Count);

	int32 Choices[FieldCount]{};

	int32 Get(EScalebornAppearanceField Field) const { return Choices[static_cast<int32>(Field)]; }
	void Step(EScalebornAppearanceField Field, int32 Direction);
	bool HasCustomColor(EScalebornAppearanceField Field) const { return CustomColors[static_cast<int32>(Field)].IsSet(); }
	void SetCustomColor(EScalebornAppearanceField Field, FColor Color);
	TOptional<float> GetShape(FName Key) const;
	void SetShape(FName Key, float Value);
	void ResetShapes(bool bBody);
	bool HasSameMeshes(const FScalebornAppearance& Other) const;
	bool UsesImportedOutfit() const { return Get(EScalebornAppearanceField::Outfit) > 1; }
	bool OutfitReplacesBoots() const;
	bool OutfitReplacesHands() const;
	bool HeadwearCoversHair() const;
	bool operator==(const FScalebornAppearance& Other) const;

	static bool IsColorField(EScalebornAppearanceField Field);
	static TConstArrayView<FScalebornShapeControl> ShapeControls();
	static TOptional<FColor> ParseColor(FString Hex);
	static FString FormatColor(FColor Color);
	static FText FieldName(EScalebornAppearanceField Field);
	FText ChoiceName(EScalebornAppearanceField Field) const;
	FLinearColor Swatch(EScalebornAppearanceField Field) const;

	static FScalebornAppearance Load();
	void Save() const;

private:
	friend struct FScalebornSavedLook;
	static FScalebornAppearance ReadSettings(const TCHAR* Section, const FString& Prefix);
	void WriteSettings(const TCHAR* Section, const FString& Prefix) const;
	TOptional<FColor> CustomColors[FieldCount];
	TMap<FName, float> Shapes;
};

struct FScalebornSavedLook
{
	FString Name;
	FScalebornAppearance Appearance;

	static TArray<FScalebornSavedLook> LoadAll();
	static bool SaveAll(TConstArrayView<FScalebornSavedLook> Looks);
};

// A completed build can be shared by the isolated preview and the live rider.
UCLASS()
class UScalebornRiderLook : public UObject
{
	GENERATED_BODY()

public:
	enum EPart : uint8 { Torso, Hair, Cape, Headwear, PartCount };

	void Build(const FScalebornAppearance& Appearance, USkeletalMesh* DefaultTorso, USkeletalMesh* DefaultHair,
		USkeletalMesh* DefaultCape, TFunction<void(bool)> OnFinished);
	bool IsReady() const { return Generated.Num() == PartCount; }
	USkeletalMesh* GetMesh(EPart Part) const { return Generated[Part]; }

private:
	void BuildNextPart();
	void Finish(bool bSuccess);

	UPROPERTY(Transient)
	TArray<TObjectPtr<USkeletalMesh>> Sources;
	UPROPERTY(Transient)
	TArray<TObjectPtr<USkeletalMesh>> Generated;
	UPROPERTY(Transient)
	TObjectPtr<UCustomizableObjectInstance> Instance;

	TFunction<void(bool)> Completion;
};
