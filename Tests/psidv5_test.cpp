// PSID v5 loader test
//
// The panning rules are checked against the tables in the collection's own
// DOCUMENTS/SID_file_format.txt, the header rules against synthetic files, and
// every v5 tune of the collection has to load and make sound.
//
// Usage: psidv5_test <HVSC.zip> [more .sid files]

#include <JuceHeader.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <future>

#include "Config/HVSCSource.h"
#include "test_common.h"
#include "ultra-shared/Config/ZipFolder.h"

#include "libSidplayEZ/src/EZ/player.h"
#include "libSidplayEZ/src/sidplayfp/SidTune.h"
#include "libSidplayEZ/src/sidtune/PSID.h"
#include "libSidplayEZ/src/sidtune/PSIDv5.h"

namespace psidinfo = libsidplayfp::psidinfo;
namespace psidv5 = libsidplayfp::psidv5;

static int	failures = 0;

static void check ( const bool ok, const std::string& what )
{
	if ( ok )
		return;

	++failures;
	std::printf ( "FAIL: %s\n", what.c_str () );
}
//-----------------------------------------------------------------------------

static std::string channelText ( const std::vector<SidTuneInfo::channel_t>& channels )
{
	std::string	text;

	for ( const auto channel : channels )
	{
		if ( ! text.empty () )
			text += '-';
		text += "LRC"[ channel ];
	}

	return text;
}
//-----------------------------------------------------------------------------

static void testPanningTables ()
{
	const auto	lines = juce::StringArray::fromLines ( hvscsource::loadText ( "DOCUMENTS/SID_file_format.txt" ) );
	const juce::StringArray	modes { "[MODE 00", "[MODE 01", "[MODE 10", "[MODE 11" };

	auto	mode = -1;
	auto	firstLayout = 0;
	auto	rows = 0;

	for ( const auto& line : lines )
	{
		if ( line.startsWith ( "[MODE " ) )
			mode = modes.indexOf ( line.substring ( 0, 8 ) );

		// Two layouts side by side
		if ( line.startsWith ( "N " ) )
			firstLayout = line.contains ( "Standard" ) ? 0 : 2;

		auto	words = juce::StringArray::fromTokens ( line, " ", {} );
		words.removeEmptyStrings ();

		if ( mode < 0 || words.size () != 4 || words[ 0 ] != words[ 2 ] || words[ 0 ].getIntValue () < 1 || ! words[ 1 ].containsOnly ( "LRC-" ) )
			continue;

		const auto	numChips = words[ 0 ].getIntValue ();

		for ( auto column = 0; column < 2; ++column )
		{
			const auto	layout = firstLayout + column;
			const auto	expected = words[ column * 2 + 1 ].toStdString ();
			const auto	got = channelText ( psidv5::sidChannels ( psidv5::PanLayout ( layout ), psidv5::PanMode ( mode ), numChips ) );

			check ( got == expected, "panning mode " + std::to_string ( mode ) + " layout " + std::to_string ( layout ) + ": " + got + ", expected " + expected );
			++rows;
		}
	}

	std::printf ( "%d panning rows compared\n", rows );
	check ( rows == 4 * 4 * 15, "the format description should hold 240 panning rows" );
}
//-----------------------------------------------------------------------------

