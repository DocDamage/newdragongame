#include "ScalebornWorldMap.h"
#include "ScalebornExpedition.h"

#include "Engine/GameViewportClient.h"
#include "Engine/Level.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"
#include "ScalebornFabLocationDoor.h"
#include "ScalebornFabRegions.h"
#include "ScalebornPlayerController.h"
#include "ScalebornRiderInteractable.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/SLeafWidget.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

namespace ScalebornMap
{
	const TCHAR* DataPath = TEXT("/Game/Scaleborn/UI/WorldMap/DA_WorldMap.DA_WorldMap");
	const FName DragonTag(TEXT("ScalebornDragon"));
	// Door interiors stream far from where their doors stand, so their hearths are left off the map.
	const TCHAR* Interiors[] = { TEXT("LV_ScarlettHome"), TEXT("LV_RomanVolcanicTemple"), TEXT("LV_DwarvenCitadel"),
		TEXT("LV_ElvenWinterWatchtower"), TEXT("LV_NortheastHiddenTomb"), TEXT("LV_NortheastCryptForge") };
	constexpr float MinimapSize = 260.f;
	constexpr float FootWidth = 70000.f;      // 700 m across on foot
	constexpr float FlightWidth = 260000.f;   // 2.6 km across while flying
	constexpr float CloseWidth = 45000.f;     // fullscreen map's closest zoom (450 m)
	// The render's open-water colour (stitch_world_map.py), so the sea runs on past the texture's edge.
	const FLinearColor Ocean = FLinearColor::FromSRGBColor(FColor(121, 196, 194));
	const FLinearColor Gold(1.f, 0.80f, 0.36f);
	const FLinearColor Ember(1.f, 0.42f, 0.12f);
	const FLinearColor PlayerColor(1.f, 0.96f, 0.86f);
	const FLinearColor DragonColor(0.62f, 0.30f, 1.f);

	FString Capitalize(FString Text)
	{
		if (Text.StartsWith(TEXT("the "))) Text.RightChopInline(4);
		if (!Text.IsEmpty()) Text[0] = FChar::ToUpper(Text[0]);
		return Text;
	}

	bool InInterior(const AActor& Actor)
	{
		const FString Package = Actor.GetLevel() ? Actor.GetLevel()->GetOutermost()->GetName() : FString();
		for (const TCHAR* Name : Interiors)
			if (Package.Contains(Name)) return true;
		return false;
	}

	FSlateFontInfo Font(int32 Size, bool bBold = true)
	{
		FSlateFontInfo Info = FCoreStyle::GetDefaultFontStyle(bBold ? "Bold" : "Regular", Size);
		Info.OutlineSettings.OutlineSize = FMath::Max(1, Size / 9);
		Info.OutlineSettings.OutlineColor = FLinearColor(0, 0, 0, .85f);
		return Info;
	}
}

using namespace ScalebornMap;

