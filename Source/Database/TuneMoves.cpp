#include <algorithm>
#include <functional>

#include "TuneMoves.h"

#include "std_lime/lime_string_utils.h"

//-----------------------------------------------------------------------------

// The scripts mix separators, and leave out slashes at either end
static std::string normalized ( std::string_view line )
{
	auto	path = std::string ( line );
	std::ranges::replace ( path, '\\', '/' );

	if ( ! path.starts_with ( '/' ) )
		path.insert ( 0, 1, '/' );

	if ( ! path.ends_with ( '/' ) && path.find ( '.', path.rfind ( '/' ) ) == std::string::npos )
		path += '/';

	return path;
}
//-----------------------------------------------------------------------------

void TuneMoves::addScript ( std::string_view script )
{
	auto nextLine = [ &script ] () -> std::string_view
	{
		while ( ! script.empty () )
		{
			auto	line = script.substr ( 0, script.find_first_of ( "\r\n" ) );
			script.remove_prefix ( std::min ( line.size () + 1, script.size () ) );

			while ( line.ends_with ( ' ' ) || line.ends_with ( '\t' ) )
				line.remove_suffix ( 1 );

			if ( ! line.empty () && line.front () != '#' && line.front () != ';' )
				return line;
		}

		return {};
	};

	auto	isMoving = false;

	for ( auto line = nextLine (); ! line.empty (); line = nextLine () )
	{
		// Only paths have separators, anything else in a list of moves is the next keyword
		if ( ! isMoving || line.find_first_of ( "/\\" ) == std::string_view::npos )
		{
			isMoving = line == "MOVE" || line == "REPLACE";
			continue;
		}

		add ( line, nextLine () );
	}
}
//-----------------------------------------------------------------------------

void TuneMoves::add ( const std::string_view from, const std::string_view to )
{
	if ( from.empty () || to.empty () )
		return;

	auto		source = lime::str::toLower ( normalized ( from ) );
	const auto	target = normalized ( to );

	// New tunes come out of the update's own folder
	if ( source.starts_with ( "/update/" ) || ( source.ends_with ( '/' ) && ! target.ends_with ( '/' ) ) )
		return;

	index[ source ].push_back ( moves.size () );
	moves.push_back ( { std::move ( source ), target } );
}
//-----------------------------------------------------------------------------

std::string TuneMoves::follow ( std::string path, size_t firstMove ) const
{
	while ( true )
	{
		const auto	lower = lime::str::toLower ( path );

		// The next move of the tune itself, or of any folder it sits in
		auto	next = moves.size ();

		for ( auto end = lower.size (); end != std::string::npos && end > 0; )
		{
			if ( const auto it = index.find ( lower.substr ( 0, end ) ); it != index.end () )
				if ( const auto move = std::ranges::lower_bound ( it->second, firstMove ); move != it->second.end () )
					next = std::min ( next, *move );

			// Up to and including the slash before
			const auto	slash = end >= 2 ? lower.rfind ( '/', end - 2 ) : std::string::npos;
			end = slash == std::string::npos ? slash : slash + 1;
		}

		if ( next == moves.size () )
			return path;

		const auto&	move = moves[ next ];

		if ( move.from.ends_with ( '/' ) )
			path = move.to + path.substr ( move.from.size () );
		else if ( move.to.ends_with ( '/' ) )
			path = move.to + path.substr ( path.rfind ( '/' ) + 1 );
		else
			path = move.to;

		firstMove = next + 1;
	}
}
//-----------------------------------------------------------------------------

std::string TuneMoves::find ( const std::string_view oldPath, const std::function<std::string ( const std::string& )>& findExisting ) const
{
	// The path may have belonged to more than one tune over the years, the latest one counts
	std::vector<size_t>	starts;

	const auto	lower = lime::str::toLower ( std::string ( oldPath ) );

	for ( auto end = lower.size (); end != std::string::npos && end > 0; )
	{
		if ( const auto it = index.find ( lower.substr ( 0, end ) ); it != index.end () )
			starts.insert ( starts.end (), it->second.begin (), it->second.end () );

		const auto	slash = end >= 2 ? lower.rfind ( '/', end - 2 ) : std::string::npos;
		end = slash == std::string::npos ? slash : slash + 1;
	}

	std::ranges::sort ( starts, std::greater<> () );

	for ( const auto start : starts )
		if ( const auto path = findExisting ( follow ( std::string ( oldPath ), start ) ); ! path.empty () )
			return path;

	return {};
}
//-----------------------------------------------------------------------------
