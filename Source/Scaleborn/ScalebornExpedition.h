#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameFramework/PhysicsVolume.h"
#include "ScalebornExpedition.generated.h"

class ACharacter;
class AScalebornPlayerController;
class AScalebornPopulationCharacter;
class ULevel;
class UStaticMesh;
class UStaticMeshComponent;
class UBoxComponent;
struct FScalebornMapMarker;

class AScalebornWarCamp;

namespace ScalebornExpedition
{
	inline constexpr int32 CompletionFlag = 1 << 8;

	AScalebornWarCamp* PlaceRoadCamp(UWorld& World, FName Region);
	void PlaceRegion(UWorld& World, ULevel& Level, FName Region);
	void RefreshSettlementChanges(const AScalebornPlayerController& Player, FName Quest = NAME_None);
	void AppendMapMarkers(const AScalebornPlayerController& Player, TArray<FScalebornMapMarker>& Markers);
	void AppendResidentFacts(const AScalebornPopulationCharacter& Resident, const AScalebornPlayerController& Player, TArray<FString>& Facts);
	enum class EResidentQuestion : uint8 { Local, Hazards, Directions };
	FString AuthoredResidentAnswer(const AScalebornPopulationCharacter& Resident, EResidentQuestion Question);
	FString Journal(const AScalebornPlayerController& Player);
}

UCLASS()
class AScalebornExpeditionSite : public AActor
{
	GENERATED_BODY()

public:
	enum class ESite : uint8 { Resident, Service, Cache, Abandoned, Entrance, Exit, Mechanism, Reward, Hazard, Scenery, CampRack };

	AScalebornExpeditionSite();
	static AScalebornExpeditionSite* FindNearby(const ACharacter& Rider);
	static void ResetInteriors(ACharacter& Rider);
	static AScalebornExpeditionSite* Place(UWorld& World, ULevel& Level, FVector At, FRotator Facing,
		FName Id, ESite Type, const FString& Label);

	UFUNCTION(BlueprintPure, Category = "Scaleborn|Expeditions")
	FString GetUsePrompt() const;
	bool Use(ACharacter& Rider);
	void Discover(AScalebornPlayerController& Player) const;
	virtual void Tick(float DeltaSeconds) override;
	UStaticMeshComponent* AddMesh(UStaticMesh& Mesh, const FTransform& Local, bool bCollides);
	void AddLight(FVector Local, FColor Color, float Intensity, float Radius);
	void AddSign(const FString& Label, FVector Local);
	void SetParentSite(AScalebornExpeditionSite& Entrance) { ParentSite = &Entrance; }
	void SetResidentActor(ACharacter& Resident);
	ACharacter* GetResidentActor() const;
	void PrepareSettlementChange();
	void RefreshSettlementChange(const AScalebornPlayerController& Player, FName Quest = NAME_None);
	void SetStep(int32 Index) { Step = Index; }

private:
	bool MoveRider(ACharacter& Rider, FVector Feet, FRotator Facing) const;
	bool SendOutside(ACharacter& Rider) const;
	bool BuildInterior();
	void RetireInterior();
	TWeakObjectPtr<AScalebornExpeditionSite> ParentSite;
	TWeakObjectPtr<ACharacter> LocalResident;
	TArray<TWeakObjectPtr<AActor>> InteriorEnemies;
	TArray<TWeakObjectPtr<AActor>> InteriorActors;
	TOptional<FVector> InteriorEntry;
	TOptional<FVector> SettlementFeature;
	TArray<TWeakObjectPtr<AActor>> RestoredSettlementActors;
	FName SiteId;
	FString SiteLabel;
	ESite Kind = ESite::Resident;
	int32 Step = 0;
	double NextDamage = 0.0;
};

UCLASS()
class AScalebornExpeditionPool : public APhysicsVolume
{
	GENERATED_BODY()

public:
	AScalebornExpeditionPool();
	void SetPoolExtent(FVector Extent);

protected:
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	UPROPERTY()
	TObjectPtr<UBoxComponent> PoolBounds;
};
