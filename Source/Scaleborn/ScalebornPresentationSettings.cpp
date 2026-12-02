#include "ScalebornPresentationSettings.h"

#include "AudioDevice.h"
#include "Engine/World.h"
#include "Misc/ConfigCacheIni.h"

namespace
{
	const TCHAR* PresentationSection = TEXT("Scaleborn.Presentation");
	const TCHAR* MasterVolumeKey = TEXT("MasterVolume");
}

float ScalebornPresentationSettings::ReadVolume()
{
	float Volume = 1.f;
	if (GConfig) GConfig->GetFloat(PresentationSection, MasterVolumeKey, Volume, GGameUserSettingsIni);
	return FMath::IsFinite(Volume) ? FMath::Clamp(Volume, 0.f, 1.f) : 1.f;
}

void ScalebornPresentationSettings::SaveVolume(float Volume)
{
	if (!GConfig) return;
	GConfig->SetFloat(PresentationSection, MasterVolumeKey, FMath::Clamp(Volume, 0.f, 1.f), GGameUserSettingsIni);
	GConfig->Flush(false, GGameUserSettingsIni);
}

void ScalebornPresentationSettings::ApplyVolume(UWorld& World, float Volume)
{
	FAudioDeviceHandle Device = World.GetAudioDevice();
	if (Device.IsValid()) Device->SetTransientPrimaryVolume(Volume);
}
