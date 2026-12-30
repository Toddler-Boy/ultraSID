#pragma once

#include <JuceHeader.h>

#include "ultra-shared/UI/Components/GUI_ViewportSmoothScroll.h"

#include "Config/Settings.h"
#include "UI/ComponentFactory.h"
#include "UI/Components/GUI_SettingsLocationStatus.h"

class AudioOutput;

//-----------------------------------------------------------------------------

class GUI_Settings final : public juce::Component, private juce::ChangeListener
{
public:
	explicit GUI_Settings ( AudioOutput& audioOutput );
	~GUI_Settings () override;

	// juce::Component
	void resized () override;

	// this
	void restorePreferences ();
	void refreshExportPreview ();
	void setHVSCStatus ( GUI_SettingsLocationStatus::Status status, const juce::String& message );

private:
	// juce::ChangeListener
	void changeListenerCallback ( juce::ChangeBroadcaster* source ) override;

	// this
	void updateDisablers ();
	void updateOutputStatus ();

	juce::SharedResourcePointer<Settings>	settings;

	std::unordered_map<juce::String, juce::Component*> componentMap;

	gin::LayoutSupport	layout { *this, [] ( const juce::String& typeName ) { return componentFactory ( typeName ); } };

	AudioOutput&	audioOutput;

	juce::Viewport	settingsVP { "viewport" };
	juce::Component	settingsWrapper { "wrapper" };
	GUI_ViewportSmoothScroll	smoothScroll { settingsVP };

	GUI_SettingsLocationStatus::Status	hvscStatus;
	juce::String						hvscStatusMessage;

	// Boot- and player-screen drop-down values, item id - 1 indexes them
	// ("Random" leads the player list)
	juce::StringArray	bootScreens;
	juce::StringArray	playerScreens;

	JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR ( GUI_Settings )
};
//-----------------------------------------------------------------------------
