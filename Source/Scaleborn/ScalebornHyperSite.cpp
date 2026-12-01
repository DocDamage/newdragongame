#include "ScalebornHyperSite.h"

#include "Components/InputComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/DataTable.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "GameplayTagContainer.h"
#include "InputCoreTypes.h"
#include "ScalebornPlayerController.h"
#include "TimerManager.h"
#include "UObject/StructOnScope.h"
#include "UObject/UnrealType.h"

namespace
{
	constexpr double UseRange = 205.0;
	const TCHAR* BuildTable = TEXT("/Game/Scaleborn/World/Locations/DT_HomeBuildables.DT_HomeBuildables");
	const TCHAR* CropTable = TEXT("/Game/Scaleborn/World/Locations/DT_HomeCrops.DT_HomeCrops");
	const TCHAR* BuilderClass = TEXT("/Game/Hyper/BuildingSystem/Blueprints/AC_CH_BuildingSystem_Base.AC_CH_BuildingSystem_Base_C");
	const TCHAR* InventoryClass = TEXT("/Game/Hyper/Inventory/Blueprints/AC_Inventory.AC_Inventory_C");
	const TCHAR* TagMapperClass = TEXT("/Game/Hyper/TagMapper/Blueprints/AC_GS_TagMapper.AC_GS_TagMapper_C");
	const TCHAR* PlantClass = TEXT("/Game/Hyper/FarmingSystem/Blueprints/Plant_Types/BP_Farming_Bush.BP_Farming_Bush_C");
	const TCHAR* LockAsset = TEXT("/Game/Hyper/LockSystem/DataModel/DataAssets/DA_Lock_Data_Medieval_Chest.DA_Lock_Data_Medieval_Chest");

	struct FHomePiece
	{
		const TCHAR* Row;
		const TCHAR* Label;
	};

	const FHomePiece HomePieces[] = {
		{ TEXT("Farm_Plot_Small"), TEXT("growing plot") },
		{ TEXT("Home_Foundation"), TEXT("timber foundation") },
		{ TEXT("Home_Railing"), TEXT("timber railing") },
	};

	struct FHyperCall
	{
		FHyperCall(UObject& InTarget, FName Name)
			: Target(InTarget), Function(Target.FindFunction(Name)), Params(Function) {}

		void* Memory() { return Params.GetStructMemory(); }
		bool Execute()
		{
			if (!Function) return false;
			Target.ProcessEvent(Function, Memory());
			return true;
		}

		UObject& Target;
		UFunction* Function;
		FStructOnScope Params;
	};

	template <typename T>
	T* Field(const UStruct* Owner, FName Name)
	{
		return Owner ? FindFProperty<T>(Owner, Name) : nullptr;
	}

	bool SetObject(const UStruct* Owner, void* Memory, FName Name, UObject* Value)
	{
		const auto* Property = Field<FObjectPropertyBase>(Owner, Name);
		if (!Property || (Value && !Value->IsA(Property->PropertyClass))) return false;
		Property->SetObjectPropertyValue_InContainer(Memory, Value);
		return true;
	}

	UObject* GetObject(const UStruct* Owner, const void* Memory, FName Name)
	{
		const auto* Property = Field<FObjectPropertyBase>(Owner, Name);
		return Property ? Property->GetObjectPropertyValue_InContainer(Memory) : nullptr;
	}

	bool SetBool(const UStruct* Owner, void* Memory, FName Name, bool Value)
	{
		const auto* Property = Field<FBoolProperty>(Owner, Name);
		if (!Property) return false;
		Property->SetPropertyValue_InContainer(Memory, Value);
		return true;
	}

	bool GetBool(const UObject& Object, FName Name)
	{
		const auto* Property = Field<FBoolProperty>(Object.GetClass(), Name);
		return Property && Property->GetPropertyValue_InContainer(&Object);
	}

	double GetNumber(const UObject& Object, FName Name)
	{
		const auto* Property = Field<FDoubleProperty>(Object.GetClass(), Name);
		return Property ? Property->GetPropertyValue_InContainer(&Object) : 0.0;
	}

	bool CopyStruct(const UStruct* Owner, void* Memory, FName Name, const UScriptStruct* Type, const void* Value)
	{
		const auto* Property = Field<FStructProperty>(Owner, Name);
		if (!Property || Property->Struct != Type || !Value) return false;
		Type->CopyScriptStruct(Property->ContainerPtrToValuePtr<void>(Memory), Value);
		return true;
	}

