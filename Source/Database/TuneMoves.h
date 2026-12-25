#pragma once

#include <functional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

//-----------------------------------------------------------------------------

// Every rename the collection's update scripts made, in order. Paths start with a
// slash ("/MUSICIANS/..."), folders end with one
class TuneMoves final
{
public:
	void addScript ( std::string_view script );
	void add ( std::string_view from, std::string_view to );

	[[ nodiscard ]] bool isEmpty () const	{	return moves.empty ();	}

	// Where a tune that's gone from its path is now, empty if it can't be found.
	// The callback returns the path as the collection spells it, or an empty string
	[[ nodiscard ]] std::string find ( std::string_view oldPath, const std::function<std::string ( const std::string& )>& findExisting ) const;

private:
	struct Move
	{
		std::string	from;	// lowercase
		std::string	to;
	};

	[[ nodiscard ]] std::string follow ( std::string path, size_t firstMove ) const;

	std::vector<Move>	moves;

	// Move::from -> indices into moves, ascending
	std::unordered_map<std::string, std::vector<size_t>>	index;
};
//-----------------------------------------------------------------------------
