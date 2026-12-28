#pragma once

//-----------------------------------------------------------------------------

// What a Linux desktop needs from an AppImage. Does nothing on the other platforms
namespace desktopintegration
{
	// Makes window title bars available on Wayland. Call before JUCE starts
	void loadTitleBars ();

	// App menu entry and icon. Call before the first window opens
	void installDesktopEntry ();

	[[ nodiscard ]] bool isWaylandSession ();
}
//-----------------------------------------------------------------------------
