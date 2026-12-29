#pragma once

#include "ultra-shared/Resources/Strings.h"
#include "ultra-shared/UI/GUI_LookAndFeel.h"
#include "ultra-shared/UI/UI_Helpers.h"

#include "UI/ui-colors.h"

#include "GUI_STIL_Item.h"
#include "GUI_STIL_Portrait.h"
#include "GUI_STIL_TextArea.h"

//----------------------------------------------------------------------------------

// Shared shell of all STIL text boxes: paints the background box and hosts
// the text area and an optional author strip (portrait + name), all
// positioned by the layout json
class GUI_STIL_TextBox : public GUI_STIL_Item
{
public:
	void layout ( const int width ) final
	{
		// The themed spacings enter the layout as constants, rounded to the
		// integer grid gin works on
		const auto	pad = UI::paddingDef ( paddingRole () );

		layoutSupport.setConstant ( "padTop", juce::roundToInt ( pad.top ) );
		layoutSupport.setConstant ( "padRight", juce::roundToInt ( pad.right ) );
		layoutSupport.setConstant ( "padBottom", juce::roundToInt ( pad.bottom ) );
		layoutSupport.setConstant ( "padLeft", juce::roundToInt ( pad.left ) );

		const auto	authorPad = UI::paddingDef ( UI::paddings::stil_author );

		layoutSupport.setConstant ( "authorPadTop", juce::roundToInt ( authorPad.top ) );
		layoutSupport.setConstant ( "authorPadRight", juce::roundToInt ( authorPad.right ) );
		layoutSupport.setConstant ( "authorPadBottom", juce::roundToInt ( authorPad.bottom ) );
		layoutSupport.setConstant ( "authorPadLeft", juce::roundToInt ( authorPad.left ) );
		layoutSupport.setConstant ( "authorHeight", juce::roundToInt ( UI::paddingDef ( UI::paddings::stil_author_height ).top ) );

		layoutSupport.setConstant ( "itemWidth", width );
		layoutSupport.setConstant ( "hasAuthor", portrait ? 1 : 0 );
		layoutSupport.setConstant ( "hasSubtitle", authorSubtitle && authorSubtitle->getText ().isNotEmpty () ? 1 : 0 );

		// The first pass only resolves the text area width, the second pass
		// applies the measured text height
		layoutSupport.setConstant ( "textHeight", 0 );
		runLayout ();

		layoutSupport.setConstant ( "textHeight", layoutText ( textArea.getWidth () ) );
		runLayout ();

		// Re-resolved here so theme switches land (they re-flow the view)
		if ( authorName )
			authorName->setColour ( juce::Label::textColourId, findColour ( UI::colors::text ) );

		if ( authorSubtitle )
			authorSubtitle->setColour ( juce::Label::textColourId, subtitleColor () );

		textLaidOut ();
	}

	int gapBelow () const override	{	return juce::roundToInt ( UI::paddingDef ( UI::paddings::stil_box_gap ).top );	}

	void paint ( juce::Graphics& g ) override
	{
		const auto	b = getLocalBounds ().toFloat ();

		g.setColour ( findColour ( fillColorId ) );
		GUI_LookAndFeel::drawOutlinedRect ( g, b, UI::corner ( UI::corners::stil_box, b ), UI::lineWidth ( UI::lines::outline ), UI::getShade ( 1.0f ).withAlpha ( UI::paddingDef ( UI::paddings::outline_alpha ).top ) );

		// The link hover highlight paints here so its expansion isn't clipped
		// at the text area's bounds; the text itself still lands on top
		if ( auto hover = textArea.hoverHighlight (); ! hover.isEmpty () )
		{
			hover.applyTransform ( juce::AffineTransform::translation ( float ( textArea.getX () ), float ( textArea.getY () ) ) );

			g.setColour ( findColour ( UI::colors::stilLink ).withMultipliedBrightness ( 0.3f ) );
			g.fillPath ( hover );
		}
	}

	// Our own remark, the last paragraph of the box
	void setNote ( const juce::String& text )	{	note = text;	}

