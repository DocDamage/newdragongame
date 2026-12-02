#pragma once

#include "CoreMinimal.h"

class AScalebornExpeditionSite;
class AScalebornPlayerController;

struct FCampGear
{
	const TCHAR* Region;
	const TCHAR* Id;
	const TCHAR* Label;
	const TCHAR* Package;
	const TCHAR* Loadout;
	int32 Rack;
	int32 AppearanceIndex = 0;
};

namespace ScalebornCampGear
{
	TConstArrayView<FCampGear> All();
	FTransform Grip(const UStaticMesh& Mesh, double Length, double Fraction, FVector Hand, FVector Direction);
	FName RackKey(FName Region, int32 Rack);
	void Display(AScalebornExpeditionSite& Rack, const FCampGear& Gear, int32 Index);
	bool Equip(AScalebornPlayerController& Player, const FCampGear& Gear);
}