/** Draws a north-up window onto the world render with markers. */
class SScalebornMapView : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SScalebornMapView) {}
		SLATE_ARGUMENT(bool, Minimap)
	SLATE_END_ARGS()

	void Construct(const FArguments& Args)
	{
		bMinimap = Args._Minimap;
		SetClipping(EWidgetClipping::ClipToBounds);
		SetCanTick(false);
	}

	TWeakObjectPtr<UScalebornWorldMapData> Data;
	const TArray<FScalebornMapMarker>* Markers = nullptr;
	FVector2D Center = FVector2D::ZeroVector;
	float Width = FootWidth;
	FVector PlayerAt = FVector::ZeroVector;
	float PlayerYaw = 0.f;
	FVector DragonAt = FVector::ZeroVector;
	float DragonYaw = 0.f;
	bool bShowDragon = false;
	bool bPlayerIsDragon = false;

	/** Widget-local position of a world point, for the given widget size. */
	FVector2D ToLocal(const FVector& World, const FVector2D& Size) const
	{
		const double Scale = Size.X / Width;
		return FVector2D(Size.X * .5 + (World.Y - Center.Y) * Scale, Size.Y * .5 - (World.X - Center.X) * Scale);
	}

	FVector2D ToWorld(const FVector2D& Local, const FVector2D& Size) const
	{
		const double Scale = Size.X / Width;
		return FVector2D(Center.X - (Local.Y - Size.Y * .5) / Scale, Center.Y + (Local.X - Size.X * .5) / Scale);
	}

	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(MinimapSize); }

	virtual int32 OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&, FSlateWindowElementList& Out,
		int32 Layer, const FWidgetStyle&, bool) const override
	{
		const FVector2D Size = Geometry.GetLocalSize();
		const FSlateBrush* White = FCoreStyle::Get().GetBrush("WhiteBrush");
		FSlateDrawElement::MakeBox(Out, Layer, Geometry.ToPaintGeometry(), White, ESlateDrawEffect::None, Ocean);
		const UScalebornWorldMapData* Map = Data.Get();
		if (!Map || !Map->Texture || Size.X <= 1.0)
			return Layer;

		// Texture rectangle in widget space, then clipped to the widget so the UVs stay in range.
		const FVector2D TopLeft = ToLocal(FVector(Map->WorldMax.X, Map->WorldMin.Y, 0), Size);
		const FVector2D BottomRight = ToLocal(FVector(Map->WorldMin.X, Map->WorldMax.Y, 0), Size);
		const FVector2D A(FMath::Max(TopLeft.X, 0.0), FMath::Max(TopLeft.Y, 0.0));
		const FVector2D B(FMath::Min(BottomRight.X, Size.X), FMath::Min(BottomRight.Y, Size.Y));
		if (B.X > A.X && B.Y > A.Y)
		{
			const FVector2D Span = BottomRight - TopLeft;
			Brush.SetResourceObject(Map->Texture);
			Brush.DrawAs = ESlateBrushDrawType::Image;
			Brush.ImageSize = FVector2D(Map->Texture->GetSizeX(), Map->Texture->GetSizeY());
			Brush.SetUVRegion(FBox2f(FVector2f((A - TopLeft) / Span), FVector2f((B - TopLeft) / Span)));
			FSlateDrawElement::MakeBox(Out, Layer + 1, Geometry.ToPaintGeometry(FVector2f(B - A), FSlateLayoutTransform(FVector2f(A))),
				&Brush, ESlateDrawEffect::None, FLinearColor::White);
		}

		const int32 MarkLayer = Layer + 2;
		const double MetresAcross = Width / 100.0;
		if (Markers)
		{
			for (const FScalebornMapMarker& Marker : *Markers)
			{
				const FVector2D At = ToLocal(Marker.Location, Size);
				if (At.X < -200 || At.Y < -60 || At.X > Size.X + 200 || At.Y > Size.Y + 60)
					continue;
				if (Marker.Kind == EScalebornMapMarkerKind::Region)
				{
					// Region names fade out once the view is closer than the region itself.
					if (bMinimap && MetresAcross < 1200.0) continue;
					const int32 FontSize = bMinimap ? 10 : (MetresAcross > 5000.0 ? 15 : 19);
					DrawLabel(Out, MarkLayer + 1, Geometry, Marker.Label.ToUpper(), At, Font(FontSize), FLinearColor(1.f, .95f, .82f), 0.0);
					continue;
				}
				const bool bWaypoint = Marker.Kind == EScalebornMapMarkerKind::Waypoint;
				const bool bCave = Marker.Kind == EScalebornMapMarkerKind::Cave;
				const bool bSettlement = Marker.Kind == EScalebornMapMarkerKind::Settlement;
				const bool bEntrance = Marker.Kind == EScalebornMapMarkerKind::Entrance || bWaypoint || bCave;
				const float Radius = bMinimap ? 4.5f : 6.5f;
				const FLinearColor MarkerColor = bWaypoint ? FLinearColor(.48f, .85f, 1.f)
					: bCave ? FLinearColor(.63f, .82f, 1.f) : Gold;
				if (bEntrance)
					Polygon(Out, MarkLayer, Geometry, At, { {0, -1.45}, {1.1, 0}, {0, 1.45}, {-1.1, 0} }, Radius * 1.25f, 0.f, MarkerColor);
				else if (Marker.Kind == EScalebornMapMarkerKind::Camp)
					Polygon(Out, MarkLayer, Geometry, At, {{-1,.8},{0,-1.25},{1,.8}}, Radius, 0.f, Ember);
				else if (bSettlement)
					Polygon(Out, MarkLayer, Geometry, At, { {-1,.7}, {-1,-.05}, {0,-1.25}, {1,-.05}, {1,.7} }, Radius, 0.f, Gold);
				else
					Polygon(Out, MarkLayer, Geometry, At, Circle(), Radius, 0.f, Ember);
				const bool bLabel = bWaypoint || (bMinimap ? (bEntrance || bSettlement) && MetresAcross < 1500.0
					: MetresAcross < (bEntrance || bSettlement ? 7000.0 : 2500.0));
				if (bLabel)
					DrawLabel(Out, MarkLayer + 1, Geometry, Marker.Label, At + FVector2D(0, Radius + 9.0), Font(bMinimap ? 8 : 11, false),
						bEntrance ? MarkerColor : FLinearColor(1.f, .75f, .55f), 0.0);
			}
		}

		const float Arrow = bMinimap ? 9.f : 11.f;
		if (bShowDragon)
			Polygon(Out, MarkLayer + 2, Geometry, ToLocal(DragonAt, Size), Arrowhead(), Arrow * 1.15f, DragonYaw, DragonColor);
		Polygon(Out, MarkLayer + 3, Geometry, ToLocal(PlayerAt, Size), Arrowhead(), Arrow,
			PlayerYaw, bPlayerIsDragon ? DragonColor : PlayerColor);

		if (bMinimap)
			DrawLabel(Out, MarkLayer + 4, Geometry, TEXT("N"), FVector2D(Size.X * .5, 11.0), Font(11), FLinearColor::White, 0.0);
		else
			DrawScaleBar(Out, MarkLayer + 4, Geometry, Size);
		return MarkLayer + 4;
	}

