#pragma once
#include "SmokePicture.h"

// The -HataSmoke command-line mode used by Build/Scripts/package.py.
namespace HataSmoke
{
	// One line of UTF-8 for the packaging script, which reads the standard output of the game.
	void Say(const std::string& Line);
	// Loads every JSON file under Content/Data, then writes a save file and reads it back.
	hata::Result CheckDataAndSave();
	// Writes the picture to standard output as text, for the packaging script to save next to its report.
	void SendPicture(const hata::smoke::Picture& Picture);
	// Reports the single line "HATA_SMOKE PASS" or "HATA_SMOKE FAIL <reason>" and asks the game to exit.
	void Finish(const hata::Result& Result);
}
