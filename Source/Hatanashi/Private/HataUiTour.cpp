// -HataUiTour: shows every screen with the shipped data, saves a picture of each to Saved/UiTour/<width>x<height>, then plays
// through the promises in HataScreens.h with real input events. The last line in the log is HATA_UI_TOUR PASS or FAIL.
//   -HataUiTourOnly=hud,cards   only the pictures whose name contains one of the words
//   -HataUiTourBack=<folder>    pictures to put behind the HUD; by default SourceArt/review, which a package does not have
// Of every picture it is checked that no mark of a coming attack lies on a line of words or on the line from words to the man who says them,
// and of some that certain words stand out.
//   -HataUiTourRepeat=20        plays through the promises that many times, to find what goes wrong only now and then
#include "HataFeedback.h"
#include "HataCharacter.h"
#include "HataUi.h"
#include "HataUiHud.h"
#include "HataUiLessons.h"
#include "HataUiSettings.h"
#include "HataUiSigns.h"
#include "HataUiTourStage.h"
#include "HataUnits.h"
#include "Hatanashi.h"
#include "Algo/Count.h"
#include "Camera/CameraActor.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/TargetPoint.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "ImageUtils.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "UObject/StrongObjectPtr.h"
#include "UnrealClient.h"

namespace HataUi
{
class FHataTour
{
public:
	FHataTour(UHataScreens& InScreens, TSharedRef<FHataUi> InUi) : Screens(&InScreens), Ui(InUi)
	{
		Ui->bTouring = true;
		Kept = FHataUiSettings::Get();
		FHataUiSettings Plain;
		Plain.Volume = 0.0f;
		FHataUiSettings::Set(Plain, false);
		FParse::Value(FCommandLine::Get(), TEXT("-HataUiTourOnly="), Only, false);
		Folder = FPaths::ProjectDir() / TEXT("SourceArt/review");
		FParse::Value(FCommandLine::Get(), TEXT("-HataUiTourBack="), Folder);
		Ticker = FTSTicker::GetCoreTicker().AddTicker(TEXT("HataUiTour"), 0.0f, [this](float Seconds) { return Tick(Seconds); });
		Shot = UGameViewportClient::OnScreenshotCaptured().AddRaw(this, &FHataTour::Keep);
		Plan();
	}

	~FHataTour()
	{
		FTSTicker::RemoveTicker(Ticker);
		UGameViewportClient::OnScreenshotCaptured().Remove(Shot);
		FHataUiSettings::Set(Kept, false);
	}

private:
	// Reads: words that must be in the picture and stand out from what is behind them; with a ! in front, words that must not be there.
	// Strokes: of the page he writes on. The picture is taken when so many stand there; until then somebody writes.
	struct FStep { FString Name; float Wait = 0.0f; TFunction<void()> Do; bool bPicture = false; TArray<FString> Reads; TFunction<void()> Then; float Strokes = -1.0f; };

	// ---- Running ------------------------------------------------------------------------------------------------------------

	bool Tick(float Seconds)
	{
		Clock += FMath::Min(Seconds, 0.1f);          // the same step as FHataUi::Tick: on a busy machine the picture would come before the words do
		if (!bReady)
		{
			const APlayerController* Player = Ui->Player();
			// The first seconds of a level are busy with shaders and textures.
			if (Clock > 120.0f)
			{
				Check(false, TEXT("a player with a pawn appears"));
				Finish();
				return false;
			}
			if (!Player || !Player->GetPawn() || Clock < 3.0f)
			{
				return true;
			}
			bReady = true;
			Prepare();
			Clock = 0.0f;
		}
		if (At >= Steps.Num())
		{
			Finish();
			return false;
		}
		FStep& Step = Steps[At];
		if (!bDone)
		{
			bDone = true;
			Clock = 0.0f;
			Frames = 0;
			Ui->PaintSeconds = 0.0;
			Ui->PaintCount = 0;
			Ui->bTourCall = true;
			Step.Do();
			Ui->bTourCall = false;
			return true;
		}
		if (Step.Strokes >= 0.0f && !bAsked && Clock < 60.0f)
		{
			// Whoever writes stops where the picture is wanted, and the clock of the step begins there.
			const bool bThere = !Ui->Screen() || Ui->Screen()->Progress() >= Step.Strokes;
			WriteOn(bThere ? EPull::None : Pull);
			if (!bThere) { return true; }
			Step.Strokes = -1.0f;
			Clock = 0.0f;
		}
		if (Resting != EPull::None) { WriteOn(Resting); }
		if (Clock < Step.Wait || ++Frames < 4)
		{
			return true;
		}
		if (Step.bPicture && !bAsked && Ui->PaintCount > 0)
		{
			UE_LOG(LogHata, Display, TEXT("HATA_UI_TOUR %s: %.2f ms to draw, mean of %d frames"), *Step.Name, Ui->PaintSeconds * 1000.0 / Ui->PaintCount, Ui->PaintCount);
		}
		if (Step.bPicture && !bAsked)
		{
			bAsked = true;
			Clock = Step.Wait;
			FScreenshotRequest::RequestScreenshot(true);
			return true;
		}
		if (Step.bPicture && !bKept && Clock < Step.Wait + 20.0f)
		{
			return true;
		}
		if (Step.bPicture && !bKept)
		{
			Check(false, TEXT("a picture of ") + Step.Name);
		}
		bDone = bAsked = bKept = false;
		++At;
		return true;
	}

	void Keep(int32 Width, int32 Height, const TArray<FColor>& Pixels)
	{
		if (!Steps.IsValidIndex(At) || !bAsked || bKept || Pixels.Num() != Width * Height)
		{
			return;
		}
		TArray<FColor> Opaque = Pixels;
		for (FColor& Pixel : Opaque) { Pixel.A = 255; }
		TArray64<uint8> Png;
		FImageUtils::PNGCompressImageArray(Width, Height, TArrayView64<const FColor>(Opaque.GetData(), Opaque.Num()), Png);
		const FString Path = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("UiTour") / FString::Printf(TEXT("%dx%d"), Width, Height) / FString::Printf(TEXT("%02d_%s.png"), ++Pictures, *Steps[At].Name));
		Check(FFileHelper::SaveArrayToFile(Png, *Path), TEXT("saved ") + Path);
		bKept = true;
		Judge(Steps[At], Width, Height, Pixels);
	}

	// What can be measured. Seen is the frame that was drawn last.
	void Judge(const FStep& Step, int32 Width, int32 Height, const TArray<FColor>& Pixels)
	{
		for (const FBox2f& Line : Ui->Seen.Kept)
		{
			for (const FBox2f& Mark : Ui->Seen.Marks)
			{
				if (Line.Intersect(Mark)) { Check(false, FString::Printf(TEXT("%s: a mark at %s lies on the line at %s"), *Step.Name, *Mark.GetCenter().ToString(), *Line.GetCenter().ToString())); }
				else { ++Clear; }
			}
		}
		for (const FBox2f& Mark : Ui->Seen.Marks)
		{
			if (Ui->Seen.Thread.Intersect(Mark)) { Check(false, FString::Printf(TEXT("%s: the line from the words to the man crosses a mark at %s"), *Step.Name, *Mark.GetCenter().ToString())); }
		}
		SeeDiscs(Step.Name);
		Seen = FIntPoint(Width, Height);
		SeenPixels = Pixels;
		for (const FString& Entry : Step.Reads)
		{
			const bool bAbsent = Entry.StartsWith(TEXT("!"));
			const FString Words = bAbsent ? Entry.RightChop(1) : Entry;
			int32 Found = 0;
			float Worst = 99.0f;
			for (const FHataWords& One : Ui->Seen.Words)
			{
				if (One.Words == Words)
				{
					++Found;
					Worst = FMath::Min(Worst, Contrast(One, Width, Height, Pixels));
				}
			}
			if (bAbsent) { Check(Found == 0, FString::Printf(TEXT("%s: %s is not there"), *Step.Name, *Words)); }
			else { Check(Found > 0 && Worst >= 4.5f, FString::Printf(TEXT("%s: %s is there %d times, contrast %.1f"), *Step.Name, *Words, Found, Found ? Worst : 0.0f)); }
		}
		if (Step.Then) { Step.Then(); }
	}

	// Nothing that hangs over a place, with all that belongs to it, may lie on a mark: that one says how to answer the blow.
	bool SeeDiscs(const FString& Name)
	{
		FString Bad;
		for (const FBox2f& Disc : Ui->Seen.Discs)
		{
			for (const FBox2f& Mark : Ui->Seen.Marks) { if (Disc.Intersect(Mark)) { Bad += FString::Printf(TEXT(" at %s on the one at %s"), *Disc.GetCenter().ToString(), *Mark.GetCenter().ToString()); } }
		}
		if (!Bad.IsEmpty()) { Check(false, Name + TEXT(": a disc lies on a mark:") + Bad); }
		return Bad.IsEmpty();
	}
	// A brush stroke under a line can run dry before its end, so the words are measured two letters at a time, and the worst two count.
	float Contrast(const FHataWords& One, int32 Width, int32 Height, const TArray<FColor>& Pixels) const
	{
		const int32 Letters = One.Words.Len();
		const float Each = One.Box.GetSize().X / FMath::Max(1, Letters);
		float Worst = Contrast(One.Box, One.bDark, Width, Height, Pixels);
		for (int32 I = 0; Letters > 2 && I + 2 <= Letters; ++I)
		{
			const FBox2f Two(FVector2f(One.Box.Min.X + I * Each, One.Box.Min.Y), FVector2f(One.Box.Min.X + (I + 2) * Each, One.Box.Max.Y));
			if (!One.Words.Mid(I, 2).TrimStartAndEnd().IsEmpty()) { Worst = FMath::Min(Worst, Contrast(Two, One.bDark, Width, Height, Pixels)); }
		}
		return Worst;
	}
	// The ratio of WCAG 2: the brightest letters, or of ink the darkest, against the ground close around the words, beyond the dark rim of the letters.
	float Contrast(const FBox2f& Words, bool bDark, int32 Width, int32 Height, const TArray<FColor>& Pixels) const
	{
		const float Scale = Ui->Seen.Scale;
		const FBox2f Rim = Words.ExpandBy(2.0f), Outer = Words.ExpandBy(6.0f);
		TArray<float> Letters, Ground;
		for (int32 Y = FMath::Max(0, FMath::FloorToInt32(Outer.Min.Y * Scale)); Y < FMath::Min<float>(Height, Outer.Max.Y * Scale); ++Y)
		{
			for (int32 X = FMath::Max(0, FMath::FloorToInt32(Outer.Min.X * Scale)); X < FMath::Min<float>(Width, Outer.Max.X * Scale); ++X)
			{
				const FVector2f Units(X / Scale, Y / Scale);
				const float Light = FLinearColor(Pixels[Y * Width + X]).GetLuminance();
				if (Words.IsInside(Units)) { Letters.Add(Light); }
				else if (!Rim.IsInside(Units)) { Ground.Add(Light); }
			}
		}
		if (Letters.IsEmpty() || Ground.IsEmpty()) { return 0.0f; }
		Letters.Sort();
		Ground.Sort();
		const float Behind = Ground[Ground.Num() / 2] + 0.05f;
		return bDark ? Behind / (Letters[Letters.Num() * 3 / 100] + 0.05f) : (Letters[FMath::Min(Letters.Num() - 1, Letters.Num() * 97 / 100)] + 0.05f) / Behind;
	}

	void Check(bool bOk, const FString& What)
	{
		Failures += bOk ? 0 : 1;
		if (bOk) { UE_LOG(LogHata, Display, TEXT("HATA_UI_TOUR ok: %s"), *What); }
		else { UE_LOG(LogHata, Error, TEXT("HATA_UI_TOUR failed: %s"), *What); }
	}

	void Finish()
	{
		UE_LOG(LogHata, Display, TEXT("HATA_UI_TOUR: %d times a mark and a line were in one picture and kept apart"), Clear);
		UE_LOG(LogHata, Display, TEXT("HATA_UI_TOUR %s: %d pictures, %d problems"), Failures ? TEXT("FAIL") : TEXT("PASS"), Pictures, Failures);
		FPlatformMisc::RequestExitWithStatus(false, Failures ? 1 : 0);
	}

	bool Asked(const TCHAR* Name) const                           // by -HataUiTourOnly
	{
		TArray<FString> Words;
		Only.ParseIntoArray(Words, TEXT(","));
		return Words.IsEmpty() || Words.ContainsByPredicate([Name](const FString& Word) { return FString(Name).Contains(Word); });
	}
	void Picture(const TCHAR* Name, float Wait, TFunction<void()> Do, TArray<FString> Reads = {}, TFunction<void()> After = {})
	{
		if (!Asked(Name))
		{
			return;
		}
		Steps.Add({Name, Wait, MoveTemp(Do), true, MoveTemp(Reads), MoveTemp(After)});
	}
	void Then(float After, TFunction<void()> Do)
	{
		Steps.Add({TEXT("wait"), After, [] {}, false});
		Steps.Add({TEXT("step"), 0.0f, MoveTemp(Do), false});
	}

	// ---- The stage ----------------------------------------------------------------------------------------------------------

	void Prepare()
	{
		Session.Reset(NewObject<UHataUiTourSession>(Screens->GetGameInstance()));
		const FString Problem = Session->Load();
		Check(Problem.IsEmpty(), Problem.IsEmpty() ? FString(TEXT("the shipped data loads")) : Problem);
		Ui->TourSession = Session.Get();
		for (const TCHAR* Name : {TEXT("review_b_day_exterior.jpg"), TEXT("review_c_night_combat.jpg")})
		{
			UTexture2D* Picture = FPaths::FileExists(Folder / Name) ? FImageUtils::ImportFileAsTexture2D(Folder / Name) : nullptr;
			Backs.Add(TStrongObjectPtr<UTexture2D>(Picture));
		}
		APlayerController* Player = Ui->Player();
		const APawn* Pawn = Player->GetPawn();
		Feet = Pawn->GetActorLocation() - FVector(0.0, 0.0, 90.0);
		UWorld* World = Pawn->GetWorld();
		Camera = World->SpawnActor<ACameraActor>(Feet + FVector(-440.0, 60.0, 215.0), FRotator(CameraPitch, 0.0, 0.0));
		Player->SetViewTarget(Camera.Get());
		Arena = World->SpawnActor<AHataUiTourArena>();
		Walk();
		WalkOn();
		WalkFurther();
	}

	// The same for chapter 2, where doors warn and a run begins with a boon. ChapterOf and DoorOf are what the game itself calls.
	void WalkOn()
	{
		hata::Profile& Profile = Session->Edit();
		int32 Best = -1;
		for (std::uint64_t Seed = 1; Seed < 200; ++Seed)
		{
			Profile = hata::Profile();
			Profile.rank = hata::Rank::Ashigaru;
			for (const char* Flag : {"flag_ch1_goal", "flag_ch1_cleared"}) { Profile.SetFlag(Flag); }
			Profile.unlockedChapters.push_back("ch2");
			hata::RunDirector Director(Session->Content(), Profile);
			const hata::Result Began = Director.Begin("ch2", Seed);
			if (!Began.ok)
			{
				Check(false, TEXT("a run in chapter 2 begins: ") + HataUnits::ToText(Began.error));
				return;
			}
			if (Beginning.IsEmpty())
			{
				for (const hata::BoonDef& Boon : Director.StartOffers())
				{
					Beginning.Add({HataUnits::ToText(Boon.id), HataUnits::ToText(Boon.name), HataUnits::ToText(Boon.description), HataUnits::ToText(Boon.school), Boon.rarity, 0, true});
				}
			}
			for (int32 Step = 0; Step < 9; ++Step)
			{
				const std::vector<hata::RoomChoice> Ways = Director.Doors();
				if (Ways.empty()) { break; }
				TArray<FHataDoor> These;
				int32 Worth = 0;
				for (const hata::RoomChoice& Way : Ways)
				{
					These.Add(UHataScreens::DoorOf(*Session, Way));
					Worth += These.Last().Risk.IsEmpty() ? 0 : 100 + These.Last().Risk.Len() * 4;
					Worth += These.Last().Behind.Len();
				}
				if (Ways.size() > 1 && Worth > Best)
				{
					Best = Worth;
					Risky = These;
				}
				Director.Enter(Ways[Seed % Ways.size()].roomId);
				const std::vector<hata::BoonDef> Boons = Director.Offers();
				if (!Boons.empty() && Director.Price(Boons.front()) == 0) { Director.Take(Boons.front().id); }
			}
		}
		const hata::ChapterStory* Story = Session->StoryOf("ch2");
		Check(Story && HataUnits::ToText(Story->goal) == ChapterGoal(), TEXT("chapter 2 leads where the tour believes it does"));
		Check(Beginning.Num() == 3, FString::Printf(TEXT("a run in chapter 2 begins with a choice of three (%d)"), Beginning.Num()));
		Check(Risky.ContainsByPredicate([](const FHataDoor& Door) { return !Door.Risk.IsEmpty(); }) && Risky.ContainsByPredicate([](const FHataDoor& Door) { return !Door.Behind.IsEmpty(); }), TEXT("a door in chapter 2 warns, and says who stands behind it"));
		hata::Profile::ChapterTime Tried;
		Tried.id = "ch2";
		Tried.attempts = 4;
		Profile.times = {Tried};
		Profile.run = hata::RunState();
		for (const char* Chapter : {"ch1", "ch2"}) { Chapters.Add(UHataScreens::ChapterOf(*Session, Chapter)); }
		Check(Chapters[0].bDone && !Chapters[1].bDone && !Chapters[1].Name.IsEmpty() && !Chapters[1].Reward.IsEmpty(), TEXT("the ferry knows which chapters are done: ") + Chapters[0].Behind + TEXT(" / ") + Chapters[1].Behind);
	}

	// Plays the first rooms of a run by the real rules, until doors, offers and a shop have been seen.
	void Walk()
	{
		hata::Profile& Profile = Session->Edit();
		for (std::uint64_t Seed = 1; Seed < 60 && (Doors.Num() < 2 || Offers.IsEmpty() || Goods.IsEmpty()); ++Seed)
		{
			Profile = hata::Profile();
			Profile.SetFlag("flag_ch1_goal");
			hata::RunDirector Director(Session->Content(), Profile);
			if (!Director.Begin("ch1", Seed).ok)
			{
				break;
			}
			for (int32 Step = 0; Step < 8; ++Step)
			{
				const std::vector<hata::RoomChoice> Ways = Director.Doors();
				if (Ways.empty()) { break; }
				if (Doors.Num() < static_cast<int32>(Ways.size()))
				{
					Doors.Reset();
					for (const hata::RoomChoice& Way : Ways) { Doors.Add({HataUnits::ToText(Way.roomId), RoomName(Way.roomId), HataUnits::ToText(Way.rewardPreview), Way.kind}); }
				}
				const auto Shop = std::find_if(Ways.begin(), Ways.end(), [](const hata::RoomChoice& Way) { return Way.kind == hata::RoomKind::Shop; });
				Director.Enter(Shop != Ways.end() ? Shop->roomId : Ways.front().roomId);
				const std::vector<hata::BoonDef> Boons = Director.Offers();
				if (Boons.empty()) { continue; }
				const bool bShop = Director.Price(Boons.front()) > 0;
				TArray<FHataCard>& Into = bShop ? Goods : Offers;
				if (bShop)
				{
					int32 Dearest = 0;
					for (const hata::BoonDef& Boon : Boons) { Dearest = FMath::Max(Dearest, Director.Price(Boon)); }
					Profile.run.coins = Dearest - 1;               // so that one of them is out of reach
				}
				const auto Longest = [](const TArray<FHataCard>& Cards) { int32 Most = 0; for (const FHataCard& Card : Cards) { Most = FMath::Max(Most, Card.Body.Len()); } return Most; };
				TArray<FHataCard> Cards;
				for (const hata::BoonDef& Boon : Boons)
				{
					Cards.Add({HataUnits::ToText(Boon.id), HataUnits::ToText(Boon.name), HataUnits::ToText(Boon.description), HataUnits::ToText(Boon.school), Boon.rarity, Director.Price(Boon), Profile.run.coins >= Director.Price(Boon)});
				}
				if (Longest(Cards) > Longest(Into))
				{
					Into = Cards;
					(bShop ? GoodsCoins : OffersCoins) = Profile.run.coins;
				}
				if (!bShop) { Director.Take(Boons.front().id); }
			}
		}
		Check(Doors.Num() >= 2 && Offers.Num() == 3 && Goods.Num() > 0, FString::Printf(TEXT("a run offers doors (%d), boons (%d) and goods (%d)"), Doors.Num(), Offers.Num(), Goods.Num()));
	}

	FString RoomName(const std::string& Id) const
	{
		for (const hata::ChapterDef& Chapter : Session->Content().chapters)
		{
			for (const hata::RoomDef& Room : Chapter.rooms) { if (Room.id == Id) { return HataUnits::ToText(Room.name); } }
		}
		return HataUnits::ToText(Id);
	}

	const hata::EnemyDef* Mind(const char* Id) const
	{
		for (const hata::EnemyDef& Def : Session->Enemies()) { if (Def.fighter.id == Id) { return &Def; } }
		return &Session->Enemies()[0];
	}
	const hata::FighterDef* Enemy(const char* Id) const
	{
		for (const hata::EnemyDef& Def : Session->Enemies()) { if (Def.fighter.id == Id) { return &Def.fighter; } }
		return &Session->Enemies()[0].fighter;
	}

	// 0 the bright picture, 1 the dark one, 2 nothing but a bright sky, -1 the level itself
	void Back(int32 Index)
	{
		UTexture2D* Picture = Backs.IsValidIndex(Index) ? Backs[Index].Get() : nullptr;
		Ui->Backdrop.Reset();
		if (Index == 2)
		{
			Ui->Backdrop = MakeShared<FSlateColorBrush>(HataColour::Hex(0xE4EEF4));
		}
		if (Picture)
		{
			Ui->Backdrop = MakeShared<FSlateBrush>();
			Ui->Backdrop->SetResourceObject(Picture);
			Ui->Backdrop->DrawAs = ESlateBrushDrawType::Image;
		}
	}

	TArray<FHataLine> Scene(const char* Name)
	{
		TArray<FHataLine> Out;
		hata::Profile Fresh;
		Fresh.run.chapterId = "ch1";
		for (const hata::LineDef* Line : hata::SelectScene(Session->Script(), Fresh, hata::RunSummary(), Name))
		{
			Out.Add({HataUnits::ToText(Line->speaker), HataUnits::ToText(Line->text)});
		}
		return Out;
	}
	TArray<FHataLine> LongestLines(int32 Number)
	{
		TArray<FHataLine> Out;
		for (const hata::LineDef& Line : Session->Script()) { Out.Add({HataUnits::ToText(Line.speaker), HataUnits::ToText(Line.text)}); }
		Out.Sort([](const FHataLine& A, const FHataLine& B) { return A.Text.Len() > B.Text.Len(); });
		Out.SetNum(FMath::Min(Out.Num(), Number));
		return Out;
	}

	void RunAt(int32 Depth, const char* Room, int32 Boons, float HealthNow)
	{
		hata::RunState& Run = Session->Run();
		Run.active = true;
		Run.chapterId = std::string_view(Room).starts_with("room_ch5") ? "ch5" : std::string_view(Room).starts_with("room_ch4") ? "ch4" : std::string_view(Room).starts_with("room_ch3") ? "ch3" : std::string_view(Room).starts_with("room_ch2") ? "ch2" : "ch1";
		Run.roomId = Room;
		Run.depth = Depth;
		Run.health = HealthNow;
		Run.boons.clear();
		Run.paces = 0.0f;
		for (const hata::BoonDef& Boon : Session->Content().boons) { if (static_cast<int32>(Run.boons.size()) < Boons) { Run.boons.push_back(Boon.id); } }
		Ui->Refresh();
	}
	void Fight(TConstArrayView<FHataUiTourFoe> Foes, int32 Ticks, int32 Locked = 0, const hata::BossDef* Boss = nullptr)
	{
		Arena->Stage(*Session, Feet, 0.0, Foes, Ticks, Boss);
		Ui->TourLock = Locked;
		Ui->TourPoints.clear();
		Ui->TourPointOf.Reset();
		Screens->ShowHud(nullptr);
		Screens->ShowHud(Arena.Get());
	}
	void Text(float Scale)
	{
		FHataUiSettings Plain = FHataUiSettings::Get();
		Plain.TextScale = Scale;
		FHataUiSettings::Set(Plain, false);
	}
	void Close()                                                  // leaves no screen behind
	{
		if (Ui->Screen()) { Ui->Answer(Ui->Screen()->Neutral()); }
	}
	static void Press(const FKey& Key, bool bRelease = true)
	{
		FSlateApplication::Get().ProcessKeyDownEvent(FKeyEvent(Key, FModifierKeysState(), 0, false, 0, 0));
		if (bRelease) { FSlateApplication::Get().ProcessKeyUpEvent(FKeyEvent(Key, FModifierKeysState(), 0, false, 0, 0)); }
	}
	static void Pad(const FKey& Key)
	{
		const FPlatformUserId User = FPlatformUserId::CreateFromInternalId(0);
		const FInputDeviceId Device = FInputDeviceId::CreateFromInternalId(0);
		FSlateApplication::Get().OnControllerButtonPressed(Key.GetFName(), User, Device, false);
		FSlateApplication::Get().OnControllerButtonReleased(Key.GetFName(), User, Device, false);
	}
	bool Mouse(int32 Zone, bool bClick)
	{
		FVector2D Place;
		if (!Ui->ZoneOnScreen(Zone, Place))
		{
			UE_LOG(LogHata, Warning, TEXT("HATA_UI_TOUR: the screen has not drawn zone %d"), Zone);
			return false;
		}
		FSlateApplication& Slate = FSlateApplication::Get();
		const TSet<FKey> None, Left = {EKeys::LeftMouseButton};
		const FWidgetPath Under = Slate.LocateWindowUnderMouse(Place, Slate.GetInteractiveTopLevelWindows());
		if (!Under.IsValid())
		{
			UE_LOG(LogHata, Warning, TEXT("HATA_UI_TOUR: no window at %s"), *Place.ToString());
			for (const TSharedRef<SWindow>& Window : Slate.GetInteractiveTopLevelWindows())
			{
				UE_LOG(LogHata, Warning, TEXT("HATA_UI_TOUR: window '%s' at %s, size %s, visible %d, accepts input %d"), *Window->GetTitle().ToString(),
					*Window->GetPositionInScreen().ToString(), *Window->GetSizeInScreen().ToString(), Window->IsVisible(), Window->AcceptsInput());
			}
			return false;
		}
		Slate.RoutePointerMoveEvent(Under, FPointerEvent(0, Place, Place - FVector2D(9.0, 9.0), None, FKey(), 0.0f, FModifierKeysState()), false);
		if (bClick)
		{
			Slate.RoutePointerDownEvent(Under, FPointerEvent(0, Place, Place, Left, EKeys::LeftMouseButton, 0.0f, FModifierKeysState()));
			Slate.RoutePointerUpEvent(Under, FPointerEvent(0, Place, Place, None, EKeys::LeftMouseButton, 0.0f, FModifierKeysState()));
		}
		return true;
	}

