#pragma once

#include <JuceHeader.h>

#include <memory>

//-----------------------------------------------------------------------------

namespace mp3writer
{
	// VBR V0 at 44.1 kHz, mono or stereo. The stream has to be seekable and at
	// its start: the closing writer puts the length and gapless info into the
	// first frame. nullptr = LAME refused the settings, the stream stays with
	// the caller then
	[[ nodiscard ]] std::unique_ptr<juce::AudioFormatWriter> create ( std::unique_ptr<juce::OutputStream>& stream, int numChannels );
}
//-----------------------------------------------------------------------------
