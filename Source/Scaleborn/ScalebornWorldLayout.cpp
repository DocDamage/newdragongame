#include "ScalebornWorldLayout.h"

namespace
{
	// Measured landmarks in scaleborn_world_edited.png. The export supplies the distance scale.
	const FVector2D ReferenceSize(3072, 3072);
	const FVector2D BeachPixel(1427, 1572);
	constexpr double CentimetresPerPixel = 1271896.82 / 3072.0;

	struct FRegionPlacement
	{
		FName Name;
		FVector LegacyOrigin;
		FVector2D ReferencePixel;
	};

	const FRegionPlacement Placements[] = {
		{TEXT("PirateBeach"), {0, 0, 0}, BeachPixel},
		{TEXT("DragonCave"), {154550, -192, 7260}, {1760, 1375}},
		{TEXT("VolcanoLand"), {562000, 275000, 7800}, {2045, 1002}},
		{TEXT("PostApocalypticDesert"), {0, 116500, 1050}, {2308, 1677}},
		{TEXT("MedievalKingdom"), {-118000, 0, 1300}, {1985, 2170}},
		{TEXT("NativeAmericanVillage"), {0, -105000, 500}, {1191, 1602}},
		{TEXT("SoutheastCoast"), {-172000, 192000, 0}, {2263, 2210}},
		{TEXT("NortheastReach"), {248000, 233000, 0}, {2585, 657}},
		{TEXT("NorthwestIsland"), {188255, -159108, 0}, {827, 866}},
		{TEXT("SouthwestIsland"), {4046, -301663, 0}, {480, 2045}},
	};

	FVector2D PixelToWorld(FVector2D Point)
	{
		// Unreal +X is north and +Y is east. PNG rows increase toward the south.
		return FVector2D(BeachPixel.Y - Point.Y, Point.X - BeachPixel.X) * CentimetresPerPixel;
	}

	const FRegionPlacement* FindPlacement(FName Name)
	{
		for (const FRegionPlacement& Placement : Placements)
			if (Placement.Name == Name)
				return &Placement;
		return nullptr;
	}
}

FVector ScalebornWorldLayout::RegionCenter(FName Name)
{
	const FRegionPlacement* Placement = FindPlacement(Name);
	return Placement ? FVector(PixelToWorld(Placement->ReferencePixel), Placement->LegacyOrigin.Z) : FVector::ZeroVector;
}

FVector ScalebornWorldLayout::MoveLegacyPosition(FName Name, FVector Position)
{
	const FRegionPlacement* Placement = FindPlacement(Name);
	return Placement ? Position + RegionCenter(Name) - Placement->LegacyOrigin : Position;
}

FVector ScalebornWorldLayout::LegacyOrigin(FName Name)
{
	const FRegionPlacement* Placement = FindPlacement(Name);
	return Placement ? Placement->LegacyOrigin : FVector::ZeroVector;
}

FVector ScalebornWorldLayout::VolcanoTerrainOffset()
{
	// The vendor map's main crater and its encounter shelf were built several kilometres apart.
	// Register the crater to the lava fountain visible in the reference and keep the shelf on the same island.
	return FVector(PixelToWorld(FVector2D(1777, 1189)), 0) - FVector(231568, 6890, 0);
}

void ScalebornWorldLayout::MapBounds(FVector2D& WorldMin, FVector2D& WorldMax)
{
	WorldMin = PixelToWorld(FVector2D(0, ReferenceSize.Y));
	WorldMax = PixelToWorld(FVector2D(ReferenceSize.X, 0));
}
