#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameFramework/DamageType.h"
#include "ScalebornExecutionTypes.generated.h"

class UAnimSequence;
class UCameraShakeBase;
class UMaterialInterface;
class USoundBase;

UENUM(BlueprintType)
enum class EScalebornExecutionStyle : uint8 { UnarmedDefault, Boxing, Capoeira, BladeSingle, BladeDual };

UENUM(BlueprintType)
enum class EScalebornExecutionTrigger : uint8 { Auto, Prompted };

UENUM(BlueprintType)
enum class EScalebornExecutionEnemyRole : uint8 { None, Quick, Heavy, Mystic };

USTRUCT(BlueprintType)
struct FScalebornExecutionCameraShot
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Execution Camera")
	bool bOrbitLeft = false;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Execution Camera", meta = (ClampMin = "60"))
	float StartDistance = 290.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Execution Camera", meta = (ClampMin = "60"))
	float EndDistance = 155.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Execution Camera", meta = (ClampMin = "30", ClampMax = "100"))
	float FOV = 62.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Execution Camera", meta = (ClampMin = "0.1", ClampMax = "1"))
	float SlowMotionScale = .35f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Execution Camera", meta = (ClampMin = "0", ClampMax = "0.25"))
	float HitStopLength = .08f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Execution Camera")
	TSoftClassPtr<UCameraShakeBase> Shake;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Execution Camera")
	TSoftObjectPtr<UMaterialInterface> PostProcess;
};

USTRUCT(BlueprintType)
struct FScalebornExecution
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Execution")
	FName Name;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Execution")
	EScalebornExecutionStyle Style = EScalebornExecutionStyle::UnarmedDefault;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Execution")
	EScalebornExecutionTrigger Trigger = EScalebornExecutionTrigger::Auto;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Execution|Clips")
	TSoftObjectPtr<UAnimSequence> AttackerClip;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Execution|Clips")
	TMap<FName, TSoftObjectPtr<UAnimSequence>> VictimClip;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Execution|Alignment")
	bool bFromBehind = false;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Execution|Alignment")
	bool bFront = true;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Execution|Alignment", meta = (ClampMin = "0"))
	float AlignDistance = 92.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Execution|Alignment")
	float AlignYawOffset = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Execution|Alignment", meta = (ClampMin = "0"))
	float MaxHeightDelta = 28.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Execution|Alignment", meta = (ClampMin = "0"))
	float ClearanceRadius = 38.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Execution|Timing")
	TArray<float> ImpactTimes = {.62f};
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Execution|Timing", meta = (ClampMin = "0"))
	int32 FatalImpactIndex = 0;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Execution|Timing", meta = (ClampMin = "0.1"))
	float Duration = 2.8f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Execution|Camera")
	FName TrackSocket = TEXT("hand_r");
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Execution|Camera")
	FName VictimImpactBone = TEXT("spine_03");
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Execution|Camera")
	FScalebornExecutionCameraShot CameraShot;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Execution|Feedback")
	bool bRagdollOnRelease = false;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Execution|Feedback")
	TSoftObjectPtr<USoundBase> ImpactSound;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Execution|Gating", meta = (ClampMin = "0"))
	float Weight = 1.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Execution|Gating", meta = (ClampMin = "0"))
	float Cooldown = 20.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Execution|Gating")
	EScalebornExecutionEnemyRole MinEnemyRole = EScalebornExecutionEnemyRole::None;
};

UCLASS(BlueprintType)
class SCALEBORN_API UScalebornExecutionSet : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Executions")
	TArray<FScalebornExecution> Executions;
};

UCLASS()
class UScalebornExecutionDamage : public UDamageType
{
	GENERATED_BODY()
};
