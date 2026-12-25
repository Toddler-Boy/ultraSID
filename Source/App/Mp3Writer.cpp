#include "Mp3Writer.h"

#include <algorithm>
#include <array>
#include <vector>

#include <lame.h>

//-----------------------------------------------------------------------------

struct LameDeleter
{
	void operator() ( lame_global_flags* const lame ) const		{	lame_close ( lame );	}
};

using LamePtr = std::unique_ptr<lame_global_flags, LameDeleter>;

static constexpr auto	exportSampleRate = 44100;
//-----------------------------------------------------------------------------

class Mp3Writer final : public juce::AudioFormatWriter
{
public:
	Mp3Writer ( juce::OutputStream* const stream, LamePtr _lame, const int channels )
		: juce::AudioFormatWriter ( stream, "MP3 file", exportSampleRate, (unsigned int) channels, 32 )
		, lame ( std::move ( _lame ) )
	{
		usesFloatingPointData = true;
	}

	~Mp3Writer () override
	{
		(void) writeEncoded ( lame_encode_flush ( lame.get (), encoded.data (), int ( encoded.size () ) ) );

		// The placeholder frame at the start gets its final content
		if ( const auto tagSize = lame_get_lametag_frame ( lame.get (), encoded.data (), encoded.size () ); tagSize <= encoded.size () && output->setPosition ( 0 ) )
			output->write ( encoded.data (), tagSize );

		output->flush ();
	}

	bool writeSampleData ( juce::ConstChannelsSlice& source ) override
	{
		while ( source.getNumFramesRemaining () > 0 )
		{
			const auto	frames = int ( std::min<juce::int64> ( source.getNumFramesRemaining (), blockFrames ) );

			const std::array<float*, 2>	channels = { block[ 0 ].data (), block[ 1 ].data () };
			source.readSamplesInto ( { juce::Span<float* const> ( channels.data (), numChannels ), frames } );

			if ( ! writeEncoded ( lame_encode_buffer_ieee_float ( lame.get (), channels[ 0 ], channels[ numChannels - 1 ], frames, encoded.data (), int ( encoded.size () ) ) ) )
				return false;
		}

		return true;
	}

private:
	static constexpr auto	blockFrames = 4096;

	// Negative sizes are LAME's error codes
	[[ nodiscard ]] bool writeEncoded ( const int numBytes )
	{
		return numBytes >= 0 && output->write ( encoded.data (), size_t ( numBytes ) );
	}

	LamePtr	lame;

	std::array<std::array<float, blockFrames>, 2>	block;

	// LAME's documented worst case for one block
	std::vector<unsigned char>	encoded = std::vector<unsigned char> ( blockFrames * 5 / 4 + 7200 );
};
//-----------------------------------------------------------------------------

std::unique_ptr<juce::AudioFormatWriter> mp3writer::create ( std::unique_ptr<juce::OutputStream>& stream, const int numChannels )
{
	auto	lame = LamePtr ( lame_init () );
	if ( lame == nullptr )
		return nullptr;

	lame_set_in_samplerate ( lame.get (), exportSampleRate );
	lame_set_out_samplerate ( lame.get (), exportSampleRate );
	lame_set_num_channels ( lame.get (), numChannels );
	lame_set_mode ( lame.get (), numChannels == 1 ? MONO : JOINT_STEREO );

	// V0 measures slightly cleaner than the OGG export on SID renders, V2
	// already has audible moments
	lame_set_VBR ( lame.get (), vbr_mtrh );
	lame_set_VBR_q ( lame.get (), 0 );

	if ( lame_init_params ( lame.get () ) < 0 )
		return nullptr;

	return std::make_unique<Mp3Writer> ( stream.release (), std::move ( lame ), numChannels );
}
//-----------------------------------------------------------------------------
