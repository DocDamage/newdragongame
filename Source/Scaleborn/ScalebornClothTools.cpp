#include "ScalebornClothTools.h"

#include "ClothingAsset.h"
#include "Components/SkeletalMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "PhysicsEngine/PhysicsAsset.h"
#include "PhysicsEngine/SkeletalBodySetup.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

namespace ScalebornClothTools
{
	UClothingAssetCommon* FirstCloth(USkeletalMesh* Mesh)
	{
		if (!Mesh || Mesh->GetMeshClothingAssets().IsEmpty())
		{
			return nullptr;
		}
		UClothingAssetCommon* Cloth = Cast<UClothingAssetCommon>(Mesh->GetMeshClothingAssets()[0]);
		return Cloth && !Cloth->LodData.IsEmpty() ? Cloth : nullptr;
	}

	/** 0 at the highest vertex (collar), 1 at the lowest (hem). */
	TArray<float> HeightFractions(const FClothPhysicalMeshData& Physical)
	{
		float Top = -UE_BIG_NUMBER, Bottom = UE_BIG_NUMBER;
		for (const FVector3f& V : Physical.Vertices)
		{
			Top = FMath::Max(Top, V.Z);
			Bottom = FMath::Min(Bottom, V.Z);
		}
		TArray<float> Out;
		Out.Reserve(Physical.Vertices.Num());
		for (const FVector3f& V : Physical.Vertices)
		{
			Out.Add(Top > Bottom ? (Top - V.Z) / (Top - Bottom) : 0.f);
		}
		return Out;
	}

	TSharedRef<FJsonObject> Stats(const TArray<float>& Values, const TArray<float>& Heights, int32 Bands)
	{
		TSharedRef<FJsonObject> Out = MakeShared<FJsonObject>();
		if (Values.IsEmpty())
		{
			return Out;
		}
		float Min = UE_BIG_NUMBER, Max = -UE_BIG_NUMBER;
		double Sum = 0.0;
		TArray<double> BandSum;
		TArray<int32> BandCount;
		BandSum.Init(0.0, Bands);
		BandCount.Init(0, Bands);
		for (int32 i = 0; i < Values.Num(); ++i)
		{
			Min = FMath::Min(Min, Values[i]);
			Max = FMath::Max(Max, Values[i]);
			Sum += Values[i];
			if (Heights.IsValidIndex(i))
			{
				const int32 Band = FMath::Clamp(FMath::FloorToInt(Heights[i] * Bands), 0, Bands - 1);
				BandSum[Band] += Values[i];
				++BandCount[Band];
			}
		}
		Out->SetNumberField(TEXT("min"), Min);
		Out->SetNumberField(TEXT("max"), Max);
		Out->SetNumberField(TEXT("mean"), Sum / Values.Num());
		TArray<TSharedPtr<FJsonValue>> BandMeans;
		for (int32 b = 0; b < Bands; ++b)
		{
			BandMeans.Add(MakeShared<FJsonValueNumber>(BandCount[b] ? FMath::RoundToFloat(float(BandSum[b] / BandCount[b]) * 1000.f) / 1000.f : -1.f));
		}
		Out->SetArrayField(TEXT("by_height"), BandMeans);
		return Out;
	}

	FString ToString(const TSharedRef<FJsonObject>& Object)
	{
		FString Text;
		const TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&Text);
		FJsonSerializer::Serialize(Object, Writer);
		return Text;
	}
}

