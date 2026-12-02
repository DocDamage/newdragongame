#include "ScalebornFootstepBridge.h"
#include "FSLFootstepComponent.h"
#include "Modules/ModuleManager.h"
#include "ScalebornFootstepListener.h"
#include "UObject/UObjectGlobals.h"

void UScalebornFootstepListener::Connect(UFSLFootstepComponent& NewSource, ScalebornFootstepBridge::FOnPlantedFootstep NewCallback)
{
	Source = &NewSource;
	Callback = MoveTemp(NewCallback);
	NewSource.OnFootstep.AddUniqueDynamic(this, &UScalebornFootstepListener::OnFootstep);
}

void UScalebornFootstepListener::Disconnect()
{
	if (UFSLFootstepComponent* Component = Source.Get())
	{
		Component->OnFootstep.RemoveDynamic(this, &UScalebornFootstepListener::OnFootstep);
	}
	Source.Reset();
	Callback = nullptr;
}

void UScalebornFootstepListener::BeginDestroy()
{
	Disconnect();
	Super::BeginDestroy();
}

void UScalebornFootstepListener::OnFootstep(const FFSLStep& Step)
{
	if (Callback && Step.Foot != EFSLFoot::Both && Step.Action != EFSLAction::Jump && Step.Action != EFSLAction::Scuff)
	{
		Callback({ Step.Location, Step.Normal, Step.PhysicalMaterial.Get(), Step.GroundActor.Get(), Step.Foot == EFSLFoot::Right });
	}
}

UObject* ScalebornFootstepBridge::Connect(UObject& Owner, UFSLFootstepComponent& Source, FOnPlantedFootstep Callback)
{
	UScalebornFootstepListener* Listener = NewObject<UScalebornFootstepListener>(&Owner);
	Listener->Connect(Source, MoveTemp(Callback));
	return Listener;
}

bool ScalebornFootstepBridge::IsConnected(const UObject* Listener)
{
	const auto* FootstepListener = Cast<UScalebornFootstepListener>(Listener);
	return FootstepListener && FootstepListener->IsConnected();
}

void ScalebornFootstepBridge::Disconnect(UObject* Listener)
{
	if (auto* FootstepListener = Cast<UScalebornFootstepListener>(Listener))
	{
		FootstepListener->Disconnect();
	}
}

IMPLEMENT_MODULE(FDefaultModuleImpl, ScalebornFootstepBridge)