static void testAddresses ()
{
	using list = std::vector<uint16_t>;

	auto addresses = [] ( const int config, const int start = 0, const bool usesOpl = false ) -> list
	{
		try
		{
			return psidv5::sidAddresses ( uint8_t ( config ), uint8_t ( start ), usesOpl );
		}
		catch ( const libsidplayfp::loadError& )
		{
			return {};
		}
	};

	check ( addresses ( 0x00 ) == list { 0xD400 }, "one chip" );
	check ( addresses ( 0x05 ) == list { 0xD400, 0xD420, 0xD440, 0xD460, 0xD480 }, "config 0" );
	check ( addresses ( 0x15 ) == list { 0xD400, 0xD440, 0xD480, 0xD4C0, 0xD500 }, "config 1" );
	check ( addresses ( 0x25 ) == list { 0xD400, 0xD480, 0xD500, 0xD580, 0xD600 }, "config 2" );
	check ( addresses ( 0x36 ) == list { 0xD400, 0xD500, 0xD600, 0xD700, 0xDE00, 0xDF00 }, "config 3" );
	check ( addresses ( 0x45 ) == list { 0xD400, 0xD420, 0xD480, 0xD4A0, 0xD500 }, "config 4" );
	check ( addresses ( 0x55 ) == list { 0xD400, 0xD420, 0xD500, 0xD520, 0xD600 }, "config 5" );
	check ( addresses ( 0x64 ) == list { 0xD400, 0xD500, 0xDE00, 0xDF00 }, "config 6" );
	check ( addresses ( 0x33, 0xE0 ) == list { 0xD400, 0xDE00, 0xDF00 }, "config 3 from $DE00" );
	check ( addresses ( 0x04, 0x60 ) == list { 0xD400, 0xD600, 0xD620, 0xD640 }, "config 0 from $D600" );

	// The limits the format description lists
	constexpr std::array	maxChips = { 15, 15, 12, 6, 15, 12, 4 };

	for ( auto config = 0; config < int ( maxChips.size () ); ++config )
		for ( auto count = 2; count <= 15; ++count )
			check ( addresses ( config << 4 | count ).empty () == ( count > maxChips[ size_t ( config ) ] ), "chip limit of config " + std::to_string ( config ) + " with " + std::to_string ( count ) );

	check ( addresses ( 0x72 ).empty (), "reserved config" );
	check ( addresses ( 0x64, 0, true ).empty (), "SID in the FM range" );
	check ( addresses ( 0x63, 0, true ).size () == 3, "SIDs below the FM range" );
}
//-----------------------------------------------------------------------------

static void testFiles ()
{
	auto pad = [] ( std::string s, const size_t n )	{	s.resize ( n, '\0' ); return s;	};

	auto strings = [] ( const std::string& area )
	{
		std::vector<uint8_t>	file ( libsidplayfp::psid_infoOffset );
		file.insert ( file.end (), area.begin (), area.end () );

		const auto	s = libsidplayfp::PSID::readInfoStrings ( 5, file );
		return s[ 0 ] + "|" + s[ 1 ] + "|" + s[ 2 ];
	};

	// Writing and reading back, for every branch of the recommended layout
	for ( const auto& lengths : { std::array { 10, 10, 10 }, { 32, 32, 32 }, { 40, 20, 32 }, { 10, 34, 25 }, { 60, 20, 14 }, { 32, 31, 31 }, { 31, 40, 23 }, { 1, 1, 92 } } )
	{
		const auto	stored = psidinfo::strings_t { std::string ( size_t ( lengths[ 0 ] ), 'T' ), std::string ( size_t ( lengths[ 1 ] ), 'A' ), std::string ( size_t ( lengths[ 2 ] ), 'R' ) };
		const auto	area = psidinfo::writeV5 ( stored );

		check ( area && psidinfo::read ( 5, *area ) == stored, "string round trip " + std::to_string ( lengths[ 0 ] ) + "/" + std::to_string ( lengths[ 1 ] ) + "/" + std::to_string ( lengths[ 2 ] ) );
	}
	check ( ! psidinfo::writeV5 ( { std::string ( 50, 'T' ), std::string ( 30, 'A' ), std::string ( 15, 'R' ) } ), "strings that don't fit" );

	const auto	longTitle = std::string ( 50, 'T' );

	check ( strings ( pad ( longTitle, 52 ) + pad ( "Author", 7 ) + "2026" ) == longTitle + "|Author|2026", "variable strings" );
	check ( strings ( "TitleThatIsExactly32OfCharacters" + pad ( "Author", 32 ) + pad ( "Released", 32 ) ) == "TitleThatIsExactly32OfCharacters|Author|Released", "fallback to fixed-width strings" );
	check ( strings ( pad ( "", 32 ) + pad ( "Author", 32 ) + pad ( "Released", 32 ) ) == "|Author|Released", "empty title" );

	// Two songs, four bytes of C64 data at $1000
	auto dataLength = [ &pad ] ( const uint8_t flagsHigh, const std::vector<uint8_t>& trailer )
	{
		const auto	header = std::string ( "PSID\0\5\0\x7C\0\0\x10\0\x10\3\0\2\0\1\0\0\0\0", 22 )
							+ pad ( "Title", 32 ) + pad ( "Author", 32 ) + pad ( "Released", 32 );

		std::vector<uint8_t>	file ( header.begin (), header.end () );
		file.insert ( file.end (), { flagsHigh, 0, 0, 0, 0, 0 } );
		file.insert ( file.end (), { 0x00, 0x10, 0x60, 0xEA, 0xEA, 0x60 } );
		file.insert ( file.end (), trailer.begin (), trailer.end () );

		SidTune	tune ( file.data (), uint32_t ( file.size () ) );
		return tune.getStatus () ? int ( tune.getInfo ()->c64dataLen () ) : -1;
	};

	constexpr auto	songLengths = uint8_t ( libsidplayfp::PSID_SONGLENGTHS >> 8 );

	check ( dataLength ( 0, {} ) == 4, "plain file" );
	check ( dataLength ( songLengths, { 0x02, 0x44, 0x05, 0x54, 0x01, 0x16, 0x08, 0x10 } ) == 4, "song lengths kept out of the C64 data" );
	check ( dataLength ( songLengths, {} ) == -1, "missing song lengths" );
}
//-----------------------------------------------------------------------------

