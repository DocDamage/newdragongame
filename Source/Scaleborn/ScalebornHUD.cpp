#include "ScalebornHUD.h"

#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "ScalebornFabGameplay.h"
#include "ScalebornOathShard.h"
#include "ScalebornPlayerController.h"
#include "ScalebornWorldBoss.h"

void AScalebornHUD::DrawHUD()
{
	Super::DrawHUD();
	const AScalebornPlayerController* Controller = Cast<AScalebornPlayerController>(GetOwningPlayerController());
	if (!Canvas || !Controller)
	{
		return;
	}
	Controller->GetFabGameplay()->DrawStats(*this);
	if (GetWorld()->GetTimeSeconds() < ExpeditionNoticeExpiresAt)
		DrawOathNoticeCard(ExpeditionTitle, ExpeditionDetail);
	else DrawOathShardNotice(*Controller);
	if (const APawn* Pawn = Controller->GetPawn())
	{
		const AScalebornWorldBoss* ActiveBoss = nullptr;
		double Closest = TNumericLimits<double>::Max();
		for (TActorIterator<AScalebornWorldBoss> Boss(GetWorld()); Boss; ++Boss)
		{
			const double Distance = FVector::DistSquared(Boss->GetActorLocation(), Pawn->GetActorLocation());
			if (Boss->IsEngaged() && Distance < Closest)
			{
				ActiveBoss = *Boss;
				Closest = Distance;
			}
		}
		if (ActiveBoss)
		{
			const float Width = FMath::Clamp(Canvas->SizeX * .34f, 176.f, 590.f);
			const float X = (Canvas->SizeX - Width) * .5f;
			const float Y = Canvas->SizeY * .072f;
			const float Fraction = ActiveBoss->GetHealth() / ActiveBoss->GetMaximumHealth();
			DrawRect(FLinearColor(.022f, .019f, .024f, .90f), X - 2.f, Y - 2.f, Width + 4.f, 12.f);
			DrawRect(FLinearColor(.46f, .043f, .055f), X, Y, Width * Fraction, 8.f);
			const FString Name = ActiveBoss->GetBossName();
			const FString Attack = ActiveBoss->GetAttackName();
			float TextWidth, TextHeight;
			GetTextSize(Name, TextWidth, TextHeight);
			DrawText(Name, FLinearColor::White, (Canvas->SizeX - TextWidth) * .5f, Y - TextHeight - 6.f);
			if (!Attack.IsEmpty())
			{
				GetTextSize(Attack, TextWidth, TextHeight);
				DrawText(Attack, FLinearColor(1.f, .75f, .45f), (Canvas->SizeX - TextWidth) * .5f, Y + 13.f);
			}
			const FString Line = ActiveBoss->GetEncounterLine().ToString();
			if (!Line.IsEmpty())
			{
				GetTextSize(Line, TextWidth, TextHeight);
				const float LineX = (Canvas->SizeX - TextWidth) * .5f;
				const float LineY = Y + 29.f;
				DrawRect(FLinearColor(.022f, .019f, .024f, .86f), LineX - 10.f, LineY - 4.f, TextWidth + 20.f, TextHeight + 8.f);
				DrawText(Line, FLinearColor::White, LineX, LineY);
			}
		}
	}
	if (const FString Selection = Controller->GetWeaponPackPrompt(); !Selection.IsEmpty())
	{
		float Width, Height;
		GetTextSize(Selection, Width, Height);
		constexpr float Margin = 20.f;
		const float X = FMath::Max(Margin, Canvas->SizeX - Width - Margin * 2.f);
		const float Y = Canvas->SizeY * 0.88f;
		DrawRect(FLinearColor(0.025f, 0.03f, 0.04f, 0.8f), X - 10.f, Y - 6.f, Width + 20.f, Height + 12.f);
		DrawText(Selection, FLinearColor::White, X, Y);
	}
	FString Prompt = Controller->GetTraversalPrompt();
	if (Prompt.IsEmpty())
	{
		Prompt = Controller->GetAerialPrompt();
	}
	if (!Prompt.IsEmpty())
	{
		float Width, Height;
		GetTextSize(Prompt, Width, Height);
		DrawText(Prompt, FLinearColor::White, (Canvas->SizeX - Width) * 0.5f, Canvas->SizeY * 0.82f - Height);
	}
	if (!Controller->ShouldShowRiderReticle())
	{
		return;
	}
	const float X = Canvas->SizeX * 0.5f;
	const float Y = Canvas->SizeY * 0.5f;
	const FLinearColor Color(1.f, 0.97f, 0.87f);
	DrawLine(X - 9.f, Y, X - 3.f, Y, Color, 2.f);
	DrawLine(X + 3.f, Y, X + 9.f, Y, Color, 2.f);
	DrawLine(X, Y - 9.f, X, Y - 3.f, Color, 2.f);
	DrawLine(X, Y + 3.f, X, Y + 9.f, Color, 2.f);
}

