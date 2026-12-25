#include "HataUiInput.h"
#include "HataUiPaint.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/InputDeviceSubsystem.h"
#include "GameFramework/InputSettings.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "InputAction.h"
#include "Input/Events.h"

namespace HataUi
{
bool FHataUiWatch::HandleKeyDownEvent(FSlateApplication&, const FKeyEvent& Event)
{
	Note(Event.GetKey().IsGamepadKey());
	// The key that is held to skip a talk is still down when the game gets its input back, and the engine takes the next repeat
	// of it for a new press: the pause menu opened, or the same talk began again. Nothing in the game needs these repeats. Those
	// of the directions pass, so that somebody who holds one walks on after a talk.
	const EHataKey Meaning = HataUiInput::Meaning(Event.GetKey());
	return Event.IsRepeat() && (Meaning == EHataKey::Confirm || Meaning == EHataKey::Cancel || Meaning == EHataKey::Log);
}

bool FHataUiWatch::HandleMouseButtonDownEvent(FSlateApplication&, const FPointerEvent&)
{
	Note(false);
	return false;
}

bool FHataUiWatch::HandleMouseMoveEvent(FSlateApplication&, const FPointerEvent& Event)
{
	if (Event.GetCursorDelta().SizeSquared() > 4.0f)
	{
		Note(false);
	}
	return false;
}

bool FHataUiWatch::HandleAnalogInputEvent(FSlateApplication&, const FAnalogInputEvent& Event)
{
	Left.X = Event.GetKey() == EKeys::Gamepad_LeftX ? Event.GetAnalogValue() : Left.X;
	Left.Y = Event.GetKey() == EKeys::Gamepad_LeftY ? -Event.GetAnalogValue() : Left.Y;
	if (Event.GetKey().IsGamepadKey() && FMath::Abs(Event.GetAnalogValue()) > 0.3f)
	{
		Note(true);
	}
	return false;
}

void FHataUiWatch::Note(bool bGamepad)
{
	if (bFixed)
	{
		return;
	}
	if (!bGamepad)
	{
		Last = EHataDevice::Keyboard;
		return;
	}
	// "PS4 Wireless Controller" and "PS5 Wireless Controller" on a Mac.
	const UInputDeviceSubsystem* Devices = UInputDeviceSubsystem::Get();
	const FHardwareDeviceIdentifier Used = Devices ? Devices->GetMostRecentlyUsedHardwareDevice(FPlatformUserId::CreateFromInternalId(0)) : FHardwareDeviceIdentifier();
	const FString Name = Used.InputClassName.ToString() + Used.HardwareDeviceIdentifier.ToString();
	const bool bSony = Name.Contains(TEXT("Dual")) || Name.Contains(TEXT("PS4")) || Name.Contains(TEXT("PS5")) || Name.Contains(TEXT("PlayStation"));
	Last = bSony ? EHataDevice::PlayStation : EHataDevice::Xbox;
}

EHataKey HataUiInput::Meaning(const FKey& Key)
{
	static const TMap<FKey, EHataKey> Table = {
		{EKeys::Up, EHataKey::Up}, {EKeys::W, EHataKey::Up}, {EKeys::Gamepad_DPad_Up, EHataKey::Up}, {EKeys::Gamepad_LeftStick_Up, EHataKey::Up},
		{EKeys::Down, EHataKey::Down}, {EKeys::S, EHataKey::Down}, {EKeys::Gamepad_DPad_Down, EHataKey::Down}, {EKeys::Gamepad_LeftStick_Down, EHataKey::Down},
		{EKeys::Left, EHataKey::Left}, {EKeys::A, EHataKey::Left}, {EKeys::Gamepad_DPad_Left, EHataKey::Left}, {EKeys::Gamepad_LeftStick_Left, EHataKey::Left},
		{EKeys::Right, EHataKey::Right}, {EKeys::D, EHataKey::Right}, {EKeys::Gamepad_DPad_Right, EHataKey::Right}, {EKeys::Gamepad_LeftStick_Right, EHataKey::Right},
		{EKeys::Enter, EHataKey::Confirm}, {EKeys::SpaceBar, EHataKey::Confirm}, {EKeys::E, EHataKey::Confirm}, {EKeys::Gamepad_FaceButton_Bottom, EHataKey::Confirm},
		{EKeys::Escape, EHataKey::Cancel}, {EKeys::BackSpace, EHataKey::Cancel}, {EKeys::Gamepad_FaceButton_Right, EHataKey::Cancel}, {EKeys::Gamepad_Special_Right, EHataKey::Cancel},
		{EKeys::L, EHataKey::Log}, {EKeys::Gamepad_FaceButton_Top, EHataKey::Log},
		{EKeys::PageUp, EHataKey::PageUp}, {EKeys::Gamepad_RightStick_Up, EHataKey::PageUp}, {EKeys::PageDown, EHataKey::PageDown}, {EKeys::Gamepad_RightStick_Down, EHataKey::PageDown},
	};
	const EHataKey* Found = Table.Find(Key);
	return Found ? *Found : EHataKey::None;
}

namespace
{
	struct FDefaultKeys { const TCHAR* Action; FKey Keyboard, Gamepad; };
	const FDefaultKeys& DefaultsOf(EHataUiAct Act)
	{
		static const FDefaultKeys Table[] = {
			{TEXT("IA_Light"), EKeys::LeftMouseButton, EKeys::Gamepad_FaceButton_Left},
			{TEXT("IA_Thrust"), EKeys::Q, EKeys::Gamepad_RightShoulder},
			{TEXT("IA_Heavy"), EKeys::RightMouseButton, EKeys::Gamepad_FaceButton_Top},
			{TEXT("IA_Dodge"), EKeys::SpaceBar, EKeys::Gamepad_FaceButton_Bottom},
			{TEXT("IA_Guard"), EKeys::LeftShift, EKeys::Gamepad_LeftShoulder},
			{TEXT("IA_Brace"), EKeys::F, EKeys::Gamepad_LeftTrigger},
			{TEXT("IA_LockOn"), EKeys::Tab, EKeys::Gamepad_RightThumbstick},
			{TEXT("IA_Interact"), EKeys::E, EKeys::Gamepad_FaceButton_Right},
			{TEXT("IA_Plant"), EKeys::R, EKeys::Gamepad_RightTrigger},
			{TEXT("IA_OrderVolley"), EKeys::One, EKeys::Gamepad_DPad_Left},
			{TEXT("IA_OrderCharge"), EKeys::Two, EKeys::Gamepad_DPad_Up},
			{TEXT("IA_OrderShield"), EKeys::Three, EKeys::Gamepad_DPad_Right},
			{TEXT("IA_Pause"), EKeys::Escape, EKeys::Gamepad_Special_Right},
			{nullptr, EKeys::W, EKeys::Gamepad_Left2D},
			{nullptr, EKeys::Mouse2D, EKeys::Gamepad_Right2D},
			{nullptr, EKeys::Enter, EKeys::Gamepad_FaceButton_Bottom},
			{nullptr, EKeys::Escape, EKeys::Gamepad_FaceButton_Right},
			{nullptr, EKeys::L, EKeys::Gamepad_FaceButton_Top},
		};
		static_assert(UE_ARRAY_COUNT(Table) == static_cast<int32>(EHataUiAct::Count));
		return Table[static_cast<int32>(Act)];
	}

