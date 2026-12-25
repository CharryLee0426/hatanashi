// Hata.Data.Strays: the boons of a chapter may be there before the chapter is. They wait for it, and nothing else does.
// Hata.Data.LastRooms: the chapter that grants no rank is not finished before the rooms of the ending are.
#include "HataData.h"
#include "HataFlow.h"
#include "HataUnits.h"
#include "Misc/AutomationTest.h"
#include <set>

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHataDataStraysTest, "Hata.Data.Strays", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)
bool FHataDataStraysTest::RunTest(const FString&)
{
	const auto Left = [this](std::initializer_list<const char*> Texts)
	{
		std::vector<hata::JsonValue> Files;
		for (const char* Text : Texts) { TestTrue(TEXT("reads"), hata::ParseJson(Text, Files.emplace_back()).ok); }
		HataData::LeaveOutStrays(Files);
		FString Ids;
		for (const hata::JsonValue& File : Files)
		{
			const hata::JsonValue* Boons = File.Find("boons");
			for (size_t i = 0; Boons && i < Boons->array.size(); ++i) { Ids += FString(UTF8_TO_TCHAR(Boons->array[i].Find("id")->string.c_str())) + TEXT(" "); }
		}
		return Ids;
	};
	const char* Boons = R"({"boons": [{"id": "always"}, {"id": "second", "fromChapterId": "ch2"}, {"id": "fourth", "fromChapterId": "ch4"}, {"id": "empty", "fromChapterId": ""}]})";
	const char* Two = R"({"chapters": [{"id": "ch1"}, {"id": "ch2"}]})";
	TestEqual(TEXT("without chapter 4"), Left({Boons, Two}), FString(TEXT("always second empty ")));
	TestEqual(TEXT("with it, in whichever file"), Left({Boons, Two, R"({"chapters": [{"id": "ch4"}]})"}), FString(TEXT("always second fourth empty ")));
	TestEqual(TEXT("a file without boons and one without chapters"), Left({R"({"doorText": {}})", Two}), FString());

	// And with what there is: every boon that is loaded names a chapter that is loaded, so whatever is merged first, the game starts.
	std::vector<hata::JsonValue> Files;
	const hata::Result Read = HataData::ForEach(TEXT("run"), [&Files](const hata::JsonValue& Json) { Files.push_back(Json); return hata::Result{}; });
	TestTrue(TEXT("reads the data of the game"), Read.ok);
	HataData::LeaveOutStrays(Files);
	std::set<std::string> There;
	for (const hata::JsonValue& File : Files) { if (const hata::JsonValue* Chapters = File.Find("chapters")) { for (const hata::JsonValue& One : Chapters->array) { There.insert(One.Find("id")->string); } } }
	int32 Named = 0;
	for (const hata::JsonValue& File : Files) { if (const hata::JsonValue* List = File.Find("boons")) { for (const hata::JsonValue& One : List->array) { if (const hata::JsonValue* From = One.Find("fromChapterId")) { ++Named; TestTrue(TEXT("its chapter is there"), There.count(From->string) == 1); } } } }
	TestTrue(TEXT("some do name one"), Named > 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHataDataLastRoomsTest, "Hata.Data.LastRooms", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)
bool FHataDataLastRoomsTest::RunTest(const FString&)
{
	const auto Missing = [this](const char* Text)
	{
		hata::JsonValue Chapter;
		TestTrue(TEXT("reads"), hata::ParseJson(Text, Chapter).ok);
		return FString::Join(HataData::RoomsWithoutMap(Chapter), TEXT(" "));
	};
	// Two rooms that nobody will ever build stand for those of a chapter that is not finished; the rooms of the ending are asked for under their own names.
	TArray<FString> Ending;
	for (const std::string& Id : hata::EndingRooms()) { if (UHataFlow::MapOf(HataUnits::ToText(Id)).IsEmpty()) { Ending.Add(HataUnits::ToText(Id)); } }
	const FString After = Ending.IsEmpty() ? FString() : TEXT(" ") + FString::Join(Ending, TEXT(" "));
	TestTrue(TEXT("the ending has a room of its own"), hata::EndingRooms().size() > 0);
	TestEqual(TEXT("a chapter that grants a rank"), Missing(R"({"startRank": "samurai", "promotesTo": "hatamoto", "rooms": [{"id": "room_none_a"}, {"id": "room_ch1_burnt_paddy"}, {"id": "room_none_b"}]})"), FString(TEXT("room_none_a room_none_b")));
	TestEqual(TEXT("one that grants the rank he has"), Missing(R"({"startRank": "taisho", "promotesTo": "taisho", "rooms": [{"id": "room_none_a"}]})"), TEXT("room_none_a") + After);
	TestEqual(TEXT("one that names none"), Missing(R"({"startRank": "taisho", "rooms": [{"id": "room_none_a"}]})"), TEXT("room_none_a") + After);
	return true;
}

#endif
