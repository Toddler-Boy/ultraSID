#pragma once

#include <JuceHeader.h>

//-----------------------------------------------------------------------------

// Placed between members, logs when construction gets there
struct StartupMark final
{
	explicit StartupMark ( const char* const name )
	{
		Z_INFO ( "TIMING " << juce::Time::getCurrentTime ().toISO8601 ( true ) << " " << name );
	}
};
//-----------------------------------------------------------------------------
