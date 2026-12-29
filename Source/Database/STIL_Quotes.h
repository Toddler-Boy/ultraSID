#pragma once

#include <string>
#include <vector>

//-----------------------------------------------------------------------------

// Splits a STIL comment body into quote and comment segments, attributing
// quotes to their speakers by shape (STIL has no formal quote syntax).
// Pure text processing, no JUCE, no UI.

struct StilSegment
{
	std::string type;      // "QUOTE" or "COMMENT"
	std::string text;      // full text; QUOTE comes without its enclosing quote characters
	std::string speaker;   // cleaned attribution ("JCH", "Anthony Lees"); empty for
						   // COMMENT segments and unattributed quotes
};

// A stretch of a quote: the interviewer's question or what the speaker says
struct QuotePart
{
	bool		isQuestion;
	std::string	text;
};

namespace stilq
{
	[[ nodiscard ]] std::vector<StilSegment> splitCommentQuotes ( const std::string& bodyIn );

	// Takes an interview apart ("Q: ...?", blank line, "A: ..." or "MG: ..."),
	// without the markers. Any other quote comes back as one part
	[[ nodiscard ]] std::vector<QuotePart> splitInterview ( const std::string& quote );
}
//-----------------------------------------------------------------------------
