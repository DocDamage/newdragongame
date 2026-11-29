#if WITH_EDITOR
#include "Components/StaticMeshComponent.h"
#include "Engine/Blueprint.h"
#include "Engine/BlueprintGeneratedClass.h"
#include "HAL/IConsoleManager.h"

namespace
{
	void FixHyperBuildableReplication()
	{
		auto* Blueprint = LoadObject<UBlueprint>(nullptr,
			TEXT("/Game/Hyper/BuildingSystem/Blueprints_Buildables/Base/BP_Buildable_Snappable.BP_Buildable_Snappable"));
		auto* Generated = Blueprint ? Cast<UBlueprintGeneratedClass>(Blueprint->GeneratedClass) : nullptr;
		if (!Generated) return;
		int32 Templates = 0;
		for (UActorComponent* Component : Generated->ComponentTemplates)
		{
			if (Cast<UStaticMeshComponent>(Component) && Component->GetName().StartsWith(TEXT("NODE_AddStaticMeshComponent")))
			{
				++Templates;
				if (Component->GetIsReplicated())
				{
					Component->Modify();
					Component->SetIsReplicated(false);
				}
			}
		}
		if (Templates)
		{
			Blueprint->MarkPackageDirty();
			UE_LOG(LogTemp, Display, TEXT("Hyper foundation extension replication fixed on %d mesh templates"), Templates);
		}
		else
		{
			UE_LOG(LogTemp, Error, TEXT("The Hyper foundation extension component template was not found"));
		}
	}

	FAutoConsoleCommand FixHyperReplication(TEXT("Scaleborn.FixHyperBuildableReplication"),
		TEXT("Disable replication on Hyper's locally constructed foundation mesh extensions."),
		FConsoleCommandDelegate::CreateStatic(FixHyperBuildableReplication));
}
#endif
