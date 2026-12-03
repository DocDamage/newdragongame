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
  return (Action && Subject) || SailingDirections || LocatedMarker;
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
  TestFalse(TEXT("Allow acknowledgment of a sketch"),
            ScalebornResidentGrounding::ContainsGuidanceRisk(
                TEXT("I'll remember that your sketch uses a round lantern.")));
  TestFalse(TEXT("Allow an opinion about a song about sailing"),
            ScalebornResidentGrounding::ContainsGuidanceRisk(
                TEXT("I like the tune the sailors sing when they set sail.")));
  return true;
}
#endif