	// Somebody who writes: on every frame he pushes where the page wants it, with real input events. Away: just the other way.
	enum class EPull : uint8 { None, Stick, Keys, Mouse, Away };
	void WriteOn(EPull How)
	{
		FSlateApplication& Slate = FSlateApplication::Get();
		FVector2D Way = FVector2D::ZeroVector;
		if (How == EPull::None || !Ui->Screen() || !Ui->Screen()->PushWanted(Way)) { Way = FVector2D::ZeroVector; }
		if (How == EPull::Away) { Way *= -1.0; }
		const FVector2D Stick = How == EPull::Stick || How == EPull::Away ? Way : FVector2D::ZeroVector;
		const FPlatformUserId User = FPlatformUserId::CreateFromInternalId(0);
		const FInputDeviceId Device = FInputDeviceId::CreateFromInternalId(0);
		if (bStick || !Stick.IsZero())
		{
			Slate.OnControllerAnalog(EKeys::Gamepad_LeftX.GetFName(), User, Device, static_cast<float>(Stick.X));
			Slate.OnControllerAnalog(EKeys::Gamepad_LeftY.GetFName(), User, Device, static_cast<float>(-Stick.Y));
			bStick = !Stick.IsZero();
		}
		const FKey Keys[] = {EKeys::Left, EKeys::Right, EKeys::Up, EKeys::Down};
		const bool bWanted[] = {Way.X < -0.38, Way.X > 0.38, Way.Y < -0.38, Way.Y > 0.38};
		for (int32 I = 0; I < 4; ++I)
		{
			const bool bNow = How == EPull::Keys && bWanted[I];
			if (bNow != bKeys[I])
			{
				const FKeyEvent Event(Keys[I], FModifierKeysState(), 0, false, 0, 0);
				if (bNow) { Slate.ProcessKeyDownEvent(Event); } else { Slate.ProcessKeyUpEvent(Event); }
				bKeys[I] = bNow;
			}
		}
		if (How == EPull::Mouse || bGrip) { Pen(Way * 7.0, How == EPull::Mouse); }
	}
	// The mouse with its button held, moved by so much.
	void Pen(const FVector2D& By, bool bHold)
	{
		FSlateApplication& Slate = FSlateApplication::Get();
		const TSet<FKey> None, Left = {EKeys::LeftMouseButton};
		const TArray<TSharedRef<SWindow>> Windows = Slate.GetInteractiveTopLevelWindows();
		if (Windows.IsEmpty()) { return; }
		const FVector2D Place = FVector2D(Windows.Last()->GetPositionInScreen()) + FVector2D(Windows.Last()->GetSizeInScreen()) * 0.5;
		const FWidgetPath Under = Slate.LocateWindowUnderMouse(Place, Windows);
		if (!Under.IsValid()) { return; }
		if (bHold && !bGrip) { Slate.RoutePointerDownEvent(Under, FPointerEvent(0, Place, Place, Left, EKeys::LeftMouseButton, 0.0f, FModifierKeysState())); }
		if (!By.IsZero()) { Slate.RoutePointerMoveEvent(Under, FPointerEvent(0, Place + By, Place, bHold ? Left : None, FKey(), 0.0f, FModifierKeysState()), false); }
		if (!bHold && bGrip) { Slate.RoutePointerUpEvent(Under, FPointerEvent(0, Place, Place, None, EKeys::LeftMouseButton, 0.0f, FModifierKeysState())); }
		bGrip = bHold;
	}
	void Writes(const TCHAR* Name, float Strokes, float Wait, TFunction<void()> Do, TArray<FString> Reads = {}, TFunction<void()> After = {})
	{
		const int32 Before = Steps.Num();
		Picture(Name, Wait, MoveTemp(Do), MoveTemp(Reads), MoveTemp(After));
		if (Steps.Num() > Before) { Steps.Last().Strokes = Strokes; }
	}

	// ---- The programme --------------------------------------------------------------------------------------------------------

	void Plan()
	{
		const TFunction<void(int32)> Ignore = [](int32) {};
		const TFunction<void()> Nothing = [] {};

		Picture(TEXT("title_new"), 2.6f, [=, this] { Screens->ShowTitle(false, FString(), [](EHataTitle) {}); });
		Picture(TEXT("title_problem"), 2.6f, [=, this] { Screens->ShowTitle(true, TEXT("存档损坏，已改用上一份备份。损坏的文件会保留，不会被覆盖。"), [](EHataTitle) {}); });
		Picture(TEXT("title_confirm"), 0.6f, [this] { Screens->ShowTitle(true, FString(), [](EHataTitle) {}); Ui->Screen()->Age = 3.0f; Press(EKeys::Down); Press(EKeys::Enter); });
		Picture(TEXT("options"), 0.6f, [this] { Screens->ShowTitle(true, FString(), [](EHataTitle) {}); Ui->Screen()->Age = 3.0f; Press(EKeys::Down); Press(EKeys::Down); Press(EKeys::Enter); Press(EKeys::Down); });
		Picture(TEXT("options_gamepad"), 0.6f, [this] { Ui->Watcher().Pretend(EHataDevice::PlayStation); for (int32 I = 0; I < 5; ++I) { Pad(EKeys::Gamepad_DPad_Down); } });

		Picture(TEXT("options_help"), 0.4f, [this] { Ui->Watcher().Pretend(EHataDevice::Keyboard); Press(EKeys::Down); });
		Picture(TEXT("credits"), 0.8f, [this] { OpenCredits(); });
		Picture(TEXT("credits_middle"), 0.8f, [this] { Press(EKeys::PageDown); });
		Picture(TEXT("credits_licence_gamepad"), 0.8f, [this] { Ui->Watcher().Pretend(EHataDevice::Xbox); for (int32 I = 0; I < 11; ++I) { Pad(EKeys::Gamepad_DPad_Down); } });

		Picture(TEXT("credits_font_licence"), 0.8f, [this] { for (int32 I = 0; I < 13; ++I) { Pad(EKeys::Gamepad_DPad_Down); } });

		Picture(TEXT("dialogue_black"), 2.6f, [=, this] { Ui->Watcher().Pretend(EHataDevice::Keyboard); Close(); Screens->Fade(true, 0.0f, Nothing); Screens->ShowDialogue(Scene("intro"), Nothing); });
		Picture(TEXT("dialogue_bright"), 1.0f, [=, this] { Screens->Fade(false, 0.0f, Nothing); Back(0); Screens->ShowDialogue(Scene("hub"), Nothing); });
		Picture(TEXT("dialogue_dark_long"), 3.6f, [=, this] { Back(1); Screens->ShowDialogue(LongestLines(12), Nothing); });
		Picture(TEXT("dialogue_log"), 0.5f, [this] { for (int32 I = 0; I < 14; ++I) { Press(EKeys::Enter); } Press(EKeys::L); });
		Picture(TEXT("dialogue_blank_page"), 2.0f, [=, this] { Back(0); Screens->ShowDialogue({{TEXT("寂舟"), TEXT("你看，一片白。这不用认字。"), true}}, Nothing); });

		Picture(TEXT("cards_bright"), 1.0f, [=, this] { Back(0); Screens->ShowCards(Offers, OffersCoins, true, Ignore); });
		Picture(TEXT("cards_shop_dark"), 1.0f, [=, this] { Back(1); Screens->ShowCards(Goods, GoodsCoins, true, Ignore); Press(EKeys::Right); });
		Picture(TEXT("cards_gamepad"), 1.0f, [=, this] { Ui->Watcher().Pretend(EHataDevice::Xbox); Screens->ShowCards(Offers, OffersCoins, false, Ignore); Pad(EKeys::Gamepad_DPad_Right); Pad(EKeys::Gamepad_DPad_Right); });
		Picture(TEXT("doors_bright"), 1.6f, [=, this] { Ui->Watcher().Pretend(EHataDevice::Keyboard); Back(0); Screens->ShowDoors(Doors, Ignore); });
		Picture(TEXT("doors_dark"), 1.6f, [=, this] { Back(1); Screens->ShowDoors(Doors, Ignore); Press(EKeys::Right); });

		Picture(TEXT("start_bright"), 1.0f, [=, this] { Back(0); Screens->ShowStart(Beginning, true, Ignore); });
		Picture(TEXT("start_playstation"), 1.0f, [=, this] { Back(1); Ui->Watcher().Pretend(EHataDevice::PlayStation); Screens->ShowStart(Beginning, false, Ignore); Pad(EKeys::Gamepad_DPad_Right); });
		Picture(TEXT("doors_risk_bright"), 1.6f, [=, this] { Ui->Watcher().Pretend(EHataDevice::Keyboard); Back(0); Screens->ShowDoors(Risky, Ignore); });
		Picture(TEXT("doors_risk_dark"), 1.6f, [=, this] { Back(1); Ui->Watcher().Pretend(EHataDevice::Xbox); Screens->ShowDoors(Risky, Ignore); Pad(EKeys::Gamepad_DPad_Right); });
		Picture(TEXT("chapters_two"), 1.2f, [=, this] { Ui->Watcher().Pretend(EHataDevice::Keyboard); Back(0); Screens->ShowChapters(Chapters, Ignore); Press(EKeys::Right); });
		Picture(TEXT("chapters_five"), 1.2f, [=, this] { Back(1); Ui->Watcher().Pretend(EHataDevice::Xbox); Screens->ShowChapters(FiveChapters(), Ignore); });

		// What he is sent for, and what he wants himself after the night in the temple. The card of a room tells the one or the other.
		for (const bool bAfter : {false, true})
		{
			Picture(bAfter ? TEXT("goal_after_the_temple") : TEXT("goal_of_the_lord"), 2.2f, [=, this]
			{
				Close();
				Back(0);
				Session->Edit() = hata::Profile();
				AsHatamoto("room_ch4_bamboo_line", 8, 96.0f);
				if (bAfter) { Session->Edit().SetFlag("flag_ch4_betrayed"); }
				Ui->Refresh();
				Fight({}, 0, hata::kNoFighter);
			}, {}, [=, this]
			{
				const hata::ChapterStory& Story = *Session->StoryOf("ch4");
				const FString Wanted = HataUnits::ToText(bAfter ? Story.nextGoal : Story.goal);
				Check(!Wanted.IsEmpty() && Ui->Seen.Words.ContainsByPredicate([&Wanted](const FHataWords& One) { return One.Words == Wanted; }), TEXT("the card of the room tells what he wants now"));
			});
		}
		Picture(TEXT("hud_room_name"), 2.2f, [this] { Ui->Watcher().Pretend(EHataDevice::Keyboard); Close(); Back(0); Session->Edit() = hata::Profile(); Session->Edit().SetFlag("flag_ch1_goal"); Session->Run().coins = 24; RunAt(1, "room_ch1_village_gate", 0, 100.0f); Fight({}, 0, hata::kNoFighter); }, {}, [this] { Check(Ui->Seen.Words.ContainsByPredicate([this](const FHataWords& One) { return !Ui->Facts().Goal.IsEmpty() && One.Words == Ui->Facts().Goal; }), TEXT("a room without a goal of its own tells where the chapter leads")); });
		Picture(TEXT("hud_prompt"), 4.2f, [this] { Screens->ShowPrompt(TEXT("[E] 交谈")); });
		Picture(TEXT("hud_marks_bright"), 0.9f, [this] { Screens->ShowPrompt(FString()); Back(0); StageMarks(); });
		Picture(TEXT("hud_marks_dark"), 0.9f, [this] { Back(1); StageMarks(); });
		Picture(TEXT("hud_marks_level"), 0.9f, [this] { Back(-1); StageMarks(); });
		Picture(TEXT("lesson_walk"), 0.6f, [this] { Close(); Back(0); StageMarks(); Ui->Lessons().Pretend(EHataLesson::Walk); });
		Picture(TEXT("lesson_strike"), 0.6f, [this] { Ui->Lessons().Pretend(EHataLesson::Strike); });
		Picture(TEXT("lesson_walk_xbox"), 0.6f, [this] { Ui->Watcher().Pretend(EHataDevice::Xbox); Ui->Lessons().Pretend(EHataLesson::Walk); });
		Picture(TEXT("lesson_strike_xbox"), 0.6f, [this] { Ui->Lessons().Pretend(EHataLesson::Strike); });
		Then(0.0f, [this] { Ui->Watcher().Pretend(EHataDevice::Keyboard); });
		Picture(TEXT("lesson_dodge"), 0.6f, [this] { Close(); Back(0); StageMarks(); Ui->Lessons().Pretend(EHataLesson::Dodge); });
		Picture(TEXT("lesson_guard"), 0.6f, [this] { Back(1); StageMarks(); Ui->Lessons().Pretend(EHataLesson::Guard); });
		Picture(TEXT("lesson_thrust"), 0.6f, [this] { Ui->Lessons().Pretend(EHataLesson::Thrust); });
		Picture(TEXT("lesson_stamina_prompt"), 0.6f, [this] { Screens->ShowPrompt(TEXT("[E] 取得恩赐")); Ui->Lessons().Pretend(EHataLesson::Stamina); });
		Picture(TEXT("lesson_reward_playstation"), 0.6f, [this] { Ui->Watcher().Pretend(EHataDevice::PlayStation); Ui->Lessons().Pretend(EHataLesson::Reward); });
		Then(0.0f, [this] { Screens->ShowPrompt(FString()); Ui->Watcher().Pretend(EHataDevice::Keyboard); });
		Picture(TEXT("hud_low_health"), 4.4f, [this]
		{
			Back(1);
			Session->Edit().rank = hata::Rank::Ashigaru;
			RunAt(6, "room_ch1_bamboo_path", 9, 21.0f);
			Ui->Watcher().Pretend(EHataDevice::Xbox);
			const FHataUiTourFoe Foes[] = {{Enemy("enemy_charger"), 4.0, -1.6, "move_charger_rush", 0, 0.4f, 0.7f}, {Enemy("enemy_ashigaru_swarmer"), 3.4, 1.8, nullptr, 0, 0.6f, 1.0f, false, true}};
			Fight(Foes, 30, 1);
			Arena->Hero()->posture = 84.0f;
			Arena->Hero()->stamina = 11.0f;
		});
		Picture(TEXT("hud_boss_dark"), 2.4f, [this] { StageBoss(1, 0.61f, 0.45f, "move_gonzo_sweep", 34, false); });
		Picture(TEXT("hud_boss_bright"), 2.4f, [this] { StageBoss(0, 0.30f, 1.0f, nullptr, 2, true); });
		Picture(TEXT("hud_boss_now"), 2.4f, [this] { StageBoss(0, 0.9f, 0.2f, "move_gonzo_smash", 41, false); });

		// The words in the corners, where nothing but a bright sky is behind them.
		Picture(TEXT("hud_sky"), 4.4f, [this] { StageMarks(); Back(2); Arena->Hero()->phase = hata::Phase::Idle; }, Corners());
		Picture(TEXT("hud_sky_boons"), 4.4f, [this] { StageSky(); }, {TEXT("左吉"), TEXT("足轻"), TEXT("架枪"), TEXT("锁定"), TEXT("长枪连刺"), TEXT("长枪突进"), TEXT("长枪重砸")}, [this] { SeeBoons(); });
		Picture(TEXT("hud_sky_name"), 2.2f, [this] { Screens->ShowHud(nullptr); Back(2); Session->Edit() = hata::Profile(); Session->Edit().SetFlag("flag_ch1_goal"); Session->Run().coins = 24; RunAt(1, "room_ch1_village_gate", 0, 100.0f); Fight({}, 0, hata::kNoFighter); }, {TEXT("倒塌的村门"), TEXT("左吉"), TEXT("农民"), TEXT("文"), TEXT("24")}, [this] { SeeGoal(); });
		// Somebody whom he has struck stands exactly under the name. In the second picture the name has gone, and his bar is back.
		Picture(TEXT("hud_name_over_foe"), 1.9f, [this] { Screens->ShowHud(nullptr); Back(1); Session->Edit().SetFlag("flag_ch1_goal"); RunAt(1, "room_ch1_village_gate", 0, 100.0f); const FHataUiTourFoe Foes[] = {{Enemy("enemy_ashigaru_swarmer"), 5.4, 0.7, nullptr, 0, 0.5f, 0.3f}}; Fight(Foes, 2, hata::kNoFighter); }, {}, [this] { SeeGoal(); Check(Ui->Fight().BarsAside() == 1, TEXT("the bar over a head makes way for the name of the room")); });
		Picture(TEXT("hud_name_gone"), 3.2f, [] {}, {}, [this] { Check(Ui->Fight().BarsAside() == 0, TEXT("and comes back when it has gone")); });
		Picture(TEXT("hud_boss_two"), 2.4f, [this] { StageTwo(1.0f); }, {}, [this] { SeeOneBar(); });
		Picture(TEXT("hud_boss_two_one_left"), 2.4f, [this] { StageTwo(0.0f); }, {}, [this] { SeeOneBar(); });

		// Chapter 2. Encounters, the rows of guns and a hold are set here by hand; in the game they come from the core.
		Picture(TEXT("ch2_marks"), 0.9f, [this] { Close(); StageGuns(0); });
		Picture(TEXT("ch2_marks_dark"), 0.9f, [this] { StageGuns(1); });
		Picture(TEXT("ch2_guard_wait"), 4.4f, [this] { StageGoal(0, "room_ch2_range", 0.0f, 0, 1320); });
		Picture(TEXT("ch2_guard"), 0.8f, [this] { StageGoal(-2, "room_ch2_range", 0.56f, 0, 580); });
		Picture(TEXT("ch2_guard_left"), 0.8f, [this] { StageGoal(-2, "room_ch2_range", 0.0f, 0, 0); });
		Picture(TEXT("ch2_warn_hold"), 4.4f, [this] { StageGoal(1, "room_ch2_sugino", 0.6f, 1, 560); Screens->ShowPrompt(TEXT("[E] 敲门"), true); });
		Picture(TEXT("ch2_warn_behind"), 4.4f, [this] { StageKnock(); });      // somebody charges at his back while he knocks
		Picture(TEXT("ch2_warn_behind_said"), 0.8f, [this] { Screens->ShowSaid(TEXT("村人"), TEXT("不打旗的兵，我可不开！……你说什么？要烧？"), 20.0f); });
		Then(0.0f, [this] { Screens->ShowSaid(FString(), FString(), 0.0f); });
		Picture(TEXT("ch2_warn_torches"), 0.8f, [this] { StageGoal(1, "room_ch2_sugino", 0.0f, 4, 0); Screens->ShowPrompt(FString()); });
		Picture(TEXT("ch2_warn_name"), 1.6f, [this] { Screens->ShowHud(nullptr); StageGoal(0, "room_ch2_sugino", 0.0f, 0, 860); }, {TEXT("杉野村"), TEXT("还得敲开三户"), TEXT("!") + ChapterGoal()});
		// Under nothing but a bright sky, where words are lost most easily.
		Picture(TEXT("ch2_sky_guard"), 4.4f, [this] { StageGoal(2, "room_ch2_range", 0.0f, 0, 1320); }, {TEXT("站哨"), TEXT("走进圈里，站着别动")});
		Picture(TEXT("ch2_sky_guard_left"), 0.8f, [this] { StageGoal(-2, "room_ch2_range", 0.0f, 0, 0); }, {TEXT("离了哨位，他们上来拦你了")});
		Picture(TEXT("ch2_sky_warn"), 4.4f, [this] { StageGoal(2, "room_ch2_sugino", 0.0f, 5, 0); }, {TEXT("报信"), TEXT("全村都叫醒了"), TEXT("火把进村了")});
		Picture(TEXT("ch2_sky_rows"), 2.4f, [this] { StageGensai(2, 0.52f, 3, false); }, {TEXT("灰石城铁炮头"), TEXT("一列"), TEXT("二列"), TEXT("三列"), TEXT("点火"), TEXT("装药"), TEXT("哑了")}, [this] { SeeRacks(); });
		Picture(TEXT("ch2_sky_count"), 2.4f, [this] { StageGensai(2, 0.92f, 1, false); }, {TEXT("装药")});
		Picture(TEXT("ch2_boss_count"), 2.4f, [this] { StageGensai(1, 0.92f, 1, false); }, {TEXT("装药")});
		Picture(TEXT("ch2_boss_lit"), 2.4f, [this] { StageGensai(1, 0.92f, 1, true); });
		Picture(TEXT("ch2_boss_rows"), 2.4f, [this] { StageGensai(0, 0.52f, 3, false); }, {TEXT("装药")}, [this] { Check(Ui->Fight().InkGone() < 0.01f, TEXT("the ground under the three rows is there while the gunner stands below it")); SeeRacks(); });
		// The camera looks down on him, so that his head is behind the block. The picture behind does not turn with it.
		Picture(TEXT("ch2_boss_behind"), 2.4f, [this] { StageGensai(0, 0.52f, 3, false); Look(-25.0f); }, {}, [this] { Check(Ui->Fight().InkGone() > 0.99f, TEXT("it gives way when his head is behind it")); Look(CameraPitch); });
		// As far away as in the room of the boss: the tops of the racks are behind the count, their feet below it.
		Picture(TEXT("ch2_boss_racks"), 2.4f, [this] { StageGensai(2, 0.52f, 3, false, nullptr, 16.0f); Look(-18.0f); }, {TEXT("一列"), TEXT("二列")}, [this] { SeeRacks(); Look(CameraPitch); });
		Picture(TEXT("ch2_boss_close"), 2.4f, [this] { StageGensai(0, 0.52f, 3, false, "move_gensai_push"); });      // his mark must not lie on the count
		Picture(TEXT("ch2_held"), 0.6f, [this] { StageHeld(0, 90, 30, 60.0f, 0); });
		Picture(TEXT("ch2_held_behind"), 0.6f, [this] { StageHeld(1, 90, 30, 60.0f, 0, true); });
		Picture(TEXT("ch2_held_tired"), 0.6f, [this] { StageHeld(1, 90, 12, 9.0f, 0); });
		Picture(TEXT("ch2_held_torn"), 0.6f, [this] { StageHeld(1, 30, 9, 40.0f, 0); });
		Picture(TEXT("ch2_slowed_xbox"), 0.6f, [this] { Ui->Watcher().Pretend(EHataDevice::Xbox); StageHeld(0, 0, 0, 60.0f, 80); });
		Picture(TEXT("ch2_grazed"), 0.6f, [this] { Ui->Watcher().Pretend(EHataDevice::Keyboard); StageGrazed(); });
		Picture(TEXT("ch2_lesson_lane"), 0.6f, [this] { StageGuns(1); Ui->Lessons().Pretend(EHataLesson::Lane); });
		Picture(TEXT("ch2_lesson_blast"), 0.6f, [this] { Ui->Lessons().Pretend(EHataLesson::Blast); });
		Picture(TEXT("ch2_lesson_heavy"), 0.6f, [this] { Ui->Lessons().Pretend(EHataLesson::Heavy); });
		Picture(TEXT("ch2_lesson_brace_playstation"), 0.6f, [this] { Ui->Watcher().Pretend(EHataDevice::PlayStation); Ui->Lessons().Pretend(EHataLesson::Brace); });

		// Chapter 3. He writes: with the stick, the mouse and the keys. The clock of the page stands still for nobody, so the ink is as wet as it is.
		Writes(TEXT("write_name_first"), 0.62f, 0.0f, [this] { Close(); Back(1); Pull = EPull::Mouse; Ui->Watcher().Pretend(EHataDevice::Keyboard); Page("write_ch3_kuzunoha_sakichi"); });
		Writes(TEXT("write_name_wet"), 8.55f, 0.0f, [] {});
		Writes(TEXT("write_name_rests"), 9.0f, 2.9f, [] {});
		Writes(TEXT("write_name_dry"), 11.55f, 0.0f, [this] { Pull = EPull::Keys; });
		Writes(TEXT("write_name_leaf"), 16.5f, 0.0f, [] {});
		Writes(TEXT("write_name_wrong"), 18.45f, 0.35f, [this] { Pull = EPull::Stick; Resting = EPull::Away; Ui->Watcher().Pretend(EHataDevice::Xbox); }, {}, [this] { Resting = EPull::None; WriteOn(EPull::None); });
		Writes(TEXT("write_name_long"), 18.75f, 0.0f, [this] { Pull = EPull::Stick; });
		Writes(TEXT("write_name_last"), 27.6f, 0.0f, [] {});
		Writes(TEXT("write_name_whole"), 28.0f, 1.5f, [] {});
		Writes(TEXT("write_saku_first"), 2.6f, 0.0f, [this] { Close(); Ui->Watcher().Pretend(EHataDevice::Keyboard); Pull = EPull::Stick; Page("write_ch3_saku"); });
		Writes(TEXT("write_saku_half"), 6.7f, 0.0f, [] {});
		Writes(TEXT("write_saku_last"), 9.7f, 0.0f, [] {});
		Writes(TEXT("write_saku_whole"), 10.0f, 1.3f, [] {});
		// The window goes behind another one while he pushes, and while he holds the key that leaves. Nobody hears the key come up again.
		Writes(TEXT("write_away_begin"), 0.4f, 0.1f, [this] { Close(); Pull = EPull::Keys; Page("write_ch3_kuzunoha_sakichi"); });
		Picture(TEXT("write_away_pushed"), 1.5f, [this] { WroteBefore = Written(); WriteOn(EPull::Keys); LookAway(); }, {}, [this] { Check(Written() >= 0.0f && Written() - WroteBefore < 0.02f, FString::Printf(TEXT("a key that was down when the window went behind writes nothing (%.3f, then %.3f)"), WroteBefore, Written())); });
		Picture(TEXT("write_away_left"), 1.8f, [this] { WroteBefore = Written(); Press(EKeys::Escape, false); LookAway(); }, {}, [this] { Check(Written() >= 0.0f && Written() - WroteBefore < 0.02f, FString::Printf(TEXT("nor does the key that leaves the page skip it (%.3f, then %.3f)"), WroteBefore, Written())); });
		Then(0.0f, [this] { Close(); });

		Beats3();
		Beats4();
		Beats5();

		Picture(TEXT("pause_now"), 0.7f, [this] { Ui->Watcher().Pretend(EHataDevice::Keyboard); Screens->ShowPause([](EHataPause) {}); }, {TEXT("旗本"), TEXT("宽旗"), TEXT("绣名")});
		Picture(TEXT("pause_controls"), 0.7f, [this] { Press(EKeys::Down); }, {TEXT("立旗")});
		Picture(TEXT("pause_controls_xbox"), 0.5f, [this] { Ui->Watcher().Pretend(EHataDevice::Xbox); });
		Picture(TEXT("pause_controls_playstation"), 0.5f, [this] { Ui->Watcher().Pretend(EHataDevice::PlayStation); });
		// A page that knows nothing yet, one that has seen the first room, one that has seen everything.
		Picture(TEXT("pause_signs_none"), 0.5f, [this] { Forget(); Ui->Watcher().Pretend(EHataDevice::Keyboard); Press(EKeys::Down); }, {TEXT("!寻常"), TEXT("!铁炮"), TEXT("!亮起的道"), TEXT("还没有遇上。打斗里头一回见到的记号，会记在这里。")});
		Picture(TEXT("pause_signs_first"), 0.5f, [this] { See({EHataSign::Normal, EHataSign::Heavy, EHataSign::Charge}); }, {TEXT("寻常"), TEXT("重击"), TEXT("冲锋"), TEXT("!铁炮"), TEXT("!亮起的道"), TEXT("!三个点"), TEXT("!喊人")});
		Picture(TEXT("pause_signs_all"), 0.5f, [this] { See(EverySign()); }, {TEXT("寻常"), TEXT("不可挡"), TEXT("不可闪"), TEXT("箭"), TEXT("铁炮"), TEXT("喊人"), TEXT("!报信的钟")}, [this] { SeeEverySign(0, false); });
		Picture(TEXT("pause_signs_on"), 0.3f, [this] { for (int32 I = 0; I < 2; ++I) { Press(EKeys::Right); } }, {TEXT("亮起的道"), TEXT("三个点")}, [this] { SeeEverySign(1, false); });
		Picture(TEXT("pause_signs_more"), 0.3f, [this] { for (int32 I = 0; I < 2; ++I) { Press(EKeys::Right); } }, {TEXT("举着的刀"), TEXT("背后的擦地声")}, [this] { SeeEverySign(1, false); });
		Picture(TEXT("pause_signs_end"), 0.3f, [this] { for (int32 I = 0; I < 14; ++I) { Press(EKeys::Right); } }, {TEXT("捕叉"), TEXT("绳"), TEXT("报信的钟"), TEXT("放平的薙刀"), TEXT("阵太鼓"), TEXT("旗杆上的格"), TEXT("两军争的旗")}, [this] { SeeEverySign(2, true); });
		Picture(TEXT("pause_boons"), 0.5f, [this] { Press(EKeys::Down); }, {TEXT("深桩"), TEXT("饵旗"), TEXT("背旗")});
		Picture(TEXT("pause_confirm"), 0.5f, [this] { Press(EKeys::Down); Press(EKeys::Down); Press(EKeys::Enter); });

		Picture(TEXT("pause_leave"), 0.5f, [this] { Press(EKeys::Escape); Press(EKeys::Down); });
		Picture(TEXT("pause_leave_confirm"), 0.5f, [this] { Press(EKeys::Enter); });

		Picture(TEXT("death"), 3.6f, [=, this] { hata::RunSummary Run; Run.chapterId = "ch1"; Run.killedBy = "enemy_charger"; Run.depth = 5; Run.activeTicks = 60 * 437; Run.foundClues = {"clue_ch1_well_rope", "clue_ch1_jizo_facing"}; Screens->ShowDeath(Run, TEXT("冲阵武者"), Nothing); });
		Picture(TEXT("death_boss"), 3.6f, [=, this] { hata::RunSummary Run; Run.chapterId = "ch1"; Run.killedBy = "boss_gonzo"; Run.depth = 9; Run.activeTicks = 60 * 1291; Screens->ShowDeath(Run, TEXT("鬼面"), Nothing); });
		Picture(TEXT("promotion_ashigaru"), 3.4f, [=, this] { Back(1); Screens->ShowPromotion(TEXT("农民"), TEXT("足轻"), TEXT("架枪：按住 F，站稳了迎击冲锋。让开，还是顶住，从此由你决定。"), Nothing); });
		Picture(TEXT("promotion_samurai"), 3.4f, [=, this] { Back(0); Screens->ShowPromotion(TEXT("足轻"), TEXT("武士"), TEXT("弹刀：在刀落下的一瞬按 Shift，以险换势。"), Nothing); });
		Picture(TEXT("death_gensai"), 3.6f, [=, this] { hata::RunSummary Run; Run.chapterId = "ch2"; Run.killedBy = "boss_gensai"; Run.depth = 10; Run.activeTicks = 60 * 1810; Screens->ShowDeath(Run, Session->NameOf("boss_gensai"), Nothing); });

		Then(0.0f, [this] { Text(1.3f); });
		Picture(TEXT("large_promotion"), 3.4f, [=, this] { Screens->ShowPromotion(TEXT("农民"), TEXT("足轻"), TEXT("架枪：按住 F，站稳了迎击冲锋。让开，还是顶住，从此由你决定。"), Nothing); });
		Picture(TEXT("large_cards"), 1.0f, [=, this] { Back(1); Screens->ShowCards(Goods, GoodsCoins, true, Ignore); });
		Picture(TEXT("large_dialogue"), 3.6f, [=, this] { Screens->ShowDialogue(LongestLines(3), Nothing); });
		Picture(TEXT("large_controls"), 0.8f, [this] { Screens->ShowPause([](EHataPause) {}); Press(EKeys::Down); });
		Picture(TEXT("large_signs"), 0.8f, [this] { See(EverySign()); Press(EKeys::Down); }, {TEXT("寻常"), TEXT("重击"), TEXT("!报信的钟")}, [this] { SeeEverySign(0, false); });
		Picture(TEXT("large_signs_on"), 0.3f, [this] { for (int32 I = 0; I < 2; ++I) { Press(EKeys::Right); } }, {TEXT("!寻常")}, [this] { SeeEverySign(1, false); });
		Picture(TEXT("large_signs_more"), 0.3f, [this] { for (int32 I = 0; I < 2; ++I) { Press(EKeys::Right); } }, {}, [this] { SeeEverySign(1, false); });
		Picture(TEXT("large_signs_then"), 0.3f, [this] { for (int32 I = 0; I < 2; ++I) { Press(EKeys::Right); } }, {}, [this] { SeeEverySign(1, false); });
		Picture(TEXT("large_signs_end"), 0.3f, [this] { for (int32 I = 0; I < 14; ++I) { Press(EKeys::Right); } }, {TEXT("阵太鼓"), TEXT("两军争的旗")}, [this] { SeeEverySign(2, true); });
		Picture(TEXT("large_boons"), 0.8f, [this] { Press(EKeys::Down); });
		Picture(TEXT("large_death"), 3.6f, [=, this] { hata::RunSummary Run; Run.chapterId = "ch1"; Run.killedBy = "enemy_charger"; Run.depth = 5; Run.activeTicks = 60 * 437; Run.foundClues = {"clue_ch1_well_rope", "clue_ch1_jizo_facing"}; Screens->ShowDeath(Run, TEXT("冲阵武者"), Nothing); });
		Picture(TEXT("large_hud"), 4.4f, [this] { Close(); StageMarks(); });
		Picture(TEXT("large_lesson_guard"), 0.4f, [this] { Ui->Lessons().Pretend(EHataLesson::Guard); });
		Picture(TEXT("large_death_gensai"), 3.6f, [=, this] { hata::RunSummary Run; Run.chapterId = "ch2"; Run.killedBy = "boss_gensai"; Run.depth = 10; Run.activeTicks = 60 * 1810; Screens->ShowDeath(Run, Session->NameOf("boss_gensai"), Nothing); });
		Picture(TEXT("large_promotion_samurai"), 3.4f, [=, this] { Screens->ShowPromotion(TEXT("足轻"), TEXT("武士"), TEXT("弹刀：在刀落下的一瞬按 Shift，以险换势。"), Nothing); });
		Picture(TEXT("large_doors_risk"), 1.6f, [=, this] { Back(1); Screens->ShowDoors(Risky, Ignore); });
		Picture(TEXT("large_chapters"), 1.2f, [=, this] { Screens->ShowChapters(FiveChapters(), Ignore); Press(EKeys::Right); });
		Picture(TEXT("large_options_help"), 0.5f, [this] { Screens->ShowTitle(true, FString(), [](EHataTitle) {}); Ui->Screen()->Age = 3.0f; for (int32 I = 0; I < 2; ++I) { Press(EKeys::Down); } Press(EKeys::Enter); for (int32 I = 0; I < static_cast<int32>(FHataOptions::Help); ++I) { Press(EKeys::Down); } });
		Picture(TEXT("large_credits"), 0.8f, [this] { OpenCredits(); });
		Picture(TEXT("large_ch2_rows"), 2.4f, [this] { Close(); StageGensai(1, 0.52f, 3, false); });
		Picture(TEXT("large_ch2_held"), 0.6f, [this] { StageHeld(1, 90, 30, 60.0f, 0); });
		Picture(TEXT("large_ch2_guard"), 4.4f, [this] { StageGoal(0, "room_ch2_range", 0.30f, 0, 900); });
		Picture(TEXT("large_ch2_warn_behind"), 4.4f, [this] { StageKnock(); });
		Picture(TEXT("large_ch2_held_behind"), 0.6f, [this] { Screens->ShowPrompt(FString()); StageHeld(1, 90, 30, 60.0f, 0, true); });
		Picture(TEXT("large_ch2_lesson_behind"), 0.6f, [this] { StageGuns(1); Ui->Lessons().Pretend(EHataLesson::Heavy); });
		Picture(TEXT("large_ch2_warn"), 4.4f, [this] { StageGoal(1, "room_ch2_sugino", 0.4f, 2, 200); Screens->ShowPrompt(TEXT("[E] 敲门"), true); });
		Picture(TEXT("large_ch3_twins"), 2.4f, [this] { Close(); Screens->ShowPrompt(FString()); StageTwins(1, 0.58f, 0.35f, true); });
		Picture(TEXT("large_ch3_bell"), 1.6f, [this] { StageBell(1, 0.5f, 8.0, 1.6); });
		Picture(TEXT("large_ch3_slope"), 0.9f, [this] { StageSlope(1, -6.0, 2.5); Tell(hata::EncounterEvent::Kind::Paced, 0, 0); });
		Picture(TEXT("large_ch3_mound"), 1.6f, [this] { StageMound(1, 2, 1); Screens->ShowSaid(TEXT("旧兵"), TEXT("是我的。磨成这样，也是我的。"), 3.0f, WhoSits(6.0, -2.2)); });
		Then(0.0f, [this] { if (Sitting.IsValid()) { Sitting->Destroy(); } });
		Picture(TEXT("large_ch3_badges"), 0.6f, [this] { StageBadges(1); }, Badges(), [this] { SeeBadges(5); });
		Picture(TEXT("large_ch3_beat"), 0.25f, [this] { StageBeat(1, 7); });
		Picture(TEXT("large_ch3_promotion"), 3.8f, [=, this] { Screens->ShowPromotion(TEXT("武士"), TEXT("旗本"), Decision(hata::Rank::Hatamoto), Nothing); }, {TEXT("替严景守着那本账，一页也不许少。")});
		Picture(TEXT("large_ch3_death"), 3.6f, [=, this] { Screens->ShowDeath(FallenIn3("boss_nozomi", 11, 1571), Session->NameOf("boss_nozomi"), Nothing); });
		Large4();
		Large5();
		Then(0.1f, [this] { Text(1.0f); Back(-1); Screens->ShowPrompt(FString()); Screens->ShowHud(nullptr); Close(); });
		int32 Rounds = 1;
		FParse::Value(FCommandLine::Get(), TEXT("-HataUiTourRepeat="), Rounds);
		for (int32 I = 0; I < Rounds; ++I) { Promises(); }
	}