	// What is written on a key cap. Empty: the key has a picture instead.
	FString CapText(const FKey& Key, EHataDevice Device)
	{
		const bool bSony = Device == EHataDevice::PlayStation;
		static const TMap<FKey, TPair<const TCHAR*, const TCHAR*>> Pads = {
			{EKeys::Gamepad_LeftShoulder, {TEXT("LB"), TEXT("L1")}}, {EKeys::Gamepad_RightShoulder, {TEXT("RB"), TEXT("R1")}},
			{EKeys::Gamepad_LeftTrigger, {TEXT("LT"), TEXT("L2")}}, {EKeys::Gamepad_RightTrigger, {TEXT("RT"), TEXT("R2")}},
			{EKeys::Gamepad_LeftThumbstick, {TEXT("LS"), TEXT("L3")}}, {EKeys::Gamepad_RightThumbstick, {TEXT("RS"), TEXT("R3")}},
			{EKeys::Gamepad_Special_Left, {TEXT("视图"), TEXT("分享")}}, {EKeys::Gamepad_Special_Right, {TEXT("菜单"), TEXT("选项")}},
			{EKeys::Gamepad_FaceButton_Bottom, {TEXT("A"), TEXT("")}}, {EKeys::Gamepad_FaceButton_Right, {TEXT("B"), TEXT("")}},
			{EKeys::Gamepad_FaceButton_Left, {TEXT("X"), TEXT("")}}, {EKeys::Gamepad_FaceButton_Top, {TEXT("Y"), TEXT("")}},
		};
		if (const TPair<const TCHAR*, const TCHAR*>* Pad = Pads.Find(Key))
		{
			return bSony ? Pad->Value : Pad->Key;
		}
		static const TMap<FKey, const TCHAR*> Names = {
			{EKeys::SpaceBar, TEXT("空格")}, {EKeys::Enter, TEXT("回车")}, {EKeys::Escape, TEXT("Esc")}, {EKeys::Tab, TEXT("Tab")}, {EKeys::BackSpace, TEXT("退格")},
			{EKeys::LeftShift, TEXT("Shift")}, {EKeys::RightShift, TEXT("Shift")}, {EKeys::LeftControl, TEXT("Ctrl")}, {EKeys::RightControl, TEXT("Ctrl")},
			{EKeys::LeftAlt, TEXT("Alt")}, {EKeys::CapsLock, TEXT("Caps")}, {EKeys::Up, TEXT("↑")}, {EKeys::Down, TEXT("↓")}, {EKeys::Left, TEXT("←")}, {EKeys::Right, TEXT("→")},
			{EKeys::W, TEXT("W")}, {EKeys::ThumbMouseButton, TEXT("侧键")}, {EKeys::ThumbMouseButton2, TEXT("侧键")},
		};
		const TCHAR* const* Name = Names.Find(Key);
		return Name ? FString(*Name) : Key.GetDisplayName(false).ToString();
	}

