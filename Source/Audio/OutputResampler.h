#pragma once

#include <cstdint>
#include <functional>
#include <vector>

//-----------------------------------------------------------------------------

// Turns our fixed sample rate into the device's, stereo. Pulls exactly the input each block
// needs, so nothing piles up in between
class OutputResampler final
{
public:
	using RenderFn = std::function<void ( float* const* buffers, int numSamples )>;

	void prepare ( double inputRate, double outputRate );

	/**
	* @param render gets called for new input, a limited number of samples at a time
	*/
	void process ( float* const* out, int numSamples, const RenderFn& render );

private:
	// The rates as a fraction: numPhases outputs take exactly numInputs inputs
	int		numInputs = 1;
	int		numPhases = 1;

	// A row of filter coefficients for every position an output can have between two inputs
	std::vector<float>	rows;
	int		numTaps = 0;

	// The first held input is where the next output's filter starts, the phase is how far
	// that output lies behind it, in steps of 1 / numPhases
	std::vector<float>	held[ 2 ];
	int		numHeld = 0;
	int		phase = 0;

	void setRatio ( double inputRate, double outputRate );
	void buildRows ( double inputRate, double outputRate );
	void processChunk ( float* const* out, int numSamples, const RenderFn& render );
};
//-----------------------------------------------------------------------------
