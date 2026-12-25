#pragma once

#include "CoreMinimal.h"

class SWindow;

// Keeps the system's pointer where the game believes it to be. On the Mac the engine notes the place of a full-screen window while the window is still on its way there
// and never looks again: it took the window to stand 2879 lines down, "locked" the pointer into it, and so put it on the lowest line of the screen at the start of every fight.
// Each cut of the player then clicked the Dock or whatever lay there. Other platforms need none of this.
namespace HataPointer
{
	// Every frame. `bPlays`: the mouse turns the view, no screen is open.
	void Tick(const TSharedPtr<SWindow>& Window, bool bPlays, float Seconds);
}