	UActorComponent* GetOrAdd(ACharacter& Rider, const TCHAR* Path)
	{
		UClass* Class = LoadClass<UActorComponent>(nullptr, Path);
		if (!Class) return nullptr;
		if (auto* Existing = Rider.FindComponentByClass(Class)) return Existing;
		return Rider.AddComponentByClass(Class, false, FTransform::Identity, false);
	}

	bool EnsureTagMapper(UWorld& World)
	{
		auto* State = World.GetGameState();
		auto* Class = LoadClass<UActorComponent>(nullptr, TagMapperClass);
		if (!State || !Class) return false;
		if (State->FindComponentByClass(Class)) return true;
		const auto* List = Field<FArrayProperty>(Class, TEXT("TagMapper Objects"));
		const auto* Element = List ? CastField<FObjectPropertyBase>(List->Inner) : nullptr;
		if (!Element) return false;

		auto* Mapper = NewObject<UActorComponent>(State, Class);
		FScriptArrayHelper Generators(List, List->ContainerPtrToValuePtr<void>(Mapper));
		for (const TCHAR* Name : {TEXT("Items"), TEXT("Building"), TEXT("Farming"), TEXT("Equipment")})
		{
			const FString Path = FString::Printf(TEXT("/Game/Hyper/TagMapper/Blueprints/Generators/BP_TagMap_Generator_%s.BP_TagMap_Generator_%s_C"),
				Name, Name);
			auto* Generator = LoadClass<UObject>(nullptr, *Path);
			if (!Generator) return false;
			UObject* Value = CastField<FClassProperty>(Element) || CastField<FSoftClassProperty>(Element)
				? static_cast<UObject*>(Generator) : NewObject<UObject>(Mapper, Generator);
			Element->SetObjectPropertyValue(Generators.GetRawPtr(Generators.AddValue()), Value);
		}
		State->AddInstanceComponent(Mapper);
		Mapper->RegisterComponent();
		return true;
	}

	bool SupplyLockpicks(ACharacter& Rider)
	{
		if (!EnsureTagMapper(*Rider.GetWorld())) return false;
		auto* Inventory = GetOrAdd(Rider, InventoryClass);
		const FGameplayTag Pick = FGameplayTag::RequestGameplayTag(TEXT("Items.Tool.Lockpick"), false);
		if (!Inventory || !Pick.IsValid()) return false;
		FHyperCall Count(*Inventory, TEXT("How Many Of Gameplay Tag In Any Inventory"));
		if (!CopyStruct(Count.Function, Count.Memory(), TEXT("Gameplay Tag"), FGameplayTag::StaticStruct(), &Pick)
			|| !Count.Execute()) return false;
		const auto* Found = Field<FIntProperty>(Count.Function, TEXT("amount of items found"));
		if (Found && Found->GetPropertyValue_InContainer(Count.Memory()) > 0) return true;
		FHyperCall Add(*Inventory, TEXT("Add Item To Any Inventory Automatically By Gameplay Tag"));
		if (!CopyStruct(Add.Function, Add.Memory(), TEXT("Inventory Item to be added"), FGameplayTag::StaticStruct(), &Pick))
			return false;
		if (const auto* Amount = Field<FIntProperty>(Add.Function, TEXT("Amount To Be Added")))
			Amount->SetPropertyValue_InContainer(Add.Memory(), 3);
		if (!Add.Execute()) return false;
		const auto* Success = Field<FBoolProperty>(Add.Function, TEXT("Success"));
		return Success && Success->GetPropertyValue_InContainer(Add.Memory());
	}

	template <typename UserClass>
	void BindEvent(AActor& Actor, FName Name, UserClass* Listener, FName Function)
	{
		if (const auto* Event = Field<FMulticastDelegateProperty>(Actor.GetClass(), Name))
		{
			FScriptDelegate Binding;
			Binding.BindUFunction(Listener, Function);
			Event->AddDelegate(Binding, &Actor, Event->ContainerPtrToValuePtr<void>(&Actor));
		}
	}

	void SiteMessage(APlayerController& Controller, const FString& Message)
	{
		if (GEngine && Controller.IsLocalController())
			GEngine->AddOnScreenDebugMessage(-1, 2.5f, FColor::Green, Message);
	}
}

AScalebornHyperSite::AScalebornHyperSite()
{
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Site")));
}