UPhysicsAsset* UScalebornClothTools::CreateCapeFitPreview(USkeletalMeshComponent* Driver, USkeletalMeshComponent* Cape)
{
#if WITH_EDITOR
	FString Root;
	if (!Driver || !Driver->GetSkeletalMeshAsset() || !Cape || Driver->GetOwner() != Cape->GetOwner()
		|| !Cape->GetWorld() || Cape->GetWorld()->WorldType != EWorldType::PIE
		|| !FParse::Value(FCommandLine::Get(), TEXT("UserDir="), Root)) return nullptr;
	FPaths::NormalizeDirectoryName(Root);
	if (!FPaths::IsSamePath(FPaths::GetPath(Root), TEXT("F:/ScalebornWork/Temp"))
		|| !FPaths::GetCleanFilename(Root).StartsWith(TEXT("ScalebornCapeMotion-"))) return nullptr;

	const FReferenceSkeleton& Skeleton = Driver->GetSkeletalMeshAsset()->GetRefSkeleton();
	const auto BoneToMesh = [&Skeleton](int32 Index)
	{
		FTransform Result = FTransform::Identity;
		while (Index != INDEX_NONE)
		{
			Result *= Skeleton.GetRefBonePose()[Index];
			Index = Skeleton.GetParentIndex(Index);
		}
		return Result;
	};
	const int32 Toe = Skeleton.FindBoneIndex(TEXT("ball_l"));
	const int32 Ankle = Skeleton.FindBoneIndex(TEXT("foot_l"));
	if (Toe == INDEX_NONE || Ankle == INDEX_NONE) return nullptr;
	const double BackSign = BoneToMesh(Toe).GetLocation().Y > BoneToMesh(Ankle).GetLocation().Y ? -1. : 1.;
	struct FCapsuleFit
	{
		FName Bone;
		FVector Center;
		float Radius;
		float Length;
		bool bHorizontal;
	};
	const FCapsuleFit Fit[] = {
		{TEXT("pelvis"), FVector(-8.6, 7.0, 94.0), 10.5f, 6.f, false},
		{TEXT("pelvis"), FVector(8.6, 7.0, 94.0), 10.5f, 6.f, false},
		{TEXT("spine_03"), FVector(0., 3.2, 112.), 7.f, 17.f, true},
		{TEXT("spine_04"), FVector(0., 2.5, 124.), 8.2f, 20.f, true},
	};
	UPhysicsAsset* Asset = NewObject<UPhysicsAsset>(Cape);
	for (const FCapsuleFit& Shape : Fit)
	{
		const int32 Index = Skeleton.FindBoneIndex(Shape.Bone);
		if (Index == INDEX_NONE) return nullptr;
		USkeletalBodySetup* Body = Asset->SkeletalBodySetups.IsEmpty() ? nullptr : Asset->SkeletalBodySetups.Last().Get();
		if (!Body || Body->BoneName != Shape.Bone)
		{
			Body = NewObject<USkeletalBodySetup>(Asset);
			Body->BoneName = Shape.Bone;
			Asset->SkeletalBodySetups.Add(Body);
		}
		const FTransform Basis = BoneToMesh(Index);
		FKSphylElem& Capsule = Body->AggGeom.SphylElems.AddDefaulted_GetRef();
		Capsule.Center = Basis.InverseTransformPosition(FVector(Shape.Center.X, Shape.Center.Y * BackSign, Shape.Center.Z));
		const FVector Axis = Shape.bHorizontal ? FVector::ForwardVector : FVector::UpVector;
		Capsule.Rotation = FRotationMatrix::MakeFromZ(Basis.InverseTransformVectorNoScale(Axis)).Rotator();
		Capsule.Radius = Shape.Radius;
		Capsule.Length = Shape.Length;
	}
	Asset->UpdateBodySetupIndexMap();
	Asset->UpdateBoundsBodiesArray();
	Cape->RemoveClothCollisionSources(Driver);
	Cape->AddClothCollisionSource(Driver, Asset);
	Cape->ForceClothNextUpdateTeleportAndReset();
	return Asset;
#else
	return nullptr;
#endif
}