void AScalebornHUD::NotifyOathShardReady(int32 ShardIndex)
{
	OathShardNotices.AddUnique(ShardIndex);
}

void AScalebornHUD::NotifyOathShardClaimed(int32 Count)
{
	OathClaimNoticeCount = Count;
	OathNoticeExpiresAt = 0.0;
}

void AScalebornHUD::NotifyExpedition(const FString& Title, const FString& Detail)
{
	ExpeditionTitle = FText::FromString(Title);
	ExpeditionDetail = FText::FromString(Detail);
	ExpeditionNoticeExpiresAt = GetWorld()->GetTimeSeconds() + 7.5;
}

void AScalebornHUD::DrawOathShardNotice(const AScalebornPlayerController& Controller)
{
	const double Now = GetWorld()->GetTimeSeconds();
	if (OathClaimNoticeCount > 0)
	{
		if (OathClaimNoticeCount == Controller.GetOathShardCount() && (OathNoticeExpiresAt == 0.0 || Now < OathNoticeExpiresAt))
		{
			if (OathNoticeExpiresAt == 0.0) OathNoticeExpiresAt = Now + 7.0;
			const bool bRestored = OathClaimNoticeCount == ScalebornOath::ShardCount;
			const FText Title = bRestored ? NSLOCTEXT("ScalebornOath", "RestoredNotice", "Shattered Oath restored")
				: NSLOCTEXT("ScalebornOath", "ShardClaimedNotice", "Shattered Oath shard claimed");
			const FText Format = bRestored ? NSLOCTEXT("ScalebornOath", "RestoredDetail", "{0} / {1} shards claimed. Equip it from the weapon wheel.")
				: NSLOCTEXT("ScalebornOath", "ShardClaimedDetail", "{0} / {1} shards claimed");
			DrawOathNoticeCard(Title, FText::Format(Format, OathClaimNoticeCount, ScalebornOath::ShardCount));
			return;
		}
		OathClaimNoticeCount = 0;
		OathNoticeExpiresAt = 0.0;
	}

	const auto Tasks = ScalebornOath::Tasks();
	while (!OathShardNotices.IsEmpty())
	{
		const int32 Index = OathShardNotices[0];
		const bool bExpired = OathNoticeExpiresAt > 0.0 && Now >= OathNoticeExpiresAt;
		if (!bExpired && Tasks.IsValidIndex(Index) && !Controller.HasOathShard(Index)
			&& Controller.IsOathBossDefeated(Tasks[Index].Gate)) break;
		OathShardNotices.RemoveAt(0);
		OathNoticeExpiresAt = 0.0;
	}
	if (OathShardNotices.IsEmpty()) return;
	if (OathNoticeExpiresAt == 0.0) OathNoticeExpiresAt = Now + 7.0;
	DrawOathNoticeCard(NSLOCTEXT("ScalebornOath", "ShardReadyNotice", "Shattered Oath shard ready to claim"),
		Tasks[OathShardNotices[0]].Clue);
}

void AScalebornHUD::DrawOathNoticeCard(const FText& Title, const FText& Detail)
{
	constexpr float Padding = 12.f;
	constexpr float LineGap = 3.f;
	const float MaxWidth = FMath::Min(430.f, Canvas->SizeX * .48f);
	UFont* Font = GEngine->GetMediumFont();
	FTextSizingParameters TextSize(0.f, 0.f, MaxWidth - 2.f * Padding, 0.f, Font);
	TArray<FWrappedStringElement> TitleLines;
	TArray<FWrappedStringElement> DetailLines;
	Canvas->WrapString(TextSize, 0.f, Title.ToString(), TitleLines);
	Canvas->WrapString(TextSize, 0.f, Detail.ToString(), DetailLines);
	float Width = 0.f;
	float Height = LineGap;
	for (const TArray<FWrappedStringElement>* Lines : {&TitleLines, &DetailLines})
	{
		for (const auto& Line : *Lines)
		{
			Width = FMath::Max(Width, static_cast<float>(Line.LineExtent.X));
			Height += Line.LineExtent.Y;
		}
	}

	const float X = FMath::Min(34.f, Canvas->SizeX * .035f);
	const float Y = Canvas->SizeY * .93f - Height - 2.f * Padding;
	const FLinearColor Gold(.96f, .77f, .43f);
	DrawRect(FLinearColor(.025f, .036f, .05f, .93f), X, Y, Width + 2.f * Padding, Height + 2.f * Padding);
	DrawRect(Gold, X, Y, 2.f, Height + 2.f * Padding);
	float TextY = Y + Padding;
	for (const auto& Line : TitleLines)
	{
		DrawText(Line.Value, Gold, X + Padding, TextY, Font);
		TextY += Line.LineExtent.Y;
	}
	TextY += LineGap;
	for (const auto& Line : DetailLines)
	{
		DrawText(Line.Value, FLinearColor(.96f, .94f, .89f), X + Padding, TextY, Font);
		TextY += Line.LineExtent.Y;
	}
}
