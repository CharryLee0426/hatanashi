#pragma once
#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Hata/Narrative.h"
#include "HataTalkShots.generated.h"

class UHataFlow;

// -HataTalkShots -HataSaveSlot=talks: takes a picture of every talk that is about a thing: the first two lines, for each Look marker
// in the rooms of all chapters, in Saved/TalkShots. It also checks by the numbers that first the thing and then the hero is in the
// picture. -HataTalkShots=<file> takes the markers from a list of "room line x y z" in metres in place of those in the maps, and
// -HataTalkShots=night shows the opening in the house, three pictures a line, and -HataTalkShots=boss Gonzo's last words.
UCLASS()
class UHataTalkShots : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

private:
	struct FTalk { FString Room, Line; FVector Thing = FVector::ZeroVector; };
	enum class EStep : uint8 { Wait, Night, Boss, Fallen, Travel, Talk, First, Second, Leave };
	void Dress(const FActorsInitializedParams& Params);          // before the flow sees the map
	void BeginFrame();
	void Judge(int32 Line);
	void Go(EStep Next) { Step = Next; Age = 0; }
	UHataFlow& Flow() const;

	TArray<FTalk> Talks;
	std::vector<hata::LineDef> Chain;                            // the talk on screen without its conditions
	EStep Step = EStep::Wait;
	int32 At = 0, Age = 0, Bad = 0, Pictures = 0;
	bool bFromMaps = true, bNight = false, bBoss = false;
};
