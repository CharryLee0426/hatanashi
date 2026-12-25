#include "HataPointer.h"
#include "Hatanashi.h"
#include "Framework/Application/SlateApplication.h"
#include "GenericPlatform/ICursor.h"
#include "Widgets/SWindow.h"

#if PLATFORM_MAC

#include "Mac/CocoaWindow.h"
#include "Mac/MacApplication.h"
#include "Mac/MacWindow.h"

namespace
{
	constexpr float PointerLooks = 0.1f;       // seconds between two looks
	constexpr double PointerMayStray = 3.0;    // points

	// Where the window really is, told to the engine when it believes something else.
	void PutWindowRight(SWindow& Window, FMacWindow& Native)
	{
		FCocoaWindow* Handle = static_cast<FCocoaWindow*>(Native.GetOSWindowHandle());
		if (!Handle || Window.GetWindowMode() == EWindowMode::Windowed)
		{
			return;                                // whoever drags a window about is told of it by the engine
		}
		const NSRect Frame = [Handle frame], Inside = [Handle openGLFrame];
		const FVector2D At = FMacApplication::ConvertCocoaPositionToSlate(Frame.origin.x, Frame.origin.y + Inside.size.height);
		const int32 X = FMath::TruncToInt32(At.X), Y = FMath::TruncToInt32(At.Y);
		const FVector2f Believed = Window.GetPositionInScreen();
		if (FMath::Abs(Believed.X - X) < 1.0f && FMath::Abs(Believed.Y - Y) < 1.0f)
		{
			return;
		}
		UE_LOG(LogHata, Log, TEXT("Pointer: the window stands at (%d, %d), the engine believed (%.0f, %.0f)"), X, Y, Believed.X, Believed.Y);
		Window.SetCachedScreenPosition(FVector2f(X, Y));
		Native.PositionX = X;
		Native.PositionY = Y;
	}

	// While the view turns with the mouse the pointer stands still in the middle of the window, so that a click can only ever land in the game.
	void HoldInTheMiddle(const SWindow& Window)
	{
		const FVector2f Middle = Window.GetPositionInScreen() + Window.GetSizeInScreen() * 0.5f;
		const CGPoint Wanted = FMacApplication::ConvertSlatePositionToCGPoint(Middle.X, Middle.Y);
		CGEventRef Now = CGEventCreate(nullptr);
		const CGPoint Is = Now ? CGEventGetLocation(Now) : Wanted;
		if (Now) { CFRelease(Now); }
		if (FMath::Abs(Is.x - Wanted.x) <= PointerMayStray && FMath::Abs(Is.y - Wanted.y) <= PointerMayStray)
		{
			return;
		}
		UE_LOG(LogHata, Verbose, TEXT("Pointer: it stood at (%.0f, %.0f) and goes back to the middle"), Is.x, Is.y);
		MacApplication->Cursor->SetPosition(FMath::TruncToInt32(Middle.X), FMath::TruncToInt32(Middle.Y));      // what the engine believes; it moves nothing while it counts only movement
		CGWarpMouseCursorPosition(Wanted);
		// The engine lets the pointer go whenever the window comes to the front, and takes it for held all the same.
		CGAssociateMouseAndMouseCursorPosition(false);
	}
}

void HataPointer::Tick(const TSharedPtr<SWindow>& Window, bool bPlays, float Seconds)
{
	static float Wait = 0.0f;
	if ((Wait -= Seconds) > 0.0f)
	{
		return;
	}
	Wait = PointerLooks;
	const TSharedPtr<FGenericWindow> Native = Window ? Window->GetNativeWindow() : nullptr;
	if (!MacApplication || !Native || FSlateApplication::Get().GetPlatformApplication().Get() != MacApplication)      // without a screen the windows are of another kind
	{
		return;
	}
	PutWindowRight(*Window, static_cast<FMacWindow&>(*Native));
	if (bPlays && FSlateApplication::Get().IsActive() && [NSApp isActive] && MacApplication->IsUsingHighPrecisionMouseMode() && MacApplication->Cursor)
	{
		HoldInTheMiddle(*Window);
	}
}

#else

void HataPointer::Tick(const TSharedPtr<SWindow>&, bool, float)
{
}

#endif
