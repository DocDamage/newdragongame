#pragma once

#include "ScalebornExecutionTypes.h"
#include "UObject/Interface.h"
#include "ScalebornExecutable.generated.h"

class ACharacter;
struct FDamageEvent;

UINTERFACE(meta = (CannotImplementInterfaceInBlueprint))
class UScalebornExecutable : public UInterface
{
	GENERATED_BODY()
};

class SCALEBORN_API IScalebornExecutable
{
	GENERATED_BODY()

public:
	virtual bool CanBeExecuted(bool bPrompted) const = 0;
	virtual bool WouldDieFrom(float Damage, const AActor& Attacker, bool bBreaksGuard) const = 0;
	virtual FName GetExecutionSkeletonKey() const = 0;
	virtual EScalebornExecutionEnemyRole GetExecutionRole() const = 0;
	virtual bool BeginExecutionVictim(ACharacter& Attacker, UAnimSequence& Clip, float Duration) = 0;
	virtual bool IsExecutionVictim(const ACharacter& Attacker) const = 0;
	virtual void OnExecutionImpact(int32 Index, bool bFatal, const FVector& Point) = 0;
	virtual void EndExecutionVictim(bool bRagdoll = false, FVector StrikeDirection = FVector::ZeroVector) = 0;

	static FVector GetExecutionImpactPoint(const ACharacter& Victim, FName Bone);

protected:
	static FName ExecutionSkeletonKey(const ACharacter& Character);
	static bool IsFatalExecutionDamage(const TWeakObjectPtr<ACharacter>& Attacker, const FDamageEvent& Event, const AActor* Causer);
	static bool RagdollExecutionVictim(ACharacter& Victim, const FVector& Direction);
	static void ApplyFatalExecutionDamage(ACharacter& Victim, ACharacter& Attacker, float Health);
};