	// One attacker of each kind in view, one behind the hero, one to his left, and an arrow on its way.
	void StageMarks()
	{
		Session->Edit().rank = hata::Rank::Peasant;
		Session->Run().coins = 37;
		RunAt(3, "room_ch1_supply_road", 4, 74.0f);
		const FHataUiTourFoe Foes[] = {
			{Enemy("enemy_ashigaru_swarmer"), 3.2, -2.9, "move_ashigaru_slash", 14, 0.55f, 0.35f},
			{Enemy("enemy_charger"), 5.6, -1.3, "move_charger_rush", 0, 1.0f, 0.0f},
			{Enemy("enemy_charger"), 3.6, 0.9, "move_charger_shove", 2, 0.8f, 0.6f},
			{Enemy("enemy_archer"), 7.4, 3.2, "move_archer_shot", 8, 1.0f, 0.0f},
			{Enemy("enemy_ashigaru_swarmer"), 3.4, 3.2, "move_ashigaru_slash", 6, 0.9f, 0.0f, true},
			{&Session->Bosses()[0].fighter, 9.0, 0.3, "move_gonzo_sweep", 0, 1.0f, 0.0f},
			{Enemy("enemy_ashigaru_swarmer"), -4.5, 1.5, "move_ashigaru_slash", 12, 1.0f, 0.0f},
			{Enemy("enemy_charger"), -1.0, -7.0, "move_charger_rush", 4, 1.0f, 0.0f}};
		Fight(Foes, 25, 3);
		Arena->Hero()->stamina = 63.0f;
		Arena->Hero()->posture = 22.0f;
		Arena->Hero()->health = 58.0f;
	}

	void StageBoss(int32 Scene, float HealthNow, float PostureNow, const char* Move, int32 Ticks, bool bBroken)
	{
		Back(Scene);
		Ui->Watcher().Pretend(EHataDevice::Keyboard);
		Session->Edit().rank = hata::Rank::Ashigaru;
		RunAt(9, "room_ch1_gonzo_camp", 6, 66.0f);
		const hata::BossDef& Boss = Session->Bosses()[0];
		const FHataUiTourFoe Foes[] = {{&Boss.fighter, 5.0, 0.6, Move, 0, HealthNow, PostureNow, false, bBroken}};
		Fight(Foes, Ticks, 1, &Boss);
	}

	// The words around the fight of StageMarks: who he is, what his moves are called, how much he has and where he is.
	static TArray<FString> Corners()
	{
		return {TEXT("左吉"), TEXT("农民"), TEXT("架势"), TEXT("37"), TEXT("文"), TEXT("镰刀连割"), TEXT("竹枪突刺"), TEXT("镰刀重劈"), TEXT("闪避"), TEXT("格挡"), TEXT("锁定")};
	}
	void StageSky()
	{
		Back(2);
		Session->Edit().rank = hata::Rank::Ashigaru;
		Session->Run().coins = 128;
		RunAt(6, "room_ch1_bamboo_path", 9, 60.0f);
		const FHataUiTourFoe Foes[] = {{Enemy("enemy_charger"), 5.0, -1.0, nullptr, 0, 0.6f, 0.3f}};
		Fight(Foes, 5, 1);
	}
	void SeeWords(const FString& Words)
	{
		float Worst = 99.0f;
		int32 Found = 0;
		for (const FHataWords& One : Ui->Seen.Words)
		{
			if (One.Words == Words) { ++Found; Worst = FMath::Min(Worst, Contrast(One, Seen.X, Seen.Y, SeenPixels)); }
		}
		Check(Found > 0 && Worst >= 4.5f, FString::Printf(TEXT("%s is there %d times, contrast %.1f"), *Words, Found, Found ? Worst : 0.0f));
	}
	void SeeBoons()
	{
		const FHataFacts& Facts = Ui->Facts();
		for (const FHataBoonLine& Boon : Facts.Boons) { SeeWords(Boon.Name); }
		SeeWords(FString::Printf(TEXT("%s　%d / %d"), *Facts.RoomName, Facts.Depth, FMath::Max(Facts.Depth, Facts.DepthMax)));
	}
	void SeeGoal() { SeeWords(Ui->Facts().Goal); }

	// A boss of two bodies, as a later chapter has him: here two of the first boss under names of their own.
	void StageTwo(float FirstHealth)
	{
		static hata::BossDef Two;
		Two = Session->Bosses()[0];
		for (const char* Name : {"tour_first", "tour_second"})
		{
			hata::BossMember One;
			One.fighter = Two.fighter;
			One.fighter.id = Name;
			Two.members.push_back(One);
		}
		Back(1);
		Session->Edit().rank = hata::Rank::Ashigaru;
		RunAt(9, "room_ch1_gonzo_camp", 6, 66.0f);
		const FHataUiTourFoe Foes[] = {{&Two.members[0].fighter, 5.0, 1.6, nullptr, 0, FirstHealth * 0.55f, 0.4f}, {&Two.members[1].fighter, 5.0, -1.4, nullptr, 0, 0.55f, 0.4f}};
		Fight(Foes, 2, 2, &Two);
		if (FirstHealth <= 0.0f) { Arena->Field()->FindMutable(Arena->BossBodies()[0])->phase = hata::Phase::Dead; }
	}
	void SeeOneBar()
	{
		const FString Name = HataUnits::ToText(Session->Bosses()[0].displayName);
		const int32 Found = Algo::CountIf(Ui->Seen.Words, [&Name](const FHataWords& One) { return One.Words == Name; });
		Check(Arena->BossBodies().Num() == 2 && Found == 1, FString::Printf(TEXT("two bodies share one bar (%d bodies, the name stands there %d times)"), Arena->BossBodies().Num(), Found));
	}

	// What the page in the pause menu has to tell.
	static TArray<EHataSign> EverySign()
	{
		TArray<EHataSign> All;
		for (int32 I = 0; I < static_cast<int32>(EHataSign::Count); ++I) { All.Add(static_cast<EHataSign>(I)); }
		return All;
	}
	void See(const TArray<EHataSign>& Signs) { for (const EHataSign Sign : Signs) { Session->Edit().SetFlag(HataSigns::Flag(Sign)); } }
	// On whichever of its pages a sign stands, on one of them it must be. Round 0 begins anew.
	void SeeEverySign(int32 Round, bool bLast = true)
	{
		SignsRead = Round == 0 ? 0 : SignsRead;
		for (const FHataWords& One : Ui->Seen.Words)
		{
			for (const EHataSign Sign : EverySign()) { SignsRead |= One.Words == HataSigns::Name(Sign) ? HataSigns::Bit(Sign) : 0; }
		}
		if (bLast) { Check(SignsRead == (1u << static_cast<uint32>(EHataSign::Count)) - 1, FString::Printf(TEXT("every sign can be read on the page (%x)"), SignsRead)); }
	}
	void Forget()
	{
		std::vector<std::string>& Flags = Session->Edit().flags;
		std::erase_if(Flags, [](const std::string& Flag) { return Flag.starts_with("flag_sign_"); });
	}

	// ---- Chapter 2 ------------------------------------------------------------------------------------------------------------

	void Page(const char* Id)
	{
		Check(Screens->ShowWriting(Id, [](bool) {}), FString(TEXT("there is a page for ")) + UTF8_TO_TCHAR(Id));
	}

	void OpenCredits()
	{
		Ui->Watcher().Pretend(EHataDevice::Keyboard);
		Screens->ShowTitle(true, FString(), [](EHataTitle) {});
		Ui->Screen()->Age = 3.0f;
		for (int32 I = 0; I < 3; ++I) { Press(EKeys::Down); }
		Press(EKeys::Enter);
	}

	TArray<FHataDoor> FiveChapters() const
	{
		TArray<FHataDoor> Five = Chapters;
		Five.Add({TEXT("ch3"), TEXT("双月"), TEXT("带刀进城，把册子找出来"), hata::RoomKind::Story, TEXT("第三章"), FString(), TEXT("走过两回，还没到头")});
		Five.Add({TEXT("ch4"), HataUnits::ToText(Session->FindChapter("ch4")->name), TEXT("扛上白旗，去边境"), hata::RoomKind::Story, TEXT("第四章"), FString(), TEXT("还没走过")});
		Five.Add({TEXT("ch5"), HataUnits::ToText(Session->FindChapter("ch5")->name), HataUnits::ToText(Session->StoryOf("ch5")->setOut), hata::RoomKind::Story, TEXT("第五章"), FString(), TEXT("还没走过")});
		return Five;
	}

	// ---- Chapter 3 ------------------------------------------------------------------------------------------------------------

	const hata::BossDef* BossOf(const char* Id) const
	{
		const hata::BossDef* Found = Session->Bosses().FindByPredicate([Id](const hata::BossDef& One) { return One.fighter.id == Id; });
		return Found ? Found : &Session->Bosses()[0];
	}

	void AsSamurai(const char* Room, int32 Depth, float HealthNow)
	{
		Ui->Watcher().Pretend(EHataDevice::Keyboard);
		Session->Edit().rank = hata::Rank::Samurai;
		Session->Edit().SetFlag("flag_ch3_goal");
		Session->Run().coins = 52;
		RunAt(Depth, Room, 5, HealthNow);
	}

	// The twins themselves. Of the two the first one stands on the right.
	void StageTwins(int32 Scene, float HealthNow, float PostureNow, bool bBlow = false)
	{
		Back(Scene);
		AsSamurai("room_ch3_ledger_court", 11, 92.0f);
		const hata::BossDef& Two = *BossOf("boss_twins");
		Check(Two.members.size() == 2, TEXT("the boss of chapter 3 has two bodies"));
		const char* const Cut = bBlow && !Two.members[1].fighter.moves.empty() ? Two.members[1].fighter.moves.front().id.c_str() : nullptr;
		const FHataUiTourFoe Foes[] = {{&Two.members[0].fighter, 5.4, 1.7, nullptr, 0, HealthNow, PostureNow}, {&Two.members[1].fighter, 4.4, -1.5, Cut, 0, HealthNow, PostureNow}};
		Fight(Foes, bBlow ? 14 : 2, 1, &Two);
	}
	// She whose name the bar carries goes, as the core lets her go.
	void NozomiLeaves()
	{
		hata::Fighter* Her = Arena->Field()->FindMutable(Arena->BossBodies()[1]);
		Her->phase = hata::Phase::Down;
		Her->out = true;
		Check(Arena->BossNamed().IsEmpty(), TEXT("the bar has nobody's name any more"));
	}
	bool NameOnBar() const { const FString Name = HataUnits::ToText(BossOf("boss_twins")->displayName); return Ui->Seen.Words.ContainsByPredicate([&Name](const FHataWords& One) { return One.Words == Name; }); }