private:
	bool bMinimap = false;
	mutable FSlateBrush Brush;

	static TArray<FVector2D> Arrowhead() { return { {0, -1.3}, {0.85, 0.95}, {0, 0.45}, {-0.85, 0.95} }; }

	static TArray<FVector2D> Circle()
	{
		TArray<FVector2D> Points;
		for (int32 I = 0; I < 12; ++I)
			Points.Add(FVector2D(FMath::Cos(I * UE_TWO_PI / 12), FMath::Sin(I * UE_TWO_PI / 12)));
		return Points;
	}

	/** Filled polygon (fan from the centre), outlined in black. Yaw 0 points north (up). */
	static void Polygon(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geometry, const FVector2D& At,
		const TArray<FVector2D>& Shape, float Scale, float YawDegrees, const FLinearColor& Color)
	{
		const FSlateBrush* White = FCoreStyle::Get().GetBrush("WhiteBrush");
		const FSlateResourceHandle Handle = FSlateApplication::Get().GetRenderer()->GetResourceHandle(*White);
		const FSlateRenderTransform& Transform = Geometry.GetAccumulatedRenderTransform();
		const double Angle = FMath::DegreesToRadians(YawDegrees);
		const double C = FMath::Cos(Angle), S = FMath::Sin(Angle);
		TArray<FVector2f> Points;
		for (const FVector2D& P : Shape)
			Points.Add(FVector2f(At + FVector2D(P.X * C - P.Y * S, P.X * S + P.Y * C) * Scale));

		const auto Fill = [&](const TArray<FVector2f>& Ring, const FColor& Tint, int32 OnLayer)
		{
			TArray<FSlateVertex> Verts;
			TArray<SlateIndex> Indices;
			FVector2f Mid = FVector2f::ZeroVector;
			for (const FVector2f& P : Ring) Mid += P / Ring.Num();
			Verts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, Mid, FVector2f(.5f, .5f), FVector2f(1, 1), Tint));
			for (const FVector2f& P : Ring)
				Verts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, P, FVector2f(.5f, .5f), FVector2f(1, 1), Tint));
			for (int32 I = 0; I < Ring.Num(); ++I)
			{
				Indices.Add(0);
				Indices.Add(1 + I);
				Indices.Add(1 + (I + 1) % Ring.Num());
			}
			FSlateDrawElement::MakeCustomVerts(Out, OnLayer, Handle, Verts, Indices, nullptr, 0, 0);
		};
		// Black rim: the same shape pushed out from its centre by two pixels.
		FVector2f Mid = FVector2f::ZeroVector;
		for (const FVector2f& P : Points) Mid += P / Points.Num();
		TArray<FVector2f> Rim;
		for (const FVector2f& P : Points) Rim.Add(P + (P - Mid).GetSafeNormal() * 2.f);
		Fill(Rim, FColor(0, 0, 0, 220), Layer);
		Fill(Points, Color.ToFColor(true), Layer + 1);
	}

	static void DrawLabel(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geometry, const FString& Text,
		const FVector2D& Centre, const FSlateFontInfo& FontInfo, const FLinearColor& Color, double)
	{
		const FVector2D Size = FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(Text, FontInfo);
		FSlateDrawElement::MakeText(Out, Layer, Geometry.ToPaintGeometry(FVector2f(Size), FSlateLayoutTransform(FVector2f(Centre - Size * .5))),
			Text, FontInfo, ESlateDrawEffect::None, Color);
	}

	void DrawScaleBar(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geometry, const FVector2D& Size) const
	{
		// Pick a round distance that is about a sixth of the view.
		const double Target = Width / 6.0 / 100.0;
		double Step = 1.0;
		for (const double Candidate : {10.0, 25.0, 50.0, 100.0, 250.0, 500.0, 1000.0, 2000.0, 5000.0})
			if (Candidate <= Target) Step = Candidate;
		const double Pixels = Step * 100.0 * Size.X / Width;
		const FVector2D Start(28.0, Size.Y - 34.0);
		const FSlateBrush* White = FCoreStyle::Get().GetBrush("WhiteBrush");
		FSlateDrawElement::MakeBox(Out, Layer, Geometry.ToPaintGeometry(FVector2f(Pixels + 4, 8), FSlateLayoutTransform(FVector2f(Start - FVector2D(2, 2)))),
			White, ESlateDrawEffect::None, FLinearColor(0, 0, 0, .8f));
		FSlateDrawElement::MakeBox(Out, Layer + 1, Geometry.ToPaintGeometry(FVector2f(Pixels, 4), FSlateLayoutTransform(FVector2f(Start))),
			White, ESlateDrawEffect::None, FLinearColor::White);
		const FString Text = Step >= 1000.0 ? FString::Printf(TEXT("%g km"), Step / 1000.0) : FString::Printf(TEXT("%g m"), Step);
		DrawLabel(Out, Layer + 1, Geometry, Text, Start + FVector2D(Pixels * .5, -12.0), Font(11), FLinearColor::White, 0.0);
	}
};