struct TuneRef
{
	std::string	path;
	bool		collection;
};

struct TuneResult
{
	std::string	text;
	bool		ok = false;
};

using Roms = std::array<std::vector<char>, 3>;

static TuneResult playTune ( const std::shared_ptr<libsidplayEZ::SharedPlayerConfig> config, const Roms& roms, const TuneRef ref )
{
	constexpr auto	sampleRate = 44100;
	constexpr auto	chunk = 735;
	constexpr auto	numChunks = 20 * sampleRate / chunk;

	const auto	path = ref.path.c_str ();

	SidTune	tune;
	if ( ref.collection )
		tune.load ( hvscsource::loadBytes, path, true );
	else
		tune.load ( path );

	const auto	info = tune.getInfo ();
	if ( ! tune.getStatus () || ! info )
		return { ref.path + ": " + tune.statusString () };

	auto	player = std::make_unique<libsidplayEZ::Player> ();
	player->setSharedConfig ( config );
	player->setRoms ( roms[ 0 ].data (), roms[ 1 ].data (), roms[ 2 ].data () );
	player->setSamplerate ( sampleRate );

	const auto	loaded = ref.collection ? player->loadSidFile ( hvscsource::loadBytes, path ) : player->loadSidFile ( path );
	if ( ! loaded || ! player->setTuneNumber ( 0, true ) )
		return { ref.path + ": the player can't start it" };

	const auto	numChips = player->getNumChips ();

	std::vector<float>	left ( chunk ), right ( chunk );
	std::vector<bool>	active ( static_cast<size_t> ( numChips ) );
	std::array<double, 2>	energy = {};

	for ( auto i = 0; i < numChunks; ++i )
	{
		if ( player->runEmulation ( left, right, {} ) != uint32_t ( chunk ) )
			return { ref.path + ": stopped playing" };

		for ( const auto s : left )		energy[ 0 ] += s * s;
		for ( const auto s : right )	energy[ 1 ] += s * s;

		for ( auto chip = 0; chip < numChips; ++chip )
		{
			// The last three hold the envelope levels
			std::array<uint8_t, 32>	regs = {};
			if ( player->getSidStatus ( chip, regs.data () ) && ( regs[ 0x1D ] || regs[ 0x1E ] || regs[ 0x1F ] ) )
				active[ size_t ( chip ) ] = true;
		}
	}

	auto toDb = [] ( const double e ) { return 10.0 * std::log10 ( e / ( numChunks * chunk ) + 1e-12 ); };

	std::vector<SidTuneInfo::channel_t>	channels;
	if ( info->hasSidChannels () )
		for ( auto i = 0; i < info->sidChips (); ++i )
			channels.push_back ( info->sidChannel ( unsigned ( i ) ) );

	const auto	name = juce::String ( ref.path ).replaceCharacter ( '\\', '/' ).fromLastOccurrenceOf ( "/", false, false ).upToLastOccurrenceOf ( ".", false, false );
	const auto	tag = name.fromLastOccurrenceOf ( "_", false, false );
	const auto	expectedChips = tag.endsWith ( "SID" ) ? std::max ( 1, tag.getIntValue () ) : 1;
	const auto	isSilent = std::max ( toDb ( energy[ 0 ] ), toDb ( energy[ 1 ] ) ) < -80.0;
	const auto&	strings = player->getFileInfo ();

	std::array<char, 256>	text;
	std::snprintf ( text.data (), text.size (), "%-33s %-2s %2d chips, %2d active  L %6.1f dB  R %6.1f dB  %-19s | ", name.toRawUTF8 (), info->usesOpl () ? "FM" : "", numChips,
					int ( std::count ( active.begin (), active.end (), true ) ), toDb ( energy[ 0 ] ), toDb ( energy[ 1 ] ), channelText ( channels ).c_str () );

	return { text.data () + strings.title + " / " + strings.author + " / " + strings.released, numChips == expectedChips && ! isSilent };
}
//-----------------------------------------------------------------------------

