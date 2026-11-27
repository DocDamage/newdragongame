#pragma once

#include "GameFramework/HUD.h"
#include "ScalebornHUD.generated.h"

UCLASS()
class SCALEBORN_API AScalebornHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;
};
