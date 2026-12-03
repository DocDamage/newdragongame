#pragma once
#include "CoreMinimal.h"
class AScalebornPopulationCharacter;
class AScalebornPlayerController;
namespace ScalebornResidentGrounding
{
// True means a source-owned response was selected; false leaves ordinary talk to the model.
bool TryGuidance(const FString &Line, const AScalebornPopulationCharacter &Resident,
                 const AScalebornPlayerController *Player, FString &Answer);
// Conservative lexical screen, not a semantic classifier. Never treat it as proof of safety.
bool ContainsGuidanceRisk(const FString &Text);
const TCHAR *UnverifiedFallback();
} // namespace ScalebornResidentGrounding