	// The box's content color, shared by every box so text and icons stay
	// visually consistent
	[[ nodiscard ]] juce::Colour textColor () const
	{
		return findColour ( boxColorId );
	}

protected:
	GUI_STIL_TextBox ( const int _boxColorId, const int _fillColorId, juce::String text, const UI::fonts::Role _textFont )
		: rawText ( std::move ( text ) )
		, boxColorId ( _boxColorId )
		, fillColorId ( _fillColorId )
		, textFont ( _textFont )
	{
		addAndMakeVisible ( textArea );
	}

	// Creates the text block for the given width and returns its height
	virtual int layoutText ( const int width )
	{
		return showText ( rawText, width, {} );
	}

	// Shows the text with the note below it and returns the height
	int showText ( juce::String text, const int width, std::vector<GUI_STIL_TextArea::Aside> asides )
	{
		if ( note.isNotEmpty () )
		{
			const juce::SharedResourcePointer<Strings>	strings;

			if ( text.isNotEmpty () )
				text += "\n\n";

			const auto	prefix = strings->get ( "stil/note" );
			const auto	start = text.length ();

			text += prefix + " " + note;

			constexpr auto	prefixExtraWeight = 170;

			asides.push_back ( { { start, start + prefix.length () }, prefixExtraWeight } );
			asides.push_back ( { { start + prefix.length (), text.length () } } );
		}

		textArea.setTextBlock ( text, width, textFont, textColor (), subtitleColor (), std::move ( asides ) );

		return textArea.textHeight ();
	}

	[[ nodiscard ]] virtual juce::Colour subtitleColor () const	{	return textColor ().withMultipliedAlpha ( 0.7f );	}

	// Rows and text lines carry different amounts of air of their own
	[[ nodiscard ]] virtual UI::paddings::Role paddingRole () const	{	return UI::paddings::stil_box;	}

	// Called after the final layout pass, for content the layout file doesn't
	// place itself
	virtual void textLaidOut ()	{}

	// A top-level constant of the layout files, valid once layout () ran
	[[ nodiscard ]] int layoutConstant ( const juce::String& name, const int defaultValue ) const
	{
		return int ( layoutSupport.getConstant ( name, defaultValue ) );
	}

	void setAuthor ( const juce::String& name, juce::Image image )
	{
		authorImage = image;

		portrait = std::make_unique<GUI_STIL_Portrait> ();
		portrait->getImage = [ this ] { return authorImage; };
		portrait->getTint = [ this ] { return textColor (); };

		authorName = std::make_unique<juce::Label> ( "author", name );
		authorName->setBorderSize ( {} );
		authorName->setInterceptsMouseClicks ( false, false );
		UI::setFontRole ( *authorName, UI::fonts::stil_author );

		addAndMakeVisible ( *portrait );
		addAndMakeVisible ( *authorName );
	}

	// A second, smaller line below the author's name, empty removes it
	void setAuthorSubtitle ( const juce::String& text )
	{
		if ( ! authorName )
			return;

		if ( ! authorSubtitle )
		{
			authorSubtitle = std::make_unique<juce::Label> ( "authorSubtitle" );
			authorSubtitle->setBorderSize ( {} );
			authorSubtitle->setInterceptsMouseClicks ( false, false );
			authorSubtitle->setMinimumHorizontalScale ( 1.0f );
			UI::setFontRole ( *authorSubtitle, UI::fonts::stil_author_subtitle );

			addAndMakeVisible ( *authorSubtitle );
		}

		authorSubtitle->setText ( text, juce::dontSendNotification );
	}

	juce::String		rawText;

	GUI_STIL_TextArea	textArea;

private:
	juce::String	note;

	void runLayout ()
	{
		UI::setLayout ( layoutSupport, {	"UI/layouts/constants.json",
											"UI/layouts/components/stil-box.json" } );
	}

	int				boxColorId;
	int				fillColorId;
	UI::fonts::Role	textFont;
	juce::Image		authorImage;

	std::unique_ptr<GUI_STIL_Portrait>	portrait;
	std::unique_ptr<juce::Label>		authorName;
	std::unique_ptr<juce::Label>		authorSubtitle;

	gin::LayoutSupport	layoutSupport { *this };

	JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR ( GUI_STIL_TextBox )
};
//----------------------------------------------------------------------------------