/** Fullscreen world map: scroll/triggers zoom about the cursor, drag/left stick pans. */
class SScalebornWorldMapScreen : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SScalebornWorldMapScreen) {}
	SLATE_END_ARGS()

	TSharedPtr<SScalebornMapView> View;
	TFunction<void()> OnClose;
	TFunction<void(FVector2D)> OnWaypoint;
	FVector2D Stick = FVector2D::ZeroVector;
	float Zoom = 0.f;   // right trigger zooms in, left zooms out
	float MaxWidth = 1000000.f;

	void Construct(const FArguments&)
	{
		const FSlateBrush* White = FCoreStyle::Get().GetBrush("WhiteBrush");
		ChildSlot
		[
			SNew(SOverlay)
			+ SOverlay::Slot()
			[
				SNew(SBorder).BorderImage(White).BorderBackgroundColor(FLinearColor(0.01f, 0.012f, 0.016f, 0.92f))
			]
			+ SOverlay::Slot().Padding(FMargin(48, 64, 48, 56))
			[
				SNew(SBorder).BorderImage(White).BorderBackgroundColor(FLinearColor(0.55f, 0.47f, 0.32f)).Padding(2)
				[
					SAssignNew(View, SScalebornMapView).Minimap(false)
				]
			]
			+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(FMargin(50, 18, 0, 0))
			[
				SNew(STextBlock).Text(NSLOCTEXT("Scaleborn", "WorldMapTitle", "WORLD MAP")).Font(Font(22))
				.ColorAndOpacity(FLinearColor(1.f, .92f, .74f))
			]
			+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(FMargin(0, 0, 0, 18))
			[
				SNew(STextBlock).Font(Font(12, false)).ColorAndOpacity(FLinearColor(.86f, .86f, .86f))
				.Text(NSLOCTEXT("Scaleborn", "WorldMapHint",
					"Scroll / triggers: zoom     Drag / left stick: pan     Right click / A: waypoint     ; / View: close"))
			]
		];
	}

	virtual bool SupportsKeyboardFocus() const override { return true; }

	void ZoomAbout(float Factor, const FVector2D& LocalCursor)
	{
		const FVector2D Size = View->GetCachedGeometry().GetLocalSize();
		const FVector2D Before = View->ToWorld(LocalCursor, Size);
		View->Width = FMath::Clamp(View->Width * Factor, CloseWidth, MaxWidth);
		const FVector2D After = View->ToWorld(LocalCursor, Size);
		View->Center += Before - After;
		ClampView();
	}

	void ClampView()
	{
		if (const UScalebornWorldMapData* Map = View->Data.Get())
		{
			View->Center.X = FMath::Clamp(View->Center.X, Map->WorldMin.X, Map->WorldMax.X);
			View->Center.Y = FMath::Clamp(View->Center.Y, Map->WorldMin.Y, Map->WorldMax.Y);
		}
	}

	virtual FReply OnMouseWheel(const FGeometry&, const FPointerEvent& Event) override
	{
		const FGeometry& MapGeometry = View->GetCachedGeometry();
		ZoomAbout(FMath::Pow(0.8f, Event.GetWheelDelta()), MapGeometry.AbsoluteToLocal(Event.GetScreenSpacePosition()));
		return FReply::Handled();
	}

	virtual FReply OnMouseButtonDown(const FGeometry&, const FPointerEvent& Event) override
	{
		if (Event.GetEffectingButton() == EKeys::RightMouseButton)
		{
			const FGeometry& MapGeometry = View->GetCachedGeometry();
			const FVector2D Size = MapGeometry.GetLocalSize();
			const FVector2D Local = MapGeometry.AbsoluteToLocal(Event.GetScreenSpacePosition());
			if (OnWaypoint && Size.X > 0.0 && FBox2D(FVector2D::ZeroVector, Size).IsInside(Local))
				OnWaypoint(View->ToWorld(Local, Size));
			return FReply::Handled();
		}
		if (Event.GetEffectingButton() != EKeys::LeftMouseButton) return FReply::Unhandled();
		bDragging = true;
		LastCursor = Event.GetScreenSpacePosition();
		return FReply::Handled().CaptureMouse(SharedThis(this));
	}

	virtual FReply OnMouseButtonUp(const FGeometry&, const FPointerEvent&) override
	{
		bDragging = false;
		return FReply::Handled().ReleaseMouseCapture();
	}

	virtual FReply OnMouseMove(const FGeometry&, const FPointerEvent& Event) override
	{
		if (!bDragging)
			return FReply::Unhandled();
		const FGeometry& MapGeometry = View->GetCachedGeometry();
		const FVector2D Delta = MapGeometry.AbsoluteToLocal(Event.GetScreenSpacePosition()) - MapGeometry.AbsoluteToLocal(LastCursor);
		LastCursor = Event.GetScreenSpacePosition();
		const double Scale = View->Width / FMath::Max(1.0, MapGeometry.GetLocalSize().X);
		View->Center += FVector2D(Delta.Y * Scale, -Delta.X * Scale);
		ClampView();
		return FReply::Handled();
	}

	virtual FReply OnKeyDown(const FGeometry&, const FKeyEvent& Event) override
	{
		const FKey Key = Event.GetKey();
		if (Key == EKeys::Gamepad_FaceButton_Bottom)
		{
			if (OnWaypoint && !Event.IsRepeat()) OnWaypoint(View->Center);
			return FReply::Handled();
		}
		if (Key == EKeys::Semicolon || Key == EKeys::Escape || Key == EKeys::Gamepad_Special_Left || Key == EKeys::Gamepad_FaceButton_Right)
		{
			if (OnClose) OnClose();
			return FReply::Handled();
		}
		return FReply::Handled();
	}

	virtual FReply OnAnalogValueChanged(const FGeometry&, const FAnalogInputEvent& Event) override
	{
		const FKey Key = Event.GetKey();
		const float Value = FMath::Abs(Event.GetAnalogValue()) > .18f ? Event.GetAnalogValue() : 0.f;
		if (Key == EKeys::Gamepad_LeftX) Stick.X = Value;
		else if (Key == EKeys::Gamepad_LeftY) Stick.Y = Value;
		else if (Key == EKeys::Gamepad_RightTriggerAxis) RightTrigger = Value;
		else if (Key == EKeys::Gamepad_LeftTriggerAxis) LeftTrigger = Value;
		else return FReply::Unhandled();
		Zoom = RightTrigger - LeftTrigger;
		return FReply::Handled();
	}

	/** Set on open: fit the whole world once the map has been laid out and knows its size. */
	bool bFitPending = false;

	void FitWorld()
	{
		const UScalebornWorldMapData* Map = View->Data.Get();
		const FVector2D Size = View->GetCachedGeometry().GetLocalSize();
		if (!Map || Size.X < 2.0 || Size.Y < 2.0)
			return;
		const FVector2D Span = Map->WorldMax - Map->WorldMin;
		MaxWidth = FMath::Max(Span.Y, Span.X * Size.X / Size.Y) * 1.02;
		View->Center = (Map->WorldMin + Map->WorldMax) * .5;
		View->Width = MaxWidth;
		bFitPending = false;
	}

	/** Gamepad pan and zoom, in real seconds (the game is paused). */
	void Step(float Seconds)
	{
		if (bFitPending)
			FitWorld();
		if (!Stick.IsNearlyZero())
		{
			View->Center += FVector2D(Stick.Y, Stick.X) * View->Width * 0.6 * Seconds;
			ClampView();
		}
		if (!FMath::IsNearlyZero(Zoom))
			ZoomAbout(FMath::Pow(0.25f, Zoom * Seconds), View->GetCachedGeometry().GetLocalSize() * .5);
	}