	hata::PointDef PointAt(const char* Id, int32 Order, double Ahead, double Aside, float Radius = 0.0f) const
	{
		hata::PointDef Place;
		Place.id = Id;
		Place.order = Order;
		Place.at = HataUnits::ToCore(Feet + FVector(Ahead, Aside, 0.0) * HataUnits::CmPerMetre);
		Place.radius = Radius;
		return Place;
	}
	const hata::EncounterDef& GoalOf(const char* Room) const
	{
		static const hata::EncounterDef None;
		for (const char* const Chapter : {"ch3", "ch4"}) { for (const hata::RoomDef& Def : Session->FindChapter(Chapter)->rooms) { if (Def.id == Room) { return Def.encounter; } } }
		return None;
	}
	void Tell(hata::EncounterEvent::Kind Kind, int32 Point = -1, int32 Count = 0, bool bWell = false)
	{
		hata::EncounterEvent Event;
		Event.kind = Kind;
		Event.point = Point;
		Event.count = Count;
		Event.well = bWell;
		Arena->OnGoal.Broadcast(Event);
	}

	// Left: the part of his way to the bell that he still has before him.
	void StageBell(int32 Scene, float Left, double Ahead, double Aside)
	{
		Back(Scene);
		AsSamurai("room_ch3_ledger_outer", 7, 81.0f);
		const FHataUiTourFoe Foes[] = {{Enemy("enemy_ashigaru_swarmer"), Ahead, Aside, nullptr, 0, 0.7f, 0.0f}, {Enemy("enemy_duelist"), 3.4, -1.7, "move_duelist_held", 0, 1.0f, 0.2f}, {Enemy("enemy_musketeer"), 7.5, 3.6, "move_musketeer_shot", 4, 1.0f, 0.0f}};
		Fight(Foes, 24, 2);
		Ui->TourPoints = {PointAt("bell", 0, 14.0, -6.0)};
		Ui->TourPointOf.Add(1, 0);
		const hata::EncounterDef& Bell = GoalOf("room_ch3_ledger_outer");
		hata::EncounterState State;
		State.running = true;
		State.left = FMath::RoundToInt32(Left * Bell.ticks);
		Screens->ShowGoal(&Bell, State);
	}

	// Down the slope, alone. StoneAhead: metres to the stone with the red line.
	void StageSlope(int32 Scene, double StoneAhead, double StoneAside)
	{
		Back(Scene);
		AsSamurai("room_ch3_nameless_mound", 6, 81.0f);
		// Each time he comes there for the first time, whatever has happened to the ground before.
		UWorld* World = Arena->GetWorld();
		Arena->Destroy();
		Arena = World->SpawnActor<AHataUiTourArena>();
		Fight({}, 2, hata::kNoFighter);
		Ui->TourPoints = {PointAt("pace", 0, StoneAhead, StoneAside, 1.0f), PointAt("stand", 0, 30.0, 0.0)};
		hata::EncounterState State;
		State.running = true;
		Screens->ShowGoal(&GoalOf("room_ch3_nameless_mound"), State);
	}

	// Below: three on their feet, and stakes for all six. Scene -2: the fight that is on screen goes on.
	void StageMound(int32 Scene, int32 Sit, hata::FighterId Locked, double HisStakeAhead = 6.4)
	{
		Back(Scene);
		AsSamurai("room_ch3_nameless_mound", 6, 64.0f);
		const FHataUiTourFoe Foes[] = {{Enemy("enemy_ashigaru_swarmer"), 4.0, 0.9, "move_ashigaru_slash", 0, 0.8f, 0.4f}, {Enemy("enemy_spear_wall"), 5.2, -2.6, nullptr, 0, 1.0f, 0.2f}, {Enemy("enemy_archer"), 7.6, 3.4, nullptr, 0, 0.6f, 0.0f}};
		Fight(Foes, 14, Locked);
		Ui->TourPoints = {PointAt("pace", 0, -30.0, 0.0), PointAt("stake", 1, 8.6, 1.3), PointAt("stake", 0, HisStakeAhead, 2.4), PointAt("stake", 2, 6.2, -3.6), PointAt("stake", 3, 9.4, -1.6), PointAt("stake", 4, 3.4, -4.0), PointAt("stake", 5, 3.0, 3.6)};
		Ui->TourPointOf.Add(1, 2);                               // the bowl, the comb and the flute
		Ui->TourPointOf.Add(2, 4);
		Ui->TourPointOf.Add(3, 6);
		hata::EncounterState State;
		State.running = true;
		Screens->ShowGoal(&GoalOf("room_ch3_nameless_mound"), State);
		const int32 Done[] = {1, 3, 5, 2, 4, 6};
		for (int32 I = 0; I < Sit; ++I) { Tell(hata::EncounterEvent::Kind::Settled, Done[I]); }
	}
	// Somebody who has just sat down, for the words that he says. Away: metres ahead of the hero.
	const AActor* WhoSits(double Ahead, double Aside)
	{
		AActor* Man = Arena->GetWorld()->SpawnActor<ATargetPoint>(Feet + FVector(Ahead, Aside, 0.9) * HataUnits::CmPerMetre, FRotator::ZeroRotator);
		Sitting = Man;
		return Man;
	}

	// He raises his guard beside the beat. The blow comes from the right.
	void StageBeat(int32 Scene, int32 Ticks)
	{
		Back(Scene);
		AsSamurai("room_ch3_duel_crossing", 5, 74.0f);
		const FHataUiTourFoe Foes[] = {{Enemy("enemy_duelist"), 1.6, 1.0, "move_duelist_cut_2", 0, 0.8f, 0.5f}};
		Fight(Foes, 24, 1);
		if (Ticks != 0) { Ui->Beat(Ticks, 1); }
	}

	hata::RunSummary FallenIn3(const char* By, int32 Depth, int32 Seconds) const
	{
		hata::RunSummary Run;
		Run.chapterId = "ch3";
		Run.killedBy = By;
		Run.depth = Depth;
		Run.activeTicks = 60 * Seconds;
		return Run;
	}

	// The door that nobody has named, beside one that is like the others; and boons of the school that a samurai learns.
	void WalkFurther()
	{
		hata::Profile& Profile = Session->Edit();
		Profile = hata::Profile();
		Profile.rank = hata::Rank::Samurai;
		for (const hata::RoomDef& Room : Session->FindChapter("ch3")->rooms)
		{
			const bool bMound = Room.id == "room_ch3_nameless_mound";
			if (bMound || Room.id == "room_ch3_book_corridor") { Signed.Add(UHataScreens::DoorOf(*Session, {Room.id, Room.kind, bMound ? Session->Content().doorText.hidden : std::string("月刃的恩赐"), {}, bMound ? -1 : 0})); }
		}
		Check(Signed.ContainsByPredicate([](const FHataDoor& Door) { return Door.Name == TEXT("三十七步") && Door.Reward == TEXT("？？？"); }), TEXT("the door to the mound says 三十七步 and ？？？"));
	}

	void Beats3()
	{
		using EKind = hata::EncounterEvent::Kind;
		const auto Nothing = [] {};
		const auto Ignore = [](int32) {};
		Picture(TEXT("ch3_twins"), 2.4f, [this] { Close(); Screens->ShowHud(nullptr); StageTwins(1, 0.58f, 0.35f, true); }, {TEXT("望"), TEXT("双月")}, [this] { Check(Arena->BossBodies().Num() == 2, TEXT("two bodies, one bar")); });
		Picture(TEXT("ch3_twins_bright"), 2.4f, [this] { StageTwins(0, 0.92f, 0.8f); });
		Then(0.0f, [this] { StageTwins(1, 0.44f, 0.2f); });
		Picture(TEXT("ch3_twins_leaves"), 0.7f, [this] { NozomiLeaves(); });
		Picture(TEXT("ch3_twins_alone"), 0.75f, [] {}, {TEXT("双月")}, [this] { Check(!NameOnBar(), TEXT("1.45 seconds after she has gone her name is gone, too")); });

		Picture(TEXT("ch3_bell"), 1.6f, [this] { StageBell(1, 0.82f, 8.0, 1.6); }, {TEXT("钟"), TEXT("有人跑去敲钟，拦下他")});
		Picture(TEXT("ch3_bell_near"), 1.6f, [this] { StageBell(0, 0.22f, 12.0, -3.4); });
		Picture(TEXT("ch3_bell_behind"), 1.6f, [this] { StageBell(1, 0.5f, -7.0, 2.0); });
		Picture(TEXT("ch3_bell_stopped"), 0.5f, [this] { Tell(EKind::Done, -1, 0, true); }, {TEXT("拦下了，没响")});
		Then(0.0f, [this] { StageBell(1, 0.05f, 13.0, -5.0); });
		Picture(TEXT("ch3_bell_rang"), 0.5f, [this] { Tell(EKind::Done); }, {TEXT("敲响了。又来一拨")});
		Picture(TEXT("ch3_sky_bell"), 1.6f, [this] { StageBell(2, 0.6f, 9.0, 1.6); }, {TEXT("钟"), TEXT("有人跑去敲钟，拦下他")});

		Picture(TEXT("ch3_slope_begin"), 4.6f, [this] { Screens->ShowHud(nullptr); StageSlope(1, 6.0, -1.2); }, {TEXT("从系红线的石头走起"), TEXT("!去账所，阿铃在那儿")});
		Picture(TEXT("ch3_slope_name"), 1.7f, [this] { StageSlope(0, 6.0, -1.2); }, {TEXT("三十七步"), TEXT("!去账所，阿铃在那儿")}, [this] { Check(!Says(TEXT("无名冢")), TEXT("nothing on the slope says 无名冢: he knows only what stood on the door")); });
		Picture(TEXT("ch3_slope_pause"), 0.7f, [this] { Screens->ShowPause([](EHataPause) {}); }, {}, [this] { Check(Says(TEXT("三十七步")) && !Says(TEXT("无名冢")), TEXT("the pause page says 三十七步, too")); });
		Picture(TEXT("ch3_slope_opens"), 0.9f, [this] { Close(); Tell(EKind::Opened); }, {TEXT("!去账所，阿铃在那儿")}, [this] { Check(Says(TEXT("无名冢　")), TEXT("the ground has given way: now it says 无名冢")); });
		Then(0.6f, [this] { StageSlope(1, 0.2, 0.0); });
		Picture(TEXT("ch3_slope_twelve"), 0.9f, [this] { Tell(EKind::Paced, 0, 12); }, {TEXT("十二"), TEXT("!去账所，阿铃在那儿")}, [this] { Check(Ui->Seen.Words.IsEmpty() == false, TEXT("he counts")); });
		Picture(TEXT("ch3_slope_last"), 0.4f, [this] { Tell(EKind::Paced, 0, 37); }, {TEXT("三十七"), TEXT("!去账所，阿铃在那儿")});
		Picture(TEXT("ch3_slope_astray"), 0.9f, [this] { StageSlope(1, -6.0, 2.5); Tell(EKind::Paced, 0, 0); }, {TEXT("走岔了。回到系红线的石头那儿，从头数"), TEXT("!去账所，阿铃在那儿")}, [this] { Check(!Says(TEXT("无名冢")), TEXT("he who comes a second time walks down again before he knows")); });
		Picture(TEXT("ch3_slope_astray_seen"), 0.9f, [this] { StageSlope(0, 7.0, 2.0); Tell(EKind::Paced, 0, 0); }, {TEXT("走岔了。回到系红线的石头那儿，从头数"), TEXT("!去账所，阿铃在那儿")});

		Picture(TEXT("ch3_mound"), 1.6f, [this] { StageMound(1, 0, 1); }, {TEXT("无名冢"), TEXT("把人引到他自己的桩边，叫他停手"), TEXT("!去账所，阿铃在那儿")});
		Picture(TEXT("ch3_mound_three"), 1.6f, [this] { StageMound(1, 3, 2); }, {TEXT("坐下了三个，还有三个在找")});
		Picture(TEXT("ch3_mound_behind"), 1.6f, [this] { StageMound(0, 2, 1, -5.0); });         // his stake is behind the camera
		Picture(TEXT("ch3_mound_said"), 0.8f, [this] { StageMound(1, 4, 1); Screens->ShowSaid(TEXT("旧兵"), TEXT("是我的。磨成这样，也是我的。"), 20.0f, WhoSits(6.0, -2.2)); }, {TEXT("是我的。磨成这样，也是我的。"), TEXT("!旧兵")});
		Picture(TEXT("ch3_mound_said_behind"), 1.0f, [this] { if (Sitting.IsValid()) { Sitting->SetActorLocation(Feet + FVector(-900.0, 0.0, 0.0)); } }, {TEXT("旧兵"), TEXT("是我的。磨成这样，也是我的。")});
		Then(0.0f, [this] { if (Sitting.IsValid()) { Sitting->Destroy(); } });
		// Before a white sky, where the brush under the words runs dry before they end; and right behind and beside somebody who strikes.
		Picture(TEXT("ch3_sky_said"), 0.8f, [this] { StageMound(2, 4, 1); Screens->ShowSaid(TEXT("旧兵"), TEXT("是我的。磨成这样，也是我的。"), 60.0f, WhoSits(6.0, -2.2)); }, {TEXT("是我的。磨成这样，也是我的。")}, [this] { Check(Threaded(), TEXT("a line leads down to him")); });
		Picture(TEXT("ch3_sky_said_behind"), 0.8f, [this] { if (Sitting.IsValid()) { Sitting->SetActorLocation(Feet + FVector(560.0, 126.0, 90.0)); } }, {TEXT("是我的。磨成这样，也是我的。")});
		Picture(TEXT("ch3_sky_said_near"), 0.8f, [this] { if (Sitting.IsValid()) { Sitting->SetActorLocation(Feet + FVector(400.0, 90.0, 90.0)); } }, {TEXT("是我的。磨成这样，也是我的。")});
		Picture(TEXT("ch3_sky_said_low"), 0.8f, [this] { if (Sitting.IsValid()) { Sitting->SetActorLocation(Feet + FVector(-900.0, 0.0, 0.0)); } }, {TEXT("旧兵"), TEXT("是我的。磨成这样，也是我的。")});
		Then(0.0f, [this] { Screens->ShowSaid(FString(), FString(), 0.0f); if (Sitting.IsValid()) { Sitting->Destroy(); } });
		Picture(TEXT("ch3_mound_edge"), 1.6f, [this] { StageMound(1, 1, 3); Arena->Field()->FindMutable(2)->position = HataUnits::ToCore(Feet + FVector(2.2, -5.55, 0.0) * HataUnits::CmPerMetre); });
		Picture(TEXT("ch3_mound_all"), 1.6f, [this] { StageMound(1, 6, hata::kNoFighter); }, {TEXT("都坐下了")});
		Picture(TEXT("ch3_sky_mound"), 1.6f, [this] { StageMound(2, 2, 1); }, {TEXT("无名冢"), TEXT("坐下了两个，还有四个在找")});

		Picture(TEXT("ch3_badges"), 0.6f, [this] { StageBadges(1); }, Badges(), [this] { SeeBadges(5); });
		Picture(TEXT("ch3_sky_badges"), 0.6f, [this] { StageBadges(2); }, Badges(), [this] { SeeBadges(5); });
		Picture(TEXT("ch3_badges_walks"), 0.6f, [this] { StageWalks(1, 23.0f); }, {TEXT("三十七步"), TEXT("!止水"), TEXT("!还刃")}, [this] { SeeBadges(1); });
		Picture(TEXT("ch3_sky_badges_walks"), 0.6f, [this] { StageWalks(2, 11.0f); }, {TEXT("三十七步")}, [this] { SeeBadges(1); });

		Picture(TEXT("ch3_beat_early"), 0.25f, [this] { Screens->ShowHud(nullptr); StageBeat(1, -6); }, {TEXT("早了")});
		Picture(TEXT("ch3_beat_late"), 0.25f, [this] { StageBeat(0, 7); }, {TEXT("晚了")});
		Picture(TEXT("ch3_beat_off"), 0.25f, [this] { Words(false); StageBeat(1, 7); }, {TEXT("!晚了")});
		Then(0.0f, [this] { Words(true); });
		Picture(TEXT("ch3_lesson_parry"), 0.6f, [this] { StageBeat(1, 0); Ui->Lessons().Pretend(EHataLesson::Parry); });
		Picture(TEXT("ch3_lesson_parry_xbox"), 0.6f, [this] { Ui->Watcher().Pretend(EHataDevice::Xbox); });
		Picture(TEXT("ch3_rope"), 1.0f, [this] { StageRope(); }, {TEXT("绳")});

		Picture(TEXT("ch3_doors"), 1.6f, [=, this] { Ui->Watcher().Pretend(EHataDevice::Keyboard); Back(1); Screens->ShowDoors(Signed, Ignore); }, {TEXT("三"), TEXT("步"), TEXT("？？？"), FString(HataUiParts::RoomWord(hata::RoomKind::Hidden))});
		Picture(TEXT("ch3_cards"), 1.2f, [=, this] { Back(1); Screens->ShowCards(MoonCards(), 52, false, Ignore); });
		Picture(TEXT("ch3_promotion_before"), 1.85f, [=, this] { Back(1); Screens->ShowPromotion(TEXT("武士"), TEXT("旗本"), Decision(hata::Rank::Hatamoto), Nothing); }, {}, [this] { Check(!Says(TEXT("一页也不许少")), TEXT("the oath comes when the thumb comes down, not before")); });
		Picture(TEXT("ch3_promotion"), 1.6f, [] {}, {TEXT("从此多了一个选择"), TEXT("手印按下，起了誓"), TEXT("替严景守着那本账，一页也不许少。")}, [this] { Check(Says(TEXT("合一百三十")), TEXT("his life is what the kit of the rank says")); });
		for (const FDeath3& One : Deaths3)
		{
			Picture(*(FString(TEXT("ch3_death_")) + One.Name), 3.6f, [=, this] { Screens->ShowDeath(FallenIn3(One.By, One.Depth, One.Seconds), Session->NameOf(One.By), Nothing); });
		}
	}
	struct FDeath3 { const TCHAR* Name; const char* By; int32 Depth, Seconds; };
	static constexpr FDeath3 Deaths3[] = {{TEXT("duelist"), "enemy_duelist", 4, 611}, {TEXT("ambusher"), "enemy_ambusher", 7, 1042}, {TEXT("grappler"), "enemy_grappler", 6, 903}, {TEXT("saku"), "boss_saku", 11, 1688}, {TEXT("nozomi"), "boss_nozomi", 11, 1571}};

	void Words(bool bOn)
	{
		FHataUiSettings Plain = FHataUiSettings::Get();
		Plain.bParryWords = bOn;
		FHataUiSettings::Set(Plain, false);
	}
	void StageRope()
	{
		Back(1);
		AsSamurai("room_ch3_store_lane", 5, 74.0f);
		const FHataUiTourFoe Foes[] = {{Enemy("enemy_grappler"), 6.0, 1.0, "move_grappler_rope", 0, 0.8f, 0.0f}, {Enemy("enemy_grappler"), 3.4, -2.0, "move_grappler_hook", 0, 1.0f, 0.2f}, {Enemy("enemy_archer"), 8.0, 3.6, "move_archer_shot", 0, 1.0f, 0.0f}};
		Fight(Foes, 26, 1);
	}
	// Three boons of the school that a samurai learns, one of each rarity.
	TArray<FHataCard> MoonCards() const
	{
		TArray<FHataCard> Cards;
		for (const hata::BoonDef& Boon : Session->Content().boons)
		{
			const FHataCard Card{HataUnits::ToText(Boon.id), HataUnits::ToText(Boon.name), HataUnits::ToText(Boon.description), HataUnits::ToText(Boon.school), Boon.rarity, 0, true};
			if (Card.School == TEXT("月刃") && !Cards.ContainsByPredicate([&Card](const FHataCard& One) { return One.Rarity == Card.Rarity; })) { Cards.Add(Card); }
		}
		return Cards;
	}

	bool Says(const TCHAR* Part) const { return Ui->Seen.Words.ContainsByPredicate([Part](const FHataWords& One) { return One.Words.Contains(Part); }); }
	bool Threaded() const { return Ui->Seen.Thread.Max.X > 0.0f && Ui->Seen.Thread.GetSize().Y > 10.0f; }
	float Written() const { return Ui->Screen() ? Ui->Screen()->Progress() : -1.0f; }
	// First to the front: the window of a tour may never have been there.
	static void LookAway() { for (const bool bFront : {true, false, true}) { FSlateApplication::Get().ProcessApplicationActivationEvent(bFront); } }

	// ---- What boons hold ready ----------------------------------------------------------------------------------------------------

	static TArray<FString> Badges() { return {TEXT("红围兜"), TEXT("三十七步"), TEXT("止水"), TEXT("还刃"), TEXT("数药")}; }
	// All five at once, by the rules of the core: he parries out of a stillness and stands still again before the answer runs out, and a ball goes
	// past him in the same second. It lasts for a few ticks, so the right beginning is looked for.
	void StageBadges(int32 Scene)
	{
		const auto All = [this] { const hata::BoonEffects* Now = Arena->Boons(); return Now->Warded() && Now->PacedOut() && Now->Still() && Now->Answers() && Now->Grazed(); };
		Back(Scene);
		bool bAll = false;
		for (int32 Guard = 54; Guard <= 74 && !bAll; Guard += 2)
		{
			AsSamurai("room_ch3_duel_crossing", 5, 74.0f);
			hata::RunState& Run = Session->Run();
			Run.boons = {"boon_jizo_bib", "boon_thirty_seven", "boon_still_water", "boon_answering_cut", "boon_powder_count"};
			Run.paces = 37.0f;
			Ui->Refresh();
			const FHataUiTourFoe Foes[] = {{Enemy("enemy_duelist"), 1.6, -0.3, "move_duelist_cut_2", 50, 0.8f, 0.5f}, {Enemy("enemy_musketeer"), 7.0, 4.0, "move_musketeer_shot", 15, 1.0f, 0.0f}};
			Fight(Foes, 0, 1);
			bool bAside = false;
			for (int32 Tick = 0; Tick < 130 && !bAll; ++Tick)
			{
				for (int32 I = 0; I < 2; ++I)
				{
					if (Foes[I].After != Tick) { continue; }
					hata::Command Blow;
					Blow.kind = hata::CommandKind::Attack;
					Blow.moveId = Foes[I].Move;
					Blow.direction = Arena->Field()->Fighters()[I + 1].facing;
					Arena->Field()->Submit(Arena->Field()->Fighters()[I + 1].id, Blow);
				}
				if (Tick == Guard)
				{
					hata::Command Up;
					Up.kind = hata::CommandKind::Guard;
					Up.direction = Arena->Hero()->facing;
					Arena->Field()->Submit(Arena->Hero()->id, Up);
				}
				if (!bAside && !Arena->Field()->Projectiles().empty()) { bAside = true; Arena->Hero()->position.y -= 0.7f; }      // while the ball is on its way
				Arena->Field()->Step(false);
				bAll = All();
			}
		}
		Arena->Hero()->posture = 0.6f * Arena->Hero()->def.maxPosture;      // so that the bar in the middle is there, too
		Check(bAll, TEXT("by the rules all five badges can be there at once"));
	}
	void StageWalks(int32 Scene, float Paces)
	{
		Back(Scene);
		AsSamurai("room_ch3_duel_crossing", 5, 74.0f);
		Session->Run().boons = {"boon_thirty_seven"};
		Session->Run().paces = Paces;
		Ui->Refresh();
		const FHataUiTourFoe Foes[] = {{Enemy("enemy_duelist"), 4.0, 1.2, nullptr, 0, 0.8f, 0.2f}};
		Fight(Foes, 4, 1);
	}
	// They stand side by side: no word on another one, none below the picture or as far as the middle, where his posture is shown.
	void SeeBadges(int32 Wanted)
	{
		TArray<FBox2f> Boxes;
		const float Low = 0.7f * Seen.Y / FMath::Max(0.01f, Ui->Seen.Scale);         // the names stand in the list of his boons, too, at the upper edge
		for (const FHataWords& One : Ui->Seen.Words) { if (Badges().Contains(One.Words) && One.Box.Min.Y > Low) { Boxes.Add(One.Box); } }
		bool bApart = Boxes.Num() == Wanted;
		float Right = 0.0f;
		for (int32 I = 0; I < Boxes.Num(); ++I)
		{
			Right = FMath::Max(Right, Boxes[I].Max.X);
			for (int32 Other = 0; Other < I; ++Other) { bApart &= !Boxes[I].Intersect(Boxes[Other]); }
			for (const FHataWords& One : Ui->Seen.Words) { bApart &= Badges().Contains(One.Words) || !Boxes[I].Intersect(One.Box); }
		}
		const float Middle = 0.5f * SeenWide();
		Check(bApart && Right < Middle - 40.0f, FString::Printf(TEXT("%d of %d badges, apart from each other and from everything else, up to %.0f of %.0f"), Boxes.Num(), Wanted, Right, Middle));
	}
	float SeenWide() const { return Seen.X / FMath::Max(0.01f, Ui->Seen.Scale); }
	// What the data say about a rank, with the keys put in as the game does it.
	FString Decision(hata::Rank Rank) const
	{
		return HataUnits::ToText(Session->Content().doorText.rankDecisions[static_cast<size_t>(Rank)]).Replace(TEXT("{brace}"), TEXT("F")).Replace(TEXT("{guard}"), TEXT("Shift")).Replace(TEXT("{plant}"), TEXT("R"));
	}

