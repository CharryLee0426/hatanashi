#pragma once
#include "CoreMinimal.h"
#include "Framework/Application/IInputProcessor.h"
#include "Input/Events.h"

// Notices every input before any widget sees it, and takes none: for the play clock and for the names of keys in prompts.
class FHataInputWatch final : public IInputProcessor
{
public:
	bool TakeAny() { const bool bWas = bAny; bAny = false; return bWas; }
	bool Gamepad() const { return bGamepad; }

	virtual void Tick(const float, FSlateApplication&, TSharedRef<ICursor>) override {}
	virtual bool HandleKeyDownEvent(FSlateApplication&, const FKeyEvent& Event) override { return Note(Event.GetKey().IsGamepadKey()); }
	virtual bool HandleMouseButtonDownEvent(FSlateApplication&, const FPointerEvent&) override { return Note(false); }
	virtual bool HandleMouseMoveEvent(FSlateApplication&, const FPointerEvent& Event) override { return Event.GetCursorDelta().SizeSquared() > 4.0 && Note(false); }
	virtual bool HandleAnalogInputEvent(FSlateApplication&, const FAnalogInputEvent& Event) override { return FMath::Abs(Event.GetAnalogValue()) > 0.25f && Note(true); }
	virtual const TCHAR* GetDebugName() const override { return TEXT("HataInputWatch"); }

private:
	bool Note(bool bFromGamepad) { bAny = true; bGamepad = bFromGamepad; return false; }
	bool bAny = false, bGamepad = false;
};