private:
	bool bDragging = false;
	FVector2D LastCursor = FVector2D::ZeroVector;
	float LeftTrigger = 0.f;
	float RightTrigger = 0.f;
};

TArray<FScalebornMapMarker> UScalebornWorldMapLibrary::CollectLiveMarkers(const UObject* WorldContext)
{
	TArray<FScalebornMapMarker> Found;
	UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::ReturnNull) : nullptr;
	if (!World)
		return Found;
	for (TActorIterator<AScalebornFabLocationDoor> Door(World); Door; ++Door)
	{
		const FString Prompt = Door->GetUsePrompt();
		const FString Enter(TEXT("E - Enter "));
		if (Prompt.StartsWith(Enter) && !InInterior(**Door))
			Found.Add({ EScalebornMapMarkerKind::Entrance, Capitalize(Prompt.RightChop(Enter.Len())), Door->GetActorLocation() });
	}
	for (TActorIterator<AScalebornRiderInteractable> Hearth(World); Hearth; ++Hearth)
	{
		if (Hearth->IsHearth() && !InInterior(**Hearth))
			Found.Add({ EScalebornMapMarkerKind::Hearth, TEXT("Hearth"), Hearth->GetActorLocation() });
	}
	if (const auto* Controller = Cast<AScalebornPlayerController>(World->GetFirstPlayerController()))
		ScalebornExpedition::AppendMapMarkers(*Controller, Found);
	return Found;
}

