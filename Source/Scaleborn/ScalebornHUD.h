#pragma once

#include "GameFramework/HUD.h"
#include "ScalebornHUD.generated.h"

class AScalebornPlayerController;

UCLASS()
class SCALEBORN_API AScalebornHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;
	void NotifyOathShardReady(int32 ShardIndex);
	void NotifyOathShardClaimed(int32 Count);
	void NotifyExpedition(const FString& Title, const FString& Detail);

private:
	void DrawOathShardNotice(const AScalebornPlayerController& Controller);
	void DrawOathNoticeCard(const FText& Title, const FText& Detail);

	TArray<int32> OathShardNotices;
	int32 OathClaimNoticeCount = 0;
	double OathNoticeExpiresAt = 0.0;
	double ExpeditionNoticeExpiresAt = 0.0;
	FText ExpeditionTitle;
	FText ExpeditionDetail;
};
