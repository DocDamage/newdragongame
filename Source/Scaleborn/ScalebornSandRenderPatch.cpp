#include "ScalebornSandRenderPatch.h"

#if UE_BUILD_DEVELOPMENT && PLATFORM_WINDOWS && WITH_SCALEBORN_FOOTSTEP_LITE
#include "Components/DynamicMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Dom/JsonObject.h"
#include "DynamicMesh/DynamicMesh3.h"
#include "DynamicMesh/DynamicMeshAttributeSet.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInterface.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "ScalebornGroundSurface.h"
#include "Serialization/JsonSerializer.h"

namespace
{
	using namespace UE::Geometry;
	TAutoConsoleVariable<int32> RenderedSandPatch(TEXT("scaleborn.Surface.RenderedTrackPatch"), 0,
		TEXT("Opt in before gameplay to the surveyed, draw-only dry-sand footprint prototype."));
	const FName PatchTag(TEXT("ScalebornRenderedTrackPatch"));
	const FName GroundTag(TEXT("ScalebornReferenceTerrain"));
	const FName BeachTag(TEXT("PirateBeach"));
	const TCHAR* FloorAsset = TEXT("/Game/Scaleborn/World/ReferenceCoast/SurfacePilot/SM_PirateBeach.SM_PirateBeach");
	const TCHAR* DryAsset = TEXT("/Game/Scaleborn/World/ReferenceCoast/SurfacePilot/MI_Coast_PirateBeach_DrySand.MI_Coast_PirateBeach_DrySand");
	constexpr int32 TrackPatchVerticesPerSide = 81, TrackPatchVertexCount = TrackPatchVerticesPerSide * TrackPatchVerticesPerSide;
	constexpr double TrackPatchVertexSpacing = 2.5, HalfWidth = 100., ShoreFloorTolerance = .05;
	constexpr double EdgeLift = .30, InnerLift = 2.50, MaxDepth = 1.40;
	constexpr double StampMargin = 16., UpdateSeconds = .10;
	constexpr int32 MaxMarks = 80;
	constexpr double FadeStart = 18., FadeEnd = 27., Expiry = 28.;

	struct FSample
	{
		FVector Position;
		FVector2D Atlas;
		double Blend;
		FVector Normal;
	};

	// The two classified DrySand faces around the verified paired-contact marker.
	// Source indices 983 and 2488 from partition(PirateBeach.json, 420, 1500).
	const FSample West = { {-1242.087, -828.058, 465.528}, {.4638672, .5126953}, .026961733723096345, {-.22543, -.01592, .97413} };
	const FSample South = { {0., -828.058, 679.516}, {.4638672, .5117188}, .04246975, {-.07803, -.01351, .99686} };
	const FSample North = { {0., 414.029, 697.507}, {.4648438, .5117188}, .0435941875, {-.02390, -.00980, .99967} };
	const FSample East = { {1242.087, 414.029, 704.416}, {.4648438, .5107422}, .04695368023068348, {-.00303, .00094, .99999} };

	FSample SampleFloor(double X, double Y)
	{
		const bool bWest = X < 0.;
		const FSample& Outer = bWest ? West : East;
		const double OuterWeight = FMath::Abs(X) / East.Position.X;
		const double HeightWeight = (Y - South.Position.Y) / (North.Position.Y - South.Position.Y);
		const double NorthWeight = HeightWeight - (bWest ? 0. : OuterWeight);
		const double SouthWeight = 1. - OuterWeight - NorthWeight;
		return { Outer.Position * OuterWeight + North.Position * NorthWeight + South.Position * SouthWeight,
			Outer.Atlas * OuterWeight + North.Atlas * NorthWeight + South.Atlas * SouthWeight,
			Outer.Blend * OuterWeight + North.Blend * NorthWeight + South.Blend * SouthWeight,
			(Outer.Normal * OuterWeight + North.Normal * NorthWeight + South.Normal * SouthWeight).GetSafeNormal() };
	}

	FSample SampleGrid(int32 Index)
	{
		return SampleFloor((Index % TrackPatchVerticesPerSide) * TrackPatchVertexSpacing - HalfWidth, (Index / TrackPatchVerticesPerSide) * TrackPatchVertexSpacing - HalfWidth);
	}

	double GetRestLift(const FVector& Base)
	{
		const double Margin = HalfWidth - FMath::Max(FMath::Abs(Base.X), FMath::Abs(Base.Y));
		return FMath::Lerp(EdgeLift, InnerLift, FMath::SmoothStep(0., 15., Margin));
	}