static UScalebornWorldMapSubsystem* GetMapSubsystem(const UObject* WorldContext)
{
	UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::ReturnNull) : nullptr;
	return World ? World->GetSubsystem<UScalebornWorldMapSubsystem>() : nullptr;
}

bool UScalebornWorldMapLibrary::IsWorldMapOpen(const UObject* WorldContext)
{
	const UScalebornWorldMapSubsystem* Map = GetMapSubsystem(WorldContext);
	return Map && Map->IsMapOpen();
}

void UScalebornWorldMapLibrary::SetWorldMapOpen(const UObject* WorldContext, bool bOpen)
{
	if (UScalebornWorldMapSubsystem* Map = GetMapSubsystem(WorldContext)) Map->SetMapOpen(bOpen);
}

float UScalebornWorldMapLibrary::GetMinimapViewWidth(const UObject* WorldContext)
{
	const UScalebornWorldMapSubsystem* Map = GetMapSubsystem(WorldContext);
	return Map ? Map->GetMinimapWidth() : 0.f;
}

void UScalebornWorldMapLibrary::GetWorldMapView(const UObject* WorldContext, FVector2D& Center, float& Width)
{
	Center = FVector2D::ZeroVector;
	Width = 0.f;
	if (const UScalebornWorldMapSubsystem* Map = GetMapSubsystem(WorldContext)) Map->GetMapView(Center, Width);
}

void UScalebornWorldMapLibrary::SetWorldMapView(const UObject* WorldContext, FVector2D Center, float Width)
{
	if (UScalebornWorldMapSubsystem* Map = GetMapSubsystem(WorldContext)) Map->SetMapView(Center, Width);
}

void UScalebornWorldMapLibrary::SetMapWidgetsHidden(const UObject* WorldContext, bool bHidden)
{
	if (UScalebornWorldMapSubsystem* Map = GetMapSubsystem(WorldContext)) Map->SetHidden(bHidden);
}

bool UScalebornWorldMapLibrary::SetMapWaypoint(const UObject* WorldContext, FVector2D Point)
{
	auto* Map = GetMapSubsystem(WorldContext);
	return Map && Map->SetWaypoint(Point);
}

void UScalebornWorldMapLibrary::ClearMapWaypoint(const UObject* WorldContext)
{
	if (auto* Map = GetMapSubsystem(WorldContext)) Map->ClearWaypoint();
}

bool UScalebornWorldMapSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	const UWorld* World = Cast<UWorld>(Outer);
	return Super::ShouldCreateSubsystem(Outer) && World && World->IsGameWorld() && World->GetNetMode() != NM_DedicatedServer;
}

void UScalebornWorldMapSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	Data = LoadObject<UScalebornWorldMapData>(nullptr, DataPath, nullptr, LOAD_NoWarn | LOAD_Quiet);
}

ETickableTickType UScalebornWorldMapSubsystem::GetTickableTickType() const
{
	return IsTemplate() ? ETickableTickType::Never : ETickableTickType::Always;
}

TStatId UScalebornWorldMapSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UScalebornWorldMapSubsystem, STATGROUP_Tickables);
}

APlayerController* UScalebornWorldMapSubsystem::GetPlayer() const
{
	return GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
}

void UScalebornWorldMapSubsystem::Deinitialize()
{
	if (bAddedWidgets)
	{
		if (UGameViewportClient* Viewport = GetWorld() ? GetWorld()->GetGameViewport() : nullptr)
		{
			Viewport->RemoveViewportWidgetContent(MinimapFrame.ToSharedRef());
			Viewport->RemoveViewportWidgetContent(MapScreen.ToSharedRef());
		}
	}
	Minimap.Reset();
	MinimapFrame.Reset();
	MapScreen.Reset();
	bAddedWidgets = false;
	Super::Deinitialize();
}

