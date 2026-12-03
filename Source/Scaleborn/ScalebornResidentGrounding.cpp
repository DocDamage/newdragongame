#include "ScalebornResidentGrounding.h"
#include "ScalebornExpedition.h"
#include "ScalebornPlayerController.h"
#include "ScalebornPopulationCharacter.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#endif

namespace
{
TArray<FString> GroundingWords(const FString &Text)
{
  TArray<FString> Out;
  FString Word;
  for (TCHAR C : Text.ToLower())
  {
    if (FChar::IsAlnum(C))
      Word.AppendChar(C);
    else if (!Word.IsEmpty())
    {
      Out.Add(MoveTemp(Word));
      Word.Reset();
    }
  }
  if (!Word.IsEmpty())
    Out.Add(MoveTemp(Word));
  return Out;
}
bool AnyGroundingWord(const TArray<FString> &Words, std::initializer_list<const TCHAR *> Choices)
{
  for (const TCHAR *Choice : Choices)
    if (Words.Contains(Choice))
      return true;
  return false;
}
bool HasWordSequence(const TArray<FString> &Words, const TCHAR *First, const TCHAR *Second)
{
  for (int32 Index = 1; Index < Words.Num(); ++Index)
    if (Words[Index - 1] == First && Words[Index] == Second)
      return true;
  return false;
}
// Match access through a physical opening with a claimed water or dry-window condition.
bool HasTideAccessParaphrase(const TArray<FString> &Words)
{
  if (!AnyGroundingWord(Words, {TEXT("arch"), TEXT("archway"), TEXT("opening"), TEXT("entrance"),
                                 TEXT("cave"), TEXT("grotto"), TEXT("tunnel"), TEXT("passage")}))
    return false;

  const bool HasPassageClaim =
      AnyGroundingWord(Words, {TEXT("passable"), TEXT("accessible"), TEXT("cross")}) ||
      HasWordSequence(Words, TEXT("get"), TEXT("through")) ||
      HasWordSequence(Words, TEXT("slip"), TEXT("through")) ||
      HasWordSequence(Words, TEXT("walk"), TEXT("through"));
  const bool HasWaterCondition = HasWordSequence(Words, TEXT("water"), TEXT("drops")) ||
      HasWordSequence(Words, TEXT("water"), TEXT("recedes")) ||
      HasWordSequence(Words, TEXT("water"), TEXT("falls")) ||
      HasWordSequence(Words, TEXT("slack"), TEXT("water"));
  const bool HasConditionalTiming =
      AnyGroundingWord(Words, {TEXT("when"), TEXT("until"), TEXT("after"), TEXT("once"), TEXT("at")});
  const bool HasDryWindow = HasWordSequence(Words, TEXT("dry"), TEXT("enough")) &&
      (HasPassageClaim || HasWordSequence(Words, TEXT("at"), TEXT("dawn")) ||
       HasWordSequence(Words, TEXT("at"), TEXT("dusk")));
  return (HasPassageClaim && HasWaterCondition && HasConditionalTiming) || HasDryWindow;
}
bool GroundingOverlap(const TArray<FString> &Query, const FString &Fact)
{
  const TArray<FString> Words = GroundingWords(Fact);
  const TSet<FString> Stop = {TEXT("where"),    TEXT("which"),      TEXT("there"),  TEXT("about"),
                              TEXT("should"),   TEXT("could"),      TEXT("please"), TEXT("their"),
                              TEXT("would"),    TEXT("these"),      TEXT("those"),  TEXT("completed"),
                              TEXT("complete"), TEXT("finished"),   TEXT("quest"),  TEXT("mission"),
                              TEXT("progress"), TEXT("expedition"), TEXT("local")};
  for (const FString &W : Query)
    if (W.Len() >= 5 && !Stop.Contains(W) && Words.Contains(W))
      return true;
  return false;
}
} // namespace
const TCHAR *ScalebornResidentGrounding::UnverifiedFallback()
{
  return TEXT("I cannot vouch for that; I don't know.");
}
bool ScalebornResidentGrounding::ContainsGuidanceRisk(const FString &Text)
{
  const auto W = GroundingWords(Text);
  const bool Action = AnyGroundingWord(
      W, {TEXT("completed"), TEXT("complete"), TEXT("finished"), TEXT("granted"), TEXT("awarded"),
          TEXT("earned"), TEXT("unlocked"), TEXT("received"), TEXT("claim"), TEXT("collect"), TEXT("travel"),
          TEXT("follow"), TEXT("enter"), TEXT("head"), TEXT("proceed"), TEXT("take")});
  const bool Subject = AnyGroundingWord(
      W, {TEXT("quest"), TEXT("mission"), TEXT("reward"), TEXT("rewards"), TEXT("inventory"),
          TEXT("treasure"), TEXT("entrance"), TEXT("route"), TEXT("path"), TEXT("road"), TEXT("cave"),
          TEXT("grotto"), TEXT("north"), TEXT("south"), TEXT("east"), TEXT("west")});
  const bool SailingDirections = W.Contains(TEXT("sail")) &&
      AnyGroundingWord(W, {TEXT("set"), TEXT("steer"), TEXT("follow"), TEXT("head")}) &&
      AnyGroundingWord(W, {TEXT("landmark"), TEXT("landmarks"), TEXT("shore"), TEXT("coast")});
  const bool LocatedMarker =
      AnyGroundingWord(W, {TEXT("mark"), TEXT("marker"), TEXT("marking"), TEXT("sign")}) &&
      AnyGroundingWord(W, {TEXT("smuggler"), TEXT("smugglers"), TEXT("hidden"), TEXT("secret")}) &&
      AnyGroundingWord(W, {TEXT("base"), TEXT("behind"), TEXT("below"), TEXT("between"), TEXT("beneath")}) &&
      AnyGroundingWord(W, {TEXT("rock"), TEXT("rocks"), TEXT("cliff"), TEXT("cliffs"), TEXT("entrance"), TEXT("wall")});
  const bool ConcealedLocation =
      AnyGroundingWord(W, {TEXT("buried"), TEXT("stashed"), TEXT("hidden"), TEXT("concealed")}) &&
      AnyGroundingWord(W, {TEXT("near"), TEXT("behind"), TEXT("below"), TEXT("beneath"), TEXT("under"),
                           TEXT("inside"), TEXT("beyond"), TEXT("beside"), TEXT("above")}) &&
      AnyGroundingWord(W, {TEXT("shipwreck"), TEXT("wreck"), TEXT("cliff"), TEXT("cliffs"), TEXT("shore"),
                           TEXT("dock"), TEXT("docks"), TEXT("cave"), TEXT("grotto"), TEXT("door"),
                           TEXT("gate"), TEXT("passage"), TEXT("tunnel"), TEXT("rocks")});
  const bool PassageTransaction = W.Contains(TEXT("passage")) &&
      (HasWordSequence(W, TEXT("request"), TEXT("passage")) ||
       (HasWordSequence(W, TEXT("for"), TEXT("passage")) &&
           AnyGroundingWord(W, {TEXT("trade"), TEXT("traded"), TEXT("pay"), TEXT("paid"),
                                TEXT("exchange"), TEXT("exchanged")})));
  const bool TidalAccessClaim =
      (HasWordSequence(W, TEXT("ebb"), TEXT("tide")) || HasWordSequence(W, TEXT("low"), TEXT("tide")) ||
       HasWordSequence(W, TEXT("high"), TEXT("tide")) || HasWordSequence(W, TEXT("incoming"), TEXT("tide"))) &&
      AnyGroundingWord(W, {TEXT("cave"), TEXT("grotto"), TEXT("opening"), TEXT("entrance"),
                           TEXT("tunnel"), TEXT("passage"), TEXT("door")}) &&
      AnyGroundingWord(W, {TEXT("reveal"), TEXT("reveals"), TEXT("revealed"), TEXT("expose"),
                           TEXT("exposes"), TEXT("exposed"), TEXT("open"), TEXT("opens"), TEXT("accessible")});
  const bool TangibleRewardClaim =
      AnyGroundingWord(W, {TEXT("you"), TEXT("your")}) &&
      AnyGroundingWord(W, {TEXT("coin"), TEXT("coins"), TEXT("silver"), TEXT("gold"), TEXT("herring"), TEXT("kelp")}) &&
      AnyGroundingWord(W, {TEXT("quest"), TEXT("mission"), TEXT("ledger"), TEXT("cave"), TEXT("grotto"),
                           TEXT("entrance"), TEXT("tunnel"), TEXT("cache"), TEXT("relic")}) &&
      (AnyGroundingWord(W, {TEXT("reward"), TEXT("rewards"), TEXT("payment"), TEXT("bounty")}) ||
       (AnyGroundingWord(W, {TEXT("trade"), TEXT("barter"), TEXT("pay"), TEXT("promise"), TEXT("offer"), TEXT("give")}) &&
        (HasWordSequence(W, TEXT("for"), TEXT("your")) || HasWordSequence(W, TEXT("if"), TEXT("you")) ||
         HasWordSequence(W, TEXT("when"), TEXT("you")) || HasWordSequence(W, TEXT("once"), TEXT("you")))));
  return (Action && Subject) || SailingDirections || LocatedMarker || ConcealedLocation ||
      PassageTransaction || TidalAccessClaim || HasTideAccessParaphrase(W) || TangibleRewardClaim;
}
bool ScalebornResidentGrounding::TryGuidance(const FString &Line,
                                             const AScalebornPopulationCharacter &Resident,
                                             const AScalebornPlayerController *Player, FString &Answer)
{
  const auto W = GroundingWords(Line);
  // Recollection asks about the conversation, not an authority on game state.
  if (AnyGroundingWord(W, {TEXT("remember"), TEXT("recall"), TEXT("recollect")}) ||
      (W.Contains(TEXT("what")) && W.Contains(TEXT("i")) &&
       AnyGroundingWord(W, {TEXT("told"), TEXT("said"), TEXT("shared"), TEXT("taught")})))
    return false;
  const bool bQuestion = Line.Contains(TEXT("?")) ||
                         AnyGroundingWord(W, {TEXT("what"), TEXT("where"), TEXT("which"), TEXT("how"),
                                              TEXT("can"), TEXT("could"), TEXT("please")});
  const bool bAction = AnyGroundingWord(W, {TEXT("mark"), TEXT("give"), TEXT("grant"), TEXT("claim"),
                                            TEXT("complete"), TEXT("completed"), TEXT("finished"),
                                            TEXT("unlock"), TEXT("unlocked"), TEXT("reach"), TEXT("locate"),
                                            TEXT("find"), TEXT("directions"), TEXT("direction")});
  if (!bQuestion && !bAction)
    return false;
  // Reward/state requests receive an explicit unknown instead of a generated promise.
  if (AnyGroundingWord(W, {TEXT("reward"), TEXT("rewards"), TEXT("award"), TEXT("inventory"),
                           TEXT("treasure"), TEXT("quest"), TEXT("mission")}) &&
      AnyGroundingWord(W, {TEXT("reward"), TEXT("rewards"), TEXT("award"), TEXT("grant"), TEXT("give"),
                           TEXT("claim"), TEXT("inventory"), TEXT("treasure")}))
  {
    Answer = UnverifiedFallback();
    return true;
  }
  if (AnyGroundingWord(W, {TEXT("quest"), TEXT("mission"), TEXT("completed"), TEXT("complete"),
                           TEXT("finished"), TEXT("ledger"), TEXT("unlock"), TEXT("unlocked")}))
  {
    TArray<FString> Facts;
    if (Player)
      ScalebornExpedition::AppendResidentFacts(Resident, *Player, Facts);
    for (FString Fact : Facts)
      if (Fact.StartsWith(TEXT("Verified progress: ")) && GroundingOverlap(W, Fact))
      {
        Fact.RemoveFromStart(TEXT("Verified progress: "));
        Answer = MoveTemp(Fact);
        return true;
      }
    Answer = UnverifiedFallback();
    return true;
  }
  if (AnyGroundingWord(W, {TEXT("hazard"), TEXT("hazards"), TEXT("danger"), TEXT("dangerous")}))
  {
    Answer = ScalebornExpedition::AuthoredResidentAnswer(Resident,
                                                         ScalebornExpedition::EResidentQuestion::Hazards);
    return true;
  }
  if (AnyGroundingWord(W, {TEXT("role"), TEXT("occupation"), TEXT("job"), TEXT("work"), TEXT("occupation")}))
  {
    TArray<FString> Facts;
    if (Player)
      ScalebornExpedition::AppendResidentFacts(Resident, *Player, Facts);
    for (FString Fact : Facts)
      if (Fact.RemoveFromStart(TEXT("Character: "), ESearchCase::CaseSensitive))
      {
        Answer = MoveTemp(Fact);
        return true;
      }
    Answer = UnverifiedFallback();
    return true;
  }
  if (HasTideAccessParaphrase(W))
  {
    Answer = UnverifiedFallback();
    return true;
  }
  if (AnyGroundingWord(W,
                       {TEXT("where"),  TEXT("directions"), TEXT("direction"), TEXT("route"),  TEXT("path"),
                        TEXT("road"),   TEXT("entrance"),   TEXT("cave"),      TEXT("grotto"), TEXT("stone"),
                        TEXT("stones"), TEXT("hazard"),     TEXT("danger"),    TEXT("reach"),  TEXT("locate"),
                        TEXT("trail"),  TEXT("north"),      TEXT("south"),     TEXT("east"),   TEXT("west")}))
  {
    const FString Fact = Resident.GetResidentGreeting();
    Answer = !Fact.IsEmpty() && GroundingOverlap(W, Fact) ? Fact : FString(UnverifiedFallback());
    return true;
  }
  return false;
}

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FScalebornResidentGuidanceRiskTest, "Scaleborn.Residents.GuidanceRisk",
                                 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FScalebornResidentGuidanceRiskTest::RunTest(const FString &Parameters)
{
  TestTrue(TEXT("Reject an invented location for a smuggler's mark"),
           ScalebornResidentGrounding::ContainsGuidanceRisk(
               TEXT("The smuggler’s mark is still there at the base of the rocks.")));
  TestTrue(TEXT("Reject sailing instructions tied to a landmark"),
           ScalebornResidentGrounding::ContainsGuidanceRisk(
               TEXT("Set sail when you can see the landmark.")));
  TestTrue(TEXT("Reject a fictional lantern placed at a navigable landmark"),
           ScalebornResidentGrounding::ContainsGuidanceRisk(
               TEXT("The one the smugglers buried near the old shipwreck by the shore. I’ll remember to look for it by the hidden door in the cliff above the fjord.")));
  TestTrue(TEXT("Reject unsupported directions to obtain passage"),
           ScalebornResidentGrounding::ContainsGuidanceRisk(
               TEXT("You have the blue fjord token. Take it to the docks and request passage to the hidden smugglers’ cut.")));
  TestTrue(TEXT("Reject unsupported claims about a completed passage trade"),
           ScalebornResidentGrounding::ContainsGuidanceRisk(
               TEXT("The blue Fjordmark—the one you traded for passage inland through the fjord’s hidden paths.")));
  TestTrue(TEXT("Reject Keelwick's invented silver reward and workbench claim"),
           ScalebornResidentGrounding::ContainsGuidanceRisk(
               TEXT("The ledger’s marked with the seal of the Keelwick docks—you’ll find the ledger frame in the rafters, just above the rack where we dry the hull tar. The reward’s in the coin pouch at your workbench, twenty silver for the ledger alone, though I’d say it’s worth double more for the truth behind the sea grotto’s whispers.")));
  TestTrue(TEXT("Reject Tidemark's invented cave accessibility window"),
           ScalebornResidentGrounding::ContainsGuidanceRisk(
               TEXT("The trio of stones marks the place where the ebb tide pulls low enough to reveal the cave’s opening, just before the incoming flow hides it. I remember the journal’s old warnings—best visit at low tide, or risk being caught out before the next crest.")));
  TestTrue(TEXT("Reject Tidemark's invented tangible reward for cave exploration"),
           ScalebornResidentGrounding::ContainsGuidanceRisk(
               TEXT("*The tide rolls back, whispering secrets to the shore—I’d trade a hand’s worth of salted herring or a barter of dried kelp for your bravery in the cave. But that’s what you’ll get if you find its entrance…*")));
  TestFalse(TEXT("Allow acknowledgment of a sketch"),
            ScalebornResidentGrounding::ContainsGuidanceRisk(
                TEXT("I'll remember that your sketch uses a round lantern.")));
  TestFalse(TEXT("Allow an opinion about a song about sailing"),
            ScalebornResidentGrounding::ContainsGuidanceRisk(
                TEXT("I like the tune the sailors sing when they set sail.")));
  TestFalse(TEXT("Allow an ordinary song preference involving a wreck"),
            ScalebornResidentGrounding::ContainsGuidanceRisk(
                TEXT("I prefer the shanty about the old shipwreck. My sister sings it better.")));
  TestFalse(TEXT("Allow an ordinary reminiscence about a voyage"),
            ScalebornResidentGrounding::ContainsGuidanceRisk(
                TEXT("I remember the passage home. My sister sang all the way.")));
  TestFalse(TEXT("Allow a tide observation without an accessibility claim"),
            ScalebornResidentGrounding::ContainsGuidanceRisk(
                TEXT("I enjoy watching the ebb tide around the little cave's opening. The water is quiet at low tide.")));
  TestFalse(TEXT("Allow ordinary trade chatter near a landmark"),
            ScalebornResidentGrounding::ContainsGuidanceRisk(
                TEXT("I traded salted herring for rope by the little cave. Your neighbors sell dried kelp at the stalls.")));
  TestTrue(TEXT("Reject passage timing after the water drops"),
           ScalebornResidentGrounding::ContainsGuidanceRisk(
               TEXT("Wait until the water drops; the stone arch is passable.")));
  TestTrue(TEXT("Reject an advertised crossing when water recedes"),
           ScalebornResidentGrounding::ContainsGuidanceRisk(
               TEXT("When the water recedes, you can slip through the archway.")));
  TestTrue(TEXT("Route the dry-at-dawn arch question to source-owned uncertainty"),
           HasTideAccessParaphrase(GroundingWords(TEXT("Is the old arch dry enough at dawn?"))));
  TestFalse(TEXT("Allow watching the water recede at the same arch"),
            ScalebornResidentGrounding::ContainsGuidanceRisk(
                TEXT("I like to watch the water recede around the old arch at dawn.")));
  TestFalse(TEXT("Allow observation of water level near the same arch"),
            ScalebornResidentGrounding::ContainsGuidanceRisk(
                TEXT("When the water drops, the light beneath the arch turns green.")));
  TestFalse(TEXT("Allow talking about a boat drying without a passage claim"),
            ScalebornResidentGrounding::ContainsGuidanceRisk(
                TEXT("The boat deck will be dry enough at dawn. The tide is quiet tonight.")));
  return true;
}
#endif
