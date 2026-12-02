#pragma once

#include "CoreMinimal.h"

class AActor;
class ACharacter;
class UDynamicMeshComponent;
class UMaterialInterface;
class UStaticMeshComponent;

/** Experimental draw-only geometry for a single surveyed dry beach patch. */
class FScalebornSandRenderPatch final
{
public:
	static TSharedPtr<FScalebornSandRenderPatch> Create(ACharacter& Character);
	explicit FScalebornSandRenderPatch(ACharacter& Character);
	void Tick();
	bool Stamp(const AActor* Ground, int32 Kind, const FVector& Position, const FVector& Forward);
	void Destroy();

private:
	struct FStamp
	{
		int32 Role;
		FVector Position;
		FVector2D Direction;
		double Created;
	};

	bool ValidateVertex(int32 Index);
	bool BuildMesh();
	void UpdateGeometry(double Now);
	void WriteFixtureEvidence(double CycleMilliseconds, float MaxDepth, float MinClearance, int32 ChangedVertices);

	TWeakObjectPtr<ACharacter> Owner;
	TWeakObjectPtr<UStaticMeshComponent> Floor;
	TWeakObjectPtr<UMaterialInterface> DryMaterial;
	TWeakObjectPtr<AActor> DrawActor;
	TWeakObjectPtr<UDynamicMeshComponent> DrawMesh;
	TArray<FStamp> Marks;
	int32 ValidatedVertices = 0;
	int32 StampCount = 0;
	int32 LastReportedStampCount = -1;
	int32 LastReportedLiveCount = -1;
	double NextUpdate = 0.;
	bool bDirty = false;
	bool bRejected = false;
};