void UScalebornWorldMapSubsystem::SetHidden(bool bInHidden)
{
	bHidden = bInHidden;
	if (MinimapFrame) MinimapFrame->SetVisibility(bHidden || bMapOpen ? EVisibility::Collapsed : EVisibility::HitTestInvisible);
	if (MapScreen) MapScreen->SetVisibility(bMapOpen && !bHidden ? EVisibility::Visible : EVisibility::Collapsed);
	if (auto* PC = Cast<AScalebornPlayerController>(GetPlayer())) PC->SetCompassVisible(!bHidden && !bMapOpen);
}

void UScalebornWorldMapSubsystem::GetMapView(FVector2D& Center, float& Width) const
{
	if (MapScreen && MapScreen->View)
	{
		Center = MapScreen->View->Center;
		Width = MapScreen->View->Width;
	}
}

void UScalebornWorldMapSubsystem::SetMapView(FVector2D Center, float Width)
{
	if (MapScreen && MapScreen->View)
	{
		MapScreen->View->Center = Center;
		MapScreen->View->Width = FMath::Clamp(Width, CloseWidth, MapScreen->MaxWidth);
		MapScreen->ClampView();
	}
}

void UScalebornWorldMapSubsystem::SetMapOpen(bool bOpen)
{
	APlayerController* PC = GetPlayer();
	if (!bAddedWidgets || !PC || bOpen == bMapOpen)
		return;
	bMapOpen = bOpen;
	if (bOpen)
	{
		// Open on the whole world. The screen has no size until it is laid out, so the exact fit happens
		// on its first ticked frame; this is a placeholder for the frame before.
		const FVector2D Span = Data->WorldMax - Data->WorldMin;
		MapScreen->MaxWidth = FMath::Max(Span.X, Span.Y) * 4.0;
		MapScreen->View->Center = (Data->WorldMin + Data->WorldMax) * .5;
		MapScreen->View->Width = MapScreen->MaxWidth;
		MapScreen->bFitPending = true;
		bWasPaused = PC->IsPaused();
		if (!bWasPaused) PC->SetPause(true);
		// The game HUD (stats, key help, prompts) draws over viewport widgets; hide it behind the map.
		if (AHUD* Hud = PC->GetHUD())
		{
			bHudWasShown = Hud->bShowHUD;
			Hud->bShowHUD = false;
		}
		FInputModeGameAndUI Mode;
		Mode.SetWidgetToFocus(MapScreen);
		Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		Mode.SetHideCursorDuringCapture(false);
		PC->SetInputMode(Mode);
		PC->SetShowMouseCursor(true);
	}
	else
	{
		MapScreen->Stick = FVector2D::ZeroVector;
		MapScreen->Zoom = 0.f;
		if (!bWasPaused) PC->SetPause(false);
		if (AHUD* Hud = PC->GetHUD()) Hud->bShowHUD = bHudWasShown;
		PC->SetInputMode(FInputModeGameOnly());
		PC->SetShowMouseCursor(false);
	}
	SetHidden(bHidden);
}

void UScalebornWorldMapSubsystem::UpdateMarkers()
{
	Markers = Data->Markers;
	if (Waypoint.IsSet()) Markers.Add({EScalebornMapMarkerKind::Waypoint, TEXT("Waypoint"), Waypoint.GetValue()});
	for (const FScalebornMapMarker& Live : UScalebornWorldMapLibrary::CollectLiveMarkers(this))
	{
		const bool bKnown = Markers.ContainsByPredicate([&](const FScalebornMapMarker& Baked)
		{
			return Baked.Kind == Live.Kind && (Live.Kind == EScalebornMapMarkerKind::Settlement || Live.Kind == EScalebornMapMarkerKind::Cave
				? Baked.Label == Live.Label : FVector::DistSquared2D(Baked.Location, Live.Location) < FMath::Square(3000.0));
		});
		if (!bKnown) Markers.Add(Live);
	}
}

void UScalebornWorldMapSubsystem::ToggleWaypoint(FVector2D Point)
{
	if (Waypoint && FVector2D::DistSquared(Point, FVector2D(Waypoint.GetValue())) < FMath::Square(3000.0)) ClearWaypoint();
	else SetWaypoint(Point);
}

bool UScalebornWorldMapSubsystem::SetWaypoint(FVector2D Point)
{
	auto* PC = Cast<AScalebornPlayerController>(GetPlayer());
	if (!PC || !Data || !FBox2D(Data->WorldMin, Data->WorldMax).IsInside(Point)) return false;
	FVector Location(Point.X, Point.Y, PC->GetPawn() ? PC->GetPawn()->GetActorLocation().Z : 0.0);
	FHitResult Ground;
	if (GetWorld()->LineTraceSingleByObjectType(Ground, Location + FVector(0, 0, 150000), Location - FVector(0, 0, 100000),
		FCollisionObjectQueryParams(ECC_WorldStatic))) Location.Z = Ground.ImpactPoint.Z + 140.0;
	Waypoint = Location;
	PC->SetNavigationWaypoint(Waypoint);
	UpdateMarkers();
	return true;
}

