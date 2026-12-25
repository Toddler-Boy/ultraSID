// Follows renamed tunes through update scripts: synthetic ones first, then every
// tune of an older collection that isn't at its place in the current one.
//
// Usage: tunemoves_test [<HVSC.zip> <older HVSC.zip>]

#include <JuceHeader.h>

#include <cstdio>
#include <map>
#include <set>

#include "Database/TuneMoves.h"
#include "ultra-shared/Config/ZipFolder.h"

//-----------------------------------------------------------------------------

static int failures = 0;

static void check ( const std::string& got, const std::string& expected, const std::string& what )
{
	if ( got == expected )
		return;

	++failures;
	std::printf ( "FAIL: %s: \"%s\", expected \"%s\"\n", what.c_str (), got.c_str (), expected.c_str () );
}
//-----------------------------------------------------------------------------

static void testScripts ()
{
	TuneMoves	moves;

	moves.addScript ( "# comment\r\n"
					  "TITLE\r\n"
					  "/MUSICIANS/A/Titled.sid\r\n"
					  "AC/DC\r\n"
					  "MOVE\r\n"
					  "/update/New.sid\r\n"
					  "/MUSICIANS/A/\r\n"
					  "\r\n"
					  "/MUSICIANS/A/Old.sid\r\n"
					  "/MUSICIANS/A/Renamed.sid\r\n"
					  "; comment\r\n"
					  "\\musicians\\a\\Lower.sid\r\n"
					  "/MUSICIANS/B\r\n"
					  "/DEMOS/Folder/\r\n"
					  "/MUSICIANS/F/Folder/\r\n"
					  "DELETE\r\n"
					  "/MUSICIANS/A/Deleted.sid\r\n" );

	moves.addScript ( "REPLACE\n"
					  "/MUSICIANS/A/Renamed.sid\n"
					  "/MUSICIANS/C/Final.sid\n"
					  "MOVE\n"
					  "/MUSICIANS/F/Folder/Tune.sid\n"
					  "/MUSICIANS/F/Folder/Tune_2.sid\n"
					  "/MUSICIANS/A/Reused.sid\n"
					  "/MUSICIANS/D/First.sid\n" );

	moves.addScript ( "MOVE\n/MUSICIANS/A/Reused.sid\n/MUSICIANS/D/Second.sid" );

	const std::set<std::string>	collection = { "/MUSICIANS/C/Final.sid", "/MUSICIANS/B/Lower.sid", "/MUSICIANS/F/Folder/Tune_2.sid", "/MUSICIANS/F/Folder/Other.sid",
											   "/MUSICIANS/D/First.sid", "/MUSICIANS/D/Second.sid" };

	auto find = [ & ] ( const std::string& path )
	{
		return moves.find ( path, [ & ] ( const std::string& p ) { return collection.contains ( p ) ? p : std::string (); } );
	};

	check ( find ( "/MUSICIANS/A/Old.sid" ), "/MUSICIANS/C/Final.sid", "two moves in a row" );
	check ( find ( "/MUSICIANS/A/Lower.sid" ), "/MUSICIANS/B/Lower.sid", "other case, other separators" );
	check ( find ( "/DEMOS/Folder/Tune.sid" ), "/MUSICIANS/F/Folder/Tune_2.sid", "folder, then tune" );
	check ( find ( "/DEMOS/Folder/Other.sid" ), "/MUSICIANS/F/Folder/Other.sid", "folder" );
	check ( find ( "/MUSICIANS/A/Reused.sid" ), "/MUSICIANS/D/Second.sid", "a path used twice" );
	check ( find ( "/MUSICIANS/A/Deleted.sid" ), "", "deleted" );
	check ( find ( "/MUSICIANS/A/Titled.sid" ), "", "never moved" );
	check ( find ( "/New.sid" ), "", "from the update folder" );
}
//-----------------------------------------------------------------------------

static void testCollection ( const char* currentZip, const char* olderZip )
{
	ZipFolder	current, older;

	if ( ! current.open ( juce::File ( currentZip ) ) || ! older.open ( juce::File ( olderZip ) ) )
	{
		check ( "", "open", "collections" );
		return;
	}

	TuneMoves	moves;
	const auto	start = juce::Time::getMillisecondCounterHiRes ();

	for ( auto release = 68; current.exists ( "DOCUMENTS/Update" + juce::String ( release ) + ".hvs" ); ++release )
		moves.addScript ( current.load ( "DOCUMENTS/Update" + juce::String ( release ) + ".hvs" ).toString ().toStdString () );

	std::printf ( "scripts read in %.0f ms\n", juce::Time::getMillisecondCounterHiRes () - start );

	std::map<std::string, std::string>	paths;		// lowercase -> as stored
	for ( const auto& file : current.listFiles ( {}, true, "*.sid" ) )
		paths[ ( "/" + file ).toLowerCase ().toStdString () ] = ( "/" + file ).toStdString ();

	auto	found = 0;
	auto	lost = 0;

	for ( const auto& file : older.listFiles ( {}, true, "*.sid" ) )
	{
		const auto	path = "/" + file;
		if ( current.exists ( file ) )
			continue;

		const auto	now = moves.find ( path.toStdString (), [ &paths ] ( const std::string& p )
		{
			const auto	it = paths.find ( juce::String ( p ).toLowerCase ().toStdString () );
			return it != paths.end () ? it->second : std::string ();
		} );

		std::printf ( "%s -> %s\n", path.toRawUTF8 (), now.empty () ? "(gone)" : now.c_str () );
		++( now.empty () ? lost : found );
	}

	std::printf ( "%d followed, %d gone\n", found, lost );
}
//-----------------------------------------------------------------------------

int main ( int argc, char* argv[] )
{
	testScripts ();

	if ( argc == 3 )
		testCollection ( argv[ 1 ], argv[ 2 ] );

	std::printf ( failures ? "FAILED: %d check(s)\n" : "PASS\n", failures );
	return failures ? 1 : 0;
}
//-----------------------------------------------------------------------------
