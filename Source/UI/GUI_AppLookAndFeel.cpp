#include "GUI_AppLookAndFeel.h"

#include "ultra-shared/UI/Components/GUI_RoundedClip.h"

#include "UI/ui-colors.h"

//-------------------------------------------------------------------------------------------------

void GUI_AppLookAndFeel::drawLinearSlider ( juce::Graphics& g, int x, int y, int width, int height, float sliderPos, float minSliderPos, float maxSliderPos, const juce::Slider::SliderStyle style, juce::Slider& slider )
{
	const auto&	prop = slider.getProperties ();

	if ( slider.isBar () || style != juce::Slider::SliderStyle::LinearHorizontal || ! prop.contains ( "progress" ) )
	{
		GUI_LookAndFeel::drawLinearSlider ( g, x, y, width, height, sliderPos, minSliderPos, maxSliderPos, style, slider );
		return;
	}

	// The transport slider: the loaded part of the tune brightens the
	// background track, the value track carries the accent gradient
	const float	sliderProgress = prop.getWithDefault ( "progress", 0.0f );

	constexpr auto	trackHeight = 4.0f;

	juce::Point<float>	startPoint ( float ( x ), y + height * 0.5f );

	// Background track
	{
		juce::Point<float>	endPoint ( float ( width + x ), startPoint.y );

		juce::Path	backgroundTrack;

		backgroundTrack.startNewSubPath ( startPoint );
		backgroundTrack.lineTo ( endPoint );
		g.setColour ( UI::getShade ( sliderProgress < 1.0f ? 0.2f : 0.35f ) );
		g.strokePath ( backgroundTrack, { trackHeight, juce::PathStrokeType::curved, juce::PathStrokeType::rounded } );

		// Draw progress on top
		if ( sliderProgress < 1.0f )
		{
			juce::Point<float>	endProgressPoint ( sliderProgress * width + x, startPoint.y );

			backgroundTrack.clear ();

			backgroundTrack.startNewSubPath ( startPoint );
			backgroundTrack.lineTo ( endProgressPoint );

			g.setColour ( UI::getShade ( 0.35f ) );
			g.strokePath ( backgroundTrack, { trackHeight, juce::PathStrokeType::curved, juce::PathStrokeType::rounded } );
		}
	}

	juce::Point<float>	maxPoint { sliderPos, ( y + height ) * 0.5f };

	// Value track
	{
		juce::Path				valueTrack;
		juce::PathStrokeType	strokeType ( trackHeight, juce::PathStrokeType::curved, juce::PathStrokeType::rounded );

		valueTrack.startNewSubPath ( startPoint );
		valueTrack.lineTo ( maxPoint );

		strokeType.createStrokedPath ( valueTrack, valueTrack );

		const auto	progB = valueTrack.getBounds ();

		GUI_RoundedClip	cl ( g, progB, progB.getHeight () / 2.0f );

		g.drawImage ( progressSliderImage, progB, juce::RectanglePlacement::stretchToFit );
	}

	// Thumb
	if ( slider.isMouseOverOrDragging () )
	{
		const auto	thumbHeight = float ( getSliderThumbRadius ( slider ) );

		g.setColour ( findColour ( UI::colors::text ) );
		g.fillRoundedRectangle ( juce::Rectangle<float> ( 3.0f, thumbHeight ).withCentre ( maxPoint ), 1.5f );
	}
}
//-------------------------------------------------------------------------------------------------

void GUI_AppLookAndFeel::drawPlaybackAnimation ( juce::Graphics& g, const juce::Rectangle<float>& rect, const juce::Colour color, const float animSpeed )
{
	g.setColour ( color );

	auto	iconRect = rect;

	const auto	w = iconRect.getWidth () / 3.0f;
	const auto	h = iconRect.getHeight () * 0.8f;

	for ( auto idx = 0; idx < 3; ++idx )
		g.fillRect ( iconRect.removeFromLeft ( w ).withTrimmedRight ( 1.5f ).withTrimmedTop ( std::abs ( std::sin ( animSpeed + idx * 1.87f ) * h ) ) );
}
//-------------------------------------------------------------------------------------------------

void GUI_AppLookAndFeel::updateProgressColors ()
{
	auto& g = progressSlider;

	g.clearColours ();

	const auto	col1 = findColour ( UI::colors::accent );
	const auto	col2 = findColour ( UI::colors::accent2 );

	g.addColour ( 0.0, col1 );
	g.addColour ( 1.0, col2 );

	const auto	pal = oklchPalette ( col1, col2, 16 );
	const auto	lerpInc = 1.0f / pal.size ();
	for ( auto i = 0.0f; const auto c : pal )
	{
		g.addColour ( double ( i ) * 0.2 + 0.8, c );
		i += lerpInc;
	}

	// Create image for slider progress (used in drawLinearSlider)
	progressSliderImage = juce::Image ( juce::Image::RGB, 200, 4, false );
	{
		juce::Graphics	ig ( progressSliderImage );

		g.point1 = { 0.0f, 0.0f };
		g.point2 = { float ( progressSliderImage.getWidth () ), 0.0f };

		ig.setGradientFill ( g );
		ig.fillAll ();
	}
}
//-------------------------------------------------------------------------------------------------