FString UScalebornClothTools::DescribeCloth(USkeletalMesh* Mesh, int32 Bands)
{
	UClothingAssetCommon* Cloth = ScalebornClothTools::FirstCloth(Mesh);
	TSharedRef<FJsonObject> Out = MakeShared<FJsonObject>();
	if (!Cloth)
	{
		Out->SetStringField(TEXT("error"), TEXT("no clothing asset"));
		return ScalebornClothTools::ToString(Out);
	}
	Bands = FMath::Clamp(Bands, 1, 32);
	const FClothLODDataCommon& Lod = Cloth->LodData[0];
	const FClothPhysicalMeshData& Physical = Lod.PhysicalMeshData;
	const TArray<float> Heights = ScalebornClothTools::HeightFractions(Physical);
	Out->SetStringField(TEXT("cloth"), Cloth->GetName());
	Out->SetNumberField(TEXT("vertices"), Physical.Vertices.Num());
	Out->SetNumberField(TEXT("lods"), Cloth->LodData.Num());
	TSharedRef<FJsonObject> Maps = MakeShared<FJsonObject>();
	for (const TPair<uint32, FPointWeightMap>& Map : Physical.WeightMaps)
	{
		Maps->SetObjectField(FString::Printf(TEXT("target_%u"), Map.Key), ScalebornClothTools::Stats(Map.Value.Values, Heights, Bands));
	}
	Out->SetObjectField(TEXT("sim_maps"), Maps);
#if WITH_EDITORONLY_DATA
	TArray<TSharedPtr<FJsonValue>> Masks;
	for (const FPointWeightMap& Mask : Lod.PointWeightMaps)
	{
		TSharedRef<FJsonObject> M = ScalebornClothTools::Stats(Mask.Values, Heights, Bands);
		M->SetStringField(TEXT("name"), Mask.Name.ToString());
		M->SetNumberField(TEXT("target"), Mask.CurrentTarget);
		M->SetBoolField(TEXT("enabled"), Mask.bEnabled);
		Masks.Add(MakeShared<FJsonValueObject>(M));
	}
	Out->SetArrayField(TEXT("masks"), Masks);
#endif
	return ScalebornClothTools::ToString(Out);
}

FString UScalebornClothTools::RepaintByHeight(USkeletalMesh* Mesh, int32 Target, float PinnedFraction, float HemValue, float Exponent,
	bool bOnlyRaise)
{
	UClothingAssetCommon* Cloth = ScalebornClothTools::FirstCloth(Mesh);
	TSharedRef<FJsonObject> Out = MakeShared<FJsonObject>();
	if (!Cloth || Target <= 0 || Target > 255)
	{
		Out->SetStringField(TEXT("error"), TEXT("no clothing asset or bad target"));
		return ScalebornClothTools::ToString(Out);
	}
	Cloth->Modify();
	PinnedFraction = FMath::Clamp(PinnedFraction, 0.f, 0.99f);
	Exponent = FMath::Max(Exponent, 0.05f);
	int32 Changed = 0;
	for (FClothLODDataCommon& Lod : Cloth->LodData)
	{
		FClothPhysicalMeshData& Physical = Lod.PhysicalMeshData;
		const TArray<float> Heights = ScalebornClothTools::HeightFractions(Physical);
		auto Repaint = [&](TArray<float>& Values)
		{
			if (Values.Num() != Heights.Num())
			{
				return;
			}
			// The value at the pinned band's lower edge is where the ramp starts, so the collar join stays smooth.
			float EdgeValue = 0.f;
			int32 EdgeCount = 0;
			for (int32 i = 0; i < Values.Num(); ++i)
			{
				if (FMath::Abs(Heights[i] - PinnedFraction) < 0.06f)
				{
					EdgeValue += Values[i];
					++EdgeCount;
				}
			}
			EdgeValue = EdgeCount ? EdgeValue / EdgeCount : 0.f;
			for (int32 i = 0; i < Values.Num(); ++i)
			{
				if (Heights[i] <= PinnedFraction)
				{
					continue;
				}
				const float Along = FMath::Pow((Heights[i] - PinnedFraction) / (1.f - PinnedFraction), Exponent);
				const float New = FMath::Lerp(EdgeValue, HemValue, Along);
				if (!bOnlyRaise || New > Values[i])
				{
					Values[i] = New;
					++Changed;
				}
			}
		};
		if (FPointWeightMap* Map = Physical.WeightMaps.Find(static_cast<uint32>(Target)))
		{
			Repaint(Map->Values);
		}
#if WITH_EDITORONLY_DATA
		for (FPointWeightMap& Mask : Lod.PointWeightMaps)
		{
			if (Mask.CurrentTarget == Target)
			{
				Repaint(Mask.Values);
			}
		}
#endif
	}
#if WITH_EDITOR
	Cloth->ApplyParameterMasks(false, true);
	Mesh->PostEditChange();
#endif
	Mesh->MarkPackageDirty();
	Out->SetNumberField(TEXT("changed_values"), Changed);
	Out->SetStringField(TEXT("after"), DescribeCloth(Mesh, 8));
	return ScalebornClothTools::ToString(Out);
}