	bool IsFixture()
	{
		FString Root;
		if (!FParse::Param(FCommandLine::Get(), TEXT("ScalebornRenderedTrackPatchProof"))
			|| !FParse::Value(FCommandLine::Get(), TEXT("UserDir="), Root)) return false;
		FString Saved = FPaths::ProjectSavedDir();
		FPaths::NormalizeDirectoryName(Root);
		FPaths::NormalizeDirectoryName(Saved);
		return FPaths::GetCleanFilename(Root).StartsWith(TEXT("ScalebornRenderedTrackPatch-"))
			&& FPaths::IsSamePath(Saved, Root / TEXT("Saved"));
	}
}

TSharedPtr<FScalebornSandRenderPatch> FScalebornSandRenderPatch::Create(ACharacter& Character)
{
	if (RenderedSandPatch.GetValueOnGameThread() == 0 || !FApp::CanEverRender()
		|| !Character.GetWorld()->GetMapName().EndsWith(TEXT("LV_PirateBeach"))) return nullptr;
	return MakeShared<FScalebornSandRenderPatch>(Character);
}

FScalebornSandRenderPatch::FScalebornSandRenderPatch(ACharacter& Character) : Owner(&Character)
{
	Marks.Reserve(MaxMarks);
}

bool FScalebornSandRenderPatch::ValidateVertex(int32 Index)
{
	const FVector Expected = SampleGrid(Index).Position;
	FHitResult Hit;
	ACharacter& Rider = *Owner.Get();
	UWorld& World = *Rider.GetWorld();
	if (!ScalebornGroundSurface::Trace(World, Expected + FVector(0, 0, 45), Expected - FVector(0, 0, 12), &Rider, Hit)
		|| Hit.bStartPenetrating || FMath::Abs(Hit.ImpactPoint.Z - Expected.Z) > ShoreFloorTolerance
		|| ScalebornGroundSurface::Classify(&Rider, Hit.PhysMaterial.Get(), Hit.GetActor(), Hit.ImpactPoint) != EScalebornGroundSurface::DrySand)
		return false;
	UStaticMeshComponent* Source = Cast<UStaticMeshComponent>(Hit.GetComponent());
	if (!Source || !Source->GetStaticMesh() || !Source->GetOwner()->ActorHasTag(GroundTag)
		|| !Source->GetOwner()->ActorHasTag(BeachTag) || Source->GetStaticMesh()->GetPathName() != FloorAsset
		|| !Source->GetComponentTransform().Equals(FTransform::Identity, .001)) return false;
	int32 Section = 0;
	UMaterialInterface* Material = Source->GetMaterialFromCollisionFaceIndex(Hit.FaceIndex, Section);
	if (!Material || Material->GetPathName() != DryAsset || Material->GetBlendMode() != BLEND_Opaque) return false;
	if (Index == 0)
	{
		Floor = Source;
		DryMaterial = Material;
	}
	return Floor.Get() == Source && DryMaterial.Get() == Material;
}

