#pragma once

#include "GUI_STIL_TextBox.h"

//----------------------------------------------------------------------------------

class GUI_STIL_MonoComment final : public GUI_STIL_TextBox
{
public:
	GUI_STIL_MonoComment ( const juce::String& text )
		: GUI_STIL_TextBox ( UI::colors::stilBoxMono, UI::colors::stilBoxMonoFill, text, UI::fonts::stil_mono )
	{
		setName ( "mono" );
	}

private:
	int layoutText ( const int width ) override
	{
		const auto	def = UI::fontDef ( UI::fonts::stil_mono );

		auto textSized = [ & ] ( const float size )
		{
			juce::AttributedString as;
			as.setWordWrap ( juce::AttributedString::WordWrap::none );
			as.setJustification ( juce::Justification::left );
			as.append ( rawText, UI::monoFont ( size, def.weight ), textColor () );

			return as;
		};

		// The columns must not wrap, so the longest line decides the font size
		constexpr auto	unlimited = 10000.0f;

		juce::TextLayout	probe;
		probe.createLayout ( textSized ( def.size ), unlimited );

		auto	longest = 1.0f;
		for ( const auto& line : probe )
			longest = std::max ( longest, line.getLineBoundsX ().getEnd () );

		// A pixel of slack for rounded glyph positions
		const auto	scale = std::min ( 1.0f, float ( width - 1 ) / longest );

		textArea.setBlock ( textSized ( def.size * scale ), width );

		return textArea.textHeight ();
	}

	JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR ( GUI_STIL_MonoComment )
};
//----------------------------------------------------------------------------------