AScalebornHyperSite* AScalebornHyperSite::FindNearby(const ACharacter& Rider)
{
	const auto* Player = Cast<APlayerController>(Rider.GetController());
	if (!Player) return nullptr;
	const FVector Facing = FRotator(0, Player->GetControlRotation().Yaw, 0).Vector();
	AScalebornHyperSite* Closest = nullptr;
	double Best = FMath::Square(UseRange);
	for (TActorIterator<AScalebornHyperSite> It(Rider.GetWorld()); It; ++It)
	{
		if (It->SiteKind == EScalebornHyperSiteType::Lock && !It->Seal.IsValid()) continue;
		const FVector Offset = It->GetActorLocation() - Rider.GetActorLocation();
		const double Distance = Offset.SizeSquared();
		if (Distance >= Best || FVector::DotProduct(Offset.GetSafeNormal2D(), Facing) < .4) continue;
		Closest = *It;
		Best = Distance;
	}
	return Closest;
}

bool AScalebornHyperSite::IsPicking(const APlayerController& Controller)
{
	for (TActorIterator<AScalebornHyperSite> It(Controller.GetWorld()); It; ++It)
		if (It->PickingPlayer.Get() == &Controller) return true;
	return false;
}

FString AScalebornHyperSite::GetUsePrompt() const
{
	if (!HomeId.IsNone()) return GetHomesteadPrompt();
	const AActor* Actor = VendorActor.Get();
	switch (SiteKind)
	{
	case EScalebornHyperSiteType::Building:
		return Actor ? TEXT("E / Y Rotate   Ctrl+E / D-pad Left Dismantle")
			: FString::Printf(TEXT("E / Y Build %s   Shift+E / D-pad Right Select piece"), HomePieces[PieceIndex].Label);
	case EScalebornHyperSiteType::Farming:
		if (!Actor) return FString::Printf(TEXT("E / Y Plant %s"), *Crop.ToString().ToLower());
		if (GetBool(*Actor, TEXT("Can_Be_Harvested"))) return TEXT("E / Y Harvest crop");
		return GetNumber(*Actor, TEXT("Current Amount of Water")) > 8.0 ? TEXT("Crop is growing") : TEXT("E / Y Water crop");
	case EScalebornHyperSiteType::Lock:
		if (PickingPlayer.IsValid()) return FString();
		return bLockEnabled ? TEXT("E / Y Pick the sanctum lock") : TEXT("Defeat both temple guards to reach the lock");
	case EScalebornHyperSiteType::Woodpile: break;
	}
	return FString();
}

bool AScalebornHyperSite::UseBuildingShortcut(bool bDismantle)
{
	if (!IsBuildingSite()) return false;
	if (!HomeId.IsNone())
	{
		auto* Player = Cast<AScalebornPlayerController>(GetWorld()->GetFirstPlayerController());
		if (!Player) return false;
		UseHomeShortcut(*Player, bDismantle);
		return true;
	}
	if (auto* Build = VendorActor.Get())
	{
		if (bDismantle) DestroyHomeBuild(*Build);
		return bDismantle;
	}
	if (bDismantle) return false;
	PieceIndex = (PieceIndex + 1) % UE_ARRAY_COUNT(HomePieces);
	return true;
}

bool AScalebornHyperSite::Use(ACharacter& Rider)
{
	auto* Player = Cast<APlayerController>(Rider.GetController());
	if (!Player || !Rider.GetCharacterMovement()->IsMovingOnGround()) return false;
	if (!HomeId.IsNone())
	{
		auto* Scaleborn = Cast<AScalebornPlayerController>(Player);
		return Scaleborn && UseHomestead(Rider, *Scaleborn);
	}
	switch (SiteKind)
	{
	case EScalebornHyperSiteType::Building: return UseBuilding(Rider, *Player);
	case EScalebornHyperSiteType::Farming: return UseFarming(Rider, *Player);
	case EScalebornHyperSiteType::Lock: return !bLockEnabled || IsPicking(*Player) || StartLockpick(*Player);
	case EScalebornHyperSiteType::Woodpile: break;
	}
	return false;
}

bool AScalebornHyperSite::UseBuilding(ACharacter& Rider, APlayerController& Player)
{
	if (auto* Build = VendorActor.Get())
	{
		if (Player.IsInputKeyDown(EKeys::LeftControl) || Player.IsInputKeyDown(EKeys::RightControl))
		{
			DestroyHomeBuild(*Build);
			return true;
		}
		return RotateHomeBuild(*Build);
	}
	if (Player.IsInputKeyDown(EKeys::LeftShift) || Player.IsInputKeyDown(EKeys::RightShift))
	{
		PieceIndex = (PieceIndex + 1) % UE_ARRAY_COUNT(HomePieces);
		return true;
	}
	const FTransform Transform(GetActorRotation(), GetActorTransform().TransformPosition(PlacementOffset));
	VendorActor = SpawnVendorBuild(Rider, HomePieces[PieceIndex].Row, Transform);
	return VendorActor.IsValid();
}

