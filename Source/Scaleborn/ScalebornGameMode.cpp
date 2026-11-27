#include "ScalebornGameMode.h"

#include "EngineUtils.h"
#include "ScalebornHUD.h"
#include "ScalebornPlayerController.h"
#include "ScalebornPracticeTarget.h"

AScalebornGameMode::AScalebornGameMode()
{
	PlayerControllerClass = AScalebornPlayerController::StaticClass();
	HUDClass = AScalebornHUD::StaticClass();
}

void AScalebornGameMode::RestartPlayer(AController* NewPlayer)
{
	Super::RestartPlayer(NewPlayer);
	const APawn* Player = NewPlayer ? NewPlayer->GetPawn() : nullptr;
	if (!Player || !GetWorld()->GetMapName().EndsWith(TEXT("LV_PirateBeach")) || TActorIterator<AScalebornPracticeTarget>(GetWorld()))
	{
		return;
	}
	const FVector Site = Player->GetActorLocation() + Player->GetActorForwardVector() * 335.0 + Player->GetActorRightVector() * 280.0;
	FHitResult Ground;
	if (GetWorld()->LineTraceSingleByObjectType(Ground, Site + FVector(0, 0, 100), Site - FVector(0, 0, 360), FCollisionObjectQueryParams(ECC_WorldStatic)))
	{
		GetWorld()->SpawnActor<AScalebornPracticeTarget>(Ground.ImpactPoint + FVector(0, 0, 2), FRotator::ZeroRotator);
	}
}