int main ( int argc, char* argv[] )
{
	if ( argc < 2 || ! hvscsource::setRoot ( juce::File ( argv[ 1 ] ) ) || ! hvscsource::isZipMode () )
	{
		std::printf ( "Usage: psidv5_test <HVSC.zip> [more .sid files]\n" );
		return 1;
	}

	testPanningTables ();
	testAddresses ();
	testFiles ();

	const auto	data = testcommon::fs::path ( SIDPLAY_TEST_ROOT ) / "Data";

	auto	config = std::make_shared<libsidplayEZ::SharedPlayerConfig> ();
	config->loadSidIDConfig ( ( data / "sidid.cfg" ).string ().c_str () );
	config->loadChipProfiles ( testcommon::slurp ( data / "Databases" / "chip-profiles.csv" ) );
	config->loadAudioProfiles ( testcommon::slurp ( data / "Databases" / "audio-profiles.csv" ) );
	config->loadTuneOverrides ( testcommon::slurp ( data / "Databases" / "tune-overrides.csv" ) );

	const Roms	roms = { testcommon::slurpBytes ( data / "Roms" / "kernal.bin" ), testcommon::slurpBytes ( data / "Roms" / "basic.bin" ), testcommon::slurpBytes ( data / "Roms" / "chargen.bin" ) };

	std::vector<TuneRef>	tunes;

	// The names give v5 tunes away, which saves unpacking the whole collection
	for ( const auto& file : hvscsource::archive ()->listFiles ( hvscsource::archivePrefix (), true, "*.sid" ) )
	{
		if ( ! file.endsWith ( "_FM.sid" ) && ! file.endsWith ( "SID.sid" ) )
			continue;

		const auto	path = "/" + ( file.startsWith ( hvscsource::archivePrefix () ) ? file.substring ( hvscsource::archivePrefix ().length () ) : file );
		const auto	header = hvscsource::loadData ( path );
		if ( header.getSize () > 6 && header[ 5 ] == 5 )
		{
			tunes.push_back ( { path.toStdString (), true } );

			// Not every file follows the recommended layout, but the strings have to survive it
			const auto	stored = std::span ( static_cast<const uint8_t*> ( header.getData () ) + libsidplayfp::psid_infoOffset, psidinfo::areaSize );
			const auto	strings = psidinfo::read ( 5, stored );
			const auto	area = psidinfo::writeV5 ( strings );
			check ( area && psidinfo::read ( 5, *area ) == strings, "strings of " + path.toStdString () );
		}
	}

	std::printf ( "%d v5 tunes in the collection\n", int ( tunes.size () ) );
	check ( ! tunes.empty (), "no v5 tunes found" );

	for ( auto i = 2; i < argc; ++i )
		tunes.push_back ( { argv[ i ], false } );

	std::vector<std::future<TuneResult>>	results;
	for ( const auto& tune : tunes )
		results.push_back ( std::async ( std::launch::async, playTune, config, std::cref ( roms ), tune ) );

	for ( auto& r : results )
	{
		const auto	result = r.get ();
		std::printf ( "%s %s\n", result.ok ? "ok  " : "FAIL", result.text.c_str () );
		failures += ! result.ok;
	}

	std::printf ( "%d failure(s)\n", failures );
	return failures ? 1 : 0;
}
//-----------------------------------------------------------------------------
