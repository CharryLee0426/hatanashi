#include "HataScreens.h"
#include "HataSession.h"
#include "HataUi.h"
#include "HataUiLessons.h"
#include "HataUnits.h"
#include "UObject/ConstructorHelpers.h"
#include <algorithm>

UHataScreens::UHataScreens()
{
	if (!HasAnyFlags(RF_ClassDefaultObject))
	{
		Art = GetDefault<UHataScreens>()->Art;
		return;
	}
	for (const TCHAR* Name : HataUi::FHataArt::Names())
	{
		const FString Path = FString::Printf(TEXT("/Game/Hata/Ui/%s.%s"), Name, Name);
		// Quiet, because the script that creates these assets runs inside an editor that has already loaded this class.
		ConstructorHelpers::FObjectFinderOptional<UObject> Finder(*Path, LOAD_Quiet | LOAD_NoWarn);
		if (UObject* Asset = Finder.Get())
		{
			Art.Add(Name, Asset);
		}
	}
}

void UHataScreens::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Ui = MakeShared<HataUi::FHataUi>(*this);
	if (HataUi::HataUiTour::Wanted())
	{
		HataUi::HataUiTour::Start(*this, Ui.ToSharedRef());
	}
}

void UHataScreens::Deinitialize()
{
	HataUi::HataUiTour::Stop();
	Ui.Reset();
	Super::Deinitialize();
}

void UHataScreens::ShowTitle(bool bHasSave, const FString& Problem, TFunction<void(EHataTitle)> Done, const FString& Record)
{
	Ui->Show(HataUi::MakeTitleScreen(bHasSave, Problem, Record), [Done = MoveTemp(Done)](int32 Choice) { Done(static_cast<EHataTitle>(Choice)); });
}

void UHataScreens::ShowDialogue(const TArray<FHataLine>& Lines, TFunction<void()> Done, TFunction<void(int32)> Began)
{
	Ui->Show(HataUi::MakeDialogueScreen(Lines, MoveTemp(Began)), [Done = MoveTemp(Done)](int32) { Done(); });
}

void UHataScreens::ShowCards(const TArray<FHataCard>& Cards, int32 Coins, bool bMayLeave, TFunction<void(int32)> Done)
{
	Ui->Show(HataUi::MakeCardScreen(Cards, Coins, bMayLeave), MoveTemp(Done));
}

void UHataScreens::ShowStart(const TArray<FHataCard>& Cards, bool bMayLeave, TFunction<void(int32)> Done)
{
	Ui->Show(HataUi::MakeStartScreen(Cards, bMayLeave), MoveTemp(Done));
}

void UHataScreens::ShowDoors(const TArray<FHataDoor>& Doors, TFunction<void(int32)> Done)
{
	Ui->Show(HataUi::MakeDoorScreen(Doors), MoveTemp(Done));
}

void UHataScreens::ShowChapters(const TArray<FHataDoor>& Chapters, TFunction<void(int32)> Done)
{
	Ui->Show(HataUi::MakeChapterScreen(Chapters), MoveTemp(Done));
}

void UHataScreens::ShowDeath(const hata::RunSummary& Summary, const FString& KillerName, TFunction<void()> Done)
{
	Ui->Show(HataUi::MakeDeathScreen(Summary, KillerName), [Done = MoveTemp(Done)](int32) { Done(); });
}

void UHataScreens::ShowPromotion(const FString& OldRank, const FString& NewRank, const FString& NewDecision, TFunction<void()> Done)
{
	Ui->Show(HataUi::MakePromotionScreen(OldRank, NewRank, NewDecision), [Done = MoveTemp(Done)](int32) { Done(); });
}

void UHataScreens::ShowCredits(TFunction<void()> Done)
{
	Ui->Show(HataUi::MakeEndCreditsScreen(), [Done = MoveTemp(Done)](int32) { Done(); });
}

void UHataScreens::ShowPause(TFunction<void(EHataPause)> Done)
{
	Ui->Show(HataUi::MakePauseScreen(), [Done = MoveTemp(Done)](int32 Choice) { Done(static_cast<EHataPause>(Choice)); });
}

bool UHataScreens::ShowWriting(const std::string& Id, TFunction<void(bool)> Done)
{
	const UHataSession* Session = GetGameInstance()->GetSubsystem<UHataSession>();
	const hata::WritingDef* What = Session ? Session->Strokes().Writing(Id) : nullptr;
	if (What)
	{
		Ui->Show(HataUi::MakeWritingScreen(Session->Strokes(), *What), [Done = MoveTemp(Done)](int32 Choice) { Done(Choice != 0); });
	}
	return What != nullptr;
}

bool UHataScreens::WritingWants(FVector2D& Out) const { return Ui->Screen() && Ui->Screen()->PushWanted(Out); }

void UHataScreens::ShowHud(AHataArena* Arena) { Ui->ShowHud(Arena); }
void UHataScreens::ShowPrompt(const FString& Text, bool bHold) { Ui->ShowPrompt(Text, bHold); }
void UHataScreens::ShowGoal(const hata::EncounterDef* Goal, const hata::EncounterState& State) { Ui->ShowGoal(Goal, State); }
void UHataScreens::ShowGuns(const std::vector<hata::GunRow>& Rows) { Ui->ShowGuns(Rows); }
void UHataScreens::ShowSaid(const FString& Speaker, const FString& Text, float Seconds, const AActor* Over) { Ui->ShowSaid(Speaker, Text, Seconds, Over); }
float UHataScreens::Darkness() const { return Ui->Darkness(); }
bool UHataScreens::Writing() const { return Ui->Writing(); }
FString UHataScreens::Lesson() const { return HataUi::FHataLessons::Name(Ui->Lessons().OnShow()); }
void UHataScreens::Fade(bool bToBlack, float Seconds, TFunction<void()> Done) { Ui->Fade(bToBlack, Seconds, MoveTemp(Done)); }

