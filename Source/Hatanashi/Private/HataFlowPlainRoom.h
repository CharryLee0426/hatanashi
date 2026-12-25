#pragma once
#include "CoreMinimal.h"

namespace hata { struct BossDef; struct RoomDef; }
class UWorld;

// Stands in for a room whose map does not exist yet: a palisade, a few posts and every marker the game needs.
namespace HataPlainRoom
{
	// Without a room it builds the hub. People: who has something to say here. Boss: the one of this chapter. bMen: there are places for nine men of his to stand.
	void Build(UWorld& World, const hata::RoomDef* Room, const TArray<FString>& People, const hata::BossDef* Boss, bool bMen);
	void BuildHome(UWorld& World);                       // the village of the ending
}