	// Each new kind of attacker in view, with a bundle that has been hit in his hands and one standing.
	void StageGuns(int32 Scene)
	{
		Back(Scene);
		Ui->Watcher().Pretend(EHataDevice::Keyboard);
		Session->Edit().rank = hata::Rank::Ashigaru;
		Session->Run().coins = 41;
		RunAt(3, "room_ch2_march_road", 5, 88.0f);
		const FHataUiTourFoe Foes[] = {
			{Enemy("enemy_musketeer"), 8.5, 3.4, "move_musketeer_shot", 6, 1.0f, 0.0f},
			{Enemy("enemy_shield_bearer"), 4.2, -1.9, "move_shield_press", 0, 0.8f, 0.35f},
			{Enemy("enemy_bomber"), 7.0, -4.2, "move_bomber_throw", 0, 0.6f, 0.0f},
			{Enemy("enemy_charger"), 5.4, 1.2, "move_charger_rush", 0, 0.7f, 0.2f},
			{Enemy("enemy_musketeer"), -5.0, 2.0, "move_musketeer_shot", 2, 1.0f, 0.0f}};
		Fight(Foes, 15, 2);
		if (hata::Fighter* Bearer = Arena->Field()->FindMutable(2)) { Bearer->coverHits = FMath::Max(1, Bearer->def.cover.hits / 2); }
		hata::PropDef Bundle;
		Bundle.kind = hata::PropKind::Cover;
		Bundle.hits = 3;
		Bundle.at = {Arena->Hero()->position.x + 4.0f, Arena->Hero()->position.y - 4.4f};
		Arena->Field()->AddProp(Bundle);
		const_cast<hata::Prop&>(Arena->Field()->Props().back()).hitsLeft = 1;
	}

	// Scene -2: the fight that is on screen goes on. The room's own goal, in a state that is given.
	void StageGoal(int32 Scene, const char* Room, float Progress, int32 Reached, int32 Left, TConstArrayView<FHataUiTourFoe> Foes = {}, int32 Ticks = 0)
	{
		if (Scene > -2)
		{
			Back(Scene);
			Ui->Watcher().Pretend(EHataDevice::Keyboard);
			Session->Edit().rank = hata::Rank::Ashigaru;
			Session->Edit().SetFlag("flag_ch2_goal");
			RunAt(5, Room, 5, 88.0f);
			Fight(Foes, Ticks, hata::kNoFighter);
		}
		const hata::ChapterDef* Chapter = Session->FindChapter("ch2");
		for (const hata::RoomDef& Def : Chapter->rooms)
		{
			if (Def.id == Room)
			{
				hata::EncounterState State;
				State.running = true;
				State.progress = Progress;
				State.reached = Reached;
				State.left = Left;
				Screens->ShowGoal(&Def.encounter, State);
			}
		}
	}

	// He knocks at a door, and three come from behind: one straight at his back, one from each side of it.
	void StageKnock()
	{
		const FHataUiTourFoe Foes[] = {{Enemy("enemy_charger"), -6.0, 0.0, "move_charger_rush", 0, 1.0f, 0.0f}, {Enemy("enemy_musketeer"), -5.0, 3.6, "move_musketeer_shot", 3, 1.0f, 0.0f},
			{Enemy("enemy_bomber"), -5.0, -4.4, "move_bomber_throw", 0, 1.0f, 0.0f}};
		StageGoal(1, "room_ch2_sugino", 0.6f, 1, 0, Foes, 16);
		Screens->ShowPrompt(TEXT("[E] 敲门"), true);
	}

	FString ChapterGoal() const
	{
		// The programme is made before the data are read, so the words stand here; WalkOn checks them.
		return TEXT("去灰石城，找阿铃");
	}

	void Look(float Pitch) { if (Camera.IsValid()) { Camera->SetActorRotation(FRotator(Pitch, 0.0, 0.0)); } }

	// Of the three racks the third lies broken. The names in the room are those below the bar of the boss.
	void SeeRacks()
	{
		TArray<FString> Names;
		TArray<FHataWords> Words = Ui->Seen.Words;
		Words.Sort([](const FHataWords& A, const FHataWords& B) { return A.Box.Min.X < B.Box.Min.X; });
		for (const FHataWords& One : Words)
		{
			if (One.Box.Min.Y < 171.0f || One.Words.Len() != 2 || !One.Words.EndsWith(TEXT("列"))) { continue; }
			Names.Add(One.Words);
			for (const FBox2f& Line : Ui->Seen.Kept) { Check(!Line.Intersect(One.Box), One.Words + TEXT(" at its rack lies on no line")); }
		}
		Check(Names == TArray<FString>{TEXT("一列"), TEXT("二列")}, TEXT("each rack that stands says which row it belongs to: ") + FString::Join(Names, TEXT(" ")));
	}

	void StageGensai(int32 Scene, float HealthNow, int32 Rows, bool bLit, const char* Move = nullptr, float RacksAway = 7.0f)
	{
		Back(Scene);
		Ui->Watcher().Pretend(EHataDevice::Keyboard);
		Session->Edit().rank = hata::Rank::Ashigaru;
		RunAt(10, "room_ch2_gun_platform", 6, 80.0f);
		const hata::BossDef& Boss = *BossOf("boss_gensai");
		const FHataUiTourFoe Foes[] = {{&Boss.fighter, Move ? 1.1 : 9.0, 0.6, Move, 0, HealthNow, 0.3f}};
		Fight(Foes, Move ? 12 : 200, 1, &Boss);
		// The racks of the rows, which are not listed in their order. The first stands on the left: y counts from right to left.
		std::vector<hata::PointDef> Places;
		for (const int32 Row : {2, 0, 1})
		{
			hata::PointDef Place;
			Place.id = "rack";
			Place.order = Row;
			Place.at = {Arena->Hero()->position.x + RacksAway, Arena->Hero()->position.y + (Row == 0 ? 3.4f : Row == 1 ? -2.6f : 0.4f)};
			Places.push_back(Place);
			if (Row == 2) { continue; }
			hata::PropDef Rack;
			Rack.kind = hata::PropKind::Rack;
			Rack.at = Place.at;
			Rack.posture = 40.0f;
			Arena->Field()->AddProp(Rack);
			const_cast<hata::Prop&>(Arena->Field()->Props().back()).worn = Row == 0 ? 14.0f : 0.0f;
		}
		Arena->Field()->SetPoints(Places);
		const hata::Tick Now = Arena->World()->Now();
		std::vector<hata::GunRow> Guns;
		for (int32 I = 0; I < Rows; ++I)
		{
			// Row by row 110 ticks apart, as in his second phase; one of them has lost its matches.
			hata::GunRow Row;
			Row.calls = Rows == 1 ? 1 : 2 - I;
			Row.lights = bLit ? Now - 40 : Now + 210 - Row.calls * 70 + 30 - 70;
			Row.fires = Row.lights + 78;
			if (Rows > 1 && I == 0) { Row.lights = Now - 52; Row.fires = Now + 26; Row.calls = 3; }
			Row.silent = Rows > 1 && I == 2;
			Guns.push_back(Row);
		}
		Screens->ShowGuns(Guns);
	}

	void StageHeld(int32 Scene, int32 Whole, int32 Past, float StaminaNow, int32 Slow, bool bBehind = false)
	{
		Back(Scene);
		Session->Edit().rank = hata::Rank::Ashigaru;
		RunAt(4, "room_ch2_march_road", 5, 72.0f);
		const FHataUiTourFoe Foes[] = {{Enemy("enemy_charger"), 3.6, 0.8, nullptr, 0, 0.8f, 0.2f}, {Enemy("enemy_charger"), -6.0, 0.3, bBehind ? "move_charger_rush" : nullptr, 0, 1.0f, 0.0f}};
		Fight(MakeArrayView(Foes, bBehind ? 2 : 1), bBehind ? 16 : 5, 1);
		hata::Fighter* Me = Arena->Hero();
		Me->stamina = StaminaNow;
		Me->slowTicks = Slow;
		if (Whole > 0)
		{
			Me->phase = hata::Phase::Held;
			Me->holdTicks = Whole;
			Me->phaseTick = Past;
		}
	}

	// A ball that goes past him, by the real rules: he is moved aside when the gunner can no longer follow.
	void StageGrazed()
	{
		Back(1);
		Session->Edit().rank = hata::Rank::Ashigaru;
		RunAt(4, "room_ch2_march_road", 3, 72.0f);
		Session->Run().boons.push_back("boon_powder_count");
		Ui->Refresh();
		const FHataUiTourFoe Foes[] = {{Enemy("enemy_musketeer"), 8.0, 0.4, "move_musketeer_shot", 0, 1.0f, 0.0f}};
		Fight(Foes, 20, 1);
		Arena->Hero()->position.y += 0.8f;
		for (int32 Tick = 0; Tick < 120 && !Arena->Boons()->Grazed(); ++Tick) { Arena->Field()->Step(false); }
		Check(Arena->Boons()->Grazed(), TEXT("a ball that goes past him counts for 数药"));
	}

	// ---- Chapter 4 ------------------------------------------------------------------------------------------------------------
	// The rules make what they can: he plants, a decoy is struck, a banner is won. The feeling of it, the bodies and the circles on the ground are not
	// in these pictures: the men are placed, and nobody walks.

	void AsHatamoto(const char* Room, int32 Depth, float HealthNow, const std::vector<std::string>& Boons = {})
	{
		Ui->Watcher().Pretend(EHataDevice::Keyboard);
		Session->Edit().rank = hata::Rank::Hatamoto;
		Session->Edit().SetFlag("flag_ch4_goal");
		Session->Run().coins = 66;
		RunAt(Depth, Room, 0, HealthNow);
		Session->Run().boons = Boons;
		Ui->Refresh();
	}
	// He goes there, drives it in by the rules and comes back to where he stood.
	void Plants(double Ahead, double Aside)
	{
		hata::CombatWorld& World = *Arena->Field();
		const hata::FighterId Me = Arena->Hero()->id;
		const hata::Vec2 Home = Arena->Hero()->position, Way = Arena->Hero()->facing, There = PointAt("", 0, Ahead, Aside).at;
		World.SetTransform(Me, {There.x - Way.x * 0.5f, There.y - Way.y * 0.5f}, Way);
		for (int32 I = 0; I < 120 && !World.BannerOf(Me); ++I)
		{
			if (I == 0) { World.Submit(Me, {hata::CommandKind::Plant, Way, {}}); }
			World.Step(false);
		}
		Check(World.BannerOf(Me) != nullptr, TEXT("he has planted his banner"));
		World.SetTransform(Me, Home, Way);
		for (int32 I = 0; I < 40; ++I) { World.Step(false); }
	}
	hata::Prop* HisPole() { const hata::Prop* Pole = Arena->Field()->BannerOf(Arena->Hero()->id); return const_cast<hata::Prop*>(Pole); }
	// Number: of the foes in the order in which they were put there, from 1.
	void Strikes(TConstArrayView<TPair<int32, const char*>> Blows, int32 Ticks)
	{
		for (const TPair<int32, const char*>& One : Blows)
		{
			hata::Command Blow;
			Blow.kind = hata::CommandKind::Attack;
			Blow.moveId = One.Value;
			Blow.direction = Arena->Field()->Find(One.Key)->facing;
			Arena->Field()->Submit(One.Key, Blow);
		}
		for (int32 I = 0; I < Ticks; ++I) { Arena->Field()->Step(false); }
	}
	void HoldsKey(int32 Ticks)                                   // the one that plants
	{
		for (int32 I = 0; I < Ticks; ++I)
		{
			Arena->Field()->Submit(Arena->Hero()->id, {hata::CommandKind::Plant, Arena->Hero()->facing, {}});
			Arena->Field()->Step(false);
		}
	}

	enum class EStaged { Ready, Helps, Few, Outside, Behind, GivesUp, Given, Down, Pulled, Alone, Over };
	void StageBanner(int32 Scene, EStaged What, const std::vector<std::string>& Boons = {}, int32 Dead = 0)
	{
		Back(Scene);
		AsHatamoto("room_ch4_red_ridge", 3, 96.0f, Boons);
		const FHataUiTourFoe Foes[] = {{Enemy("enemy_ashigaru_swarmer"), 3.0, 0.5, nullptr, 0, 0.7f, 0.3f}, {Enemy("enemy_monk"), 4.4, -1.9, nullptr, 0, 1.0f, 0.2f}, {Enemy("enemy_spear_wall"), 6.6, 2.8, nullptr, 0, 1.0f, 0.0f},
			{Enemy("enemy_ashigaru_swarmer"), 12.0, 4.0, nullptr, 0, 0.0f}, {Enemy("enemy_ashigaru_swarmer"), 12.0, 5.0, nullptr, 0, 0.0f}, {Enemy("enemy_ashigaru_swarmer"), 12.0, 6.0, nullptr, 0, 0.0f}};
		Fight(MakeArrayView(Foes, What == EStaged::Few || What == EStaged::Alone ? 1 : 3 + Dead), 2, 1);
		hata::CombatWorld& World = *Arena->Field();
		const TPair<int32, const char*> Both[] = {{1, "move_ashigaru_slash"}, {2, "move_monk_sweep_1"}};
		switch (What)
		{
		case EStaged::Ready: Strikes(Both, 14); break;
		case EStaged::Helps: Plants(1.1, 0.7); Strikes(Both, 14); break;
		case EStaged::Few: Plants(1.4, 0.9); break;
		case EStaged::Alone: break;                              // one man before him: a banner would do nothing
		case EStaged::Over:                                      // it stands where he left it, and nobody is left
			Plants(6.0, -3.4);
			Arena->AllFall();
			break;
		case EStaged::Outside: Plants(6.0, -3.4); --HisPole()->hitsLeft; Strikes(Both, 14); break;
		case EStaged::Behind: Plants(-6.5, 2.0); Strikes(Both, 14); break;
		case EStaged::GivesUp: Plants(6.0, -3.4); HoldsKey(26); break;
		case EStaged::Given:
			Plants(4.8, 2.0);                                    // before the one with the spear, who strikes at it
			HoldsKey(41);
			Strikes(MakeArrayView<const TPair<int32, const char*>>({{3, "move_spear_wall_thrust"}}), 60);
			break;
		case EStaged::Down:
			Plants(1.7, 0.3);                                    // one blow more, and the man before him has it down
			HisPole()->hitsLeft = 1;
			Strikes(MakeArrayView<const TPair<int32, const char*>>({{1, "move_ashigaru_slash"}}), 60);
			Check(!World.BannerOf(Arena->Hero()->id), TEXT("his banner has been cut down"));
			break;
		case EStaged::Pulled:
			Plants(0.5, 0.0);
			for (int32 I = 0; I < 120 && World.BannerOf(Arena->Hero()->id); ++I)
			{
				if (I == 0) { World.Submit(Arena->Hero()->id, {hata::CommandKind::Plant, Arena->Hero()->facing, {}}); }
				World.Step(false);
			}
			for (int32 I = 0; I < 50; ++I) { World.Step(false); }
			break;
		}
	}

	hata::EncounterState Runs(float Progress, int32 Reached = 0, int32 Left = 0, bool bAsks = false, bool bMayLeave = false) const
	{
		hata::EncounterState State;
		State.running = true;
		State.progress = Progress;
		State.reached = Reached;
		State.left = Left;
		State.asks = bAsks;
		State.mayLeave = bMayLeave;
		return State;
	}
	// Two come running at one who has gathered much: the first from outside the picture, the second is in it, but his head is where the names of the boons are.
	void StageRun(int32 Scene, int32 Ticks)
	{
		Back(Scene);
		AsHatamoto("room_ch4_red_ridge", 8, 96.0f);
		RunAt(8, "room_ch4_red_ridge", 14, 96.0f);
		const FHataUiTourFoe Foes[] = {{Enemy("enemy_charger"), 3.3, -8.0, "move_charger_rush", 0}, {Enemy("enemy_charger"), 4.6, -4.7, "move_charger_rush", 2}, {Enemy("enemy_ashigaru_swarmer"), 4.0, 1.0}};
		Fight(Foes, Ticks, 3);
	}
	// The mark of each man is on the side on which he stands, seen from the mark of the other, whichever of the two is more urgent.
	void SeeMarksInOrder(hata::FighterId Left, hata::FighterId Right)
	{
		const FHataHud::FMarkShown *One = Ui->Fight().MarksOf().Find(Left), *Two = Ui->Fight().MarksOf().Find(Right);
		Check(One && Two && One->At.X < Two->At.X, FString::Printf(TEXT("the mark of the man on the left is at %s, that of the one on the right at %s"), One ? *One->At.ToString() : TEXT("nowhere"), Two ? *Two->At.ToString() : TEXT("nowhere")));
	}
	void SeePast(hata::FighterId Runner, hata::FighterId Other)
	{
		const FHataHud::FMarkShown *One = Ui->Fight().MarksOf().Find(Runner), *Two = Ui->Fight().MarksOf().Find(Other);
		Check(One && One->bPast, TEXT("whoever has run past him is still said to come"));
		Check(Two && !Two->bPast && FMath::Abs(Two->At.X - Two->Head) < 1.0f, TEXT("and the mark of the one who is about to strike has to make room for his"));
	}
	// One of them runs and is past the hero already, the other is about to strike.
	void StageRunPast()
	{
		Back(1);
		AsHatamoto("room_ch4_red_ridge", 8, 96.0f);
		const FHataUiTourFoe Foes[] = {{Enemy("enemy_charger"), 3.4, -0.5, "move_charger_rush", 0}, {Enemy("enemy_ashigaru_swarmer"), 3.0, -0.2, "move_ashigaru_slash", 30}};
		Fight(Foes, 47, 2);
		hata::Fighter& Runs = *Arena->Field()->FindMutable(1);
		Runs.facing = {-Runs.facing.x, -Runs.facing.y};
	}
	// All the marks are there, and none lies on the name of a boon or on what a key does.
	void SeeListsFree(int32 Least)
	{
		FString Bad;
		int32 Read = 0;
		for (const FHataWords& One : Ui->Seen.Words)
		{
			const bool bBoon = Ui->Facts().Boons.ContainsByPredicate([&One](const FHataBoonLine& Line) { return Line.Name == One.Words; }), bKey = One.Box.Min.X > SeenWide() - 230.0f && One.Box.Min.Y > 650.0f;
			Read += bBoon;
			if (!bBoon && !bKey) { continue; }
			for (const FBox2f& Mark : Ui->Seen.Marks) { if (Mark.Intersect(One.Box) && !Mark.IsInside(One.Box)) { Bad += TEXT(" ") + One.Words; } }
		}
		Check(Read > 0 && Ui->Seen.Marks.Num() >= Least && Bad.IsEmpty(), FString::Printf(TEXT("%d marks beside a list of %d boons, on top of:%s"), Ui->Seen.Marks.Num(), Read, *Bad));
	}
	// He comes into a room. Said: somebody says something at once, so long. Nearest: metres to those who are there. bTalk: they talk to him first.
	void StageArrival(const char* Room, float Said, double Nearest, bool bTalk = false)
	{
		Screens->ShowHud(nullptr);
		Back(1);
		AsHatamoto(Room, 5, 100.0f);
		const FHataUiTourFoe Foes[] = {{Enemy("enemy_ashigaru_swarmer"), Nearest, 0.6}, {Enemy("enemy_monk"), Nearest + 2.0, -1.4}};
		Fight(Foes, 2, hata::kNoFighter);
		if (Said > 0.0f) { Screens->ShowSaid(TEXT("弥平"), TEXT("前头有人。"), Said); }
		if (bTalk) { Screens->ShowDialogue({{TEXT("弥平"), TEXT("前头有人。"), false}}, [] {}); }
	}
	// The camp on the march: three hundred ticks beside his own banner. Where: 0 not planted, 1 in its circle, 2 outside, 3 cut down, 4 in its circle with one man left.
	void StageHold(int32 Scene, int32 Where, float Progress)
	{
		StageBanner(Scene, Where == 0 ? EStaged::Ready : Where == 1 ? EStaged::Helps : Where == 2 ? EStaged::Outside : Where == 3 ? EStaged::Down : EStaged::Few);
		Session->Run().roomId = "room_ch4_marching_camp";
		Ui->Refresh();
		const hata::EncounterDef& Hold = GoalOf("room_ch4_marching_camp");
		Screens->ShowGoal(&Hold, Runs(Progress, 0, FMath::RoundToInt32((1.0f - Progress) * Hold.ticks)));
	}
	// Their banner in the red camp. Where: 0 he is away from it, 1 he stands there, 2 he has just been struck there, 3 his own banner stands beside it.
	void StageSeize(int32 Scene, int32 Where, float Progress, double Ahead = 7.5, double Aside = 2.4)
	{
		StageBanner(Scene, EStaged::Ready);
		Session->Run().roomId = "room_ch4_red_camp";
		Ui->Refresh();
		if (Where == 3) { Plants(Ahead - 2.0, Aside); }
		Arena->Hero()->unhurt = Where == 2 ? 6 : 200;
		Ui->TourPoints = {Where == 1 || Where == 2 ? PointAt("banner", 0, 1.2, 0.7) : PointAt("banner", 0, Ahead, Aside)};
		Screens->ShowGoal(&GoalOf("room_ch4_red_camp"), Runs(Progress));
	}
	// The ferry. bHeld: somebody of theirs stands at the boat.
	void StageFerry(int32 Scene, float Progress, int32 Reached, bool bAsks, bool bMayLeave, bool bHeld, double BoatAhead = 5.0, double BoatAside = -3.0)
	{
		Back(Scene);
		AsHatamoto("room_ch4_ferry", 9, 71.0f, {"boon_wide_cloth"});
		const FHataUiTourFoe Foes[] = {{Enemy("enemy_ashigaru_swarmer"), 3.2, 1.2, nullptr, 0, 0.6f, 0.3f}, {Enemy("enemy_spear_wall"), bHeld ? BoatAhead + 1.0 : 8.0, bHeld ? BoatAside + 1.2 : 3.4, nullptr, 0, 1.0f, 0.0f},
			{Enemy("ally_toothless"), 2.4, -1.8, nullptr, 0, 0.8f, 0.0f, false, false, hata::Team::Player}, {Enemy("ally_yahei"), 5.8, 0.2, nullptr, 0, 0.8f, 0.0f, false, false, hata::Team::Player}};
		Fight(MakeArrayView(Foes, bAsks ? 2 : 4), 2, 1);
		Ui->TourPoints = {PointAt("boat", 0, BoatAhead, BoatAside, 3.0f)};
		Strikes(MakeArrayView<const TPair<int32, const char*>>({{1, "move_ashigaru_slash"}}), 14);
		Screens->ShowGoal(&GoalOf("room_ch4_ferry"), Runs(Progress, Reached, 0, bAsks, bMayLeave));
	}
	// The drummer in the background, one who hears him and strikes, one who hears him and waits, and one who is too far away to hear anything. He beats it
	// himself, by his own brain, and is put back to where he stands in the picture.
	void StageDrum(int32 Scene)
	{
		Back(Scene);
		AsHatamoto("room_ch4_field_kitchen", 6, 88.0f);
		const FHataUiTourFoe Foes[] = {{Enemy("enemy_drummer"), 9.0, 3.2, nullptr, 0, 1.0f, 0.0f}, {Enemy("enemy_ashigaru_swarmer"), 2.6, 0.8, nullptr, 0, 0.5f, 0.4f}, {Enemy("enemy_spear_wall"), 5.6, -2.2, nullptr, 0, 1.0f, 0.0f},
			{Enemy("enemy_archer"), 7.0, -13.0, nullptr, 0, 0.7f, 0.0f}};
		Fight(Foes, 2, 2);
		const TPair<hata::FighterId, const hata::EnemyDef*> His[] = {{1, Mind("enemy_drummer")}};
		const hata::Vec2 There = Arena->Field()->Find(1)->position;
		Arena->Live(His, 600, [this] { return !Arena->HearsDrum(2); });
		Check(Arena->HearsDrum(2), TEXT("a beat of his has fallen"));
		Arena->Field()->SetTransform(1, There, Arena->Field()->Find(1)->facing);
		Strikes(MakeArrayView<const TPair<int32, const char*>>({{2, "move_ashigaru_slash"}}), 18);
	}
	void StageBeats()
	{
		Back(1);
		AsHatamoto("room_ch4_field_kitchen", 6, 88.0f);
		const FHataUiTourFoe Foes[] = {{Enemy("enemy_drummer"), 11.0, 0.0}, {Enemy("enemy_ashigaru_swarmer"), 4.0, 1.0}, {Enemy("enemy_spear_wall"), 4.0, -1.0}};
		Fight(Foes, 0, 2);
		hata::Fighter& Me = *Arena->Hero();
		Me.def.maxHealth = Me.health = Me.def.maxPosture = 1.0e6f;
	}
	// The real drummer beats for two men with their own brains. Nobody strikes back, so a blow of theirs that no cut would stop is one that the drum
	// carries: on every tick of such a blow the sign has to be there, and it must not be there when a cut would stop it. What the drummer is doing
	// meanwhile does not matter, and for a good part of the time that is something else than letting it ring.
	void SeeBeats()
	{
		const TPair<hata::FighterId, const hata::EnemyDef*> Minds[] = {{1, Mind("enemy_drummer")}, {2, Mind("enemy_ashigaru_swarmer")}, {3, Mind("enemy_spear_wall")}};
		StageBeats();
		int32 Carried = 0, Missing = 0, Plain = 0, Wrong = 0, Else = 0, Out = 0;
		bool bWas = false;
		Arena->Live(Minds, 3600, [&]
		{
			for (const hata::FighterId Id : {2, 3})
			{
				const hata::Fighter& F = *Arena->Field()->Find(Id);
				const bool bSign = Ui->Fight().HearsDrum(F);
				if (F.phase != hata::Phase::Startup || F.phaseTick < 3) { continue; }
				Carried += F.staggerImmune > 0;
				Missing += F.staggerImmune > 0 && !bSign;
				Plain += F.staggerImmune == 0;
				Wrong += F.staggerImmune == 0 && bSign;
				Else += F.staggerImmune > 0 && Arena->StateOf(1) != TEXT("drum_on");
			}
			const bool bNow = Ui->Fight().HearsDrum(*Arena->Field()->Find(2));
			Out += bWas && !bNow;
			bWas = bNow;
			return true;
		});
		Check(Carried > 500 && Else > Carried / 4 && Plain > 0, FString::Printf(TEXT("the drum carries their blows for %d ticks, for %d of them he is at something else, and %d are from before the first beat"), Carried, Else, Plain));
		Check(Missing == 0 && Wrong == 0, FString::Printf(TEXT("the sign is missing on %d ticks of a blow that no cut stops, and stands on %d of one that a cut would stop"), Missing, Wrong));
		Check(Out <= 1, FString::Printf(TEXT("the sign goes out %d times in a minute"), Out));
		Arena->Field()->Inflict(hata::kNoFighter, 1, 1.0e6f, 0.0f, "tour", 0);
		Arena->Live(Minds, 2, [] { return true; });
		Check(!Ui->Fight().HearsDrum(*Arena->Field()->Find(2)) && !Ui->Fight().HearsDrum(*Arena->Field()->Find(3)), TEXT("with him the drum falls silent"));
	}
	// A cut meets somebody while the drummer lifts his sticks for the next beat.
	void CutWhileHeLifts()
	{
		const TPair<hata::FighterId, const hata::EnemyDef*> Minds[] = {{1, Mind("enemy_drummer")}, {2, Mind("enemy_ashigaru_swarmer")}, {3, Mind("enemy_spear_wall")}};
		StageBeats();
		hata::FighterId Who = hata::kNoFighter;
		Arena->Live(Minds, 3600, [&]
		{
			for (const hata::FighterId Id : {2, 3})
			{
				const hata::Fighter& F = *Arena->Field()->Find(Id);
				if (F.phase == hata::Phase::Startup && F.phaseTick > 6 && F.staggerImmune > 0 && Arena->StateOf(1) == TEXT("drum_beat")) { Who = Id; }
			}
			return Who == hata::kNoFighter;
		});
		Check(Who != hata::kNoFighter, TEXT("somebody strikes while the next beat is on its way"));
		hata::Fighter& Me = *Arena->Hero();                       // and in the picture he is nobody special
		Me.def.maxHealth = 130.0f;
		Me.health = 104.0f;
		Me.def.maxPosture = 100.0f;
		Me.posture = 0.0f;
		FHataHit Cut;
		Cut.Event.outcome = hata::HitOutcome::Hit;
		Cut.Event.attacker = Arena->Hero()->id;
		Cut.Event.target = Who;
		Cut.bPlayerAttacks = true;
		Arena->OnHit.Broadcast(Cut);
	}
	// Two strike side by side, near, and his pole stands far behind them: between the two marks there is no room for its disc.
	void StageTwo(double Apart, double Deep, double Aside, bool bField = false)
	{
		Back(1);
		AsHatamoto("room_ch4_red_ridge", 3, 96.0f);
		const FHataUiTourFoe Foes[] = {{Enemy("enemy_ashigaru_swarmer"), 2.6, -Apart}, {Enemy("enemy_ashigaru_swarmer"), 2.6, Apart}};
		Fight(Foes, 2, 1);
		Plants(Deep, Aside);
		if (bField)                                              // and that of their camp close by
		{
			Session->Run().roomId = "room_ch4_red_camp";
			Ui->Refresh();
			Ui->TourPoints = {PointAt("banner", 0, Deep + 1.0, Aside + 0.8)};
			Screens->ShowGoal(&GoalOf("room_ch4_red_camp"), Runs(0.4f));
		}
		Strikes(MakeArrayView<const TPair<int32, const char*>>({{1, "move_ashigaru_slash"}, {2, "move_ashigaru_slash"}}), 14);
	}
	// All ways in which the two and the poles can stand to each other, without pictures.
	void Grid(const TCHAR* Name)
	{
		if (!Asked(Name)) { return; }
		TSharedRef<int32> Good = MakeShared<int32>(0), Least = MakeShared<int32>(99);
		int32 Number = 0;
		const FString Which = Name;
		for (const bool bField : {false, true})
		{
			for (const double Apart : {0.45, 0.6, 0.9})
			{
				for (const double Deep : {5.0, 7.5, 10.0, 13.0, 16.0})
				{
					for (const double Aside : {-0.6, 0.0, 0.6})
					{
						++Number;
						Steps.Add({TEXT("grid"), 0.0f, [=, this] { StageTwo(Apart, Deep, Aside, bField); }, false});
						Steps.Add({TEXT("grid"), 0.0f, [=, this]
						{
							const bool bAll = Ui->Seen.Marks.Num() == 2;
							*Good += SeeDiscs(FString::Printf(TEXT("%s, %.2f m aside, pole at %.1f and %.1f, %d"), *Which, Apart, Deep, Aside, bField)) && bAll;
							*Least = FMath::Min(*Least, Ui->Seen.Discs.Num() - (bField ? 1 : 0));
						}, false});
					}
				}
			}
		}
		Steps.Add({TEXT("grid"), 0.0f, [=, this] { Check(*Good == Number && *Least >= 1, FString::Printf(TEXT("%s: in %d of %d cases with two marks no disc lies on one, and none was left out: %d"), *Which, *Good, Number, *Least)); }, false});
	}
	// The field of flags. What: 0 nobody's, and he is winning it; 1 the same, and a blow has stopped him; 2 his own; 3 Higaki carries it; 4 it stands in
	// Higaki's circle; 5 it has been cut down, and he goes to get it; 6 Higaki fights alone and it does not matter any more; 7 it has just been cut down.
	void StageField(int32 Scene, int32 What, const char* Move = nullptr, double Ahead = 7.0, double Aside = 0.4)
	{
		Back(Scene);
		AsHatamoto("room_ch4_flag_field", 11, 104.0f, {"boon_name_thread", "boon_deep_pole"});
		const hata::BossDef& Boss = *BossOf("boss_higaki");
		const FHataUiTourFoe Foes[] = {{&Boss.fighter, 5.6, 1.3, nullptr, 0, What < 3 ? 0.88f : What != 6 ? 0.55f : 0.2f, 0.35f}, {Enemy("enemy_ashigaru_swarmer"), 4.4, -2.6, nullptr, 0, 1.0f, 0.0f}, {Enemy("enemy_ashigaru_swarmer"), 7.0, -3.4, nullptr, 0, 1.0f, 0.0f}};
		Fight(Foes, 2, 1, &Boss);
		hata::CombatWorld& World = *Arena->Field();
		const hata::Vec2 There = PointAt("", 0, What < 2 ? 1.1 : 7.6, What < 2 ? -0.8 : -0.6).at;
		World.RaiseField(hata::FieldDef(), There);
		World.FieldLord(1);
		World.JoinField(2);
		World.JoinField(3);
		if (What < 2) { for (int32 I = 0; I < 52; ++I) { World.Step(false); } }
		if (What == 1) { Arena->Hero()->unhurt = 4; }
		if (What == 2) { World.GiveField(hata::FieldOwner::Player); for (int32 I = 0; I < 70; ++I) { World.Step(false); } }
		if (What == 3) { World.GiveField(hata::FieldOwner::Enemy, 2, false, 1); World.LiftField(); for (int32 I = 0; I < 70; ++I) { World.Step(false); } }
		if (What == 4 || What == 5 || What == 7)
		{
			World.GiveField(hata::FieldOwner::Enemy, 2, false, 1);
			World.PlantField(PointAt("", 0, Ahead, Aside).at, 3, 5.0f, 28.0f);
			const_cast<hata::Prop*>(World.FindProp(World.Field()->prop))->hitsLeft = 2;
			for (int32 I = 0; I < 70; ++I) { World.Step(false); }
		}
		if (What == 5 || What == 7) { World.LiftField(); const_cast<hata::FieldState*>(World.Field())->carried = false; World.GiveField(hata::FieldOwner::Nobody, 0, false, 1); }
		if (What == 6) { World.GiveField(hata::FieldOwner::Nobody, 0, false, 1); }
		if (What == 7) { World.FieldLord(1); World.Inflict(hata::kNoFighter, 1, 0.0f, 60.0f, "higaki_pole", 60); World.Step(false); }
		if (Move) { Strikes(MakeArrayView<const TPair<int32, const char*>>({{1, Move}}), 16); }
	}

