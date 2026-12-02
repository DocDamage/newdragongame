#pragma once

class UWorld;

namespace ScalebornPresentationSettings
{
	float ReadVolume();
	void SaveVolume(float Volume);
	void ApplyVolume(UWorld& World, float Volume);
}
