#pragma once

#include "ultra-shared/Config/DataSource.h"
#include "ultra-shared/Resources/Strings.h"

#include "Database/STIL_Quotes.h"

#include "GUI_STIL_TextBox.h"

//----------------------------------------------------------------------------------

class GUI_STIL_Quote final : public GUI_STIL_TextBox
{
public:
	GUI_STIL_Quote ( const juce::String& text, const juce::String& _speaker = "" )
		: GUI_STIL_TextBox ( UI::colors::stilBoxQuote, UI::colors::stilBoxQuoteFill, text, UI::fonts::stil_quote )
		, speaker ( _speaker )
	{
		setName ( "quote" );

		if ( speaker.isNotEmpty () )
			setAuthor ( speaker, datasource::loadImage ( "Portraits/Musicians/" + speaker + ".jpg" ) );
	}

	void setSubject ( const juce::String& title ) override
	{
		const juce::SharedResourcePointer<Strings>	strings;

		setAuthorSubtitle ( title.isEmpty () ? title : strings->get ( "stil/quote_subject" ).replace ( "{}", title ) );
	}

	// Whether a following quote can go on in this box; an unknown speaker could be anyone
	[[ nodiscard ]] bool isBy ( const juce::String& name ) const	{	return name.isNotEmpty () && name == speaker;	}

	void append ( const juce::String& text )	{	rawText += "\n\n" + text;	}

protected:
	// An interviewer's questions step back, the speaker's words are the quote
	int layoutText ( const int width ) override
	{
		juce::String							text;
		std::vector<GUI_STIL_TextArea::Aside>	questions;

		for ( const auto& part : stilq::splitInterview ( rawText.toStdString () ) )
		{
			if ( text.isNotEmpty () )
				text += "\n\n";

			const auto	start = text.length ();
			text += juce::String ( part.text );

			if ( part.isQuestion )
				questions.push_back ( { { start, text.length () } } );
		}

		return showText ( text, width, std::move ( questions ) );
	}

private:
	const juce::String	speaker;

	JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR ( GUI_STIL_Quote )
};
//----------------------------------------------------------------------------------
