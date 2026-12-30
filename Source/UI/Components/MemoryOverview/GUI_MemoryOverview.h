#pragma once

#include <JuceHeader.h>

#include "libUltraSID/src/tune/Info.h"

#include "ultra-shared/Resources/Strings.h"

//-----------------------------------------------------------------------------

class GUI_MemoryOverview final : public juce::Component, public juce::TooltipClient
{
public:
	GUI_MemoryOverview ();

	// juce::Component
	void paint ( juce::Graphics& g ) override;

	// juce::TooltipClient
	juce::String getTooltip () override;

	// this
	void setSidTuneInfo ( const libUltraSID::tune::Info& _info );

private:
	libUltraSID::tune::Info	info;
	juce::SharedResourcePointer<Strings>	strings;

	JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR ( GUI_MemoryOverview )
};
//-----------------------------------------------------------------------------
