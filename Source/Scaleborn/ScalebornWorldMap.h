#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Subsystems/WorldSubsystem.h"
#include "ScalebornWorldMap.generated.h"

class SScalebornMapView;
class SScalebornWorldMapScreen;
class SWidget;
class UTexture2D;

UENUM(BlueprintType)
enum class EScalebornMapMarkerKind : uint8
{
	Region, Entrance, Hearth, Waypoint, Settlement, Cave, Camp
};

USTRUCT(BlueprintType)
struct FScalebornMapMarker
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Map")
	EScalebornMapMarkerKind Kind = EScalebornMapMarkerKind::Region;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Map")
	FString Label;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Map")
	FVector Location = FVector::ZeroVector;
};

/** The overhead world render and the markers baked with it by Scripts/capture_world_map.py. */
UCLASS(BlueprintType)
class SCALEBORN_API UScalebornWorldMapData : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Map")
	TObjectPtr<UTexture2D> Texture;

	/** World X (north) / Y (east) at the texture's bottom-left corner. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Map")
	FVector2D WorldMin = FVector2D::ZeroVector;

	/** World X (north) / Y (east) at the texture's top-right corner. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Map")
	FVector2D WorldMax = FVector2D::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Map")
	TArray<FScalebornMapMarker> Markers;
};

UCLASS()
class SCALEBORN_API UScalebornWorldMapLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** Entrances and hearths currently spawned in the world (doors are placed as regions stream in). */
	UFUNCTION(BlueprintCallable, Category = "Scaleborn|Map", meta = (WorldContext = "WorldContext"))
	static TArray<FScalebornMapMarker> CollectLiveMarkers(const UObject* WorldContext);

	UFUNCTION(BlueprintCallable, Category = "Scaleborn|Map", meta = (WorldContext = "WorldContext"))
	static bool IsWorldMapOpen(const UObject* WorldContext);

	UFUNCTION(BlueprintCallable, Category = "Scaleborn|Map", meta = (WorldContext = "WorldContext"))
	static void SetWorldMapOpen(const UObject* WorldContext, bool bOpen);

	/** Minimap view width in world units (for tests). */
	UFUNCTION(BlueprintCallable, Category = "Scaleborn|Map", meta = (WorldContext = "WorldContext"))
	static float GetMinimapViewWidth(const UObject* WorldContext);

	/** Fullscreen map view: centre (world X/Y) and width in world units. */
	UFUNCTION(BlueprintCallable, Category = "Scaleborn|Map", meta = (WorldContext = "WorldContext"))
	static void GetWorldMapView(const UObject* WorldContext, FVector2D& Center, float& Width);

	UFUNCTION(BlueprintCallable, Category = "Scaleborn|Map", meta = (WorldContext = "WorldContext"))
	static void SetWorldMapView(const UObject* WorldContext, FVector2D Center, float Width);

	/** Hides both map widgets (used while capturing the map itself). */
	UFUNCTION(BlueprintCallable, Category = "Scaleborn|Map", meta = (WorldContext = "WorldContext"))
	static void SetMapWidgetsHidden(const UObject* WorldContext, bool bHidden);

	UFUNCTION(BlueprintCallable, Category = "Scaleborn|Map", meta = (WorldContext = "WorldContext"))
	static bool SetMapWaypoint(const UObject* WorldContext, FVector2D Point);

	UFUNCTION(BlueprintCallable, Category = "Scaleborn|Map", meta = (WorldContext = "WorldContext"))
	static void ClearMapWaypoint(const UObject* WorldContext);

};

/** Adds the north-up minimap and the fullscreen world map (; or gamepad View) to game worlds. */
UCLASS()
class SCALEBORN_API UScalebornWorldMapSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual bool IsTickableWhenPaused() const override { return true; }
	virtual ETickableTickType GetTickableTickType() const override;

	bool IsMapOpen() const { return bMapOpen; }
	void SetMapOpen(bool bOpen);
	float GetMinimapWidth() const { return MinimapWidth; }
	void GetMapView(FVector2D& Center, float& Width) const;
	void SetMapView(FVector2D Center, float Width);
	void SetHidden(bool bHidden);
	bool SetWaypoint(FVector2D Point);
	void ClearWaypoint();

private:
	void UpdateMarkers();
	void ToggleWaypoint(FVector2D Point);
	void UpdateTracked();
	APlayerController* GetPlayer() const;

	UPROPERTY()
	TObjectPtr<UScalebornWorldMapData> Data;

	TSharedPtr<SScalebornMapView> Minimap;
	TSharedPtr<SWidget> MinimapFrame;
	TSharedPtr<SScalebornWorldMapScreen> MapScreen;
	TArray<FScalebornMapMarker> Markers;
	TOptional<FVector> Waypoint;
	double NextMarkerScan = 0.0;
	float MinimapWidth = 60000.f;
	bool bMapOpen = false;
	bool bHidden = false;
	bool bWasPaused = false;
	bool bHudWasShown = true;
	bool bAddedWidgets = false;
};