	FName CapPicture(const FKey& Key, EHataDevice Device)
	{
		static const TMap<FKey, FName> Pictures = {
			{EKeys::LeftMouseButton, "MouseLeft"}, {EKeys::RightMouseButton, "MouseRight"}, {EKeys::MiddleMouseButton, "MouseMiddle"}, {EKeys::Mouse2D, "MouseMove"},
			{EKeys::Gamepad_Left2D, "PadStick"}, {EKeys::Gamepad_Right2D, "PadStick"},
			{EKeys::Gamepad_DPad_Up, "PadUp"}, {EKeys::Gamepad_DPad_Down, "PadDown"}, {EKeys::Gamepad_DPad_Left, "PadLeft"}, {EKeys::Gamepad_DPad_Right, "PadRight"},
		};
		static const TMap<FKey, FName> Shapes = {
			{EKeys::Gamepad_FaceButton_Bottom, "PadShapeCross"}, {EKeys::Gamepad_FaceButton_Right, "PadShapeCircle"},
			{EKeys::Gamepad_FaceButton_Left, "PadShapeSquare"}, {EKeys::Gamepad_FaceButton_Top, "PadShapeTriangle"},
		};
		if (const FName* Shape = Device == EHataDevice::PlayStation ? Shapes.Find(Key) : nullptr)
		{
			return *Shape;
		}
		return Pictures.FindRef(Key);
	}

