#pragma once

#include "CoreMinimal.h"

class ACharacter;
class UAnimSequence;
class UStaticMesh;
class UStaticMeshComponent;

namespace ScalebornSmoking
{
	enum class EStage : uint8 { None, Equip, Light, HoldIdle, Inhale, Exhale, Stow, Count };
	inline constexpr float StageBlend = .18f;
	inline constexpr double FilterBehindGrip = 2.7;

	bool LoadClips(bool bMannequin, TArray<TObjectPtr<UAnimSequence>>& Clips);
	UStaticMesh* LoadJoint();
	void Light(ACharacter& Character, const UStaticMeshComponent& Joint);
	void Exhale(ACharacter& Character, FVector Mouth);
}
