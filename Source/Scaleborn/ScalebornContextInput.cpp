#include "ScalebornPlayerController.h"

#include "Components/InputComponent.h"
#include "InputMappingContext.h"
#include "Misc/ConfigCacheIni.h"
#include "ScalebornFabGameplay.h"
#include "ScalebornRiderActionComponent.h"

namespace
{
	const TCHAR* ContextKeysSection = TEXT("Scaleborn.Keyboard");

	TConstArrayView<FKey> ContextKeyDefaults()
	{
		static const FKey Keys[] = {EKeys::X, EKeys::M, EKeys::LeftBracket, EKeys::RightBracket};
		return Keys;
	}

	bool IsBindableContextKey(const FKey& Key)
	{
		static const FKey ReservedKeys[] = {
			EKeys::LeftMouseButton, EKeys::RightMouseButton, EKeys::MiddleMouseButton,
			EKeys::MouseScrollUp, EKeys::MouseScrollDown, EKeys::Enter, EKeys::Escape,
			EKeys::F11, EKeys::Tilde, EKeys::Tab, EKeys::Semicolon
		};
		return Key.IsValid() && !Key.IsGamepadKey() && !Key.IsModifierKey()
			&& !Key.IsAxis1D() && !Key.IsAxis2D() && !Key.IsAxis3D()
			&& !TConstArrayView<FKey>(ReservedKeys).Contains(Key);
	}
}

FKey AScalebornPlayerController::GetContextKey(FKey DefaultKey) const
{
	if (const FKey* Key = ContextKeys.Find(DefaultKey)) return *Key;
	return DefaultKey;
}

void AScalebornPlayerController::LoadContextKeys()
{
	ContextKeys.Reset();
	for (const FKey& Original : ContextKeyDefaults())
	{
		FString Name;
		if (GConfig && GConfig->GetString(ContextKeysSection, *Original.GetFName().ToString(), Name, GGameUserSettingsIni))
		{
			const FKey Key{FName(*Name)};
			bool bUsed = false;
			for (const FKey& Other : ContextKeyDefaults()) bUsed |= Other != Original && GetContextKey(Other) == Key;
			if (IsBindableContextKey(Key) && !bUsed)
				ContextKeys.Add(Original, Key);
		}
	}
}

void AScalebornPlayerController::BindContextKeys()
{
	if (!InputComponent) return;
	InputComponent->KeyBindings.RemoveAll([this](const FInputKeyBinding& Existing)
	{
		return BoundContextKeys.Contains(Existing.Chord.Key) && Existing.KeyDelegate.IsBoundToObject(this);
	});
	BoundContextKeys.Reset();
	for (const FKey& Action : ContextKeyDefaults())
	{
		const auto Bind = [this, &Action](bool bPressed)
		{
			FInputKeyBinding Binding(FInputChord(GetContextKey(Action)), bPressed ? IE_Pressed : IE_Released);
			Binding.bConsumeInput = false;
			auto& Delegate = Binding.KeyDelegate.GetDelegateForManualSet();
			Delegate.BindWeakLambda(this, [this, Action, bPressed] { DispatchContextKey(Action, bPressed); });
			BoundContextKeys.Add(Binding.Chord.Key);
			InputComponent->KeyBindings.Add(MoveTemp(Binding));
		};
		Bind(true);
		if (Action == EKeys::M) Bind(false);
	}
}

bool AScalebornPlayerController::SetContextKey(FKey DefaultKey, FKey RequestedKey)
{
	if (!InputComponent || !ContextKeyDefaults().Contains(DefaultKey) || !IsBindableContextKey(RequestedKey))
		return false;
	if (RequestedKey == GetContextKey(DefaultKey)) return true;
	for (const FKey& Other : ContextKeyDefaults())
		if (Other != DefaultKey && (Other == RequestedKey || GetContextKey(Other) == RequestedKey)) return false;
	for (const FInputKeyBinding& Binding : InputComponent->KeyBindings)
		if (Binding.Chord.Key == RequestedKey
			&& !(BoundContextKeys.Contains(RequestedKey) && Binding.KeyDelegate.IsBoundToObject(this)))
			return false;
	for (const auto& Soft : RiderContexts)
		if (const UInputMappingContext* Context = Soft.Get())
			for (const auto& Mapping : Context->GetMappings())
				if (Mapping.Key == RequestedKey) return false;
	FabGameplay->EndForce(false);
	ContextKeys.Add(DefaultKey, RequestedKey);
	BindContextKeys();
	if (GConfig)
	{
		GConfig->SetString(ContextKeysSection, *DefaultKey.GetFName().ToString(),
			*RequestedKey.GetFName().ToString(), GGameUserSettingsIni);
		GConfig->Flush(false, GGameUserSettingsIni);
	}
	return true;
}

void AScalebornPlayerController::ResetContextKeys()
{
	if (FabGameplay) FabGameplay->EndForce(false);
	ContextKeys.Reset();
	BindContextKeys();
	if (!GConfig) return;
	for (const FKey& Key : ContextKeyDefaults())
		GConfig->RemoveKey(ContextKeysSection, *Key.GetFName().ToString(), GGameUserSettingsIni);
	GConfig->Flush(false, GGameUserSettingsIni);
}

void AScalebornPlayerController::FlushPressedKeys()
{
	if (FabGameplay) FabGameplay->EndForce(false);
	Super::FlushPressedKeys();
}

void AScalebornPlayerController::DispatchContextKey(FKey Key, bool bPressed)
{
	if (!bPressed)
	{
		if (Key == EKeys::M) FabGameplay->EndForce();
		return;
	}
	if (IsPaused() || IsWeaponWheelOpen() || IsRiderAnimationBrowserOpen()
		|| IsControllingDragon() || GetPawn() != Rider.Get() || bSwitchingRide) return;
	auto* Actions = GetRiderActions();
	if (!Actions || Actions->IsDefeated()) return;

	const bool bShift = IsInputKeyDown(EKeys::LeftShift) || IsInputKeyDown(EKeys::RightShift);
	if (Key == EKeys::X)
	{
		if (bShift) Actions->UseTechnique(EScalebornRiderTechnique::Grapple, true);
		else Actions->ToggleCrawl();
	}
	else if (Key == EKeys::M)
	{
		if (bShift) Actions->CycleUnarmedStyle();
		else FabGameplay->BeginForce();
	}
	else if (Key == EKeys::RightBracket && bShift)
	{
		Actions->ToggleWeapon(EScalebornRiderWeapon::SwordShield);
	}
	else if (!bShift)
	{
		FabGameplay->CycleLockTarget(Key == EKeys::LeftBracket ? -1 : 1);
	}
}