bool AScalebornHyperSite::RotateHomeBuild(AActor& Build)
{
	if (USceneComponent* Root = Build.GetRootComponent(); Root && Root->Mobility != EComponentMobility::Movable)
		Root->SetMobility(EComponentMobility::Movable);
	if (!Build.SetActorRotation(Build.GetActorRotation() + FRotator(0, 90, 0))) return false;
	if (Build.ActorHasTag(TEXT("ScalebornHomeHyperBuildable"))) FHyperCall(Build, TEXT("Store All Snapping Transforms")).Execute();
	return true;
}

void AScalebornHyperSite::DestroyHomeBuild(AActor& Build)
{
	if (Build.ActorHasTag(TEXT("ScalebornHomeHyperBuildable"))) FHyperCall(Build, TEXT("Destroy Buildable")).Execute();
	if (IsValid(&Build) && !Build.IsActorBeingDestroyed()) Build.Destroy();
}

AActor* AScalebornHyperSite::SpawnVendorBuild(ACharacter& Rider, FName Row, const FTransform& Transform)
{
	const auto* Table = LoadObject<UDataTable>(nullptr, BuildTable);
	const uint8* Data = Table ? Table->FindRowUnchecked(Row) : nullptr;
	auto* Builder = Data ? GetOrAdd(Rider, BuilderClass) : nullptr;
	if (!Builder) return nullptr;
	FDataTableRowHandle Handle;
	Handle.DataTable = Table;
	Handle.RowName = Row;
	FHyperCall Place(*Builder, TEXT("Spawn_Buildable"));
	if (!SetBool(Place.Function, Place.Memory(), TEXT("Is buildmode on"), true)
		|| !SetBool(Place.Function, Place.Memory(), TEXT("Can Build"), true)
		|| !CopyStruct(Place.Function, Place.Memory(), TEXT("transform"), TBaseStructure<FTransform>::Get(), &Transform)
		|| !CopyStruct(Place.Function, Place.Memory(), TEXT("selected buildable"), Table->GetRowStruct(), Data)
		|| !CopyStruct(Place.Function, Place.Memory(), TEXT("buildable data table row"), FDataTableRowHandle::StaticStruct(), &Handle))
		return nullptr;
	Place.Execute();
	AActor* Build = Cast<AActor>(GetObject(Place.Function, Place.Memory(), TEXT("Spawned Buildable")));
	if (Build)
	{
		Build->Tags.AddUnique(TEXT("ScalebornHomeHyperBuildable"));
		FHyperCall(*Build, TEXT("Set Builable to finished")).Execute();
	}
	return Build;
}

bool AScalebornHyperSite::UseFarming(ACharacter& Rider, APlayerController& Player)
{
	if (AActor* Plant = VendorActor.Get())
	{
		if (GetBool(*Plant, TEXT("Can_Be_Harvested")))
		{
			if (!GetOrAdd(Rider, InventoryClass)) return false;
			FHyperCall Harvest(*Plant, TEXT("Try_Harvest"));
			SetObject(Harvest.Function, Harvest.Memory(), TEXT("Controller"), &Player);
			Harvest.Execute();
			if (!GetBool(*Plant, TEXT("Can_Be_Harvested"))) SiteMessage(Player, TEXT("Harvest stored in Scarlett's inventory"));
			return true;
		}
		if (GetNumber(*Plant, TEXT("Current Amount of Water")) <= 8.0) WaterVendorCrop(*Plant, Player);
		return true;
	}
	const FTransform Transform(GetActorRotation(), GetActorTransform().TransformPosition(PlacementOffset));
	VendorActor = SpawnVendorCrop(Rider, Crop, Transform);
	return VendorActor.IsValid();
}

bool AScalebornHyperSite::WaterVendorCrop(AActor& Plant, APlayerController& Player)
{
	FHyperCall Water(Plant, TEXT("Try_Add_Water"));
	if (const auto* Amount = Field<FDoubleProperty>(Water.Function, TEXT("Amount")))
		Amount->SetPropertyValue_InContainer(Water.Memory(), 100.0);
	SetObject(Water.Function, Water.Memory(), TEXT("Controller"), &Player);
	return Water.Execute();
}

