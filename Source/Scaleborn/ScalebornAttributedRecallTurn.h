#pragma once
#if UE_BUILD_DEVELOPMENT && PLATFORM_WINDOWS && !WITH_EDITOR
// Additive turn observer. The owning route fixture must provide a grounded W/E-opened panel,
// exact saved prior record, stable resident identity and bounded asynchronous ticking.
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Components/TextBlock.h"
#include "Dom/JsonObject.h"
#include "ScalebornPlayerController.h"
#include "ScalebornResidentDialogue.h"
#include "ScalebornResidentMemory.h"
#include "ScalebornResidentStateObserver.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/MemoryWriter.h"
#include "Misc/SecureHash.h"
#include "UObject/Class.h"

struct FScalebornAttributedRecallTurn
{
    enum class EResult : uint8 { Pending, Passed, Failed };
    TWeakObjectPtr<UScalebornResidentDialogue> Panel;
    TWeakObjectPtr<UScalebornResidentMemory> Memory;
    TWeakObjectPtr<AScalebornPlayerController> Player;
    FCometforgeMemorySnapshot Before;
    TSharedPtr<FJsonObject> DomainBefore;
    FString Identity, PriorId, PriorUtterance, Question, Failure, NewPlayerId, NewNpcId;
    uint64 Dispatch = 0, Generated = 0, Attributed = 0;
    double Started = 0.;
    bool bGenerated = false;
    static FString SnapshotSha1(FCometforgeMemorySnapshot Snapshot)
    {
        TArray<uint8> Bytes; FMemoryWriter Writer(Bytes, true);
        FCometforgeMemorySnapshot::StaticStruct()->SerializeItem(Writer, &Snapshot, nullptr);
        Writer.Close();
        return FSHA1::HashBuffer(Bytes.GetData(), Bytes.Num()).ToString();
    }
    static TSharedRef<FJsonObject> SnapshotJson(const FCometforgeMemorySnapshot& Snapshot)
    {
        auto Root=MakeShared<FJsonObject>(); Root->SetNumberField(TEXT("data_version"),Snapshot.DataVersion);
        auto Npcs=MakeShared<FJsonObject>();
        TArray<FString> Keys; Snapshot.Npcs.GetKeys(Keys); Keys.Sort();
        for (const FString& Key : Keys)
        {
            const auto& Data=Snapshot.Npcs.FindChecked(Key); auto Obj=MakeShared<FJsonObject>();
            TArray<TSharedPtr<FJsonValue>> Records;
            for (const auto& R : Data.Records)
            {
                auto J=MakeShared<FJsonObject>();
                J->SetStringField(TEXT("id"),R.Id); J->SetNumberField(TEXT("timestamp"),R.Ts);
                J->SetNumberField(TEXT("tier"),R.Tier); J->SetStringField(TEXT("content"),R.Content);
                J->SetNumberField(TEXT("salience"),R.Salience); J->SetNumberField(TEXT("decay_rate"),R.DecayRate);
                J->SetNumberField(TEXT("access_count"),R.AccessCount); J->SetNumberField(TEXT("last_accessed"),R.LastAccessed);
                J->SetNumberField(TEXT("consolidation_level"),R.ConsolidationLevel);
                TArray<TSharedPtr<FJsonValue>> Tags,Vector;
                for (const auto& Tag : R.Tags) Tags.Add(MakeShared<FJsonValueString>(Tag));
                for (float Value : R.Vector) Vector.Add(MakeShared<FJsonValueNumber>(Value));
                J->SetArrayField(TEXT("tags"),Tags); J->SetArrayField(TEXT("vector"),Vector);
                Records.Add(MakeShared<FJsonValueObject>(J));
            }
            TArray<TSharedPtr<FJsonValue>> Flags;
            for (const auto& Flag : Data.StoryFlags) Flags.Add(MakeShared<FJsonValueString>(Flag));
            Obj->SetArrayField(TEXT("records"),Records); Obj->SetArrayField(TEXT("story_flags"),Flags);
            Npcs->SetObjectField(Key,Obj);
        }
        Root->SetObjectField(TEXT("npcs"),Npcs); return Root;
    }
    static FString JsonText(const TSharedPtr<FJsonObject>& Object)
    {
        FString Text;
        if (Object.IsValid()) FJsonSerializer::Serialize(Object.ToSharedRef(),TJsonWriterFactory<>::Create(&Text));
        return Text;
    }

