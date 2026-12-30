#include <JuceHeader.h>

#include "GUI_Info.h"

#include "libUltra64/src/player/tune/Info.h"

#include "Helpers/Messages.h"

static constexpr auto	likeGap = 4;

//-----------------------------------------------------------------------------

GUI_Info::GUI_Info ()
{
	setName ( "info" );

	title.setName ( "title" );
	author.setName ( "author" );
	released.setName ( "released" );

	thumbnail.setTitle ( juce::SharedResourcePointer<Strings> ()->get ( "footer/thumbnail_tip" ) );
	thumbnail.onClick = []
	{
		msg::ShowPage { "crt" }.send ();
	};

	addAndMakeVisible ( thumbnail );

	addAndMakeVisible ( title );
	addAndMakeVisible ( author );
	addAndMakeVisible ( released );

	like.useOrgSize = false;
	like.margin = 3.0f;
	like.tooltips = { "footer/like", "footer/unlike" };
	like.onClick = [ this ]
	{
		setLiked ( like.getStage () != 0 );
		msg::LikePlaying {}.send ();
	};
	setLiked ( false );

	// Shows up with the first tune
	addChildComponent ( like );
}
//-----------------------------------------------------------------------------

void GUI_Info::lookAndFeelChanged ()
{
	placeLike ();
}
//-----------------------------------------------------------------------------

void GUI_Info::setStrings ( const libUltra64::player::tune::Info& src )
{
	title.setText ( src.title );
	author.setText ( src.author );
	released.setText ( src.released );

	placeLike ();
	like.setVisible ( true );
}
//-----------------------------------------------------------------------------

void GUI_Info::setLiked ( const bool liked )
{
	like.setStage ( liked ? 1 : 0 );
	like.colId = liked ? UI::colors::tagLiked : UI::colors::text;
	like.alpha[ 0 ] = liked ? 1.0f : 0.5f;
}
//-----------------------------------------------------------------------------

void GUI_Info::placeLike ()
{
	// A title too long for the footer gives up its end to the heart
	const auto	textWidth = int ( std::ceil ( juce::GlyphArrangement::getStringWidth ( UI::font ( UI::fonts::footer_title ), title.getText () ) ) );
	const auto	maxWidth = std::max ( 0, getWidth () - title.getX () - likeGap - like.getWidth () );

	title.setSize ( std::min ( textWidth, maxWidth ), title.getHeight () );
	like.setTopLeftPosition ( title.getRight () + likeGap, like.getY () );
}
//-----------------------------------------------------------------------------