AActor* AScalebornHyperSite::SpawnVendorCrop(ACharacter& Rider, FName PlantRow, const FTransform& Transform)
{
	const auto* Table = LoadObject<UDataTable>(nullptr, CropTable);
	UClass* Class = Table && Table->FindRowUnchecked(PlantRow) ? LoadClass<AActor>(nullptr, PlantClass) : nullptr;
	if (!Class) return nullptr;
	AActor* Plant = GetWorld()->SpawnActorDeferred<AActor>(Class, Transform, this, &Rider,
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Plant) return nullptr;
	FDataTableRowHandle Handle;
	Handle.DataTable = Table;
	Handle.RowName = PlantRow;
	CopyStruct(Class, Plant, TEXT("Plant"), FDataTableRowHandle::StaticStruct(), &Handle);
	Plant->Tags.AddUnique(TEXT("ScalebornHomeHyperPlant"));
	Plant->FinishSpawning(Transform);
	FHyperCall(*Plant, TEXT("Manually_Place_In_World")).Execute();
	return Plant;
}

bool AScalebornHyperSite::StartLockpick(APlayerController& Player)
{
	auto* Rider = Cast<ACharacter>(Player.GetPawn());
	if (!Rider || !SupplyLockpicks(*Rider)) return false;
	auto* Data = LoadObject<UObject>(nullptr, LockAsset);
	UClass* Class = Data ? Cast<UClass>(GetObject(Data->GetClass(), Data, TEXT("Lock Actor"))) : nullptr;
	if (!Class) return false;
	FActorSpawnParameters Params;
	Params.Owner = &Player;
	Params.OverrideLevel = GetLevel();
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Params.bDeferConstruction = true;
	const FTransform Transform(Rider->GetActorLocation() + FVector(0, 0, 2000));
	AActor* Lock = GetWorld()->SpawnActor<AActor>(Class, Transform, Params);
	if (!Lock) return false;
	if (!SetObject(Class, Lock, TEXT("Lock Asset"), Data)
		|| !SetObject(Class, Lock, TEXT("Instigating Player Controller"), &Player))
	{
		Lock->Destroy();
		return false;
	}
	VendorActor = Lock;
	PickingPlayer = &Player;
	Lock->bBlockInput = true;
	BindEvent(*Lock, TEXT("Lockpicking Finished"), this, GET_FUNCTION_NAME_CHECKED(AScalebornHyperSite, OnLockpickFinished));
	BindEvent(*Lock, TEXT("Lockpicking Canceled"), this, GET_FUNCTION_NAME_CHECKED(AScalebornHyperSite, OnLockpickCanceled));
	Player.SetIgnoreMoveInput(true);
	Player.SetIgnoreLookInput(true);
	Lock->Tags.AddUnique(TEXT("ScalebornTempleHyperLockpick"));
	Lock->FinishSpawning(Transform);
	if (!Lock->InputComponent) Lock->EnableInput(&Player);
	if (Lock->InputComponent)
	{
		Lock->InputComponent->BindKey(EKeys::Escape, IE_Pressed, this, &AScalebornHyperSite::CancelLockpick);
		Lock->InputComponent->BindKey(EKeys::Gamepad_FaceButton_Right, IE_Pressed, this, &AScalebornHyperSite::CancelLockpick);
	}
	SiteMessage(Player, TEXT("Right stick positions the pick   A or RT turns   B backs out"));
	return true;
}

void AScalebornHyperSite::CancelLockpick()
{
	if (auto* Actor = VendorActor.Get())
	{
		FHyperCall Cancel(*Actor, TEXT("Stop Lockpicking"));
		SetBool(Cancel.Function, Cancel.Memory(), TEXT("Success"), false);
		Cancel.Execute();
	}
}

void AScalebornHyperSite::ReleaseLockInput()
{
	if (auto* Player = PickingPlayer.Get())
	{
		Player->SetIgnoreMoveInput(false);
		Player->SetIgnoreLookInput(false);
	}
	PickingPlayer.Reset();
}

void AScalebornHyperSite::OnLockpickFinished(bool Success)
{
	if (Success)
	{
		if (auto* Gate = Seal.Get())
		{
			Gate->SetActorEnableCollision(false);
			Gate->SetActorHiddenInGame(true);
			Seal.Reset();
		}
	}
	ReleaseLockInput();
	VendorActor.Reset();
}

void AScalebornHyperSite::OnLockpickCanceled()
{
	OnLockpickFinished(false);
}

void AScalebornHyperSite::EndPlay(const EEndPlayReason::Type Reason)
{
	GetWorldTimerManager().ClearTimer(HomeCropVisualTimer);
	if (auto* Plant = CropActor.Get(); IsValid(Plant) && Reason == EEndPlayReason::RemovedFromWorld) Plant->Destroy();
	if (auto* Actor = VendorActor.Get(); IsValid(Actor) && Reason == EEndPlayReason::RemovedFromWorld)
	{
		if (SiteKind == EScalebornHyperSiteType::Lock) CancelLockpick();
		else Actor->Destroy();
	}
	ReleaseLockInput();
	Super::EndPlay(Reason);
}