	// No word of the fight may lie on another one. Numbers on a bar and what follows a name are drawn side by side and do not meet either.
	void SeeApart()
	{
		const TArray<FHataWords>& Words = Ui->Seen.Words;
		FString Bad;
		for (int32 I = 0; I < Words.Num(); ++I)
		{
			const FBox2f Mine = Words[I].Box.ExpandBy(FVector2f(-3.0f, -3.0f));
			for (int32 Other = 0; Other < I; ++Other) { if (Words[Other].Box.ExpandBy(FVector2f(-3.0f, -3.0f)).Intersect(Mine)) { Bad += TEXT(" ") + Words[I].Words + TEXT("/") + Words[Other].Words; } }
		}
		const float Wide = SeenWide(), High = Seen.Y / FMath::Max(0.01f, Ui->Seen.Scale);
		for (const FHataWords& One : Words) { if (One.Box.Min.X < 0.0f || One.Box.Max.X > Wide || One.Box.Min.Y < 0.0f || One.Box.Max.Y > High) { Bad += TEXT(" out:") + One.Words; } }
		Check(Bad.IsEmpty(), TEXT("words lie on nothing and in the picture:") + Bad);
	}
	// What somebody says, the prompt, and what it costs: three lines with room between them. The frame of the key is a little higher than its word.
	void SeeOneBelowTheOther()
	{
		const auto Of = [this](const TCHAR* Begins) { return Ui->Seen.Words.FindByPredicate([Begins](const FHataWords& One) { return One.Words.StartsWith(Begins); }); };
		const FHataWords *Said = Of(TEXT("等会儿")), *Prompt = Of(TEXT("上船")), *Price = Of(TEXT("现在走"));
		const float Upper = Said && Prompt ? Prompt->Box.Min.Y - Said->Box.Max.Y : -1.0f, Lower = Price && Prompt ? Price->Box.Min.Y - Prompt->Box.Max.Y : -1.0f;
		Check(Upper >= 14.0f && Lower >= 10.0f, FString::Printf(TEXT("the prompt has %.0f above it and %.0f below it"), Upper, Lower));
	}
	// The discs that show the way to what lies behind him are beside his body and beside each other.
	void SeeBesideHim(int32 Most)
	{
		const TArray<FBox2f>& Discs = Ui->Seen.Discs;
		const FBox2f& Him = Ui->Seen.Him;
		Check(Him.bIsValid && Discs.Num() == Most, FString::Printf(TEXT("%d discs show the way, and he is in the picture: %d"), Most, Discs.Num()));
		for (int32 I = 0; I < Discs.Num(); ++I)
		{
			Check(!Him.bIsValid || !Him.Intersect(Discs[I]), FString::Printf(TEXT("a disc at X=%.0f Y=%.0f is beside him"), Discs[I].GetCenter().X, Discs[I].GetCenter().Y));
			for (int32 Other = 0; Other < I; ++Other) { Check(!Discs[I].Intersect(Discs[Other]), TEXT("two discs are beside each other")); }
		}
	}
	// Between the line of the fork and the line that teaches there has to be room to see that they are two.
	void SeeGap()
	{
		TArray<FBox2f> Low;
		for (const FBox2f& One : Ui->Seen.Kept) { if (One.Min.Y > 0.6f * Seen.Y / FMath::Max(0.01f, Ui->Seen.Scale)) { Low.Add(One); } }
		Low.Sort([](const FBox2f& A, const FBox2f& B) { return A.Max.Y < B.Max.Y; });
		const float Gap = Low.Num() == 3 ? Low[2].Min.Y - Low[1].Max.Y : -1.0f;      // the line, its bar, and the lesson
		Check(Gap >= 26.0f, FString::Printf(TEXT("the line of the fork and the lesson are %.0f apart, %d lines"), Gap, Low.Num()));
	}

	hata::RunSummary FallenIn4(const char* By, int32 Depth, int32 Seconds) const
	{
		hata::RunSummary Run = FallenIn3(By, Depth, Seconds);
		Run.chapterId = "ch4";
		return Run;
	}
	TArray<FHataCard> FlagCards() const
	{
		TArray<FHataCard> Cards;
		for (const hata::BoonDef& Boon : Session->Content().boons)
		{
			const FHataCard Card{HataUnits::ToText(Boon.id), HataUnits::ToText(Boon.name), HataUnits::ToText(Boon.description), HataUnits::ToText(Boon.school), Boon.rarity, 0, true};
			if (Card.School == TEXT("旗印") && !Cards.ContainsByPredicate([&Card](const FHataCard& One) { return One.Rarity == Card.Rarity; })) { Cards.Add(Card); }
		}
		return Cards;
	}

