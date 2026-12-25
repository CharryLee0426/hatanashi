#pragma once
#include "CoreMinimal.h"
#include "HataFlow.h"

class ACameraActor;

// The picture during a conversation: over the shoulder when the two stand close, otherwise a shot of one alone.
namespace HataShot
{
	constexpr double CloseUp = 420.0;                // from here on both fit into one picture

	// Moves Shot to where Seen can be seen well by, or over the shoulder of, From. The same subject twice: alone, from the front.
	// False when there is no room for that. Side: on which side of the line between the two the pictures of this talk are taken, see SideOf; 0: it has none yet.
	// One who looks to the right goes on looking to the right, and the other one answers from there: the other side has to be much better to be taken.
	bool Aim(ACameraActor& Shot, const FSubject& Seen, const FSubject& From, double Side = 0.0);
	double SideOf(const FVector& Eye, const FSubject& Seen, const FSubject& From);      // 1 or -1, the same for both of them; 0 where there are no two

	void PutAway(ACameraActor& Shot, bool bCut);                 // the picture has gone on. After a cut its light has to be out at once: from the next lens it is a white hole in the air
	FVector HeadOf(const AHataFighter& Body);
	FVector FaceOf(const AHataFighter& Body);        // where his face looks
	FString Speaking(const FString& State);         // of a clip that a scene has named ("clip:a|b") the one in which he speaks, where there is one
	// The picture stays, but the lens goes along with the head of somebody who sinks to his knees meanwhile. Head: where it was seen last.
	void Follow(ACameraActor& Shot, const AHataFighter& Seen, FVector& Head, float Seconds);
}
