#include "ScalebornSeaAmbience.h"

#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"

bool UScalebornSeaAmbienceSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	const UWorld* W = Cast<UWorld>(Outer);
	return W && (W->WorldType == EWorldType::Game || W->WorldType == EWorldType::PIE);
}

void UScalebornSeaAmbienceSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	// PIE worlds are named UEDPIE_<n>_<Map>; the asset is keyed by the plain map name.
	const FString MapName = UWorld::RemovePIEPrefix(InWorld.GetMapName());
	const FString Path = FString::Printf(TEXT("/Game/Scaleborn/Audio/DA_SeaAmbience_%s.DA_SeaAmbience_%s"), *MapName, *MapName);
	const UScalebornSeaAmbience* Set = LoadObject<UScalebornSeaAmbience>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!Set)
	{
		return;
	}
	for (const FScalebornSeaEmitter& E : Set->Emitters)
	{
		if (!E.Sound)
		{
			continue;
		}
		UAudioComponent* C = UGameplayStatics::SpawnSoundAtLocation(&InWorld, E.Sound, E.Location, FRotator::ZeroRotator,
			E.Volume, 1.f, 0.f, E.Attenuation, nullptr, /*bAutoDestroy*/ false);
		if (!C)
		{
			continue;
		}
		if (E.CycleScale > 0.f)
		{
			C->SetFloatParameter(TEXT("Secs per Cycle"), Set->BaseSecsPerCycle * E.CycleScale);
		}
		Sounds.Add(C);
	}
	UE_LOG(LogTemp, Log, TEXT("ScalebornSeaAmbience: %d sea sounds for %s"), Sounds.Num(), *MapName);
}

UScalebornSeaAmbienceSubsystem* UScalebornSeaAmbienceSubsystem::GetSeaAmbience(const UObject* WorldContext)
{
	const UWorld* W = WorldContext ? WorldContext->GetWorld() : nullptr;
	return W ? W->GetSubsystem<UScalebornSeaAmbienceSubsystem>() : nullptr;
}

int32 UScalebornSeaAmbienceSubsystem::GetNumPlaying() const
{
	int32 N = 0;
	for (const UAudioComponent* C : Sounds)
	{
		N += (C && C->IsPlaying()) ? 1 : 0;
	}
	return N;
}

TArray<UAudioComponent*> UScalebornSeaAmbienceSubsystem::GetSeaSounds() const
{
	TArray<UAudioComponent*> Out;
	for (const TObjectPtr<UAudioComponent>& C : Sounds)
	{
		Out.Add(C.Get());
	}
	return Out;
}
