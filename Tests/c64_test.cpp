// Boots a C64 with its real ROMs and uses it like a person would: types on its keyboard, moves the
// joysticks, reads the screen. Also covers the socket for the video chip.
//
// Usage: c64_test

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <functional>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

#include "libUltra64/src/c64/Machine.h"
#include "libUltra64/src/c64/vic/Vic.h"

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

class Computer final
{
public:
	explicit Computer ( const c64::Machine::Model model )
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
		machine.reset ();
		machine.resetCpu ();

		wait ( 150 );
	}

	c64::Machine	machine;
	c64::Vic		vic;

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

static void testBoot ()
{
	Computer	pal ( c64::Machine::Model::palB );

	check ( pal.getLine ( 1 ) == "    **** COMMODORE 64 BASIC V2 ****", "boots with the start screen" );
	check ( pal.showsLine ( " 64K RAM SYSTEM  38911 BASIC BYTES FREE" ), "finds all of its memory" );
	check ( pal.showsLine ( "READY." ), "is ready" );
	check ( pal.readRam ( 0x02A6 ) == 1, "knows that it's a PAL one" );

	Computer	ntsc ( c64::Machine::Model::ntscM );

	check ( ntsc.showsLine ( "READY." ) && ntsc.readRam ( 0x02A6 ) == 0, "NTSC boots and knows it, too" );
}
//-----------------------------------------------------------------------------

static void testKeyboard ()
{
	using enum c64::Key;

	Computer	computer ( c64::Machine::Model::palB );

	for ( const auto key : { p, r, i, n, t, digit6, asterisk, digit7, returnKey } )
		computer.press ( key );

	check ( computer.showsLine ( "PRINT6*7" ), "types a line" );
	check ( computer.showsLine ( " 42" ), "and Basic does what it says" );

	computer.press ( slash, true );
	computer.press ( digit2, true );
	for ( const auto key : { h, e, l, l, o } )
		computer.press ( key );
	computer.press ( digit2, true );
	computer.press ( returnKey );

	check ( computer.showsLine ( "?\"HELLO\"" ) && computer.showsLine ( "HELLO" ), "shift gives the other characters" );

	computer.machine.setKey ( runStop, true );
	computer.machine.pressRestore ();
	computer.wait ( 10 );
	computer.machine.setKey ( runStop, false );

	check ( computer.getLine ( 1 ) == "READY." && ! computer.showsLine ( "HELLO" ), "run/stop and restore clear the screen" );
}
//-----------------------------------------------------------------------------

static void testPorts ()
{
	using enum c64::Key;
	using c64::Controls;

	Computer	computer ( c64::Machine::Model::palB );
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
			const auto	key = c64::Key ( line << 4 | bit );

			machine.setKey ( key, true );
			for ( auto other = 0; other < 8; ++other )
				areAllRight &= readColumn ( other ) == ( other == line ? uint8_t ( ~( 1 << bit ) ) : 0xFF );
			machine.setKey ( key, false );
		}

	check ( areAllRight, "each of the 64 keys is on its own lines" );

	// Three corners of a rectangle make the fourth one show up
	for ( const auto key : { a, s, f } )
		machine.setKey ( key, true );
	const auto	ghost = readColumn ( 2 );
	for ( const auto key : { a, s, f } )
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
	void setMemoryBank ( const uint16_t address ) noexcept override			{	memoryBank = address;	}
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

int main ()
{
	testBoot ();
	testKeyboard ();
	testPorts ();
	testVideoSocket ();

	std::printf ( "%d failure(s)\n", failures );
	return failures ? 1 : 0;
}
//-----------------------------------------------------------------------------
