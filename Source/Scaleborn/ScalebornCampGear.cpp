#include "ScalebornCampGear.h"
#include "ScalebornExpedition.h"
#include "ScalebornInventory.h"
#include "ScalebornOutfitComponent.h"
#include "ScalebornPlayerController.h"
#include "ScalebornRiderActionComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/AssetManager.h"
#include "Engine/Level.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/StreamableManager.h"
#include "GameFramework/Pawn.h"

TConstArrayView<FCampGear> ScalebornCampGear::All()
{
	static const FCampGear Items[] = {
#include "ScalebornCampGear.inl"
	};
	return MakeArrayView(Items);
}

FTransform ScalebornCampGear::Grip(const UStaticMesh& Mesh, double Length, double Fraction, FVector Hand, FVector Direction)
{
	// These meshes were exported at combat scale with the measured palm at the local origin.
	if (Mesh.GetName().StartsWith(TEXT("SM_Equipped_")))
		return FTransform(FQuat::FindBetweenNormals(FVector::UpVector,Direction.GetSafeNormal()), Hand);
	const FBox Box = Mesh.GetBoundingBox();
	const FVector Size = Box.GetSize();
	const int32 Axis = Size.Z >= Size.X && Size.Z >= Size.Y ? 2 : (Size.X >= Size.Y ? 0 : 1);
	FVector Shaft = FVector::ZeroVector;
	Shaft[Axis] = 1.;
	FVector Hilt = Box.GetCenter();
	Hilt[Axis] = FMath::Lerp(Box.Min[Axis],Box.Max[Axis],Fraction);
	const FQuat Rotation = FQuat::FindBetweenNormals(Shaft,Direction.GetSafeNormal());
	const double Scale = Length / FMath::Max(1.,Size[Axis]);
	return FTransform(Rotation,Hand - Rotation.RotateVector(Hilt*Scale),FVector(Scale));
}

FName ScalebornCampGear::RackKey(FName Region, int32 Rack)
{
	return FName(FString::Printf(TEXT("Camp.%s.Rack%d"), *Region.ToString(), Rack));
}

void ScalebornCampGear::Display(AScalebornExpeditionSite& Rack, const FCampGear& Gear, int32 Index)
{
	const FString Package(Gear.Package);
	const FSoftObjectPath Path(Package + TEXT(".") + FPaths::GetBaseFilename(Package));
	UAssetManager::GetStreamableManager().RequestAsyncLoad(Path, FStreamableDelegate::CreateLambda(
		[Weak = TWeakObjectPtr<AScalebornExpeditionSite>(&Rack), Path, Index, Key = RackKey(Gear.Region,Gear.Rack)]()
		{
			auto* Site = Weak.Get();
			if (!Site || !Site->GetLevel()->bIsVisible) return;
			auto* Mesh = Cast<UStaticMesh>(Path.ResolveObject());
			auto* Outfit = Cast<USkeletalMesh>(Path.ResolveObject());
			if (!Mesh && !Outfit) return;
			const FBox Box = Mesh ? Mesh->GetBoundingBox() : Outfit->GetBounds().GetBox();
			const double Scale = (Index%2 ? 63. : 78.) / FMath::Max(1., Box.GetSize().GetMax());
			// Two rows of trophies stand on the supply crate with their bases on its lid.
			const FVector Foot((Index%2-.5)*49., (Index/2-1)*53., 66.);
			const FVector Pivot(Box.GetCenter().X,Box.GetCenter().Y,Box.Min.Z);
			const FTransform T(FQuat::Identity,Foot-Pivot*Scale,FVector(Scale));
			USceneComponent* Part = nullptr;
			if (Mesh) Part = Site->AddMesh(*Mesh,T,false);
			else
			{
				auto* Piece = NewObject<USkeletalMeshComponent>(Site);
				Piece->SetSkeletalMeshAsset(Outfit);
				Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				Piece->SetupAttachment(Site->GetRootComponent());
				Piece->SetRelativeTransform(T);
				Site->AddInstanceComponent(Piece);
				Piece->RegisterComponent();
				Part = Piece;
			}
			Part->ComponentTags.Add(TEXT("CampTreasure"));
			const auto* PC = Cast<AScalebornPlayerController>(Site->GetWorld()->GetFirstPlayerController());
			Part->SetVisibility(!PC || !PC->GetExpeditionSteps(Key));
		}));
}

bool AScalebornPlayerController::EquipRecoveredGear(FName Id)
{
	const FCampGear* Gear = ScalebornCampGear::All().FindByPredicate([Id](const FCampGear& Item){return Id == Item.Id;});
	return Gear && ScalebornCampGear::Equip(*this,*Gear);
}

bool ScalebornCampGear::Equip(AScalebornPlayerController& Player, const FCampGear& Gear)
{
	APawn* Pawn = Player.GetPawn();
	if (!Pawn || !Player.GetExpeditionSteps(RackKey(Gear.Region,Gear.Rack))) return false;
	auto* Actions = Pawn->FindComponentByClass<UScalebornRiderActionComponent>();
	if (!Actions || !Actions->CanUseFabEquipment()) return false;
	const FName Kind(Gear.Loadout);
	if (Kind == TEXT("Headwear") || Kind == TEXT("Outfit"))
	{
		auto* Outfit = Pawn->FindComponentByClass<UScalebornOutfitComponent>();
		return Outfit && Outfit->WearRecoveredPiece(Kind==TEXT("Headwear"),Gear.AppearanceIndex);
	}
	FScalebornEquipmentSave Selection;
	Selection.ItemId = Kind == TEXT("Shield") ? FName(TEXT("SwordShield")) : Kind;
	const FName Model(FPaths::GetBaseFilename(Gear.Package));
	if (Kind==TEXT("Shield")) Selection.Shield = Model;
	else Selection.Model = Model;
	Actions->RestoreEquipment(Selection);
	const FScalebornEquipmentSave Actual = Actions->CaptureEquipment();
	return Actual.ItemId == Selection.ItemId && (Kind == TEXT("Shield") ? Actual.Shield == Model : Actual.Model == Model);
}
