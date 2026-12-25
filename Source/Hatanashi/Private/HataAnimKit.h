#pragma once
// The things on a body: the weapons of its stance, what always hangs on it, and what a clip takes up, hands over, throws or lays down.
// A stance shows its things in one place each. A clip with rows of its own (HataAnim::HeldIn) shows its things instead, frame by frame:
// the same mesh moves from the back into a hand, from one hand to the other, or lies on the ground. Without such rows nothing here acts.
#include "CoreMinimal.h"

class USkeletalMeshComponent;
class UStaticMesh;
class UStaticMeshComponent;
struct FHataAnimClip;
struct FHataAnimHeld;

class FHataAnimKit
{
public:
	// Hangs on him what a man of this stance always wears: the rows of "<stance>.worn".
	FHataAnimKit(USkeletalMeshComponent& InBody, const FString& Stance);
	void Adopt(const FHataAnimHeld& Row, UStaticMeshComponent* Piece);       // a weapon of the stance; whoever has made it also removes it. nullptr: it is made here
	void Wear(const FHataAnimHeld& Row, UStaticMeshComponent& Piece);        // what hangs on him in every clip that does not say otherwise: the sheath in his belt
	void Keeps(const TCHAR* Name, bool bOn);                                 // whether he has at the moment what usually hangs on him; a clip that shows it has the last word
	void Gives(const FString& Name);                                         // he has given it away and never has it again, whatever a clip says
	void Leaves(const FString& Name);                                        // he does not take it up again: once a clip has laid it on the ground it stays there, wherever he goes
	UStaticMeshComponent* LetsFall(const FString& Name);                     // it is in his hand and he lets go of it: from now on it belongs to whoever has asked. nullptr: it is not in his hand
	UStaticMeshComponent* Dropped();                                         // the same for one of Leaves() that no clip has laid down: he has lost it since the last time
	UStaticMeshComponent* Grasped(const FString& Name, const FHataAnimHeld*& OutRow) const;       // nullptr: it is somewhere else
	void Lying(TArray<TObjectPtr<UStaticMeshComponent>>& Out);               // hands over what lies there: it outlives this
	void From(const TCHAR* Name, const FTransform& World, float Ticks);      // the next time that a clip shows it, it comes from there and does not jump into his hand
	void Prepare(const FHataAnimClip& Clip);                                 // makes the things of a clip, so that nothing is read from disk in a fight
	void Show(const FHataAnimClip* Clip, float Frame, float Ticks = 0.0f);   // after the pose; nullptr: what the stance shows. Ticks since the last time
	UStaticMeshComponent* Seen(const FString& Name) const;                   // one of his things, wherever he has it now; nullptr while it is not seen
	// The thing that strikes in the present clip, or else what he has in his hands. False when the stance knows better.
	bool Line(FVector& OutGrip, FVector& OutTip) const;
	void Clear();
	static UStaticMesh* Mesh(const FString& Name);                           // or the one that stands in for it, see HataBodies::PropFor

private:
	struct FThing
	{
		FString Name;
		int32 Which = 0;                             // two swords are one mesh and two things
		TWeakObjectPtr<UStaticMeshComponent> Piece;
		const FHataAnimHeld* Usual = nullptr;        // where the stance has it
		const FHataAnimHeld* Now = nullptr;
		bool bOurs = false, bWorn = false, bAway = false;
		float Gone = 0.0f;                           // ticks until he has the next one in his hand
		FTransform Left = FTransform::Identity;      // where in the world he had put down his second sword when something kept him from taking it up again,
		float Back = 0.0f, BackFor = 1.0f;           // and the ticks that it still needs to be in his hand, of so many
		bool bFlies = false, bGently = false;        // evenly, and not slowly at first; or slowly at first and at last
		FTransform Seen = FTransform::Identity;      // where it was in the last picture
		float Slid = 0.0f, Slides = 0.0f;            // cm along itself from where the stance holds it, and the ticks until it is there

		bool Is(const FHataAnimHeld& Row) const;
	};

	FThing& Thing(const FHataAnimHeld& Row);
	void Place(FThing& Thing, const FHataAnimHeld* Row, float Frame) const;
	void Return(FThing& Thing, const FHataAnimHeld* Row, float Ticks) const;
	static void Slide(FThing& Thing, const FHataAnimHeld* Row, float Ticks);

	TWeakObjectPtr<USkeletalMeshComponent> Body;
	TArray<FThing> Things;
	TConstArrayView<const FHataAnimHeld*> Rows;      // of the clip that is shown
	TSet<FString> Given, Left;
	TArray<TWeakObjectPtr<UStaticMeshComponent>> Laid;
	TWeakObjectPtr<UStaticMeshComponent> Lost;
	bool bActs = false;
};
