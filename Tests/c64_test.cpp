// Boots a C64 with its real ROMs and uses it like a person would: types on its keyboard, moves the
// joysticks, reads the screen. Also covers the socket for the video chip, cartridges and the files of disks.
//
// Usage: c64_test

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <functional>
#include <iterator>
#include <memory>
#include <random>
#include <string>
#include <utility>
#include <vector>

#include "libUltra64/src/c64/cartridge/Cartridge.h"
#include "libUltra64/src/c64/cartridge/CartridgeFile.h"
#include "libUltra64/src/c64/Machine.h"
#include "libUltra64/src/c64/vic/FastVic.h"
#include "libUltra64/src/c64/vic/Vic.h"
#include "libUltra64/src/drive/GcrDisk.h"
#include "libUltra64/src/drive/MfmDisk.h"

namespace c64 = libUltra64::c64;

static int	failures = 0;

static void check ( const bool ok, const std::string& what )
{
	std::printf ( "%s %s\n", ok ? "ok  " : "FAIL", what.c_str () );
	failures += ! ok;
}
//-----------------------------------------------------------------------------

static std::vector<uint8_t> loadRom ( const char* const name )
{
	std::ifstream	file ( std::string ( C64_TEST_ROOT ) + "/Data/Roms/" + name, std::ios::binary );

	return { std::istreambuf_iterator<char> ( file ), {} };
}
//-----------------------------------------------------------------------------

// The chips expect the CPU in the second half of a cycle, so that's when a test has to talk to them
static void atCpuTime ( c64::Machine& machine, std::function<void ()> action )
{
	struct Access final : libUltra64::Event
	{
		std::function<void ()>	run;

		void event () noexcept override	{	run ();	}
	};

	Access	access;
	access.run = std::move ( action );

	machine.getScheduler ().schedule ( access, 1, libUltra64::EVENT_CLOCK_PHI2 );
	machine.run ( 3 );
}
//-----------------------------------------------------------------------------

template <typename Video>
class Computer final
{
public:
	explicit Computer ( const c64::Machine::Model model, const c64::CartridgeFile* const file = nullptr )
		: vic ( machine, machine.getScheduler () )
	{
		const auto	kernal = loadRom ( "kernal.bin" );
		const auto	basic = loadRom ( "basic.bin" );
		const auto	characters = loadRom ( "chargen.bin" );

		auto&	memory = machine.getMemory ();
		memory.setKernal ( kernal.data () );
		memory.setBasic ( basic.data () );
		memory.setCharacters ( characters.data () );

		machine.setVideoChip ( vic );
		machine.setModel ( model );

		if ( file )
		{
			cartridge = c64::Cartridge::create ( *file, machine );
			machine.setCartridge ( cartridge.get () );
		}

		machine.reset ();
		machine.resetCpu ();

		wait ( 150 );
	}

	c64::Machine	machine;
	Video			vic;

	std::unique_ptr<c64::Cartridge>	cartridge;