// ---- What is written on a door ------------------------------------------------------------------------------------------------

namespace
{
	// One man of a kind has just the name: 竹束手、枪阵足轻、无旗足轻二人.
	FString MenBehind(const UHataSession& Session, const std::vector<std::string>& Group)
	{
		static const TCHAR* const Counts[] = {TEXT(""), TEXT(""), TEXT("二人"), TEXT("三人"), TEXT("四人"), TEXT("五人"), TEXT("六人"), TEXT("七人"), TEXT("八人")};
		FString Out;
		for (auto Man = Group.begin(); Man != Group.end(); ++Man)
		{
			if (std::find(Group.begin(), Man, *Man) == Man)
			{
				const int32 Count = FMath::Min(static_cast<int32>(std::count(Group.begin(), Group.end(), *Man)), static_cast<int32>(UE_ARRAY_COUNT(Counts)) - 1);
				Out += (Out.IsEmpty() ? TEXT("") : TEXT("、")) + Session.NameOf(*Man) + Counts[Count];
			}
		}
		return Out;
	}
}

FHataDoor UHataScreens::DoorOf(const UHataSession& Session, const hata::RoomChoice& Choice)
{
	FHataDoor Door{HataUnits::ToText(Choice.roomId), HataUnits::ToText(Choice.roomId), HataUnits::ToText(Choice.rewardPreview), Choice.kind};
	const hata::RunContent& Content = Session.Content();
	for (const hata::RiskDef& Risk : Content.risks)
	{
		if (Risk.id == Choice.risk) { Door.Risk = HataUnits::ToText(Risk.text); }
	}
	for (const hata::ChapterDef& Chapter : Content.chapters)
	{
		for (const hata::RoomDef& Room : Chapter.rooms)
		{
			if (Room.id != Choice.roomId)
			{
				continue;
			}
			Door.Name = HataUnits::ToText(Room.sign.empty() ? Room.name : Room.sign);
			// Whatever he has saved or used up: with the last one he has as many as the chapter says, neither fewer nor more (RunOrders.cpp).
			if (Room.kind == hata::RoomKind::Boss && Chapter.orders.boss > 0)
			{
				const int32 Has = Session.Profile().run.orders, Goes = Chapter.orders.boss;
				Door.Orders = Has > Goes ? FString::Printf(TEXT("%d 道令只带得进 %d 道"), Has, Goes) : Has < Goes ? FString::Printf(TEXT("令补足到 %d 道"), Goes) : FString::Printf(TEXT("带 %d 道令进去"), Goes);
			}
			// A room that asks for something keeps back who will come: that depends on what he does there.
			if (Choice.group >= 0 && Room.encounter.kind == hata::EncounterKind::None)
			{
				const size_t Index = static_cast<size_t>(Choice.group), Own = Room.groups.size();         // its own groups first, then the deck, as RunState::group counts them
				if (Index < Own + Chapter.deck.size()) { Door.Behind = MenBehind(Session, Index < Own ? Room.groups[Index] : Chapter.deck[Index - Own]); }
			}
		}
	}
	return Door;
}

FHataDoor UHataScreens::ChapterOf(const UHataSession& Session, const std::string& ChapterId)
{
	static const TCHAR* const Numbers[] = {TEXT("第一章"), TEXT("第二章"), TEXT("第三章"), TEXT("第四章"), TEXT("第五章")};
	static const TCHAR* const Times[] = {TEXT("一"), TEXT("两"), TEXT("三"), TEXT("四"), TEXT("五"), TEXT("六"), TEXT("七"), TEXT("八"), TEXT("九"), TEXT("十")};
	FHataDoor Page{HataUnits::ToText(ChapterId), HataUnits::ToText(ChapterId), TEXT("上路"), hata::RoomKind::Story};
	if (const hata::ChapterDef* Chapter = Session.FindChapter(ChapterId))
	{
		const int32 Number = static_cast<int32>(Chapter - Session.Content().chapters.data());
		Page.Name = HataUnits::ToText(Chapter->name);
		Page.Word = Number < static_cast<int32>(UE_ARRAY_COUNT(Numbers)) ? Numbers[Number] : TEXT("");
	}
	Page.bDone = Session.Cleared(ChapterId);
	if (const hata::ChapterStory* Story = Session.StoryOf(ChapterId))
	{
		Page.Reward = HataUnits::ToText(Page.bDone ? Story->setOutAgain : Story->setOut);
	}
	const int32 Fails = hata::ChapterFails(Session.Profile(), ChapterId);
	Page.Behind = Page.bDone ? FString(TEXT("走完了")) : Fails == 0 ? FString(TEXT("还没走过")) : FString::Printf(TEXT("走过%s回，还没到头"), Fails <= 10 ? Times[Fails - 1] : TEXT("十多"));
	return Page;
}
