#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "ScalebornGameMode.generated.h"

/** Uses AScalebornPlayerController; the default pawn (Scarlett) is set in the BP_ScalebornGameMode child. */
UCLASS()
class SCALEBORN_API AScalebornGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AScalebornGameMode();
	virtual void StartPlay() override;
	virtual void RestartPlayer(AController* NewPlayer) override;
};
