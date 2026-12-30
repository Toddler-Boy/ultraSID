#pragma once

#include <JuceHeader.h>

#include "ultra-shared/UI/Components/GUI_Label.h"
#include "ultra-shared/UI/Components/GUI_SVG_Button.h"

#include "GUI_Thumbnail.h"

namespace libUltra64::player::tune { struct Info; }

//-----------------------------------------------------------------------------

class GUI_Info : public juce::Component
{
public:
	GUI_Info ();

	// juce::Component
	void lookAndFeelChanged () override;

	// this
	void setStrings ( const libUltra64::player::tune::Info& src );
	void setLiked ( const bool liked );

	// The heart follows the end of the title, call after every layout
	void placeLike ();

	GUI_Thumbnail	thumbnail { "thumbnail" };

private:
	GUI_Label		title { "", UI::fonts::footer_title, UI::colors::text };
	GUI_Label		author { "", UI::fonts::footer_author, UI::colors::textMuted };
	GUI_Label		released { "", UI::fonts::footer_released, UI::colors::textMuted };
	GUI_SVG_Button	like { "like", { "not-liked", "liked" } };

	JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR ( GUI_Info )
};
//-----------------------------------------------------------------------------