void UScalebornWorldMapSubsystem::ClearWaypoint()
{
	if (!Waypoint) return;
	Waypoint.Reset();
	if (auto* PC = Cast<AScalebornPlayerController>(GetPlayer())) PC->SetNavigationWaypoint(Waypoint);
	if (Data) UpdateMarkers();
}

void UScalebornWorldMapSubsystem::UpdateTracked()
{
	APlayerController* PC = GetPlayer();
	APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	if (!Pawn)
		return;
	AActor* Dragon = nullptr;
	for (TActorIterator<ACharacter> It(GetWorld()); It; ++It)
	{
		if (It->ActorHasTag(DragonTag))
		{
			Dragon = *It;
			break;
		}
	}
	const bool bIsDragon = Pawn == Dragon;
	const bool bRiding = bIsDragon || (Dragon && Pawn->IsAttachedTo(Dragon));
	const ACharacter* Mover = Cast<ACharacter>(bRiding && Dragon ? Dragon : Pawn);
	const bool bFlying = Mover && Mover->GetCharacterMovement() && Mover->GetCharacterMovement()->IsFlying();
	const float Target = bFlying ? FlightWidth : FootWidth;
	MinimapWidth = FMath::FInterpTo(MinimapWidth, Target, GetWorld()->GetDeltaSeconds() > 0 ? GetWorld()->GetDeltaSeconds() : 1.f / 60.f, 2.5f);

	const FVector At = bRiding && Dragon ? Dragon->GetActorLocation() : Pawn->GetActorLocation();
	const float Yaw = (bRiding && Dragon ? Dragon : Pawn)->GetActorRotation().Yaw;
	for (SScalebornMapView* View : { Minimap.Get(), MapScreen->View.Get() })
	{
		View->PlayerAt = At;
		View->PlayerYaw = Yaw;
		View->bPlayerIsDragon = bRiding;
		View->bShowDragon = Dragon && !bRiding;
		if (Dragon)
		{
			View->DragonAt = Dragon->GetActorLocation();
			View->DragonYaw = Dragon->GetActorRotation().Yaw;
		}
	}
	Minimap->Center = FVector2D(At.X, At.Y);
	Minimap->Width = MinimapWidth;
}

void UScalebornWorldMapSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	UWorld* World = GetWorld();
	if (!World || !Data || !Data->Texture)
		return;
	APlayerController* PC = GetPlayer();
	UGameViewportClient* Viewport = World->GetGameViewport();
	if (!bAddedWidgets)
	{
		// Only the streamed Pirate Beach world matches the render.
		if (!PC || !Viewport || !TActorIterator<AScalebornFabRegions>(World))
			return;
		SAssignNew(Minimap, SScalebornMapView).Minimap(true);
		Minimap->Data = Data;
		Minimap->Markers = &Markers;
		const FSlateBrush* White = FCoreStyle::Get().GetBrush("WhiteBrush");
		MinimapFrame = SNew(SBox).HAlign(HAlign_Right).VAlign(VAlign_Top).Padding(FMargin(0, 22, 22, 0))
		[
			SNew(SBorder).BorderImage(White).BorderBackgroundColor(FLinearColor(0.55f, 0.47f, 0.32f, .95f)).Padding(2)
			[
				SNew(SBox).WidthOverride(MinimapSize).HeightOverride(MinimapSize)
				[
					Minimap.ToSharedRef()
				]
			]
		];
		SAssignNew(MapScreen, SScalebornWorldMapScreen);
		MapScreen->View->Data = Data;
		MapScreen->View->Markers = &Markers;
		MapScreen->OnClose = [this] { SetMapOpen(false); };
		MapScreen->OnWaypoint = [this](FVector2D Point) { ToggleWaypoint(Point); };
		Viewport->AddViewportWidgetContent(MinimapFrame.ToSharedRef(), 5);
		Viewport->AddViewportWidgetContent(MapScreen.ToSharedRef(), 50);
		bAddedWidgets = true;
		SetHidden(bHidden);
		UpdateMarkers();
	}
	if (!PC)
		return;

	const double Now = FPlatformTime::Seconds();
	if (Now >= NextMarkerScan)
	{
		NextMarkerScan = Now + 1.0;
		UpdateMarkers();
	}
	UpdateTracked();

	if (PC->WasInputKeyJustPressed(EKeys::Semicolon) || PC->WasInputKeyJustPressed(EKeys::Gamepad_Special_Left))
		SetMapOpen(!bMapOpen);
	if (bMapOpen)
		MapScreen->Step(FMath::Min(FApp::GetDeltaTime(), 0.1));
}
