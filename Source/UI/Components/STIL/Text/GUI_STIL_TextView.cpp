#include "GUI_STIL_TextView.h"

#include "ultra-shared/UI/UI_Helpers.h"

#include "Resources/STIL_Lookup.h"

#include "GUI_STIL_Bug.h"
#include "GUI_STIL_Comment.h"
#include "GUI_STIL_Group.h"
#include "GUI_STIL_MonoComment.h"
#include "GUI_STIL_Quote.h"
#include "GUI_STIL_Title.h"

//----------------------------------------------------------------------------------

GUI_STIL_TextView::GUI_STIL_TextView ()
{
	setName ( "stilTextView" );

	setScrollBarsShown ( true, false );
	setViewedComponent ( &content, false );
	content.setWantsKeyboardFocus ( false );
	getVerticalScrollBar ().setAutoHide ( false );

	setWantsKeyboardFocus ( true );
	getProperties ().set ( "focusMargin", "2" );
}
//----------------------------------------------------------------------------------

void GUI_STIL_TextView::setBlocks ( const juce::String& _filename, const GUI_STIL_blocks& blocks )
{
	filename = _filename;

	tuneGroups.getLock ().enter ();

	content.rootItem = nullptr;
	content.removeAllChildren ();
	tuneGroups.clear ();

	auto	root = new GUI_STIL_Group;
	tuneGroups.add ( root );

	auto	infoGroups = 0;
	auto	infoBlocks = 0;

	auto	group = new GUI_STIL_Group;
	for ( const auto& [ name, value, speaker ] : blocks )
	{
		if ( name == "COMMENT" )
		{
			group->addItem ( new GUI_STIL_Comment ( value ) );
			infoBlocks += infoGroups;
		}
		else if ( name == "QUOTE" )
		{
			if ( auto previous = dynamic_cast<GUI_STIL_Quote*> ( group->getLastItem () ); previous && previous->isBy ( speaker ) )
				previous->append ( value );
			else
				group->addItem ( new GUI_STIL_Quote ( value, speaker ) );

			infoBlocks += infoGroups;
		}
		else if ( name == "NOTE" )
		{
			// Goes into the box it comments on, on its own it gets a grey one
			auto	box = dynamic_cast<GUI_STIL_TextBox*> ( group->getLastItem () );
			if ( ! box || dynamic_cast<GUI_STIL_Title*> ( box ) || dynamic_cast<GUI_STIL_MonoComment*> ( box ) )
				box = static_cast<GUI_STIL_TextBox*> ( group->addItem ( new GUI_STIL_Comment ( {} ) ) );

			box->setNote ( value );
			infoBlocks += infoGroups;
		}
		else if ( name == "MONO" )
		{
			group->addItem ( new GUI_STIL_MonoComment ( value ) );
			infoBlocks += infoGroups;
		}
		else if ( name == "TUNE" )
		{
			tuneGroups.add ( group );
			group = new GUI_STIL_Group;
			infoGroups = 1;
		}
		else if ( ( name == "TITLE" || name == "ARTIST" ) && value.isNotEmpty () )
		{
			auto	lastItem = dynamic_cast<GUI_STIL_Title*> ( group->getLastItem () );
			if ( ! lastItem )
			{
				lastItem = static_cast<GUI_STIL_Title*> ( group->addItem ( new GUI_STIL_Title ) );
				infoBlocks += infoGroups;
			}

			lastItem->addEntry ( name, value );
		}
		else if ( name == "BUG" )
		{
			group->addItem ( new GUI_STIL_Bug ( value ) );
			infoBlocks += infoGroups;
		}
	}

	hasInfo = infoBlocks > 0;

	tuneGroups.add ( group );

	content.rootItem = tuneGroups[ 1 ];
	tuneGroups.getLock ().exit ();

	content.addAndMakeVisible ( content.rootItem );

	contentWidth = 0;
	resized ();
}
//-----------------------------------------------------------------------------

void GUI_STIL_TextView::setTunePlaying ( const int tune, const juce::String& title )
{
	if ( tune < 0 || tune > tuneGroups.size () )
		return;

	content.removeAllChildren ();
	content.rootItem = tuneGroups[ tune + 1 ];
	if ( content.rootItem )
		content.rootItem->setSubject ( title );

	content.addAndMakeVisible ( content.rootItem );

	contentWidth = 0;
	resized ();
}
//----------------------------------------------------------------------------------

void GUI_STIL_TextView::resized ()
{
	juce::Viewport::resized ();

	// The content only depends on the width; pure height changes (the sidebar
	// balances STIL vs visualizations in two layout passes) need no re-flow
	if ( const auto width = getWidth () - getScrollBarThickness (); width != contentWidth )
	{
		contentWidth = width;
		content.refresh ( width );
	}
}
//----------------------------------------------------------------------------------

// Fades the notes out towards an edge that hides more of them. Painting the
// window color on top is enough, nothing else lies behind the notes
void GUI_STIL_TextView::paintOverChildren ( juce::Graphics& g )
{
	const auto	hidden = content.getHeight () - getViewHeight ();
	if ( hidden <= 0 )
		return;

	const auto	view = juce::Rectangle<int> ( getViewWidth (), getViewHeight () ).toFloat ();
	const auto	fadeHeight = std::min ( UI::paddingDef ( UI::paddings::stil_fade ).top, view.getHeight () / 2.0f );
	if ( fadeHeight <= 0.0f )
		return;

	const auto	color = findColour ( UI::colors::window );

	// Grows with the hidden part, so it's gone when the end is reached
	auto fade = [ & ] ( const juce::Rectangle<float>& r, const float edgeY, const float innerY, const int hiddenPixels )
	{
		const auto	strength = std::min ( float ( hiddenPixels ) / fadeHeight, 1.0f );
		if ( strength <= 0.0f )
			return;

		g.setGradientFill ( juce::ColourGradient::vertical ( color.withMultipliedAlpha ( strength ), edgeY, color.withAlpha ( 0.0f ), innerY ) );
		g.fillRect ( r );
	};

	const auto	above = getViewPositionY ();
	const auto	top = view.withHeight ( fadeHeight );
	const auto	bottom = view.withTop ( view.getBottom () - fadeHeight );

	fade ( top, top.getY (), top.getBottom (), above );
	fade ( bottom, bottom.getBottom (), bottom.getY (), hidden - above );
}
//----------------------------------------------------------------------------------

void GUI_STIL_TextView::Content::refresh ( int width )
{
	constexpr auto	paddingRight = 0;

	width = std::max ( width, 200 );

	if ( rootItem )
	{
		rootItem->setTopLeftPosition ( 0, 0 );
		rootItem->layout ( width - paddingRight );

		setSize ( width, rootItem->getHeight () );
	}

	repaint ();
}
//----------------------------------------------------------------------------------
