#pragma once

#include <JuceHeader.h>

//-----------------------------------------------------------------------------

class GUI_Thumbnail : public juce::Button
{
public:
	GUI_Thumbnail ( const juce::String& name );

	// juce::Button
	void paintButton ( juce::Graphics& g, bool isMouseOverButton, bool isButtonDown ) override;

	// this
	void setMipMap ( gin::MipMap& newImage );

private:
	gin::MipMap	mipMap[ 2 ];

	JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR ( GUI_Thumbnail )
};
//-----------------------------------------------------------------------------
