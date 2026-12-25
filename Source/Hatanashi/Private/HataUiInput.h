#pragma once
#include "CoreMinimal.h"
#include "Framework/Application/IInputProcessor.h"
#include "InputCoreTypes.h"

class APlayerController;

namespace HataUi
{
class FHataPaint;

enum class EHataDevice : uint8 { Keyboard, Xbox, PlayStation };

// Everything the interface shows a button for. The game actions come first, then the interface's own.
enum class EHataUiAct : uint8 { Light, Thrust, Heavy, Dodge, Guard, Brace, LockOn, Interact, Plant, OrderVolley, OrderCharge, OrderShield, Pause, Move, Look, Confirm, Cancel, Log, Count };

// What a key means while a screen is open.
enum class EHataKey : uint8 { None, Up, Down, Left, Right, Confirm, Cancel, Log, PageUp, PageDown };

// Watches the input before any widget gets it, to know which device was used last. It takes nothing but the repeats of a key that
// is held to confirm or to leave.
class FHataUiWatch final : public IInputProcessor
{
public:
	EHataDevice Device() const { return Last; }
	void Pretend(EHataDevice Wanted) { Last = Wanted; bFixed = true; }       // for the picture tour
	FVector2f Stick() const { return Left; }                     // the left one, x to the right, y down, each -1..1
	void LetGo() { Left = FVector2f::ZeroVector; }

	virtual void Tick(const float, FSlateApplication&, TSharedRef<ICursor>) override {}
	virtual bool HandleKeyDownEvent(FSlateApplication&, const FKeyEvent& Event) override;
	virtual bool HandleMouseButtonDownEvent(FSlateApplication&, const FPointerEvent&) override;
	virtual bool HandleMouseMoveEvent(FSlateApplication&, const FPointerEvent& Event) override;
	virtual bool HandleAnalogInputEvent(FSlateApplication&, const FAnalogInputEvent& Event) override;
	virtual const TCHAR* GetDebugName() const override { return TEXT("HataUiWatch"); }

private:
	void Note(bool bGamepad);
	EHataDevice Last = EHataDevice::Keyboard;
	FVector2f Left = FVector2f::ZeroVector;
	bool bFixed = false;
};

namespace HataUiInput
{
	EHataKey Meaning(const FKey& Key);
	// The key the pawn really uses, read from the input mapping of the running game by the name of the action (IA_Light, IA_LockOn
	// and so on). Without such an action it is the key agreed with feat/game.
	FKey KeyFor(EHataUiAct Act, EHataDevice Device, const APlayerController* Player);
	bool JustPressed(EHataUiAct Act, const APlayerController* Player);      // on this frame, by any key that is mapped to it
	// Draws the button, middle left at X, and returns its width in units.
	float DrawKey(FHataPaint& Paint, const FKey& Key, EHataDevice Device, float X, float MiddleY, float Size, bool bDark, float Strength = 1.0f);
	float KeyWidth(const FHataPaint& Paint, const FKey& Key, EHataDevice Device, float Size);
}
}
