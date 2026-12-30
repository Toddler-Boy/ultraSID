#pragma once

#include "FX_Helpers.h"

//-----------------------------------------------------------------------------

class FX_Noise final
{
public:
	void process ( float* const* __restrict__ srcDst, const int numSamples )
	{
		if ( gate.restingAtZero () )
			return;

		// Both channels walk the same gate ramp
		auto	stepped = gate;

		if ( gate.get () == gate.getTarget () )
		{
			for ( auto ch = 0; ch < 2; ++ch )
				addNoise ( srcDst[ ch ], numSamples, curNoise[ ch ], volume * gate.get () );
			return;
		}

		for ( auto ch = 0; ch < 2; ++ch )
		{
			stepped = gate;

			for ( auto i = 0; i < numSamples; ++i )
				srcDst[ ch ][ i ] += coloredNoise ( curNoise[ ch ] ) * volume * stepped.getAndStep ();
		}

		gate = stepped;
	}
	//-----------------------------------------------------------------------------

	// A generator keeps adding signal forever, so an idle chain fades it out
	// to let the output drain to true silence
	void setActive ( const bool active )
	{
		gate.set ( active ? 1.0f : 0.0f );
	}
	//-----------------------------------------------------------------------------

	void setVolume ( const float vol )
	{
		volume = fast::pow2 ( vol );
	}
	//-----------------------------------------------------------------------------

	void setColor ( const float col )
	{
		color = fast::pow2 ( col );
	}
	//-----------------------------------------------------------------------------

private:
	static constexpr auto	multiplier = 1103515245u;
	static constexpr auto	increment = 12345u;

	[[ nodiscard ]] static fxinline float toWhiteNoise ( const unsigned int random )
	{
		return float ( int ( random & 0x7FFFFFFF ) ) * ( 1.0f / 2147483648.0f ) - 0.5f;
	}
	//-----------------------------------------------------------------------------

	[[ nodiscard ]] fxinline float coloredNoise ( float& state )
	{
		seed = multiplier * seed + increment;

		state += color * ( toWhiteNoise ( seed ) - state );
		return state;
	}
	//-----------------------------------------------------------------------------

	// The same with a steady volume, several samples at once: the random numbers and the
	// low-pass are written out so that a group only depends on the one before
	fxnoinline void addNoise ( float* __restrict__ dst, int numSamples, float& state, const float gain )
	{
		constexpr auto	group = 4;

		// Four steps of the generator in one
		constexpr auto	multiplier4 = multiplier * multiplier * multiplier * multiplier;
		constexpr auto	increment4 = increment * ( 1u + multiplier + multiplier * multiplier + multiplier * multiplier * multiplier );

		if ( numSamples >= group )
		{
			// What the state and each random number of a group add to its samples
			const auto	keep = 1.0f - color;

			alignas ( 16 ) float	fromState[ group ], fromNoise[ group ][ group ] = {};
			auto	decay = 1.0f;
			for ( auto i = 0; i < group; ++i )
			{
				for ( auto s = 0; s + i < group; ++s )
					fromNoise[ s ][ s + i ] = color * decay;

				fromState[ i ] = decay *= keep;
			}

			alignas ( 16 ) unsigned int	random[ group ];
			for ( auto& r : random )
				r = seed = multiplier * seed + increment;

			auto	last = state;

			for ( ; numSamples >= group; numSamples -= group, dst += group )
			{
				alignas ( 16 ) float	white[ group ], noise[ group ];

				for ( auto i = 0; i < group; ++i )
					white[ i ] = toWhiteNoise ( random[ i ] );

				seed = random[ group - 1 ];

				for ( auto i = 0; i < group; ++i )
					noise[ i ] = ( white[ 0 ] * fromNoise[ 0 ][ i ] + white[ 1 ] * fromNoise[ 1 ][ i ] )
							   + ( white[ 2 ] * fromNoise[ 2 ][ i ] + white[ 3 ] * fromNoise[ 3 ][ i ] )
							   + last * fromState[ i ];

				for ( auto i = 0; i < group; ++i )
					dst[ i ] += noise[ i ] * gain;

				last = noise[ group - 1 ];

				for ( auto i = 0; i < group; ++i )
					random[ i ] = multiplier4 * random[ i ] + increment4;
			}

			state = last;
		}

		for ( auto i = 0; i < numSamples; ++i )
			dst[ i ] += coloredNoise ( state ) * gain;
	}
	//-----------------------------------------------------------------------------

	unsigned int	seed = 12345;
	float			volume = 0.0025f;
	float			color = 0.5f;
	float			curNoise[ 2 ] = {};
	SmoothedValue	gate { 1.0f };
};
//-----------------------------------------------------------------------------