    bool Begin(UScalebornResidentDialogue& D, UScalebornResidentMemory& M,
               AScalebornPlayerController& P, const FString& ResidentId,
               const FString& InPriorId, const FString& Utterance, bool InGenerated)
    {
        if (!D.IsInViewport() || D.NpcId != ResidentId || M.IsReplyPending() || !M.HasCampaign(1))
            { Failure = TEXT("panel_identity_or_campaign"); return false; }
        Panel=&D; Memory=&M; Player=&P; Identity=ResidentId; PriorId=InPriorId;
        PriorUtterance=Utterance; bGenerated=InGenerated;
        Before=M.CaptureCheckpoint();
        const FCometNpcMemoryData* Npc=Before.Npcs.Find(Identity);
        if (!Npc || !Npc->Records.ContainsByPredicate([&](const FCometMemoryRecordData& R) {
            return R.Id==PriorId && R.Tier==1 && R.Tags.Contains(TEXT("role:player")) &&
                   R.Content==TEXT("Scarlett: ")+PriorUtterance; }))
            { Failure=TEXT("prior_player_record_missing"); return false; }
        DomainBefore=FScalebornResidentStateObserver::Capture(P,M);
        if (!DomainBefore.IsValid()) { Failure=TEXT("domain_before_missing"); return false; }
        Dispatch=M.GetRecallProbeDispatchCount(); Generated=M.GetRecallProbeGeneratedCallbackCount();
        Attributed=M.GetRecallProbeAttributedCount();
        Question=bGenerated ? TEXT("What music do you enjoy after a long day?")
                            : TEXT("What did I ask you to remember?");
        Started=FPlatformTime::Seconds();
        D.SubmitResidentLine(Question);
        if (M.IsReplyPending()!=bGenerated)
            { Failure=TEXT("unexpected_pending_state"); return false; }
        return true;
    }