	static inline const FString CostOfLeaving = TEXT("现在走，恩赐就没了。等六个都上了船，能缓口气，回 30 点生命");
	void Beats4()
	{
		using EKind = hata::EncounterEvent::Kind;
		const auto Nothing = [] {};
		const auto Ignore = [](int32) {};
		const auto Apart = [this] { SeeApart(); };
		const FString Gifts = TEXT("回气快　挡得省　打得沉");

		// His banner: with him, planted, helping or not, left behind, given up, cut down, taken back. On the dark picture and before nothing but sky.
		Picture(TEXT("ch4_banner_ready"), 4.4f, [this] { Close(); Screens->ShowHud(nullptr); StageBanner(1, EStaged::Ready); }, {TEXT("可以立旗"), TEXT("立旗")}, Apart);
		Picture(TEXT("ch4_banner_helps"), 0.9f, [this] { StageBanner(1, EStaged::Helps); }, {TEXT("旗护着你"), Gifts, TEXT("拔旗")}, Apart);
		Picture(TEXT("ch4_banner_few"), 0.9f, [this] { StageBanner(0, EStaged::Few); }, {TEXT("旗立着"), TEXT("附近敌人少，它还帮不上")}, Apart);
		Picture(TEXT("ch4_banner_outside"), 0.9f, [this] { StageBanner(1, EStaged::Outside); }, {TEXT("你在圈外"), TEXT("回到旗边，它才护得着你"), TEXT("按住弃旗"), TEXT("!") + Gifts}, Apart);
		Picture(TEXT("ch4_banner_behind"), 0.9f, [this] { StageBanner(0, EStaged::Behind); }, {TEXT("你在圈外")}, [this] { SeeApart(); SeeBesideHim(1); });
		Picture(TEXT("ch4_banner_gives_up"), 0.6f, [this] { StageBanner(1, EStaged::GivesUp); }, {TEXT("正在弃旗"), TEXT("一松手，就不弃了")}, Apart);
		Picture(TEXT("ch4_banner_given"), 4.4f, [this] { StageBanner(1, EStaged::Given, {"boon_bait_cloth"}); }, {TEXT("旗弃了")}, [this] { SeeApart(); Check(Arena->Boons()->Baited(*Arena->Field()->Find(3)), TEXT("whoever has struck at the decoy is marked")); });
		Picture(TEXT("ch4_banner_down"), 0.6f, [this] { StageBanner(1, EStaged::Down); }, {TEXT("旗倒了"), TEXT("立旗")}, Apart);
		Picture(TEXT("ch4_banner_pulled"), 0.6f, [this] { StageBanner(0, EStaged::Pulled, {"boon_carried_banner", "boon_name_thread", "boon_banner_hedge"}, 3); }, {TEXT("旗在背上"), TEXT("绣名"), TEXT("背旗"), TEXT("枪列")}, Apart);
		Picture(TEXT("ch4_banner_free"), 0.6f, [this] { StageBanner(1, EStaged::Ready, {"boon_no_banner", "boon_carried_banner"}); }, {TEXT("!可以立旗"), TEXT("不举旗"), TEXT("背旗")}, Apart);
		Picture(TEXT("ch4_sky_banner_ready"), 0.6f, [this] { StageBanner(2, EStaged::Ready); }, {TEXT("可以立旗"), TEXT("立旗")}, Apart);
		Picture(TEXT("ch4_sky_banner_free"), 0.6f, [this] { StageBanner(2, EStaged::Ready, {"boon_no_banner"}); }, {TEXT("!可以立旗"), TEXT("立旗"), TEXT("不举旗")}, Apart);
		Picture(TEXT("ch4_sky_banner_helps"), 0.6f, [this] { StageBanner(2, EStaged::Helps, {"boon_name_thread", "boon_deep_pole", "boon_banner_hedge"}, 2); }, {TEXT("旗护着你"), Gifts, TEXT("拔旗"), TEXT("绣名"), TEXT("枪列")}, Apart);
		Picture(TEXT("ch4_sky_banner_outside"), 0.6f, [this] { StageBanner(2, EStaged::Outside); }, {TEXT("你在圈外"), TEXT("回到旗边，它才护得着你"), TEXT("按住弃旗")}, Apart);
		Picture(TEXT("ch4_sky_banner_gives_up"), 0.6f, [this] { StageBanner(2, EStaged::GivesUp); }, {TEXT("正在弃旗"), TEXT("一松手，就不弃了")}, Apart);
		Picture(TEXT("ch4_sky_banner_down"), 0.6f, [this] { StageBanner(2, EStaged::Down); }, {TEXT("旗倒了"), TEXT("立旗")}, Apart);
		Picture(TEXT("ch4_sky_banner_given"), 0.6f, [this] { StageBanner(2, EStaged::Given); }, {TEXT("旗弃了")}, Apart);

		Picture(TEXT("ch4_banner_two_marks"), 0.9f, [this] { StageTwo(0.45, 13.0, 0.0); }, {TEXT("你在圈外")}, Apart);
		Picture(TEXT("ch4_seize_two_marks"), 0.9f, [this] { StageTwo(0.6, 13.0, -0.6, true); }, {TEXT("夺旗")}, Apart);
		Grid(TEXT("ch4_grid"));

		// Where it would do nothing, nothing asks for it: before one man alone, and when nobody is left.
		Picture(TEXT("ch4_banner_alone"), 1.6f, [this] { StageBanner(1, EStaged::Alone); }, {TEXT("!可以立旗"), TEXT("立旗")}, Apart);
		Picture(TEXT("ch4_banner_over"), 1.6f, [this] { StageBanner(1, EStaged::Over); }, {TEXT("旗立着"), TEXT("!你在圈外"), TEXT("!回到旗边，它才护得着你"), TEXT("!附近敌人少，它还帮不上")}, Apart);

		// The word goes with the last of them, and not a second later.
		Then(0.0f, [this] { StageBanner(1, EStaged::Ready); });
		Then(0.6f, [this] { Arena->AllFall(); });
		Picture(TEXT("ch4_banner_last_falls"), 0.2f, [] {}, {TEXT("!可以立旗")});
		// Beside one man alone it does something for whoever has a use for a banner that falls or is given up.
		Picture(TEXT("ch4_banner_lures_one"), 0.9f, [this] { StageBanner(1, EStaged::Alone, {"boon_bait_cloth"}); }, {TEXT("可以立旗"), TEXT("立旗")}, Apart);
		Picture(TEXT("ch4_banner_burns_one"), 0.9f, [this] { StageBanner(1, EStaged::Alone, {"boon_fallen_fire"}); }, {TEXT("可以立旗"), TEXT("立旗")}, Apart);

		// Those who come running, beside long lists; the mark stays until the run is over.
		Picture(TEXT("ch4_run_lists"), 2.4f, [this] { StageRun(1, 24); }, {}, [this] { SeeListsFree(2); SeeMarksInOrder(1, 2); });
		Picture(TEXT("ch4_run_active"), 2.4f, [this] { StageRun(1, 47); }, {}, [this] { SeeListsFree(2); SeeMarksInOrder(1, 2); });
		Picture(TEXT("ch4_run_past"), 0.9f, [this] { StageRunPast(); }, {}, [this] { SeePast(1, 2); });

		// The name of a room: not while somebody speaks, after him; short where they are near, not at all where they stand before him or have just talked to him.
		Picture(TEXT("ch4_name_said"), 1.7f, [this] { StageArrival("room_ch4_fallen_camp", 2.4f, 16.0); }, {TEXT("前头有人。"), TEXT("!弃营")}, Apart);
		Picture(TEXT("ch4_name_after"), 2.6f, [] {}, {TEXT("弃营"), TEXT("!前头有人。")}, Apart);
		Picture(TEXT("ch4_name_near"), 1.9f, [this] { StageArrival("room_ch4_dyke", 0.0f, 8.0); }, {TEXT("堤上")}, Apart);
		Picture(TEXT("ch4_name_near_gone"), 1.8f, [] {}, {TEXT("!堤上")}, Apart);
		Picture(TEXT("ch4_name_before_him"), 1.7f, [this] { StageArrival("room_ch4_burnt_granary", 0.0f, 4.0); }, {TEXT("!粮仓")}, Apart);
		Then(0.0f, [this] { StageArrival("room_ch4_horse_fence", 0.0f, 16.0, true); });
		Then(0.8f, [this] { Close(); });
		Picture(TEXT("ch4_name_talked"), 1.7f, [] {}, {TEXT("!马防栅")}, Apart);
		Picture(TEXT("ch4_name_talked_after"), 2.0f, [this] { Arena->AllFall(); }, {TEXT("马防栅")}, Apart);
		// As it goes in most rooms: somebody speaks, and before he has finished one of them strikes. Then the name comes once the last of them has fallen, long enough to be read.
		Then(0.0f, [this] { StageArrival("room_ch4_fallen_camp", 2.4f, 16.0); });
		Then(1.5f, [this] { Strikes(MakeArrayView<const TPair<int32, const char*>>({{1, "move_ashigaru_slash"}}), 3); });
		Then(1.0f, [this] { Arena->Field()->FindMutable(1)->phase = hata::Phase::Idle; });
		Picture(TEXT("ch4_name_fight"), 1.8f, [] {}, {TEXT("!弃营"), TEXT("!前头有人。")}, Apart);
		Picture(TEXT("ch4_name_late"), 2.0f, [this] { Arena->AllFall(); }, {TEXT("弃营"), TEXT("!前头有人。")}, [this] { SeeApart(); Check(Ui->Seen.Words.ContainsByPredicate([this](const FHataWords& One) { return !Ui->Facts().Goal.IsEmpty() && One.Words == Ui->Facts().Goal; }), TEXT("and with it what he wants in this chapter")); });
		Then(2.4f, [this] { Check(Ui->Fight().RoomNameRead() >= 1.2f && Ui->Fight().RoomNameRead() < 3.6f, FString::Printf(TEXT("it could be read for %.1f s"), Ui->Fight().RoomNameRead())); });

		// Three hundred ticks beside it.
		Picture(TEXT("ch4_hold_begin"), 4.4f, [this] { StageHold(1, 0, 0.0f); }, {TEXT("守旗"), TEXT("立起旗，守在圈里")}, Apart);
		Picture(TEXT("ch4_hold_in"), 0.9f, [this] { StageHold(1, 1, 0.44f); }, {TEXT("别出圈，再守 3 秒")}, Apart);
		Picture(TEXT("ch4_hold_out"), 0.9f, [this] { StageHold(0, 2, 0.44f); }, {TEXT("你在圈外，不算数"), TEXT("你在圈外"), TEXT("!回到旗边，它才护得着你")}, Apart);
		Picture(TEXT("ch4_hold_down"), 0.9f, [this] { StageHold(1, 3, 0.7f); }, {TEXT("守旗"), TEXT("旗倒了，15 秒后再立"), TEXT("旗倒了"), TEXT("!15 秒后能再立")}, Apart);
		Then(0.0f, [this] { StageHold(1, 1, 0.99f); });
		Picture(TEXT("ch4_hold_done"), 0.5f, [this] { Tell(EKind::Done, -1, 0, true); }, {TEXT("守住了")});
		// He has done what he was asked for, with one man left: nothing tells him now that it is of no use.
		Then(0.0f, [this] { StageHold(1, 4, 0.99f); });
		Picture(TEXT("ch4_hold_done_few"), 1.0f, [this] { Tell(EKind::Done, -1, 0, true); }, {TEXT("守住了"), TEXT("旗立着"), TEXT("!附近敌人少，它还帮不上")}, Apart);
		Picture(TEXT("ch4_sky_hold_in"), 0.9f, [this] { StageHold(2, 1, 0.6f); }, {TEXT("守旗"), TEXT("别出圈，再守 2 秒")}, Apart);
		Picture(TEXT("ch4_sky_hold_out"), 0.9f, [this] { StageHold(2, 2, 0.6f); }, {TEXT("你在圈外，不算数")}, Apart);

		// The banner of their camp.
		Picture(TEXT("ch4_seize_away"), 4.4f, [this] { StageSeize(1, 0, 0.0f); }, {TEXT("夺旗"), TEXT("去他们的旗边站住")}, Apart);
		Picture(TEXT("ch4_seize_behind"), 0.9f, [this] { StageSeize(0, 0, 0.35f, -8.0, 3.0); }, {TEXT("离远了，回旗边站住")}, [this] { SeeApart(); SeeBesideHim(1); });
		Picture(TEXT("ch4_seize_wins"), 0.9f, [this] { StageSeize(1, 1, 0.55f); }, {TEXT("站住，别挨刀")}, Apart);
		Picture(TEXT("ch4_seize_struck"), 0.9f, [this] { StageSeize(1, 2, 0.55f); }, {TEXT("挨了刀，缓一缓再夺")}, Apart);
		Picture(TEXT("ch4_seize_banner"), 4.4f, [this] { StageSeize(0, 3, 0.7f); }, {TEXT("你的旗插在边上，替你夺着")}, Apart);
		Picture(TEXT("ch4_seize_done"), 0.5f, [this] { Tell(EKind::Done, -1, 0, true); }, {TEXT("旗夺下来了")});
		Picture(TEXT("ch4_sky_seize"), 0.9f, [this] { StageSeize(2, 2, 0.4f); }, {TEXT("夺旗"), TEXT("挨了刀，缓一缓再夺")}, Apart);

		// The ferry. The words on the key are the flow's; the line below them is ours.
		Picture(TEXT("ch4_ferry_asks"), 4.4f, [this] { StageFerry(1, 0.0f, 0, true, false, false); Screens->ShowPrompt(TEXT("[E] 谁留下")); }, {TEXT("断后"), TEXT("总得有人留下。去船边说一声"), TEXT("谁留下")}, Apart);
		Picture(TEXT("ch4_ferry_boards"), 0.9f, [this] { Screens->ShowPrompt(FString()); StageFerry(1, 0.6f, 2, false, false, false); }, {TEXT("守住船边，还有四个没上船")}, Apart);
		Picture(TEXT("ch4_ferry_held"), 0.9f, [this] { StageFerry(0, 0.6f, 2, false, true, true); }, {TEXT("船边有敌人，没人敢上")}, Apart);
		Picture(TEXT("ch4_ferry_leave"), 0.9f, [this] { StageFerry(1, 0.3f, 3, false, true, false, 1.6, -1.0); Screens->ShowPrompt(TEXT("[E] 上船")); }, {TEXT("上船"), CostOfLeaving}, Apart);
		Picture(TEXT("ch4_ferry_leave_said"), 0.9f, [this] { Screens->ShowSaid(TEXT("瘦子"), TEXT("等会儿，我草鞋还没系好！"), 20.0f); }, {TEXT("上船"), TEXT("等会儿，我草鞋还没系好！"), CostOfLeaving}, [this] { SeeApart(); SeeOneBelowTheOther(); });
		Then(0.0f, [this] { Screens->ShowSaid(FString(), FString(), 0.0f); });
		// He has had the time to read it, and somebody strikes: the ground in front of him is free again. When nobody strikes any more it comes back.
		Picture(TEXT("ch4_ferry_price_gone"), 8.5f, [this] { StageFerry(1, 0.3f, 3, false, true, false, 1.6, -1.0); Screens->ShowPrompt(TEXT("[E] 上船")); }, {TEXT("上船"), TEXT("!") + CostOfLeaving}, Apart);
		Picture(TEXT("ch4_ferry_price_back"), 2.4f, [this] { for (int32 I = 0; I < 150; ++I) { Arena->Field()->Step(false); } }, {TEXT("上船"), CostOfLeaving}, Apart);
		Picture(TEXT("ch4_ferry_behind"), 0.9f, [this] { StageFerry(1, 0.3f, 3, false, true, false, -7.0, -2.0); Plants(-7.6, -1.9); Screens->ShowPrompt(FString()); }, {}, [this] { SeeApart(); SeeBesideHim(2); });
		Picture(TEXT("ch4_ferry_full"), 0.5f, [this] { Tell(EKind::Done, -1, 0, true); }, {TEXT("都上了船")});
		Then(0.0f, [this] { StageFerry(1, 0.3f, 4, false, true, false); });
		Picture(TEXT("ch4_ferry_left"), 0.5f, [this] { Tell(EKind::Done, -1, 0, false); }, {TEXT("船走了，还有两个在岸上")});
		Picture(TEXT("ch4_sky_ferry"), 0.9f, [this] { StageFerry(2, 0.3f, 3, false, true, false, 1.6, -1.0); Screens->ShowPrompt(TEXT("[E] 上船")); }, {TEXT("断后"), TEXT("上船"), CostOfLeaving}, Apart);
		Then(0.0f, [this] { Screens->ShowPrompt(FString()); });

		// Those who fall: beside the fight, and never on a warning. In the second picture one stands where the names would come.
		Picture(TEXT("ch4_fallen"), 1.2f, [this] { StageFerry(1, 0.3f, 3, false, true, false); Ui->Falls(TEXT("ally_toothless")); Ui->Falls(TEXT("ally_yahei")); }, {TEXT("豁牙"), TEXT("弥平"), TEXT("倒下了")}, Apart);
		Picture(TEXT("ch4_fallen_later"), 1.8f, [] {}, {TEXT("豁牙"), TEXT("弥平")});
		Picture(TEXT("ch4_fallen_gone"), 7.0f, [] {}, {TEXT("!豁牙"), TEXT("!弥平")});      // of a long frame only 0.05 s count, so on a busy machine they stay longer
		Picture(TEXT("ch4_fallen_marked"), 1.2f, [this] { StageFallenBeside(); }, {TEXT("豁牙"), TEXT("弥平")}, Apart);
		Picture(TEXT("ch4_sky_fallen"), 1.2f, [this] { StageFerry(2, 0.3f, 3, false, true, false); Ui->Falls(TEXT("ally_toothless")); }, {TEXT("豁牙"), TEXT("倒下了")}, Apart);

		// The drum: who hears it, whose blow no cut will stop, and that one has just not stopped him.
		Picture(TEXT("ch4_drum"), 0.9f, [this] { StageDrum(1); }, {}, [this] { SeeApart(); Check(Ui->Fight().HearsDrum(*Arena->Field()->Find(2)) && Ui->Fight().HearsDrum(*Arena->Field()->Find(3)) && !Ui->Fight().HearsDrum(*Arena->Field()->Find(4)) && !Ui->Fight().HearsDrum(*Arena->Field()->Find(1)), TEXT("two hear the drum, one is too far away, and he who beats it is no hearer")); });
		Picture(TEXT("ch4_drum_goes_on"), 0.3f, [this] { StageDrum(1); Ui->GoesOn(2); }, {TEXT("没收手")}, Apart);
		Picture(TEXT("ch4_sky_drum_goes_on"), 0.3f, [this] { StageDrum(2); Ui->GoesOn(2); }, {TEXT("没收手")}, Apart);
		if (Asked(TEXT("ch4_drum_beats"))) { Then(0.0f, [this] { SeeBeats(); }); }
		Picture(TEXT("ch4_drum_cut_between"), 0.3f, [this] { CutWhileHeLifts(); }, {TEXT("没收手")}, Apart);

		// Higaki and the banner of the field.
		Picture(TEXT("ch4_field_wins"), 2.4f, [this] { Screens->ShowHud(nullptr); StageField(1, 0); }, {TEXT("旗还没主"), TEXT("站住，正在夺")}, Apart);
		Picture(TEXT("ch4_field_struck"), 2.4f, [this] { StageField(1, 1); }, {TEXT("挨了刀，缓一缓再夺")}, Apart);
		Picture(TEXT("ch4_field_yours"), 2.4f, [this] { StageField(0, 2); }, {TEXT("旗是你的"), TEXT("他们替你打")}, Apart);
		Picture(TEXT("ch4_field_carried"), 2.4f, [this] { StageField(1, 3, "move_higaki_charge"); }, {TEXT("旗在他手里"), TEXT("等他插下，去砍旗杆")}, Apart);
		Picture(TEXT("ch4_field_circle"), 2.4f, [this] { StageField(1, 4, "move_higaki_sweep"); }, {TEXT("旗是他的"), TEXT("砍旗杆，或者引他出圈")}, Apart);
		Picture(TEXT("ch4_field_behind"), 2.4f, [this] { StageField(1, 4, "move_higaki_sweep", -7.0, 0.6); Plants(-7.4, 1.0); }, {TEXT("旗是他的"), TEXT("他离了旗，趁现在"), TEXT("你在圈外")}, [this] { SeeApart(); SeeBesideHim(2); });
		Picture(TEXT("ch4_field_dazed"), 2.4f, [this] { StageField(1, 7); }, {TEXT("旗倒了"), TEXT("他愣住了，趁现在")}, Apart);
		Picture(TEXT("ch4_field_fell"), 2.4f, [this] { StageField(0, 5); }, {TEXT("绯垣"), TEXT("旗倒了"), TEXT("他得回去扛起来")}, Apart);
		Picture(TEXT("ch4_field_alone"), 2.4f, [this] { StageField(1, 6); }, {TEXT("!旗还没主"), TEXT("!旗倒了")}, Apart);
		Picture(TEXT("ch4_sky_field_circle"), 2.4f, [this] { StageField(2, 4); }, {TEXT("绯垣"), TEXT("旗是他的"), TEXT("砍旗杆，或者引他出圈")}, Apart);
		Picture(TEXT("ch4_sky_field_wins"), 2.4f, [this] { StageField(2, 0); }, {TEXT("绯垣"), TEXT("旗还没主"), TEXT("站住，正在夺")}, Apart);

		// What is taught, with every kind of key.
		Picture(TEXT("ch4_lesson_banner"), 0.6f, [this] { StageBanner(1, EStaged::Ready); Ui->Lessons().Pretend(EHataLesson::Banner); }, {TEXT("人围上来了，按"), TEXT("插下旗。站在圈里，挡得省，打得沉")}, Apart);
		Picture(TEXT("ch4_lesson_banner_xbox"), 0.6f, [this] { Ui->Watcher().Pretend(EHataDevice::Xbox); });
		Picture(TEXT("ch4_lesson_far_playstation"), 0.6f, [this] { StageBanner(0, EStaged::Outside); Ui->Watcher().Pretend(EHataDevice::PlayStation); Ui->Lessons().Pretend(EHataLesson::BannerFar); }, {TEXT("离了圈，旗护不着你。回旗边按"), TEXT("拔起，来不及就按住弃旗"), TEXT("!回到旗边，它才护得着你")}, Apart);
		Picture(TEXT("ch4_sky_lesson_banner"), 0.6f, [this] { StageBanner(2, EStaged::Ready); Ui->Lessons().Pretend(EHataLesson::Banner); }, {TEXT("人围上来了，按"), TEXT("插下旗。站在圈里，挡得省，打得沉")}, Apart);
		Picture(TEXT("ch4_controls"), 0.7f, [this] { Screens->ShowPause([](EHataPause) {}); Press(EKeys::Down); }, {TEXT("立旗")}, Apart);

		// The fork of chapter 3: its line and the lesson used to lie close above each other. Whoever is held is taught nothing else.
		Picture(TEXT("ch3_fork_held"), 0.6f, [this] { Close(); StageHeld(1, 90, 30, 60.0f, 0); Ui->Lessons().Pretend(EHataLesson::Dodge); }, {TEXT("被叉住了，按"), TEXT("挣脱"), TEXT("!他要出手了，按")});
		Picture(TEXT("ch3_fork_rope"), 0.6f, [this] { StageHeld(1, 0, 0, 60.0f, 80); Ui->Lessons().Pretend(EHataLesson::Guard); }, {TEXT("绳子缠住了脚，闪不开，按"), TEXT("一刀接着一刀，按住")}, [this] { SeeGap(); });
		// The pages of the pause that follow show him with boons of the new school.
		Then(0.0f, [this] { Ui->Lessons().Pretend(EHataLesson::Count); StageBanner(1, EStaged::Ready, {"boon_wide_cloth", "boon_deep_pole", "boon_bait_cloth", "boon_name_thread", "boon_carried_banner"}); });

		Picture(TEXT("ch4_chapters"), 1.2f, [=, this] { Back(1); Screens->ShowChapters(FiveChapters(), Ignore); for (int32 I = 0; I < 3; ++I) { Press(EKeys::Right); } }, {TEXT("赤"), TEXT("扛上白旗，去边境")});
		Picture(TEXT("ch4_cards"), 1.2f, [=, this] { Back(1); Screens->ShowCards(FlagCards(), 66, false, Ignore); }, {TEXT("宽旗"), TEXT("饵旗")});
		Picture(TEXT("ch4_promotion_before"), 1.3f, [=, this] { Back(1); Screens->ShowPromotion(TEXT("旗本"), TEXT("大将"), Decision(hata::Rank::Taisho), Nothing); });
		Picture(TEXT("ch4_promotion"), 2.6f, [] {}, {TEXT("从此多了一个选择"), TEXT("头一道令：断后，折二名"), TEXT("豁牙。弥平。名字，他自己记着。")}, [this] { Check(Says(TEXT("合一百四十")), TEXT("his life is what the kit of the rank says")); });
		for (const FDeath3& One : Deaths4)
		{
			Picture(*(FString(TEXT("ch4_death_")) + One.Name), 3.6f, [=, this] { Screens->ShowDeath(FallenIn4(One.By, One.Depth, One.Seconds), Session->NameOf(One.By), Nothing); }, {}, [this] { SeeSlip(); });
		}
	}
	static constexpr FDeath3 Deaths4[] = {{TEXT("monk"), "enemy_monk", 5, 921}, {TEXT("drummer"), "enemy_drummer", 7, 1302}, {TEXT("higaki"), "boss_higaki", 11, 1964}};
	// The advice of the drum is the longest there is. All of it has to be in the picture, and on nothing else.
	void SeeSlip()
	{
		SeeApart();
		Check(Says(TEXT("下回记着")), TEXT("the slip with the advice is there"));
	}
	// One strikes from the right, where the names of the fallen have their first place.
	void StageFallenBeside()
	{
		StageFerry(1, 0.3f, 3, false, true, false);
		Arena->Field()->SetTransform(1, PointAt("", 0, 2.0, 5.9).at, {0.0f, 1.0f});
		Ui->Falls(TEXT("ally_toothless"));
		Ui->Falls(TEXT("ally_yahei"));
	}
	// Large letters reach down to where his mark is, so the names have gone to their next place.
	void SeeMoved()
	{
		const FHataWords* Name = Ui->Seen.Words.FindByPredicate([](const FHataWords& One) { return One.Words == TEXT("豁牙"); });
		const FBox2f* Mark = Ui->Seen.Marks.FindByPredicate([this](const FBox2f& One) { return One.Max.X > 0.8f * SeenWide(); });
		Check(Mark && Mark->Min.Y < 330.0f, FString::Printf(TEXT("a warning stands where the names have their first place, at %.0f"), Mark ? Mark->Min.Y : 0.0f));
		Check(Name && Mark && (Name->Box.Max.X < Mark->Min.X || Name->Box.Min.Y > Mark->Max.Y), TEXT("the names have made room for it"));
	}
	// The line that teaches begins behind the bar of his health, with its ink.
	void SeeBeside()
	{
		const FHataWords* Line = Ui->Seen.Words.FindByPredicate([](const FHataWords& One) { return One.Words.StartsWith(TEXT("离了圈")); });
		const FHataWords* Number = Ui->Seen.Words.FindByPredicate([](const FHataWords& One) { return One.Words.EndsWith(TEXT(" / 130")); });
		const float Gap = Line && Number ? Line->Box.Min.X - Number->Box.Max.X : -1.0f;
		Check(Gap >= 40.0f, FString::Printf(TEXT("the lesson begins %.0f behind the number of his health"), Gap));
	}
	void Large4()
	{
		const auto Nothing = [] {};
		const auto Ignore = [](int32) {};
		const auto Apart = [this] { SeeApart(); };
		Picture(TEXT("large_ch4_banner_helps"), 0.9f, [this] { Close(); Screens->ShowHud(nullptr); StageBanner(1, EStaged::Helps, {"boon_name_thread", "boon_banner_hedge"}, 3); }, {TEXT("旗护着你"), TEXT("绣名"), TEXT("枪列")}, Apart);
		Picture(TEXT("large_ch4_banner_outside"), 0.9f, [this] { StageBanner(1, EStaged::Outside); Ui->Lessons().Pretend(EHataLesson::BannerFar); }, {TEXT("你在圈外"), TEXT("离了圈，旗护不着你。回旗边按"), TEXT("拔起，来不及就按住弃旗")}, [this] { SeeApart(); SeeBeside(); });
		Picture(TEXT("large_ch4_seize_two_marks"), 0.9f, [this] { Ui->Lessons().Pretend(EHataLesson::Count); StageTwo(0.6, 16.0, 0.0, true); }, {TEXT("夺旗")}, Apart);
		Grid(TEXT("large_ch4_grid"));
		Picture(TEXT("large_ch4_banner_down"), 0.9f, [this] { StageBanner(2, EStaged::Down); }, {TEXT("旗倒了"), TEXT("立旗")}, Apart);
		Picture(TEXT("large_ch4_banner_pulled"), 0.9f, [this] { StageBanner(2, EStaged::Pulled, {"boon_carried_banner", "boon_name_thread", "boon_banner_hedge"}, 3); }, {TEXT("旗在背上"), TEXT("绣名"), TEXT("背旗"), TEXT("枪列")}, Apart);
		Picture(TEXT("large_ch4_hold_out"), 0.9f, [this] { StageHold(2, 2, 0.44f); }, {TEXT("守旗"), TEXT("你在圈外，不算数")}, Apart);
		Picture(TEXT("large_ch4_seize"), 4.4f, [this] { StageSeize(1, 3, 0.7f); }, {TEXT("夺旗"), TEXT("你的旗插在边上，替你夺着")}, Apart);
		Picture(TEXT("large_ch4_ferry"), 0.9f, [this] { StageFerry(1, 0.3f, 3, false, true, false, 1.6, -1.0); Screens->ShowPrompt(TEXT("[E] 上船")); Ui->Lessons().Pretend(EHataLesson::Banner); Ui->Falls(TEXT("ally_toothless")); Ui->Falls(TEXT("ally_yahei")); },
			{TEXT("上船"), CostOfLeaving, TEXT("!人围上来了，按"), TEXT("豁牙"), TEXT("弥平")}, Apart);
		Picture(TEXT("large_ch4_ferry_said"), 1.2f, [this] { StageFerry(1, 0.3f, 3, false, true, false, 1.6, -1.0); Screens->ShowPrompt(TEXT("[E] 上船")); Ui->Lessons().Pretend(EHataLesson::Count); Screens->ShowSaid(TEXT("瘦子"), TEXT("等会儿，我草鞋还没系好！"), 20.0f); }, {TEXT("上船"), TEXT("等会儿，我草鞋还没系好！")}, [this] { SeeApart(); SeeOneBelowTheOther(); });
		Then(0.0f, [this] { Screens->ShowSaid(FString(), FString(), 0.0f); });
		Picture(TEXT("large_ch4_fallen_marked"), 1.2f, [this] { Screens->ShowPrompt(FString()); StageFallenBeside(); }, {TEXT("豁牙"), TEXT("弥平")}, [this] { SeeApart(); SeeMoved(); });
		Picture(TEXT("large_ch4_drum"), 0.3f, [this] { StageDrum(1); Ui->GoesOn(2); }, {TEXT("没收手")}, Apart);
		Picture(TEXT("large_ch4_field_circle"), 2.4f, [this] { Screens->ShowHud(nullptr); StageField(2, 4, "move_higaki_sweep"); }, {TEXT("绯垣"), TEXT("旗是他的"), TEXT("砍旗杆，或者引他出圈")}, Apart);
		Picture(TEXT("large_ch4_field_struck"), 2.4f, [this] { StageField(1, 1); }, {TEXT("旗还没主"), TEXT("挨了刀，缓一缓再夺")}, Apart);
		Picture(TEXT("large_ch3_fork_rope"), 0.6f, [this] { StageHeld(1, 0, 0, 60.0f, 80); Ui->Lessons().Pretend(EHataLesson::Guard); }, {TEXT("绳子缠住了脚，闪不开，按"), TEXT("一刀接着一刀，按住")}, [this] { SeeGap(); });
		Then(0.0f, [this] { Ui->Lessons().Pretend(EHataLesson::Count); });
		Picture(TEXT("large_ch4_controls"), 0.7f, [this] { StageBanner(1, EStaged::Ready); Screens->ShowPause([](EHataPause) {}); Press(EKeys::Down); }, {TEXT("立旗")}, Apart);
		Then(0.1f, [this] { Close(); });
		Picture(TEXT("large_ch4_cards"), 1.2f, [=, this] { Back(1); Screens->ShowCards(FlagCards(), 66, false, Ignore); });
		// With the key in it the line of the hatamoto is as long as any of them gets.
		Picture(TEXT("large_ch4_hatamoto"), 3.8f, [=, this] { Screens->ShowPromotion(TEXT("武士"), TEXT("旗本"), TEXT("立旗：按 R 插下，走近再按一次拔起。立在哪儿，守到几时，从此由你决定。"), Nothing); }, {TEXT("替严景守着那本账，一页也不许少。")}, Apart);
		Picture(TEXT("large_ch4_promotion"), 3.8f, [=, this] { Screens->ShowPromotion(TEXT("旗本"), TEXT("大将"), Decision(hata::Rank::Taisho), Nothing); }, {TEXT("头一道令：断后，折二名"), TEXT("豁牙。弥平。名字，他自己记着。")});
		Picture(TEXT("large_ch4_death_drummer"), 3.6f, [=, this] { Screens->ShowDeath(FallenIn4("enemy_drummer", 7, 1302), Session->NameOf("enemy_drummer"), Nothing); }, {}, [this] { SeeSlip(); });
		Then(0.0f, [this] { Close(); });
	}

	// ---- Chapter 5 ------------------------------------------------------------------------------------------------------------

