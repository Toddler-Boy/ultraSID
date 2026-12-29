#pragma once

#include "ultra-shared/Config/DataSource.h"
#include "ultra-shared/Resources/Strings.h"

#include "GUI_STIL_TextBox.h"

//----------------------------------------------------------------------------------

class GUI_STIL_Quote final : public GUI_STIL_TextBox
{
public:
	GUI_STIL_Quote ( const juce::String& text, const juce::String& speaker = "" )
		: GUI_STIL_TextBox ( UI::colors::stilBoxQuote, UI::colors::stilBoxQuoteFill, text, UI::fonts::stil_quote )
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

private:
	JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR ( GUI_STIL_Quote )
};
//----------------------------------------------------------------------------------