	void wait ( const int frames )	{	machine.run ( unsigned ( frames ) * 20'000 );	}

	void press ( const c64::Key key, const bool withShift = false )
	{
		machine.setKey ( c64::Key::leftShift, withShift );
		machine.setKey ( key, true );
		wait ( 3 );
		machine.setKey ( key, false );
		machine.setKey ( c64::Key::leftShift, false );
		wait ( 3 );
	}

	[[ nodiscard ]] uint8_t readRam ( const uint16_t address )	{	return machine.getMemory ().readRam ( address );	}

	[[ nodiscard ]] uint8_t read ( const uint16_t address )
	{
		uint8_t	value = 0;
		atCpuTime ( machine, [ & ] { value = machine.getMemory ().cpuRead ( address ); } );

		return value;
	}

	void write ( const uint16_t address, const uint8_t value )
	{
		atCpuTime ( machine, [ & ] { machine.getMemory ().cpuWrite ( address, value ); } );
	}

	// Without the spaces at the end
	[[ nodiscard ]] std::string getLine ( const int line )
	{
		std::string	text;

		for ( auto x = 0; x < 40; ++x )
		{
			const auto	code = readRam ( uint16_t ( 0x0400 + line * 40 + x ) ) & 0x7F;
			text += code == 0 ? '@' : code < 27 ? char ( 'A' + code - 1 ) : code >= 32 && code < 64 ? char ( code ) : '?';
		}

		text.erase ( text.find_last_not_of ( ' ' ) + 1 );

		return text;
	}

	[[ nodiscard ]] bool showsLine ( const std::string& text )
	{
		for ( auto line = 0; line < 25; ++line )
			if ( getLine ( line ) == text )
				return true;

		return false;
	}
};
//-----------------------------------------------------------------------------

template <typename Video>
static void testBoot ()
{
	Computer<Video>	pal ( c64::Machine::Model::palB );

	check ( pal.getLine ( 1 ) == "    **** COMMODORE 64 BASIC V2 ****", "boots with the start screen" );
	check ( pal.showsLine ( " 64K RAM SYSTEM  38911 BASIC BYTES FREE" ), "finds all of its memory" );
	check ( pal.showsLine ( "READY." ), "is ready" );
	check ( pal.readRam ( 0x02A6 ) == 1, "knows that it's a PAL one" );

	Computer<Video>	ntsc ( c64::Machine::Model::ntscM );

	check ( ntsc.showsLine ( "READY." ) && ntsc.readRam ( 0x02A6 ) == 0, "NTSC boots and knows it, too" );
}
//-----------------------------------------------------------------------------

static void testPicture ()
{
	constexpr auto	blue = 6;
	constexpr auto	lightBlue = 14;

	Computer<c64::Vic>	computer ( c64::Machine::Model::palB );

	const auto&	vic = computer.vic;
	const auto	area = vic.getVisibleArea ();

	size_t	counts[ 16 ] = {};

	for ( auto y = area.y; y < area.y + area.height; ++y )
		for ( auto x = area.x; x < area.x + area.width; ++x )
			++counts[ vic.getPicture ()[ y * vic.getPictureWidth () + x ] ];

	const auto	pixels = size_t ( area.width ) * area.height;
	const auto	inside = size_t ( 320 * 200 );

	check ( counts[ blue ] + counts[ lightBlue ] == pixels, "the start screen has two colors" );
	check ( counts[ lightBlue ] > pixels - inside && counts[ blue ] > inside * 9 / 10, "a light blue border, and a blue screen with some text" );
}
//-----------------------------------------------------------------------------

// The VIC sleeps and draws many cycles at once. It has to be the same picture as when it's woken up in every single one
static void testCatchingUp ()
{
	struct WakeUp final : libUltra64::Event
	{
		Computer<c64::Vic>&	computer;

		explicit WakeUp ( Computer<c64::Vic>& _computer ) : computer ( _computer )	{}

		void event () noexcept override
		{
			computer.vic.catchUp ();
			computer.machine.getScheduler ().schedule ( *this, 1 );
		}
	};

	using Model = c64::Machine::Model;

	for ( const auto model : { Model::palB, Model::ntscM } )
	{
		Computer<c64::Vic>	sleepy ( model );
		Computer<c64::Vic>	awake ( model );

		WakeUp	wakeUp ( awake );
		awake.machine.getScheduler ().schedule ( wakeUp, 0, libUltra64::EVENT_CLOCK_PHI2 );

		std::mt19937	random ( 64 );

		const auto	size = size_t ( sleepy.vic.getPictureWidth () ) * sleepy.vic.getPictureHeight ();

		auto	isSame = true;
		auto	pictureNumber = 0u;

		for ( auto i = 0; i < 20'000; ++i )
		{
			const auto	pause = 1 + random () % 100;
			const auto	value = uint8_t ( random () );
			const auto	isRegister = random () % 2 == 0;

			// Everything but the interrupts, those would disturb Basic
			auto	address = uint16_t ( isRegister ? 0xD000 + random () % 0x2F : 0x0400 + random () % 0x3C00 );
			if ( address == 0xD019 || address == 0xD01A )
				address = 0xD021;

			for ( auto computer : { &sleepy, &awake } )
			{
				computer->machine.run ( unsigned ( pause ) );
				atCpuTime ( computer->machine, [ & ]	{	computer->machine.getMemory ().cpuWrite ( address, value );	} );
			}

			if ( const auto number = sleepy.vic.getPictureNumber (); number != pictureNumber )
			{
				pictureNumber = number;
				isSame &= awake.vic.getPictureNumber () == number && std::equal ( sleepy.vic.getPicture (), sleepy.vic.getPicture () + size, awake.vic.getPicture () );
			}
		}

		check ( isSame, "asleep or awake, all pictures are the same" );
	}
}
//-----------------------------------------------------------------------------

static void testKeyboard ()
{
	using Key = c64::Key;

	Computer<c64::FastVic>	computer ( c64::Machine::Model::palB );

	for ( const auto key : { Key::p, Key::r, Key::i, Key::n, Key::t, Key::digit6, Key::asterisk, Key::digit7, Key::returnKey } )
		computer.press ( key );

	check ( computer.showsLine ( "PRINT6*7" ), "types a line" );
	check ( computer.showsLine ( " 42" ), "and Basic does what it says" );

	computer.press ( Key::slash, true );
	computer.press ( Key::digit2, true );
	for ( const auto key : { Key::h, Key::e, Key::l, Key::l, Key::o } )
		computer.press ( key );
	computer.press ( Key::digit2, true );
	computer.press ( Key::returnKey );

	check ( computer.showsLine ( "?\"HELLO\"" ) && computer.showsLine ( "HELLO" ), "shift gives the other characters" );

	computer.machine.setKey ( Key::runStop, true );
	computer.machine.pressRestore ();
	computer.wait ( 10 );
	computer.machine.setKey ( Key::runStop, false );

	check ( computer.getLine ( 1 ) == "READY." && ! computer.showsLine ( "HELLO" ), "run/stop and restore clear the screen" );
}
//-----------------------------------------------------------------------------

static void testPorts ()
{
	using Key = c64::Key;
	using c64::Controls;

	Computer<c64::FastVic>	computer ( c64::Machine::Model::palB );
	auto&		machine = computer.machine;

	// All lines of port A are outputs, all of port B inputs. That's how the Kernal leaves them
	auto readPorts = [ &machine ] ( const uint8_t outputA )
	{
		Controls::Ports	ports = {};

		atCpuTime ( machine, [ & ]
		{
			auto&	memory = machine.getMemory ();

			memory.cpuWrite ( 0xDC00, outputA );
			ports.a = memory.cpuRead ( 0xDC00 );
			ports.b = memory.cpuRead ( 0xDC01 );
			memory.cpuWrite ( 0xDC00, 0x7F );
		} );

		return ports;
	};

	auto readColumn = [ &readPorts ] ( const int line )	{	return readPorts ( uint8_t ( ~( 1 << line ) ) ).b;	};

	auto	areAllRight = true;

	for ( auto line = 0; line < 8; ++line )
		for ( auto bit = 0; bit < 8; ++bit )
		{
			const auto	key = Key ( line << 4 | bit );

			machine.setKey ( key, true );
			for ( auto other = 0; other < 8; ++other )
				areAllRight &= readColumn ( other ) == ( other == line ? uint8_t ( ~( 1 << bit ) ) : 0xFF );
			machine.setKey ( key, false );
		}

	check ( areAllRight, "each of the 64 keys is on its own lines" );

	// Three corners of a rectangle make the fourth one show up
	for ( const auto key : { Key::a, Key::s, Key::f } )
		machine.setKey ( key, true );
	const auto	ghost = readColumn ( 2 );
	for ( const auto key : { Key::a, Key::s, Key::f } )
		machine.setKey ( key, false );

	check ( ghost == uint8_t ( ~( 1 << 2 | 1 << 5 ) ), "three keys can make a fourth one appear" );

	auto arePorts = [ &readPorts ] ( const uint8_t a, const uint8_t b )
	{
		const auto	ports = readPorts ( 0xFF );
		return ports.a == a && ports.b == b;
	};

	machine.setJoystick ( 2, Controls::up | Controls::fire );
	check ( arePorts ( 0xEE, 0xFF ), "joystick 2 is on port A" );

	machine.setJoystick ( 2, 0 );
	machine.setJoystick ( 1, Controls::left | Controls::down );
	check ( arePorts ( 0xFF, 0xF9 ), "joystick 1 is on port B" );

	// Its fire button is also the light pen
	computer.wait ( 2 );
	const auto	oldY = computer.read ( 0xD014 );
	machine.run ( 5'000 );
	machine.setJoystick ( 1, Controls::fire );
	machine.run ( 10 );
	check ( computer.read ( 0xD014 ) != oldY, "joystick 1's fire button triggers the light pen" );

	machine.setJoystick ( 1, 0 );
	check ( arePorts ( 0xFF, 0xFF ), "nothing pressed, nothing left" );
}
//-----------------------------------------------------------------------------

// A video chip that only writes down what the C64 tells it
class TestVideo final : public c64::VideoChip
{
public:
	Model		model = {};
	uint16_t	memoryBank = 0xFFFF;
	uint16_t	lastAddress = 0;
	uint8_t		lastValue = 0;

	void setModel ( const Model newModel ) noexcept override				{	model = newModel;		}
	void reset () noexcept override											{	memoryBank = 0;			}
	void setMemoryBank ( const uint16_t address, bool ) noexcept override	{	memoryBank = address;	}
	void memoryChanged () noexcept override									{}
	[[ nodiscard ]] uint8_t getLastReadByte () noexcept override			{	return 0;				}
	void catchUp () noexcept override										{}
	void beforeWrite ( uint16_t, uint8_t ) noexcept override				{}
	void triggerLightpen () noexcept override								{}
	void clearLightpen () noexcept override									{}

	void poke ( const uint16_t address, const uint8_t value ) noexcept override
	{
		lastAddress = address;
		lastValue = value;
	}

	[[ nodiscard ]] uint8_t peek ( const uint16_t address ) noexcept override	{	return uint8_t ( address * 3 );	}
};
//-----------------------------------------------------------------------------

static void testVideoSocket ()
{
	c64::Machine	machine;
	TestVideo		video;

	machine.setModel ( c64::Machine::Model::palN );
	machine.setVideoChip ( video );
	check ( video.model == c64::VideoChip::Model::mos6572, "a video chip gets the C64's model, plugged in later or not" );

	machine.setModel ( c64::Machine::Model::ntscM );
	check ( video.model == c64::VideoChip::Model::mos6567R8, "and a new one as well" );

	machine.reset ();

	atCpuTime ( machine, [ & ]
	{
		auto&	memory = machine.getMemory ();

		memory.cpuWrite ( 0xD3A1, 0x42 );
		check ( video.lastAddress == 0xD3A1 && video.lastValue == 0x42 && memory.cpuRead ( 0xD021 ) == 0x63, "it's at $D000-$D3FF" );

		// Both lines are outputs, 3 = the first 16k
		memory.cpuWrite ( 0xDD02, 0x3F );

		auto	areAllRight = true;
		for ( auto bank = 0; bank < 4; ++bank )
		{
			memory.cpuWrite ( 0xDD00, uint8_t ( 3 - bank ) );
			areAllRight &= video.memoryBank == bank << 14;
		}
		check ( areAllRight, "CIA 2 selects its memory" );

		// As inputs they're high
		memory.cpuWrite ( 0xDD02, 0x3C );
		check ( video.memoryBank == 0, "the first 16k without a selection" );
	} );
}
//-----------------------------------------------------------------------------

struct Rom final
{
	uint8_t					bank;
	uint8_t					page;		// of its address
	std::vector<uint8_t>	bytes;
};

[[ nodiscard ]] static std::vector<uint8_t> makeCartridge ( const uint8_t type, const std::vector<Rom>& roms )
{
	auto	file = std::vector<uint8_t> ( 0x40 );

	std::ranges::copy ( std::string ( "C64 CARTRIDGE   " ), file.begin () );
	file[ 0x13 ] = 0x40;
	file[ 0x14 ] = 1;
	file[ 0x17 ] = type;
	std::ranges::copy ( std::string ( "TEST" ), file.begin () + 0x20 );

	for ( const auto& rom : roms )
	{
		const auto	sizeHigh = uint8_t ( rom.bytes.size () >> 8 );
		const auto	packetHigh = uint8_t ( ( rom.bytes.size () + 0x10 ) >> 8 );

		file.insert ( file.end (), { 'C', 'H', 'I', 'P', 0, 0, packetHigh, 0x10, 0, 0, 0, rom.bank, rom.page, 0, sizeHigh, 0 } );
		file.insert ( file.end (), rom.bytes.begin (), rom.bytes.end () );
	}

	return file;
}
//-----------------------------------------------------------------------------

static void testCartridgeFiles ()
{
	auto getError = [] ( const std::vector<uint8_t>& content )
	{
		c64::CartridgeFile	file;
		return file.load ( content );
	};

	const auto	good = makeCartridge ( 0, { { 0, 0x80, std::vector<uint8_t> ( 0x2000, 0x55 ) } } );

	c64::CartridgeFile	file;
	check ( file.load ( good ).empty () && file.name == "TEST" && file.chips.size () == 1 && file.chips[ 0 ].address == 0x8000 && file.chips[ 0 ].bytes.size () == 0x2000, "reads a cartridge file" );

	auto	cutOff = good;
	cutOff.resize ( cutOff.size () - 1 );

	auto	tooLarge = good;
	tooLarge[ 0x40 + 0x0E ] = 0xFF;

	auto	farAway = good;
	farAway[ 0x10 ] = 0xFF;

	check ( ! getError ( {} ).empty () && ! getError ( std::vector<uint8_t> ( 100 ) ).empty (), "something else isn't a cartridge" );
	check ( ! getError ( cutOff ).empty () && ! getError ( tooLarge ).empty () && ! getError ( farAway ).empty (), "broken files are errors" );
	check ( ! getError ( makeCartridge ( 0, {} ) ).empty (), "and empty ones" );

	c64::Machine	machine;
	file.type = 0xFFFF;
	check ( c64::Cartridge::create ( file, machine ) == nullptr, "an unknown type is no cartridge" );
}
//-----------------------------------------------------------------------------

static void testCartridges ()
{
	using Machine = c64::Machine;

	auto load = [] ( const std::vector<uint8_t>& content )
	{
		c64::CartridgeFile	file;
		check ( file.load ( content ).empty (), "loads a cartridge of type " + std::to_string ( content[ 0x17 ] ) );
		return file;
	};

	// Every bank is full of its number
	auto makeBanks = [] ( const int numBanks, const uint8_t page, const size_t size )
	{
		std::vector<Rom>	roms;
		for ( auto i = 0; i < numBanks; ++i )
			roms.push_back ( { uint8_t ( i ), page, std::vector<uint8_t> ( size, uint8_t ( 0x10 + i ) ) } );

		return roms;
	};

	{
		const auto	file = load ( makeCartridge ( 0, makeBanks ( 1, 0x80, 0x2000 ) ) );

		Computer<c64::Vic>	computer ( Machine::Model::palB, &file );
		check ( computer.showsLine ( " 64K RAM SYSTEM  30719 BASIC BYTES FREE" ), "Basic has 8k less with a cartridge" );

		computer.write ( 0x9000, 0x42 );
		check ( computer.read ( 0x9000 ) == 0x10 && computer.readRam ( 0x9000 ) == 0x42, "writes go into the RAM behind it" );

		computer.write ( 1, 0x36 );
		check ( computer.read ( 0x9000 ) == 0x42, "without Basic the cartridge is gone as well" );
	}

	{
		constexpr auto	magicDesk = 19;
		constexpr auto	off = 0x80;

		const auto	file = load ( makeCartridge ( magicDesk, makeBanks ( 8, 0x80, 0x2000 ) ) );
		Computer<c64::Vic>	computer ( Machine::Model::palB, &file );

		auto	areAllRight = true;
		for ( auto bank = 0; bank < 8; ++bank )
		{
			computer.write ( 0xDE00, uint8_t ( bank ) );
			areAllRight &= computer.read ( 0x8000 ) == 0x10 + bank && computer.read ( 0x9FFF ) == 0x10 + bank;
		}

		check ( areAllRight, "selects its banks" );

		computer.write ( 0x8000, 0x42 );
		computer.write ( 0xDE00, off );
		check ( computer.read ( 0x8000 ) == 0x42, "and turns itself off" );
	}

	{
		constexpr auto	easyFlash = 32;
		constexpr auto	rom8k = 0x06;
		constexpr auto	ultimax = 0x05;

		// The reset vector points to an endless loop
		auto	roms = makeBanks ( 2, 0xE0, 0x2000 );
		for ( const auto [ place, value ] : { std::pair ( 0x1FFC, 0x00 ), { 0x1FFD, 0xE0 }, { 0, 0x4C }, { 1, 0x00 }, { 2, 0xE0 } } )
			roms[ 0 ].bytes[ size_t ( place ) ] = uint8_t ( value );

		const auto	lowRoms = makeBanks ( 2, 0x80, 0x2000 );
		roms.insert ( roms.end (), lowRoms.begin (), lowRoms.end () );

		const auto	file = load ( makeCartridge ( easyFlash, roms ) );

		Computer<c64::Vic>	computer ( Machine::Model::palB, &file );
		check ( ( computer.machine.getProgramCounter () & 0xFFFC ) == 0xE000, "starts in Ultimax mode" );

		computer.write ( 0xDF10, 0x99 );
		check ( computer.read ( 0xDF10 ) == 0x99, "has some RAM" );

		auto program = [ & ] ( const uint16_t address, const uint8_t value )
		{
			for ( const auto [ place, byte ] : { std::pair ( 0x8555, 0xAA ), { 0x82AA, 0x55 }, { 0x8555, 0xA0 } } )
				computer.write ( uint16_t ( place ), uint8_t ( byte ) );

			computer.write ( address, value );
		};

		computer.write ( 0xDE00, 1 );
		computer.write ( 0xDE02, ultimax );
		check ( ! computer.cartridge->hasNewData (), "there's nothing to save yet" );

		program ( 0x9234, 0x01 );
		check ( computer.read ( 0x9234 ) == ( 0x11 & 0x01 ) && computer.read ( 0x9235 ) == 0x11, "writes a byte to its flash" );
		check ( computer.cartridge->hasNewData (), "that's something to save" );

		const auto	saved = computer.cartridge->getSavedData ();
		check ( ! computer.cartridge->hasNewData (), "only once" );

		Computer<c64::Vic>	later ( Machine::Model::palB, &file );
		later.cartridge->setSavedData ( std::vector<uint8_t> ( 10 ) );
		later.cartridge->setSavedData ( saved );
		later.write ( 0xDE00, 1 );
		check ( later.read ( 0x9234 ) == 0x01, "and it's still there the next time" );

		later.write ( 0xDE02, rom8k );
		check ( later.read ( 0x9235 ) == 0x11, "also in 8k mode" );
	}
}
//-----------------------------------------------------------------------------

static void testDiskFiles ()
{
	using libUltra64::drive::Disk;
	using libUltra64::drive::GcrDisk;
	using libUltra64::drive::MfmDisk;

	std::mt19937	random ( 1541 );

	auto saveAll = [] ( auto& disk, const int numTracks )
	{
		for ( auto side = 0; side < 2; ++side )
			for ( auto i = 0; i < numTracks; ++i )
				disk.getTrack ( side, i ).hasChanged = true;

		const auto	content = disk.save ();
		return std::vector ( content.begin (), content.end () );
	};

	for ( const auto [ numTracks, numSectors ] : { std::pair ( 35, 683 ), { 40, 768 }, { 42, 802 }, { 70, 1366 } } )
	{
		auto	content = std::vector<uint8_t> ( size_t ( numSectors ) * 256 );
		std::ranges::generate ( content, [ & ]	{	return uint8_t ( random () );	} );

		GcrDisk	disk;
		check ( disk.load ( content ).empty () && ! disk.hasChanged (), "loads a disk with " + std::to_string ( numTracks ) + " tracks" );
		check ( disk.getKind () == ( numTracks == 70 ? Disk::Kind::doubleSided : Disk::Kind::singleSided ), "and knows its sides" );
		check ( saveAll ( disk, GcrDisk::numHalfTracks ) == content && ! disk.hasChanged (), "all sectors are the same after they were bits on a disk" );

		// The second sector has a wrong checksum, the third one no data at all. A program that writes the first one doesn't repair them
		constexpr uint8_t	good = 1;

		content.insert ( content.end (), size_t ( numSectors ), good );
		content[ size_t ( numSectors ) * 256 + 1 ] = 5;
		content[ size_t ( numSectors ) * 256 + 2 ] = 4;

		GcrDisk	damaged;
		check ( damaged.load ( content ).empty () && saveAll ( damaged, GcrDisk::numHalfTracks ) == content, "and damaged ones stay damaged" );
	}

	for ( const auto [ numTracks, size ] : { std::pair ( 80, 819'200 ), { 80, 822'400 }, { 83, 849'920 } } )
	{
		auto	content = std::vector<uint8_t> ( size_t ( size ) );
		std::ranges::generate ( content, [ & ]	{	return uint8_t ( random () );	} );

		MfmDisk	small;
		check ( small.load ( content ).empty () && saveAll ( small, MfmDisk::maxTracks ) == content, "a 3 1/2 inch one with " + std::to_string ( numTracks ) + " tracks stays the same" );

		// A sector with a wrong checksum doesn't get into the file
		auto&	track = small.getTrack ( 1, 5 );
		*( std::ranges::find ( track.bytes, uint16_t ( 0xFB ) ) + 1 ) ^= 0x01;
		check ( saveAll ( small, MfmDisk::maxTracks ) == content, "a damaged sector stays out of the file" );
	}

	check ( Disk::load ( std::vector<uint8_t> ( 819'200 ) ).disk->getKind () == Disk::Kind::threeInch, "every file finds its kind of disk" );
	check ( ! Disk::load ( std::vector<uint8_t> ( 1'000 ) ).disk && ! Disk::load ( {} ).error.empty (), "other sizes aren't disks" );

	GcrDisk	disk;

	// Two tracks, the second one isn't formatted
	auto	bits = std::vector<uint8_t> ( { 'G', 'C', 'R', '-', '1', '5', '4', '1', 0, 2, 0xF8, 0x1E, 28, 0, 0, 0, 0, 0, 0, 0, 3, 0, 0, 0, 3, 0, 0, 0 } );
	bits.insert ( bits.end (), { 4, 0, 0xFF, 0xFF, 0x52, 0x40 } );

	check ( disk.load ( bits ).empty () && disk.getTrack ( 0, 0 ).bytes == std::vector<uint8_t> ( { 0xFF, 0xFF, 0x52, 0x40 } ), "loads a disk with bits" );

	disk.getTrack ( 0, 0 ).bytes[ 3 ] = 0x41;
	disk.getTrack ( 0, 0 ).hasChanged = true;

	auto	changed = bits;
	changed.back () = 0x41;

	const auto	saved = disk.save ();
	check ( std::ranges::equal ( saved, changed ), "and saves only what has changed" );

	disk.getTrack ( 0, 1 ).hasChanged = true;
	const auto	second = disk.getTrack ( 0, 1 ).bytes;
	const auto	longer = disk.save ();

	GcrDisk	again;
	check ( again.load ( longer ).empty () && again.getTrack ( 0, 1 ).bytes == second, "a new track finds its place" );

	for ( const auto size : { 9, 12, 20, 29, 33 } )
		check ( ! disk.load ( std::span ( bits ).first ( size_t ( size ) ) ).empty (), "a file that ends too early is an error" );
}
//-----------------------------------------------------------------------------

int main ()
{
	testBoot<c64::FastVic> ();
	testBoot<c64::Vic> ();
	testPicture ();
	testCatchingUp ();
	testKeyboard ();
	testPorts ();
	testVideoSocket ();
	testCartridgeFiles ();
	testCartridges ();
	testDiskFiles ();

	std::printf ( "%d failure(s)\n", failures );
	return failures ? 1 : 0;
}
//-----------------------------------------------------------------------------