bool FScalebornSandRenderPatch::BuildMesh()
{
	using namespace UE::Geometry;
	FDynamicMesh3 Mesh;
	Mesh.EnableAttributes();
	Mesh.Attributes()->SetNumUVLayers(3);
	auto* Normals = Mesh.Attributes()->PrimaryNormals();
	for (int32 Index = 0; Index < TrackPatchVertexCount; ++Index)
	{
		const FSample Sample = SampleGrid(Index);
		const int32 Vertex = Mesh.AppendVertex(Sample.Position + FVector(0, 0, GetRestLift(Sample.Position)));
		if (Vertex != Index || Normals->AppendElement(FVector3f(Sample.Normal)) != Index) return false;
		for (int32 UV = 0; UV < 3; ++UV)
		{
			const FVector2f Value = UV == 2 ? FVector2f(Sample.Blend, 0.f) : FVector2f(Sample.Atlas);
			if (Mesh.Attributes()->GetUVLayer(UV)->AppendElement(Value) != Index) return false;
		}
	}
	const auto AddTriangle = [&](const FIndex3i& Indices)
	{
		const int32 Triangle = Mesh.AppendTriangle(Indices);
		if (Triangle < 0) return false;
		Normals->SetTriangle(Triangle, Indices);
		for (int32 UV = 0; UV < 3; ++UV) Mesh.Attributes()->GetUVLayer(UV)->SetTriangle(Triangle, Indices);
		return true;
	};
	for (int32 Row = 0; Row < TrackPatchVerticesPerSide - 1; ++Row)
	{
		for (int32 Column = 0; Column < TrackPatchVerticesPerSide - 1; ++Column)
		{
			const int32 A = Row * TrackPatchVerticesPerSide + Column;
			if (!AddTriangle(FIndex3i(A, A + TrackPatchVerticesPerSide + 1, A + 1)) || !AddTriangle(FIndex3i(A, A + TrackPatchVerticesPerSide, A + TrackPatchVerticesPerSide + 1))) return false;
		}
	}
	FActorSpawnParameters Params;
	Params.Owner = Owner.Get();
	Params.OverrideLevel = Floor->GetOwner()->GetLevel();
	Params.ObjectFlags |= RF_Transient;
	AActor* Actor = Owner->GetWorld()->SpawnActor<AActor>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
	if (!Actor) return false;
	DrawActor = Actor;
	Actor->Tags.Add(PatchTag);
	Actor->SetActorEnableCollision(false);
	UDynamicMeshComponent* Draw = NewObject<UDynamicMeshComponent>(Actor, TEXT("ScalebornRenderedTrackMesh"), RF_Transient);
	Actor->SetRootComponent(Draw);
	Actor->AddInstanceComponent(Draw);
	Draw->SetCanEverAffectNavigation(false);
	Draw->SetGenerateOverlapEvents(false);
	Draw->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Draw->SetCullDistance(2000.f);
	Draw->SetMaterial(0, DryMaterial.Get());
	Draw->SetTangentsType(EDynamicMeshComponentTangentsMode::AutoCalculated);
	Draw->SetMesh(MoveTemp(Mesh));
	Draw->ComponentTags.Add(PatchTag);
	Draw->RegisterComponent();
	DrawMesh = Draw;
	return true;
}

void FScalebornSandRenderPatch::Tick()
{
	ACharacter* Rider = Owner.Get();
	if (!Rider || bRejected) return;
	if (RenderedSandPatch.GetValueOnGameThread() == 0)
	{
		bRejected = true;
		Destroy();
		return;
	}
	const APlayerController* Player = Rider->GetWorld()->GetFirstPlayerController();
	if (!DrawMesh.IsValid())
	{
		if (!Player || Player->GetPawn() != Rider || Rider->GetActorLocation().SizeSquared2D() > FMath::Square(1800.)) return;
		const double Started = FPlatformTime::Seconds();
		for (int32 Batch = 0; Batch < 128 && ValidatedVertices < TrackPatchVertexCount; ++Batch)
		{
			if (!ValidateVertex(ValidatedVertices++))
			{
				bRejected = true;
				UE_LOG(LogTemp, Warning, TEXT("Rendered track patch missed the dry survey at vertex %d"), ValidatedVertices - 1);
				return;
			}
			if ((Batch & 7) == 7 && FPlatformTime::Seconds() - Started > .00075) return;
		}
		if (ValidatedVertices < TrackPatchVertexCount) return;
		if (!Floor.IsValid() || !DryMaterial.IsValid() || !BuildMesh()) { bRejected = true; Destroy(); return; }
		UpdateGeometry(Rider->GetWorld()->GetTimeSeconds());
	}
	if (!Floor.IsValid() || !Floor->GetComponentTransform().Equals(FTransform::Identity, .001)
		|| Floor->GetOwner()->IsHidden()) { bRejected = true; Destroy(); return; }
	const double Now = Rider->GetWorld()->GetTimeSeconds();
	if (Now < NextUpdate || (!bDirty && Marks.IsEmpty())) return;
	NextUpdate = Now + UpdateSeconds;
	bDirty |= Marks.RemoveAll([Now](const FStamp& Mark) { return Now - Mark.Created >= Expiry; }) > 0;
	if (bDirty || (!Marks.IsEmpty() && Now - Marks[0].Created >= FadeStart)) UpdateGeometry(Now);
}

bool FScalebornSandRenderPatch::Stamp(const AActor* Ground, int32 Kind, const FVector& Position, const FVector& Forward)
{
	if (Kind < 0 || Kind > 1 || !DrawMesh.IsValid() || !Owner.IsValid() || !Floor.IsValid()
		|| Ground != Floor->GetOwner()
		|| FMath::Max(FMath::Abs(Position.X), FMath::Abs(Position.Y)) > HalfWidth - StampMargin
		|| FMath::Abs(SampleFloor(Position.X, Position.Y).Position.Z - Position.Z) > ShoreFloorTolerance) return false;
	const FVector2D Direction = FVector2D(Forward).GetSafeNormal();
	if (Direction.IsNearlyZero()) return false;
	if (Marks.Num() == MaxMarks) Marks.RemoveAt(0, EAllowShrinking::No);
	Marks.Add({ Kind, Position, Direction, Owner->GetWorld()->GetTimeSeconds() });
	++StampCount;
	bDirty = true;
	return true;
}

