#pragma once
#include "CoreMinimal.h"
#include "Hata/Combat.h"
#include "Hata/Run.h"

namespace HataUi
{
class FHataPaint;

// The signs of a fight: marks above heads, shapes on the ground, marks that count. The pause menu explains those that he has met and is
// silent about the others, so nobody reads there what still lies before him. The profile remembers them as flag_sign_<name>.
enum class EHataSign : uint8 { Normal, Heavy, Unparryable, Undodgeable, Charge, Arrow, Gun, Call, Lane, Circle, Rows, Notches, Held, Scrape, Fork, Rope, Bell, Sweep, Drum, Pole, Field, Count };

namespace HataSigns
{
	std::string Flag(EHataSign Sign);
	const TCHAR* Name(EHataSign Sign);                           // as the page calls it
	// What can be seen now, one bit for each sign. bCalls: somebody calls for help. bRows: the count of the guns is shown.
	uint32 In(const hata::CombatWorld& World, bool bCalls, bool bRows);
	uint32 InWhatHeDoes(const FString& Mechanic);                // of one man, AHataArena::MechanicOf: what is read from the body and has no mark of its own
	inline uint32 Bit(EHataSign Sign) { return 1u << static_cast<uint32>(Sign); }
	uint32 Known(const hata::Profile& Profile);
	const TCHAR* Text(EHataSign Sign);                           // and what it says about it
	void PaintPage(FHataPaint& Paint, uint32 Known, hata::Rank Rank, float X, float Y, float Wide, float High, float& Scroll);      // Scroll: how far its list has been turned, kept within its bounds
}
}
