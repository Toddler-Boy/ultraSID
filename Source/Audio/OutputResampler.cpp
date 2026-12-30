#include "Audio/OutputResampler.h"

#include <algorithm>
#include <cmath>
#include <numbers>

// The most input that gets rendered at once
static constexpr auto	maxInputs = 1024;

//-----------------------------------------------------------------------------

void OutputResampler::prepare ( const double inputRate, const double outputRate )
{
	setRatio ( inputRate, outputRate );
	buildRows ( inputRate, outputRate );

	for ( auto& channel : held )
		channel.assign ( size_t ( maxInputs + numTaps ), 0.0f );

	// The silence before the first input, which puts that one into the middle of the filter
	numHeld = numTaps / 2 - 1;
	phase = 0;
}
//-----------------------------------------------------------------------------

void OutputResampler::process ( float* const* const out, const int numSamples, const RenderFn& render )
{
	// A chunk can start one input late
	const auto	chunkSize = std::max ( 1, int ( int64_t ( maxInputs - 1 ) * numPhases / numInputs ) );

	for ( auto done = 0; done < numSamples; done += chunkSize )
	{
		float* const	chunk[ 2 ] = { out[ 0 ] + done, out[ 1 ] + done };

		processChunk ( chunk, std::min ( chunkSize, numSamples - done ), render );
	}
}
//-----------------------------------------------------------------------------

void OutputResampler::processChunk ( float* const* const out, const int numSamples, const RenderFn& render )
{
	// Where the filter starts for an output, with the phase in the rest
	auto position = [ this ] ( const int output ) { return phase + int64_t ( output ) * numInputs; };

	if ( const auto missing = int ( position ( numSamples - 1 ) / numPhases ) + numTaps - numHeld; missing > 0 )
	{
		float* const	end[ 2 ] = { held[ 0 ].data () + numHeld, held[ 1 ].data () + numHeld };

		render ( end, missing );
		numHeld += missing;
	}

	for ( auto i = 0; i < numSamples; ++i )
	{
		const auto	start = position ( i );
		const auto	left = held[ 0 ].data () + start / numPhases;
		const auto	right = held[ 1 ].data () + start / numPhases;
		const auto	row = rows.data () + start % numPhases * numTaps;

		auto	sumLeft = 0.0f;
		auto	sumRight = 0.0f;

		for ( auto tap = 0; tap < numTaps; ++tap )
		{
			sumLeft += row[ tap ] * left[ tap ];
			sumRight += row[ tap ] * right[ tap ];
		}

		out[ 0 ][ i ] = sumLeft;
		out[ 1 ][ i ] = sumRight;
	}

	const auto	next = position ( numSamples );
	const auto	used = int ( next / numPhases );

	for ( auto& channel : held )
		std::copy ( channel.begin () + used, channel.begin () + numHeld, channel.begin () );

	numHeld -= used;
	phase = int ( next % numPhases );
}
//-----------------------------------------------------------------------------

// The smallest fraction that hits the ratio, exact for all common rates (48 kHz: 147 / 160)
void OutputResampler::setRatio ( const double inputRate, const double outputRate )
{
	constexpr auto	tolerance = 1e-6;

	const auto	ratio = inputRate / outputRate;

	for ( numPhases = 1; ; ++numPhases )
	{
		numInputs = int ( std::lround ( ratio * numPhases ) );

		if ( numInputs > 0 && std::abs ( double ( numInputs ) / numPhases - ratio ) <= tolerance * ratio )
			return;
	}
}
//-----------------------------------------------------------------------------

// A sinc with a Kaiser window. At 44.1 kHz its slope starts at 20 kHz, lower rates scale it
void OutputResampler::buildRows ( const double inputRate, const double outputRate )
{
	constexpr auto	attenuation = 120.0;
	constexpr auto	pi = std::numbers::pi;

	const auto	cutoff = std::min ( inputRate, outputRate ) / inputRate;	// 1 = half the input rate
	const auto	slope = 2.0 * pi * cutoff * ( 1.0 - 20'000.0 / 22'050.0 );
	const auto	beta = 0.1102 * ( attenuation - 8.7 );

	// Whole SIMD registers
	numTaps = ( int ( std::ceil ( ( attenuation - 7.95 ) / ( 2.285 * slope ) ) ) + 7 ) / 8 * 8;

	// The modified Bessel function of the first kind
	auto bessel = [] ( const double x )
	{
		auto	sum = 1.0;
		auto	term = 1.0;

		for ( auto n = 1; term > sum * 1e-12; ++n )
		{
			term *= ( x / 2.0 / n ) * ( x / 2.0 / n );
			sum += term;
		}

		return sum;
	};

	const auto	center = numTaps / 2.0;

	rows.clear ();
	rows.reserve ( size_t ( numPhases ) * size_t ( numTaps ) );

	std::vector<double>	row ( size_t ( numTaps ), 0.0 );

	for ( auto i = 0; i < numPhases; ++i )
	{
		auto	sum = 0.0;

		for ( auto tap = 0; tap < numTaps; ++tap )
		{
			const auto	x = tap - ( center - 1.0 ) - double ( i ) / numPhases;
			const auto	fromEdge = 1.0 - ( x / center ) * ( x / center );
			const auto	window = fromEdge > 0.0 ? bessel ( beta * std::sqrt ( fromEdge ) ) : 0.0;
			const auto	angle = pi * cutoff * x;
			const auto	sinc = std::abs ( angle ) > 1e-9 ? std::sin ( angle ) / angle : 1.0;

			row[ size_t ( tap ) ] = window * sinc;
			sum += row[ size_t ( tap ) ];
		}

		// Every position at the same level
		for ( const auto value : row )
			rows.push_back ( float ( value / sum ) );
	}
}
//-----------------------------------------------------------------------------
