#pragma once
#include "CoreMinimal.h"
#include "Hata/Combat.h"

class AHataArena;
class UHataSession;
struct FHataHit;

namespace HataUi
{
class FHataPaint;
class FHataUi;

// What is taught while playing. The more urgent comes first: it takes the place of the others.
enum class EHataLesson : uint8 { Blast, Lane, Walk, Strike, Brace, Heavy, Undodgeable, Parry, Dodge, Guard, Stamina, Thrust, LockOn, Banner, BannerFar, Order, Reward, Door, Count };

// One line in the lower middle that names a move in the moment it is needed. It comes back until the player has done it once;
// the profile remembers that. Locking on is advice that one may leave: that line gives up after a while, until the next start of the
// game. A switch in the options turns all of them off.
class FHataLessons
{
public:
	explicit FHataLessons(FHataUi& InUi) : Ui(InUi) {}
	~FHataLessons() { Attach(nullptr); }
	static bool Wanted();                                        // off in unattended runs, unless -HataLessons asks for them
	static const TCHAR* Name(EHataLesson Lesson);
	static float MiddleY(float High) { return High * 0.88f; }    // of the line, in a picture so many units high
	void Attach(AHataArena* InArena);
	void Tick(float Seconds);
	void Paint(FHataPaint& Paint) const;
	EHataLesson OnShow() const { return Shown; }                 // Count: none
	void Pretend(EHataLesson Lesson);                            // for the picture tour

private:
	using FMarks = TStaticArray<bool, static_cast<uint32>(EHataLesson::Count)>;
	void Heard(const FHataHit& Hit);
	void Look(const AHataArena& Fight, const hata::Fighter& Me, const UHataSession& Session, FMarks& Due, FMarks& Done) const;

	FHataUi& Ui;
	TWeakObjectPtr<AHataArena> Arena;
	FMarks Struck{InPlace, false};                               // learned by a contact since the last frame
	EHataLesson Shown = EHataLesson::Count;
	float Strength = 0.0f, Age = 0.0f, Unasked = 0.0f;           // Unasked: how long ago there was a reason to show it
	float Praise = -1.0f;                                        // seconds left after it was done
	float SinceBlow = 99.0f;                                     // since somebody last struck at the player
	FVector2D Set = FVector2D::ZeroVector;                       // where he stood when the line about walking came
	float LockOnRead = 0.0f;                                     // seconds that line has been on the screen, in all rooms
	bool bPretend = false;
};
}