void FScalebornSandRenderPatch::UpdateGeometry(double Now)
{
	using namespace UE::Geometry;
	const double Started = FPlatformTime::Seconds();
	TArray<double> Depths;
	Depths.SetNumZeroed(TrackPatchVertexCount);
	for (const FStamp& Mark : Marks)
	{
		const double Fade = 1. - FMath::Clamp((Now - Mark.Created - FadeStart) / (FadeEnd - FadeStart), 0., 1.);
		const int32 LowX = FMath::Clamp(FMath::CeilToInt((Mark.Position.X + HalfWidth - StampMargin) / TrackPatchVertexSpacing), 0, TrackPatchVerticesPerSide - 1);
		const int32 HighX = FMath::Clamp(FMath::FloorToInt((Mark.Position.X + HalfWidth + StampMargin) / TrackPatchVertexSpacing), 0, TrackPatchVerticesPerSide - 1);
		const int32 LowY = FMath::Clamp(FMath::CeilToInt((Mark.Position.Y + HalfWidth - StampMargin) / TrackPatchVertexSpacing), 0, TrackPatchVerticesPerSide - 1);
		const int32 HighY = FMath::Clamp(FMath::FloorToInt((Mark.Position.Y + HalfWidth + StampMargin) / TrackPatchVertexSpacing), 0, TrackPatchVerticesPerSide - 1);
		for (int32 Y = LowY; Y <= HighY; ++Y)
		{
			for (int32 X = LowX; X <= HighX; ++X)
			{
				const FVector2D Delta(X * TrackPatchVertexSpacing - HalfWidth - Mark.Position.X, Y * TrackPatchVertexSpacing - HalfWidth - Mark.Position.Y);
				const double Along = FVector2D::DotProduct(Delta, Mark.Direction);
				const double Across = FVector2D::CrossProduct(Mark.Direction, Delta);
				const double Arch = (Mark.Role == 0 ? -1. : 1.) * .65 * FMath::Clamp(Along / 14., -1., 1.);
				const double Inside = FMath::Max(0., 1. - FMath::Square(Along / 14.) - FMath::Square((Across + Arch) / 7.2));
				double& Depth = Depths[Y * TrackPatchVerticesPerSide + X];
				Depth = FMath::Min(MaxDepth, Depth + MaxDepth * Inside * Inside * Fade);
			}
		}
	}
	FDynamicMesh3& Mesh = *DrawMesh->GetMesh();
	double MeasuredDepth = 0., MeasuredClearance = TNumericLimits<double>::Max();
	int32 Changed = 0;
	for (int32 Index = 0; Index < TrackPatchVertexCount; ++Index)
	{
		const FSample Sample = SampleGrid(Index);
		const double Rest = GetRestLift(Sample.Position);
		const double Offset = FMath::Max(EdgeLift, Rest - Depths[Index]);
		Mesh.SetVertex(Index, Sample.Position + FVector(0, 0, Offset));
		const int32 Col = Index % TrackPatchVerticesPerSide, Row = Index / TrackPatchVerticesPerSide;
		const double Right = Depths[Row * TrackPatchVerticesPerSide + FMath::Min(Col + 1, TrackPatchVerticesPerSide - 1)];
		const double Left = Depths[Row * TrackPatchVerticesPerSide + FMath::Max(Col - 1, 0)];
		const double Up = Depths[FMath::Min(Row + 1, TrackPatchVerticesPerSide - 1) * TrackPatchVerticesPerSide + Col];
		const double Down = Depths[FMath::Max(Row - 1, 0) * TrackPatchVerticesPerSide + Col];
		const FVector Normal = (Sample.Normal + FVector((Right - Left) / (2. * TrackPatchVertexSpacing), (Up - Down) / (2. * TrackPatchVertexSpacing), 0.)).GetSafeNormal();
		Mesh.Attributes()->PrimaryNormals()->SetElement(Index, FVector3f(Normal));
		const double MeasuredOffset = Mesh.GetVertex(Index).Z - Sample.Position.Z;
		MeasuredClearance = FMath::Min(MeasuredClearance, MeasuredOffset - ShoreFloorTolerance);
		MeasuredDepth = FMath::Max(MeasuredDepth, Rest - MeasuredOffset);
		Changed += Rest - MeasuredOffset > .001;
	}
	DrawMesh->InvalidateAutoCalculatedTangents();
	DrawMesh->FastNotifyPositionsUpdated(true);
	bDirty = false;
	WriteFixtureEvidence((FPlatformTime::Seconds() - Started) * 1000., MeasuredDepth, MeasuredClearance, Changed);
}