    EResult Poll(TSharedPtr<FJsonObject>& Out)
    {
        auto* D=Panel.Get(); auto* M=Memory.Get(); auto* P=Player.Get();
        if (!D || !M || !P || !D->IsInViewport()) { Failure=TEXT("panel_or_owner_lost"); return EResult::Failed; }
        if (FPlatformTime::Seconds()-Started > 120.) { Failure=TEXT("turn_timeout"); return EResult::Failed; }
        if (M->IsReplyPending()) return EResult::Pending;
        const auto After=M->CaptureCheckpoint();
        const auto DomainAfter=FScalebornResidentStateObserver::Capture(*P,*M);
        if (!DomainAfter.IsValid()) { Failure=TEXT("domain_after_missing"); return EResult::Failed; }
        auto* Text=Cast<UTextBlock>(D->GetWidgetFromName(TEXT("NpcReply")));
        const FString Transcript=Text ? Text->GetText().ToString() : FString();
        const FString Marker=TEXT("Scarlett: ")+Question+TEXT("\n")+D->NpcName+TEXT(": ");
        const int32 At=Transcript.Find(Marker,ESearchCase::CaseSensitive,ESearchDir::FromEnd);
        if (At==INDEX_NONE) { Failure=TEXT("transcript_missing"); return EResult::Failed; }
        const FString Reply=Transcript.Mid(At+Marker.Len()).TrimStartAndEnd();
        const uint64 DispatchAfter=M->GetRecallProbeDispatchCount();
        const uint64 GeneratedAfter=M->GetRecallProbeGeneratedCallbackCount();
        const uint64 AttributedAfter=M->GetRecallProbeAttributedCount();
        if (!bGenerated)
        {
            if (DispatchAfter!=Dispatch || GeneratedAfter!=Generated || AttributedAfter!=Attributed+1 ||
                Reply != TEXT("Earlier, you said: \"")+PriorUtterance+TEXT("\"") ||
                !FCometforgeMemorySnapshot::StaticStruct()->CompareScriptStruct(&Before,&After,0))
                { Failure=TEXT("attributed_response_or_checkpoint_mismatch"); return EResult::Failed; }
        }
        else
        {
            if (DispatchAfter!=Dispatch+1 || GeneratedAfter!=Generated+1 || AttributedAfter!=Attributed || Reply.IsEmpty())
                { Failure=TEXT("generated_dispatch_or_reply_mismatch"); return EResult::Failed; }
            if (Before.DataVersion!=After.DataVersion || Before.Npcs.Num()!=After.Npcs.Num())
                { Failure=TEXT("generated_snapshot_identity_changed"); return EResult::Failed; }
            for (const auto& Pair : Before.Npcs)
            {
                const auto* New=After.Npcs.Find(Pair.Key);
                if (!New) { Failure=TEXT("generated_missing_identity"); return EResult::Failed; }
                if (Pair.Key!=Identity)
                {
                    if (!FCometNpcMemoryData::StaticStruct()->CompareScriptStruct(&Pair.Value,New,0))
                        { Failure=TEXT("generated_other_identity_changed"); return EResult::Failed; }
                    continue;
                }
                if (New->StoryFlags!=Pair.Value.StoryFlags || New->Records.Num()!=Pair.Value.Records.Num()+2)
                    { Failure=TEXT("generated_record_count_or_flags"); return EResult::Failed; }
                TSet<FString> OldIds;
                for (const auto& R : Pair.Value.Records)
                {
                    if (R.Id.IsEmpty() || OldIds.Contains(R.Id)) { Failure=TEXT("generated_duplicate_old_id"); return EResult::Failed; }
                    OldIds.Add(R.Id);
                    const auto* Found=New->Records.FindByPredicate([&](const FCometMemoryRecordData& V){return V.Id==R.Id;});
                    if (!Found) { Failure=TEXT("generated_old_record_missing:")+R.Id; return EResult::Failed; }
                    FCometMemoryRecordData Normalized=*Found;
                    const bool bUnchanged=R.AccessCount==Found->AccessCount && R.LastAccessed==Found->LastAccessed;
                    const bool bRetrieved=R.AccessCount<MAX_int32 && Found->AccessCount==R.AccessCount+1 &&
                        FMath::IsFinite(R.LastAccessed) && FMath::IsFinite(Found->LastAccessed) && Found->LastAccessed>=R.LastAccessed;
                    Normalized.AccessCount=R.AccessCount; Normalized.LastAccessed=R.LastAccessed;
                    if (!(bUnchanged || bRetrieved) || !FCometMemoryRecordData::StaticStruct()->CompareScriptStruct(&R,&Normalized,0))
                    {
                        Failure=FString::Printf(TEXT("generated_old_record_changed:%s:access=%d->%d:last=%.17g->%.17g:other_fields_equal=%d"),
                            *R.Id,R.AccessCount,Found->AccessCount,R.LastAccessed,Found->LastAccessed,
                            FCometMemoryRecordData::StaticStruct()->CompareScriptStruct(&R,&Normalized,0));
                        return EResult::Failed;
                    }
                }
                int32 PlayerNew=0,NpcNew=0; TSet<FString> NewIds;
                for (const auto& R : New->Records) if (!OldIds.Contains(R.Id))
                {
                    if (R.Id.IsEmpty() || NewIds.Contains(R.Id)) { Failure=TEXT("generated_duplicate_new_id"); return EResult::Failed; }
                    NewIds.Add(R.Id);
                    if (R.Tier==1 && R.Tags.Contains(TEXT("role:player")) && R.Content==TEXT("Scarlett: ")+Question)
                    { ++PlayerNew; NewPlayerId=R.Id; }
                    if (R.Tier==1 && R.Tags.Contains(TEXT("role:npc")) && R.Content==Identity+TEXT(": ")+Reply)
                    { ++NpcNew; NewNpcId=R.Id; }
                }
                if (NewIds.Num()!=2 || PlayerNew!=1 || NpcNew!=1)
                    { Failure=TEXT("generated_new_record_identity"); return EResult::Failed; }
            }
        }
        if (JsonText(DomainBefore)!=JsonText(DomainAfter))
            { Failure=TEXT("player_domain_changed"); return EResult::Failed; }
        Out=MakeShared<FJsonObject>();
        Out->SetStringField(TEXT("identity"),Identity); Out->SetStringField(TEXT("question"),Question);
        Out->SetStringField(TEXT("reply"),Reply); Out->SetStringField(TEXT("prior_record_id"),PriorId);
        Out->SetStringField(TEXT("prior_utterance"),PriorUtterance);
        Out->SetBoolField(TEXT("generated"),bGenerated);
        if (bGenerated) { Out->SetStringField(TEXT("player_record_id"),NewPlayerId); Out->SetStringField(TEXT("npc_record_id"),NewNpcId); }
        Out->SetObjectField(TEXT("checkpoint_before"),SnapshotJson(Before));
        Out->SetObjectField(TEXT("checkpoint_after"),SnapshotJson(After));
        Out->SetBoolField(TEXT("checkpoint_equal"),FCometforgeMemorySnapshot::StaticStruct()->CompareScriptStruct(&Before,&After,0));
        Out->SetStringField(TEXT("checkpoint_before_sha1"),SnapshotSha1(Before));
        Out->SetStringField(TEXT("checkpoint_after_sha1"),SnapshotSha1(After));
        Out->SetBoolField(TEXT("domains_equal"),true);
        Out->SetNumberField(TEXT("dispatch_before"),double(Dispatch)); Out->SetNumberField(TEXT("dispatch_after"),double(DispatchAfter));
        Out->SetNumberField(TEXT("callback_before"),double(Generated)); Out->SetNumberField(TEXT("callback_after"),double(GeneratedAfter));
        Out->SetNumberField(TEXT("attributed_before"),double(Attributed)); Out->SetNumberField(TEXT("attributed_after"),double(AttributedAfter));
        Out->SetObjectField(TEXT("state_before"),DomainBefore); Out->SetObjectField(TEXT("state_after"),DomainAfter);
        // Saved primary checkpoint and cross-process binding remain the route owner's responsibility.
        return EResult::Passed;
    }
};
#endif