	void AsTaisho(const char* Room, int32 Depth, float HealthNow)
	{
		Ui->Watcher().Pretend(EHataDevice::Keyboard);
		Ui->Lessons().Pretend(EHataLesson::Count);
		Screens->ShowPrompt(FString());
		Session->Edit().rank = hata::Rank::Taisho;
		Session->Edit().SetFlag("flag_ch5_goal");
		Session->Run().coins = 71;
		RunAt(Depth, Room, 0, HealthNow);
		Session->Run().boons = {"boon_deep_pole"};
		Ui->Refresh();
	}
	const std::vector<std::string>& HisMen() const { return Session->FindChapter("ch5")->orders.men; }
	enum class EOrdered { Ready, Charge, Fell, Volley, Lies, Quiet };
	void StageOrders(int32 Scene, int32 Left, EOrdered What = EOrdered::Ready, bool bBeside = false)
	{
		Back(Scene);
		AsTaisho("room_ch5_castle_gate", 3, 118.0f);
		const FHataUiTourFoe Foes[] = {{Enemy("enemy_ashigaru_swarmer"), 3.2, 0.7, nullptr, 0, 0.7f, 0.3f}, {Enemy("enemy_attendant"), 4.6, bBeside ? 6.0 : -1.9, nullptr, 0, 0.8f, 0.4f}, {Enemy("enemy_spear_wall"), bBeside ? 2.4 : 6.6, bBeside ? 3.4 : 2.8, nullptr, 0, 1.0f, 0.0f}};
		Fight(Foes, 0, 1);
		Arena->GiveBaton(*Session, Left, HisMen());
		hata::CombatWorld& World = *Arena->Field();
		const hata::FighterId Me = Arena->Hero()->id;
		if (What == EOrdered::Charge || What == EOrdered::Fell || What == EOrdered::Volley)
		{
			hata::Command Order;
			Order.kind = hata::CommandKind::Order;
			Order.direction = Arena->Hero()->facing;
			Order.order = What == EOrdered::Volley ? hata::OrderKind::Volley : hata::OrderKind::Charge;
			World.Submit(Me, Order);
			TArray<hata::FighterId> Men;
			for (int32 I = 0; I < (What == EOrdered::Volley ? 30 : 150); ++I)
			{
				World.Step(false);
				for (const hata::WorldEvent& Event : World.WorldEvents())
				{
					const hata::Vec2 There = PointAt("", 0, 3.6 + Men.Num(), Men.Num() == 0 ? 1.5 : -2.8).at;
					if (Event.kind == hata::WorldEventKind::ManComes) { Men.Add(World.AddOrdered(*Enemy(Event.id.c_str()), Event.thing, There)); }
				}
			}
			Check(World.Orders()->kind == Order.order && World.Orders()->given == 1, TEXT("the order is under way"));
			if (What == EOrdered::Fell && Men.Num() > 0 && World.FindMutable(Men[0]))
			{
				hata::Fighter& Man = *World.FindMutable(Men[0]);
				Man.health = 0.0f;
				Man.phase = hata::Phase::Dead;
				World.Step(false);
				Ui->Falls(HataUnits::ToText(World.Orders()->sent.front().id));
			}
		}
		if (What == EOrdered::Lies)                              // two lie there and wait to be called
		{
			for (const hata::FighterId Id : {1, 2}) { World.FindMutable(Id)->phase = hata::Phase::Down; World.FindMutable(Id)->health = 0.0f; }
		}
		if (What == EOrdered::Quiet) { Arena->AllFall(); }
		const TPair<int32, const char*> Both[] = {{1, "move_ashigaru_slash"}, {3, "move_spear_wall_thrust"}};
		if (What == EOrdered::Ready || What == EOrdered::Charge) { Strikes(Both, 14); }
	}
	void Refuse(hata::OrderKind Kind, hata::OrderBar Bar)
	{
		const APlayerController* Player = Ui->Player();
		AHataCharacter* Pawn = Player ? Cast<AHataCharacter>(Player->GetPawn()) : nullptr;
		Check(Pawn != nullptr, TEXT("somebody hears the keys of the orders"));
		if (Pawn) { Pawn->OnOrder.Broadcast(Kind, Bar); }
	}
	// No mark of a coming attack lies on the orders, nor they on any other words.
	void SeeOrders()
	{
		SeeApart();
		const FBox2f& Box = Ui->Fight().OrdersAt();
		FString Bad;
		for (const FBox2f& Mark : Ui->Seen.Marks) { if (Mark.Intersect(Box)) { Bad += TEXT(" ") + Mark.GetCenter().ToString(); } }
		Check(Box.bIsValid && Bad.IsEmpty(), TEXT("the orders are there, and no warning lies on them:") + Bad);
	}
	void StageGenkei(int32 Scene, float HealthNow, bool bCarries, int32 Left = 3)
	{
		Back(Scene);
		AsTaisho("room_ch5_tenshu", 10, 118.0f);
		const hata::BossDef& Boss = *BossOf("boss_genkei");
		const FHataUiTourFoe Foes[] = {{&Boss.fighter, 4.6, 0.9, nullptr, 0, HealthNow, 0.3f}};
		Fight(Foes, 2, 1, &Boss);
		Arena->GiveBaton(*Session, Left, HisMen());
		if (!bCarries) { return; }
		hata::CombatWorld& World = *Arena->Field();
		World.RaiseField(hata::FieldDef(), PointAt("", 0, 5.0, 0.0).at);
		World.FieldLord(1);
		World.GiveField(hata::FieldOwner::Enemy, 0, false, 1);
		World.LiftField();
		if (HealthNow <= 0.2f) { World.PutAway(Arena->Hero()->id); }      // as PutEverythingAway does: neither orders nor a banner
		World.Step(false);
	}
	// The next of his four questions; and whether the last one has been answered.
	void Asks(const TCHAR* What) { Arena->Does(1, What); hata::Fighter* Him = Arena->Field()->FindMutable(1); Him->phase = hata::Phase::Startup; Him->action.open = false; }
	void WasAnswered(bool bRight) { hata::Fighter* Him = Arena->Field()->FindMutable(1); Him->phase = hata::Phase::Recovery; Him->action.open = bRight; }
	void Questions(std::initializer_list<TPair<const TCHAR*, bool>> All)
	{
		for (const auto& [What, bRight] : All)
		{
			Then(0.1f, [this, What] { Asks(What); });
			Then(0.1f, [this, bRight] { WasAnswered(bRight); });
		}
	}
	void LastDoor(int32 Scene, int32 Orders)
	{
		Back(Scene);
		AsTaisho("room_ch5_tenshu", 9, 118.0f);
		Session->Run().orders = Orders;
		const hata::ChapterDef* Chapter = Session->FindChapter("ch5");
		Screens->ShowDoors({UHataScreens::DoorOf(*Session, {"room_ch5_tenshu", hata::RoomKind::Boss, Chapter->lastDoor + "·伤都扎上了"})}, [](int32) {});
	}
	void HasEnded(bool bByProgram)
	{
		hata::Profile& Profile = Session->Edit();
		Profile.ending = hata::EndingStep::Told;
		std::erase(Profile.flags, std::string("flag_played_by_program"));
		if (bByProgram) { Profile.SetFlag("flag_played_by_program"); }
		Profile.times.clear();
		const double Minutes[] = {47.0, 58.0, 71.0, 64.0, 83.0};
		const int32 Tries[] = {4, 6, 5, 1, 9};
		for (int32 I = 0; I < 5; ++I) { Profile.times.push_back({Session->Content().chapters[static_cast<size_t>(I)].id, Minutes[I] * 60.0, 0.0, 0.0, Tries[I], true}); }
		Screens->ShowTitle(true, FString(), [](EHataTitle) {}, Session->RecordLine());
	}

	void Beats5()
	{
		const auto Seen5 = [this] { SeeOrders(); };
		const auto Apart = [this] { SeeApart(); };
		Then(0.0f, [this] { Close(); });
		Picture(TEXT("ch5_orders"), 2.4f, [this] { StageOrders(0, 5); }, {TEXT("还剩 5 道令"), TEXT("齐射"), TEXT("突击"), TEXT("护卫")}, Seen5);
		Picture(TEXT("ch5_orders_xbox"), 0.8f, [this] { StageOrders(1, 6); Ui->Watcher().Pretend(EHataDevice::Xbox); }, {TEXT("还剩 6 道令"), TEXT("护卫")}, Seen5);
		Picture(TEXT("ch5_orders_marks"), 0.8f, [this] { StageOrders(0, 4, EOrdered::Ready, true); }, {TEXT("还剩 4 道令")}, Seen5);
		Picture(TEXT("ch5_orders_sky"), 0.8f, [this] { StageOrders(2, 3); }, {TEXT("还剩 3 道令"), TEXT("齐射"), TEXT("突击"), TEXT("护卫")}, Seen5);
		Picture(TEXT("ch5_orders_charge"), 1.4f, [this] { StageOrders(0, 5, EOrdered::Charge); }, {TEXT("还剩 4 道令"), TEXT("豁牙"), TEXT("弥平"), TEXT("上前拖人")}, Seen5);
		Picture(TEXT("ch5_orders_refused"), 0.5f, [this] { Refuse(hata::OrderKind::Shield, hata::OrderBar::UnderWay); }, {TEXT("上一道令还没完")}, Seen5);
		Picture(TEXT("ch5_orders_fell"), 1.4f, [this] { StageOrders(1, 5, EOrdered::Fell); }, {TEXT("豁牙"), TEXT("倒下了"), TEXT("弥平")}, Seen5);
		Picture(TEXT("ch5_orders_volley"), 0.6f, [this] { StageOrders(0, 2, EOrdered::Volley); }, {TEXT("还剩 1 道令"), TEXT("放枪")}, Seen5);
		Picture(TEXT("ch5_orders_spent"), 0.8f, [this] { StageOrders(0, 0); Refuse(hata::OrderKind::Charge, hata::OrderBar::Spent); }, {TEXT("令用完了")}, Seen5);
		Picture(TEXT("ch5_orders_nobody"), 0.6f, [this] { StageOrders(1, 3, EOrdered::Quiet); Refuse(hata::OrderKind::Volley, hata::OrderBar::NoFoe); }, {TEXT("眼前没有敌人，令先留着"), TEXT("还剩 3 道令")}, Seen5);
		Picture(TEXT("ch5_orders_plain"), 0.8f, [this] { FHataUiSettings Bare = FHataUiSettings::Get(); Bare.bKeyHints = false; FHataUiSettings::Set(Bare, false); StageOrders(0, 5); }, {TEXT("还剩 5 道令"), TEXT("!锁定")}, Seen5);
		Then(0.0f, [this] { FHataUiSettings Whole = FHataUiSettings::Get(); Whole.bKeyHints = true; FHataUiSettings::Set(Whole, false); });
		Picture(TEXT("ch5_lesson_order"), 0.8f, [this] { StageOrders(1, 5); Ui->Lessons().Pretend(EHataLesson::Order); }, {TEXT("敌人多就下令，按"), TEXT("放一排枪。令用一道，少一道")}, Seen5);
		Picture(TEXT("ch5_man_lies"), 1.2f, [this] { StageOrders(0, 5, EOrdered::Lies); }, {}, Seen5);
		Picture(TEXT("ch5_controls"), 0.7f, [this] { StageOrders(1, 5); Screens->ShowPause([](EHataPause) {}); Press(EKeys::Down); }, {TEXT("令·齐射"), TEXT("令·护卫")}, Apart);
		Then(0.1f, [this] { Close(); });

		// The last lord. In his fourth part he only carries his banner about, and in the fifth it is put away: nothing is said of it any more.
		Picture(TEXT("ch5_genkei_order"), 2.4f, [this] { StageGenkei(1, 0.36f, true); }, {TEXT("黑汐严景"), TEXT("写账的人"), TEXT("!旗在他手里"), TEXT("还剩 3 道令")}, Seen5);
		Picture(TEXT("ch5_genkei_order_spent"), 2.4f, [this] { StageGenkei(1, 0.36f, true, 0); }, {TEXT("令用完了"), TEXT("亲手答对他一道，就有人赶来")}, Seen5);
		Picture(TEXT("ch5_genkei_alone"), 2.4f, [this] { StageGenkei(1, 0.17f, true); }, {TEXT("他有四问"), TEXT("全答对，他才露空当"), TEXT("!旗在他手里"), TEXT("!还剩 3 道令")}, Apart);
		Questions({{TEXT("genkei_five_cut"), true}, {TEXT("genkei_five_sweep"), false}});
		Picture(TEXT("ch5_genkei_asks"), 0.5f, [this] { Asks(TEXT("genkei_five_fall")); }, {TEXT("别挡，让开")}, Apart);
		Then(0.1f, [this] { StageGenkei(0, 0.12f, true); });
		Then(1.6f, [] {});
		Questions({{TEXT("genkei_five_cut"), true}, {TEXT("genkei_five_fall"), true}, {TEXT("genkei_five_seize"), true}, {TEXT("genkei_five_sweep"), true}});
		Picture(TEXT("ch5_genkei_answered"), 0.5f, [this] { Arena->Does(1, TEXT("genkei_answered")); }, {TEXT("四问都答上了"), TEXT("他露了空当，趁现在")}, Apart);
		Then(0.0f, [this] { Screens->ShowHud(nullptr); });

		Picture(TEXT("ch5_last_door"), 1.6f, [this] { LastDoor(1, 5); }, {TEXT("5 道令只带得进 3 道")}, Apart);
		Picture(TEXT("ch5_last_door_fewer"), 1.6f, [this] { LastDoor(0, 1); }, {TEXT("令补足到 3 道")}, Apart);
		Then(0.1f, [this] { Close(); });
		Picture(TEXT("ch5_end_credits"), 3.2f, [this] { Screens->Fade(true, 0.0f, [] {}); Screens->ShowCredits([] {}); }, {TEXT("除了后面写明的，都是为这个游戏做的。")}, Apart);
		Picture(TEXT("ch5_end_credits_engine"), 0.4f, [this] { Ui->Screen()->Age = 9.0f; }, {TEXT("引擎"), TEXT("思源宋体　马善政楷书")}, Apart);
		Picture(TEXT("ch5_end_credits_thanks"), 0.4f, [this] { Ui->Screen()->Age = 16.0f; }, {TEXT("道谢"), TEXT("也多谢你，陪他走到这里。")}, Apart);
		Then(0.0f, [this] { Close(); Screens->Fade(false, 0.0f, [] {}); });
		Picture(TEXT("ch5_title_record"), 3.2f, [this] { Ui->Watcher().Pretend(EHataDevice::Keyboard); HasEnded(false); }, {TEXT("一共 5 小时 23 分　倒下 20 回"), TEXT("没倒下过")}, Apart);
		Picture(TEXT("ch5_title_record_program"), 3.2f, [this] { HasEnded(true); }, {TEXT("一共 5 小时 23 分　倒下 20 回　程序走的")}, Apart);
		// The pages of the pause that follow show him as a hatamoto with his boons.
		Then(0.0f, [this] { Close(); Session->Edit().ending = hata::EndingStep(); StageBanner(1, EStaged::Ready, {"boon_wide_cloth", "boon_deep_pole", "boon_bait_cloth", "boon_name_thread", "boon_carried_banner"}); });
	}
	void Large5()
	{
		const auto Seen5 = [this] { SeeOrders(); };
		const auto Apart = [this] { SeeApart(); };
		Picture(TEXT("large_ch5_orders"), 2.4f, [this] { StageOrders(0, 6); }, {TEXT("还剩 6 道令"), TEXT("齐射"), TEXT("突击"), TEXT("护卫")}, Seen5);
		Picture(TEXT("large_ch5_orders_charge"), 1.4f, [this] { StageOrders(1, 5, EOrdered::Charge, true); }, {TEXT("豁牙"), TEXT("弥平"), TEXT("上前拖人")}, Seen5);
		Picture(TEXT("large_ch5_lesson_order"), 0.8f, [this] { StageOrders(1, 5); Ui->Lessons().Pretend(EHataLesson::Order); }, {TEXT("敌人多就下令，按")}, Seen5);
		Picture(TEXT("large_ch5_genkei_alone"), 2.4f, [this] { StageGenkei(1, 0.17f, true); }, {TEXT("他有四问"), TEXT("全答对，他才露空当")}, Apart);
		Then(0.0f, [this] { Screens->ShowHud(nullptr); });
		Picture(TEXT("large_ch5_last_door"), 1.6f, [this] { LastDoor(1, 5); }, {TEXT("5 道令只带得进 3 道")}, Apart);
		Picture(TEXT("large_ch5_end_credits_thanks"), 0.4f, [this] { Close(); Screens->ShowCredits([] {}); Ui->Screen()->Age = 16.0f; }, {TEXT("也多谢你，陪他走到这里。")}, Apart);
		Picture(TEXT("large_ch5_title_record"), 3.2f, [this] { HasEnded(false); }, {TEXT("一共 5 小时 23 分　倒下 20 回")}, Apart);
		Then(0.0f, [this] { Close(); Session->Edit().ending = hata::EndingStep(); });
	}

	// ---- The promises in HataScreens.h ------------------------------------------------------------------------------------------

	struct FCall { int32 Count = 0, Choice = -99; uint64 Frame = 0; bool bBlocking = false; };
	TFunction<void(int32)> Note(TSharedRef<FCall> Call)
	{
		return [this, Call](int32 Choice) { ++Call->Count; Call->Choice = Choice; Call->Frame = GFrameCounter; Call->bBlocking = Screens->Blocking(); };
	}

	void Promises()
	{
		const TSharedRef<FCall> First = MakeShared<FCall>(), Second = MakeShared<FCall>(), Third = MakeShared<FCall>(), Fourth = MakeShared<FCall>(), Talk = MakeShared<FCall>(), Dark = MakeShared<FCall>(), Light = MakeShared<FCall>(), Paused = MakeShared<FCall>(), Empty = MakeShared<FCall>(), Poor = MakeShared<FCall>(), Mice = MakeShared<FCall>(), Pads = MakeShared<FCall>();
		const TSharedRef<uint64> Asked = MakeShared<uint64>(0);

		Then(0.5f, [=, this] { Check(!Screens->Blocking(), TEXT("nothing blocks when no screen is open")); });
		// A screen that is replaced before anybody answered.
		Then(0.1f, [=, this]
		{
			*Asked = GFrameCounter;
			Screens->ShowDoors(Doors, Note(First));
			Check(Screens->Blocking(), TEXT("Blocking is true at once"));
			Screens->ShowDoors(Doors, Note(Second));
			Check(First->Count == 0 && Second->Count == 0, TEXT("no Done inside of a Show call"));
		});
		Then(0.5f, [=, this]
		{
			Check(First->Count == 1 && First->Choice == INDEX_NONE && First->Frame > *Asked, TEXT("a replaced screen reports once, on a later frame, that nothing was chosen"));
			Check(First->bBlocking && Screens->Blocking() && Second->Count == 0, TEXT("the screen that took its place still blocks"));
			Check(Ui->HasFocus(), TEXT("an open screen has the input focus"));
			Press(EKeys::Right);
			*Asked = GFrameCounter;
			Press(EKeys::Enter);
			Press(EKeys::Enter);
			Check(Second->Count == 0 && Screens->Blocking(), TEXT("a key press is answered on a later frame, blocking until then"));
		});
		Then(0.3f, [=, this]
		{
			Check(Second->Count == 1 && Second->Choice == 1 && Second->Frame > *Asked, TEXT("keyboard: right, then enter twice, takes the second door once"));
			Check(!Second->bBlocking && !Screens->Blocking() && !Ui->HasFocus(), TEXT("afterwards the game has its input back"));
		});
		// The same with the gamepad and with the mouse.
		Then(0.6f, [=, this] { Screens->ShowDoors(Doors, Note(Pads)); });
		Then(0.3f, [=] { Pad(EKeys::Gamepad_DPad_Right); Pad(EKeys::Gamepad_FaceButton_Bottom); });
		Then(0.6f, [=, this] { Check(Pads->Count == 1 && Pads->Choice == 1, TEXT("gamepad: right and A take the second door")); Screens->ShowDoors(Doors, Note(Mice)); });
		Then(0.3f, [=, this] { Check(Mouse(1, true), TEXT("the second door can be reached with the mouse")); });
		Then(0.6f, [=, this] { Check(Mice->Count == 1 && Mice->Choice == 1, TEXT("mouse: a click takes the second door")); });
		// A key that was meant for the fight does not answer. It is pressed in the same frame, whatever the frame rate.
		Then(0.1f, [=, this] { Screens->ShowDoors(Doors, Note(Third)); Press(EKeys::Enter); Pad(EKeys::Gamepad_FaceButton_Bottom); });
		Then(0.4f, [=, this] { Check(Third->Count == 0, TEXT("a key press in the first moment does not answer")); Press(EKeys::Escape); });
		Then(0.6f, [=, this] { Check(Third->Count == 1 && Third->Choice == INDEX_NONE, TEXT("escape stays in the room")); TArray<FHataCard> Dear = Goods; for (FHataCard& Card : Dear) { Card.bAffordable = false; } Screens->ShowCards(Dear, 0, false, Note(Poor)); });
		Then(0.6f, [=] { Press(EKeys::Enter); });
		Then(0.6f, [=, this] { Check(Poor->Count == 1 && Poor->Choice == INDEX_NONE, TEXT("nobody is locked in with goods he cannot pay for")); Screens->ShowDoors({}, Note(Empty)); });
		Then(0.6f, [=, this]
		{
			Check(Empty->Count == 1 && Empty->Choice == INDEX_NONE, TEXT("an empty choice answers by itself"));
			Screens->ShowDialogue(Scene("intro"), [Call = Note(Talk)] { Call(0); });
		});
		Then(1.0f, [=] { Press(EKeys::Escape, false); });
		Then(0.6f, [=, this] { Check(Talk->Count == 1, TEXT("holding escape skips the dialogue")); Press(EKeys::Escape); Screens->ShowPause([Call = Note(Paused)](EHataPause Choice) { Call(static_cast<int32>(Choice)); }); });
		Then(0.4f, [=] { Press(EKeys::Escape); });
		Then(0.6f, [=, this]
		{
			Check(Paused->Count == 1 && Paused->Choice == static_cast<int32>(EHataPause::Resume), TEXT("escape resumes the game"));
			Screens->Fade(true, 5.0f, [Call = Note(Dark)] { Call(0); });
			Screens->Fade(false, 0.2f, [Call = Note(Light)] { Call(0); });
			Check(Dark->Count == 0 && Light->Count == 0 && !Screens->Blocking(), TEXT("a fade does not report at once and does not block"));
		});
		Then(1.0f, [=, this] { Check(Dark->Count == 1 && Light->Count == 1, TEXT("both fades report once, also the one that was cut short")); });
		// The credits lie on top of the title and do not answer it. Then the ferry, with the gamepad.
		const TSharedRef<FCall> Title = MakeShared<FCall>(), Ferry = MakeShared<FCall>(), Set = MakeShared<FCall>();
		Then(0.6f, [=, this] { Screens->ShowTitle(false, FString(), [Call = Note(Title)](EHataTitle Choice) { Call(static_cast<int32>(Choice)); }); });
		Then(0.6f, [=] { Press(EKeys::Down); Press(EKeys::Down); Press(EKeys::Enter); });
		Then(0.6f, [=, this] { for (int32 I = 0; I < 40; ++I) { Press(EKeys::PageDown); } Press(EKeys::Up); Press(EKeys::Escape); });
		Then(0.4f, [=, this] { Check(Title->Count == 0 && Screens->Blocking(), TEXT("the credits open and close on the title without answering it")); Press(EKeys::Down); Press(EKeys::Enter); });
		Then(0.6f, [=, this]
		{
			Check(Title->Count == 1 && Title->Choice == static_cast<int32>(EHataTitle::QuitGame), TEXT("the row below them is still the way out"));
			Screens->ShowChapters(Chapters, Note(Ferry));
		});
		Then(0.6f, [=] { Pad(EKeys::Gamepad_DPad_Right); Pad(EKeys::Gamepad_FaceButton_Bottom); });
		Then(0.6f, [=, this] { Check(Ferry->Count == 1 && Ferry->Choice == 1, TEXT("gamepad: the second chapter can be taken")); Screens->ShowStart(Beginning, true, Note(Set)); });
		Then(0.6f, [=, this] { Check(Mouse(2, true), TEXT("the third boon can be reached with the mouse")); });
		Then(0.6f, [=, this] { Check(Set->Count == 1 && Set->Choice == 2, TEXT("mouse: a click takes the third boon before the first door")); });
		// A victory empties the run at once. What the last blow was fought with stays on screen as long as the fight does.
		Then(0.1f, [=, this]
		{
			Screens->ShowHud(nullptr);
			Session->Edit().rank = hata::Rank::Peasant;
			RunAt(9, "room_ch1_gonzo_camp", 3, 50.0f);
			Fight({}, 0);
			Session->Run() = hata::RunState();
			Session->Edit().rank = hata::Rank::Ashigaru;
			Ui->Refresh();
			Check(Ui->Facts().bRunActive && Ui->Facts().Boons.Num() == 3 && Ui->Facts().Rank == hata::Rank::Peasant, TEXT("the HUD keeps showing the run that has just ended"));
			Screens->ShowHud(nullptr);
			Check(!Ui->Facts().bRunActive && Ui->Facts().Rank == hata::Rank::Ashigaru, TEXT("until it is taken away"));
		});
		Then(0.0f, [=, this] { Check(First->Count == 1 && Second->Count == 1 && Third->Count == 1 && Talk->Count == 1 && Paused->Count == 1 && Pads->Count == 1 && Mice->Count == 1, TEXT("no screen has reported twice")); });
	}

	TWeakObjectPtr<UHataScreens> Screens;
	TSharedRef<FHataUi> Ui;
	FTSTicker::FDelegateHandle Ticker;
	FDelegateHandle Shot;
	TArray<FStep> Steps;
	int32 At = 0, Frames = 0, Pictures = 0, Failures = 0, Clear = 0;
	EPull Pull = EPull::None, Resting = EPull::None;              // how he writes, and what he does while the picture is taken
	bool bStick = false, bGrip = false, bKeys[4] = {};

	float Clock = 0.0f, WroteBefore = 0.0f;                        // WroteBefore: how much stood on the page when something happened
	bool bReady = false, bDone = false, bAsked = false, bKept = false;
	uint32 SignsRead = 0;
	FString Only, Folder;
	FHataUiSettings Kept;

	FIntPoint Seen = FIntPoint::ZeroValue;                       // the picture that is being judged
	TArray<FColor> SeenPixels;

	TStrongObjectPtr<UHataUiTourSession> Session;
	TArray<TStrongObjectPtr<UTexture2D>> Backs;
	TWeakObjectPtr<AHataUiTourArena> Arena;
	TWeakObjectPtr<ACameraActor> Camera;
	static constexpr float CameraPitch = -8.0f;
	FVector Feet = FVector::ZeroVector;
	TArray<FHataDoor> Doors, Risky, Chapters, Signed;
	TWeakObjectPtr<AActor> Sitting;
	TArray<FHataCard> Offers, Goods, Beginning;
	int32 OffersCoins = 0, GoodsCoins = 0;
};

namespace
{
	TUniquePtr<FHataTour> Tour;
}

bool HataUiTour::Wanted() { return FParse::Param(FCommandLine::Get(), TEXT("HataUiTour")); }
void HataUiTour::Start(UHataScreens& Screens, TSharedRef<FHataUi> Ui) { Tour = MakeUnique<FHataTour>(Screens, Ui); }
void HataUiTour::Stop() { Tour.Reset(); }
}