void FScalebornSandRenderPatch::WriteFixtureEvidence(double CycleMilliseconds, float Depth, float Clearance, int32 ChangedVertices)
{
	if (!IsFixture() || (LastReportedStampCount == StampCount && LastReportedLiveCount == Marks.Num())) return;
	LastReportedStampCount = StampCount;
	LastReportedLiveCount = Marks.Num();
	ACharacter& Rider = *Owner.Get();
	const FVector Center(0, 0, 691.51);
	FHitResult Hit;
	const bool bTrace = ScalebornGroundSurface::Trace(*Rider.GetWorld(), Center + FVector(0, 0, 50), Center - FVector(0, 0, 25), &Rider, Hit);
	const auto Evidence = MakeShared<FJsonObject>();
	Evidence->SetNumberField(TEXT("accepted_footprints"), StampCount);
	Evidence->SetNumberField(TEXT("live_footprints"), Marks.Num());
	Evidence->SetNumberField(TEXT("mesh_vertices"), DrawMesh->GetMesh()->VertexCount());
	Evidence->SetNumberField(TEXT("mesh_triangles"), DrawMesh->GetMesh()->TriangleCount());
	Evidence->SetNumberField(TEXT("validated_vertices"), ValidatedVertices);
	Evidence->SetNumberField(TEXT("changed_vertices"), ChangedVertices);
	Evidence->SetNumberField(TEXT("max_measured_depth_cm"), Depth);
	Evidence->SetNumberField(TEXT("min_conservative_clearance_cm"), Clearance);
	Evidence->SetNumberField(TEXT("cpu_update_ms"), CycleMilliseconds);
	Evidence->SetNumberField(TEXT("ground_z_cm"), Hit.ImpactPoint.Z);
	TArray<TSharedPtr<FJsonValue>> Contacts;
	for (const FStamp& Mark : Marks)
	{
		const auto Entry = MakeShared<FJsonObject>();
		Entry->SetStringField(TEXT("role"), Mark.Role == 1 ? TEXT("right") : TEXT("left"));
		Entry->SetNumberField(TEXT("world_time_s"), Mark.Created);
		Entry->SetArrayField(TEXT("position_cm"), { MakeShared<FJsonValueNumber>(Mark.Position.X),
			MakeShared<FJsonValueNumber>(Mark.Position.Y), MakeShared<FJsonValueNumber>(Mark.Position.Z) });
		Contacts.Add(MakeShared<FJsonValueObject>(Entry));
	}
	Evidence->SetArrayField(TEXT("active_contacts"), Contacts);
	Evidence->SetBoolField(TEXT("original_floor_hit"), bTrace && Hit.GetComponent() == Floor.Get());
	Evidence->SetBoolField(TEXT("draw_has_no_collision"), DrawMesh->GetCollisionEnabled() == ECollisionEnabled::NoCollision);
	Evidence->SetBoolField(TEXT("draw_render_state_created"), DrawMesh->IsRenderStateCreated());
	Evidence->SetStringField(TEXT("floor_component"), Floor->GetPathName());
	Evidence->SetStringField(TEXT("material"), DryMaterial->GetPathName());
	FString Json;
	const auto Writer = TJsonWriterFactory<>::Create(&Json);
	FJsonSerializer::Serialize(Evidence, Writer);
	const FString ReportDir = FPaths::ProjectSavedDir() / TEXT("PlanVerification/RenderedTrackPatch");
	IFileManager::Get().MakeDirectory(*ReportDir, true);
	const FString File = FString::Printf(TEXT("mesh_%04d_%02d.json"), StampCount, Marks.Num());
	FFileHelper::SaveStringToFile(Json, *(ReportDir / File));
}

void FScalebornSandRenderPatch::Destroy()
{
	if (AActor* Actor = DrawActor.Get()) Actor->Destroy();
	DrawActor.Reset();
	DrawMesh.Reset();
	Marks.Reset();
}
#endif
