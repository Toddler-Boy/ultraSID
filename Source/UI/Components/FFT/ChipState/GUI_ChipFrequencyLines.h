#pragma once

#include <JuceHeader.h>

#include "libUltraSID/src/fm/FmVoice.h"

#include "Audio/sid-constants.h"

#include "../fft-helpers.h"

//-----------------------------------------------------------------------------

class GUI_ChipFrequencyLines final : public juce::Component
{
public:
	explicit GUI_ChipFrequencyLines ( const int numVoices = SID::numVoices );

	// juce::Component
	void paint ( juce::Graphics& g ) override;
	void colourChanged () override;
	void parentHierarchyChanged () override;

	// this
	void reset ( const bool isNTSC );
	void updateState ( uint8_t* regs, const int regIndex );
	void updateState ( const libUltraSID::fm::Voices* voices, const int index );

private:
	[[ nodiscard ]] inline float pitchRegToFreq ( const uint16_t _curPitch ) const
	{
		if ( !_curPitch )
			return -1.0f;

		return _curPitch * clockspeed;
	}

	static constexpr auto	fmColor = 4;
	static constexpr auto	fmDrumColor = 5;

	float	clockspeed;

	struct freqLine
	{
		float	freq = -1.0f;
		float	volume = 0.0f;
		int		colIdx = 0;
	};

	// The level of a voice on the way to its opacity
	[[ nodiscard ]] static float displayVolume ( const int level )	{	const auto a = 1.0f - float ( level ) * ( 1.0f / 255.0f ); return 1.0f - a * a * a;	}

	[[ nodiscard ]] static float displayFreq ( const float freq );

	std::array<juce::Colour, 6>		voiceColorTable;

	std::array<std::vector<freqLine>, UI::fft::numHistory>	lines;

	std::array<juce::Image, 6>		particles;
	int		particleWidth = 0;
	int		particleHeight = 0;

	// The themed width the particles were built with: small width changes can
	// round to the same particleWidth, so the cache tracks it separately
	float	particleLineWidth = 0.0f;

	JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR ( GUI_ChipFrequencyLines )
};
//-----------------------------------------------------------------------------
