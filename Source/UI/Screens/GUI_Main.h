#pragma once

#include <JuceHeader.h>

#include "Helpers/StartupMark.h"
#include "UI/Components/Badge/GUI_ultraSID_badge.h"
#include "UI/Components/Footer/GUI_Footer.h"
#include "UI/Components/GUI_AlertBanner.h"
#include "UI/GUI_SidebarLeft.h"
#include "UI/GUI_SidebarRight.h"
#include "UI/Pages/GUI_Pages.h"

//-----------------------------------------------------------------------------

class GUI_Main final : public juce::Component
{
public:
	GUI_Main ( juce::AudioDeviceManager& deviceManager );

	// juce::Component
	void resized () override;

	// The sidebar tiles cache Database::entry pointers too, and live outside GUI_Pages
	void refreshUserTunes ()
	{
		pages.refreshUserTunes ();
		sidebarLeft.refreshPlaylists ();
	}

	// Empty hides it again, so a fixed data file clears the banner by itself
	void showError ( const juce::String& message )
	{
		alertBanner.setMessage ( message );
	}

	gin::LayoutSupport	layout { *this };

	GUI_ultraSID_Badge	badge;
	StartupMark	mark18 { "main: badge" };
	GUI_Pages			pages;
	StartupMark	mark19 { "main: pages" };
	GUI_SidebarLeft		sidebarLeft;
	StartupMark	mark20 { "main: left sidebar" };
	GUI_SidebarRight	sidebarRight;
	StartupMark	mark21 { "main: right sidebar" };
	GUI_Footer			footer;
	StartupMark	mark22 { "main: footer" };

private:
	// Declared and added last so it overlays everything else
	GUI_AlertBanner		alertBanner;

	JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR ( GUI_Main )
};
//-----------------------------------------------------------------------------