	bool IsFace(const FKey& Key)
	{
		return Key == EKeys::Gamepad_FaceButton_Bottom || Key == EKeys::Gamepad_FaceButton_Right || Key == EKeys::Gamepad_FaceButton_Left || Key == EKeys::Gamepad_FaceButton_Top;
	}
}

namespace
{
	// Every key that the running game has mapped to an action, the main one first; none when there is no such action.
	TArray<FKey> KeysMappedTo(EHataUiAct Act, const APlayerController* Player)
	{
		const FDefaultKeys& Defaults = DefaultsOf(Act);
		const APawn* Pawn = Player && Defaults.Action ? Player->GetPawn() : nullptr;
		const UEnhancedInputComponent* Bound = Pawn ? Cast<UEnhancedInputComponent>(Pawn->InputComponent) : nullptr;
		const UEnhancedInputLocalPlayerSubsystem* Mapped = Bound ? ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(Player->GetLocalPlayer()) : nullptr;
		TArray<FKey> Keys;
		for (int32 I = 0; Mapped && I < Bound->GetActionEventBindings().Num(); ++I)
		{
			// The name of an action made from an enum can carry a space ("IA_Lock On") in the editor.
			const UInputAction* Action = Bound->GetActionEventBindings()[I]->GetAction();
			if (Action && Action->GetName().Replace(TEXT(" "), TEXT("")) == Defaults.Action)
			{
				for (const FKey& Key : Mapped->QueryKeysMappedToAction(Action)) { Keys.AddUnique(Key); }
			}
		}
		return Keys;
	}
}

FKey HataUiInput::KeyFor(EHataUiAct Act, EHataDevice Device, const APlayerController* Player)
{
	const FDefaultKeys& Defaults = DefaultsOf(Act);
	const bool bPad = Device != EHataDevice::Keyboard;
	for (const FKey& Key : KeysMappedTo(Act, Player))
	{
		if (Key.IsGamepadKey() == bPad) { return Key; }
	}
	return bPad ? Defaults.Gamepad : Defaults.Keyboard;
}

bool HataUiInput::JustPressed(EHataUiAct Act, const APlayerController* Player)
{
	return Player && KeysMappedTo(Act, Player).ContainsByPredicate([Player](const FKey& Key) { return Player->WasInputKeyJustPressed(Key); });
}

float HataUiInput::KeyWidth(const FHataPaint& Paint, const FKey& Key, EHataDevice Device, float Size)
{
	if (!CapPicture(Key, Device).IsNone() || IsFace(Key))
	{
		return Size;
	}
	return FMath::Max(Size, Paint.Width(CapText(Key, Device), Size * 0.56f, EHataFont::Bold) + Size * 0.52f);
}

float HataUiInput::DrawKey(FHataPaint& Paint, const FKey& Key, EHataDevice Device, float X, float MiddleY, float Size, bool bDark, float Strength)
{
	const FName Picture = CapPicture(Key, Device);
	const float Wide = KeyWidth(Paint, Key, Device, Size);
	const auto Faded = [Strength](FLinearColor C) { C.A *= Strength; return C; };
	const FLinearColor Front = Faded(bDark ? HataColour::Ink : HataColour::Paper);
	const FLinearColor Back = Faded(bDark ? HataColour::Hex(0xF4ECD9, 0.55f) : HataColour::Hex(0x171311, 0.74f));
	if (IsFace(Key))
	{
		Paint.Disc(X + Size * 0.5f, MiddleY, Size * 0.5f, Back, Front, FMath::Max(1.5f, Size * 0.055f));
		if (Picture.IsNone())
		{
			Paint.Text(CapText(Key, Device), X + Size * 0.5f, MiddleY, Size * 0.60f, EHataFont::Bold, Front, EHataAlign::Centre);
		}
		else
		{
			Paint.Icon(Picture, X + Size * 0.5f, MiddleY, Size * 0.62f, Front);
		}
	}
	else if (!Picture.IsNone())
	{
		if (!bDark)
		{
			Paint.Round(X + Size * 0.18f, MiddleY - Size * 0.46f, Size * 0.64f, Size * 0.92f, Size * 0.32f, Back);
		}
		Paint.Icon(Picture, X + Size * 0.5f, MiddleY, Size, Front);
		if (Key == EKeys::Gamepad_Left2D || Key == EKeys::Gamepad_Right2D)
		{
			Paint.Text(Key == EKeys::Gamepad_Left2D ? TEXT("L") : TEXT("R"), X + Size * 0.5f, MiddleY, Size * 0.42f, EHataFont::Bold, Faded(bDark ? HataColour::Paper : HataColour::Ink), EHataAlign::Centre);
		}
	}
	else
	{
		const bool bRoundTop = Key.IsGamepadKey();
		Paint.Round(X, MiddleY - Size * 0.46f, Wide, Size * 0.92f, Size * (bRoundTop ? 0.40f : 0.16f), Back, Front, FMath::Max(1.5f, Size * 0.05f));
		Paint.Text(CapText(Key, Device), X + Wide * 0.5f, MiddleY, Size * 0.56f, EHataFont::Bold, Front, EHataAlign::Centre);
	}
	return Wide;
}
}
