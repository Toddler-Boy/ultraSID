#include <JuceHeader.h>

#include <thread>

#include "ultra-shared/App/AppUpdater.h"
#include "ultra-shared/Config/DataSource.h"
#include "ultra-shared/Helpers/PlatformHelper.h"
#include "ultra-shared/Resources/Strings.h"

#include "App/TuneExporter.h"
#include "Config/Settings.h"
#include "Helpers/Messages.h"
#include "Helpers/StartupMark.h"
#include "UI/GUI_AppLookAndFeel.h"
#include "UI/GUI_ultraSID.h"

//-----------------------------------------------------------------------------

#if JUCE_WINDOWS
	// JUCE sets up Direct2D for the first image and keeps it while one exists, which
	// takes a sixth of a second. A dummy image gets that done while the UI is built
	class Direct2DWarmUp final
	{
	public:
		Direct2DWarmUp ()
			: thread ( [ this ] { image = juce::Image ( juce::Image::ARGB, 1, 1, false, juce::NativeImageType () ); } )
		{
		}

		~Direct2DWarmUp ()
		{
			thread.join ();
		}

	private:
		juce::Image	image;
		std::thread	thread;		// Last, it writes the image

		JUCE_DECLARE_NON_COPYABLE ( Direct2DWarmUp )
	};
	//-----------------------------------------------------------------------------
#endif

class ultraSIDApp : public juce::JUCEApplication
{
public:
	ultraSIDApp ()
	{
		juce::Logger::setCurrentLogger ( lime::Logger::getInstance () );

		const auto	logFile = juce::File::getSpecialLocation ( juce::File::userApplicationDataDirectory )
								.getChildFile ( ProjectInfo::projectName ).getChildFile ( "log.txt" );

		lime::Logger::getInstance ()->setLogFile ( logFile, juce::String ( ProjectInfo::projectName ) + " " + ProjectInfo::versionString
																	   + ", " + juce::SystemStats::getOperatingSystemName () );

		Z_INFO ( "TIMING " << juce::Time::getCurrentTime ().toISO8601 ( true ) << " app constructed" );
	}

	~ultraSIDApp () override
	{
		juce::Logger::setCurrentLogger ( nullptr );
	}

	const juce::String getApplicationName () override { return ProjectInfo::projectName; }
	const juce::String getApplicationVersion () override { return ProjectInfo::versionString; }
	bool moreThanOneInstanceAllowed () override { return false; }

	//-----------------------------------------------------------------------------

	void initialise ( const juce::String& /*commandLine*/ ) override
	{
		// The running version shows in the sidebar's version pill instead
		auto	title = getApplicationName ();

		#if ULTRA_DEVELOPMENT
			title += " - development";
		#elif JUCE_DEBUG
			title += " - debug";
		#endif

		mainWindow.reset ( new MainWindow ( title, laf ) );

		// The Authenticode digest seals code and appended pak in one hash, so
		// this doubles as a data-integrity check. Off the message thread, the
		// verify hashes the whole exe. Hard-coded text: a corrupted file must
		// not source its error message from its own (corrupted) data
		juce::Thread::launch ( juce::Thread::Priority::low, [ this ]
		{
			if ( verifyExecutableSignature () != SignatureState::corrupted )
				return;

			Z_ERR ( "Executable signature check failed, the file is corrupted" );

			juce::MessageManager::callAsync ( [ this ]
			{
				mainWindow->setVisible ( false );

				juce::NativeMessageBox::showMessageBoxAsync ( juce::MessageBoxIconType::WarningIcon,
					"ultraSID is damaged",
					"The ultraSID program file is corrupted. Please download and install it again.",
					nullptr,
					juce::ModalCallbackFunction::create ( [] ( int ) { juce::JUCEApplication::quit (); } ) );
			} );
		} );
	}
	//-----------------------------------------------------------------------------

	void shutdown () override
	{
		// The OpenGL teardown takes a third of a second, hide the window first.
		// The peer, as setVisible () runs the context's detach before it hides
		if ( auto peer = mainWindow->getPeer () )
			peer->setVisible ( false );

		// Export workers message UI objects the window owns, stop them first
		tuneExporter->stopThreads ();

		mainWindow = nullptr;
	}
	//-----------------------------------------------------------------------------

	void systemRequestedQuit () override
	{
		if ( tuneExporter->getNumWorkEntries () == 0 )
			return quit ();

		quitBox = juce::NativeMessageBox::showScopedAsync ( juce::MessageBoxOptions ()
															.withIconType ( juce::MessageBoxIconType::WarningIcon )
															.withTitle ( strings->get ( "quit/title" ) )
															.withMessage ( strings->get ( "quit/message" ) )
															.withButton ( TRANS ( "Yes" ), 1 )
															.withButton ( TRANS ( "No" ), 0 ),
			[] ( int r )
			{
				if ( r == 1 )
					quit ();
			}
		);
	}
	//-----------------------------------------------------------------------------

	void anotherInstanceStarted ( const juce::String& /*commandLine*/ ) override
	{
	}
	//-----------------------------------------------------------------------------

	class MainWindow : public juce::DocumentWindow
	{
	public:
		MainWindow ( juce::String name, juce::LookAndFeel& laf )
			: juce::DocumentWindow ( name, juce::Colours::black, juce::DocumentWindow::allButtons, false )
		{
			Z_INFO ( "TIMING " << juce::Time::getCurrentTime ().toISO8601 ( true ) << " MainWindow start" );

			juce::LookAndFeel::setDefaultLookAndFeel ( &laf );

			//layout.setConstant ( "mac", 1 );
			//layout.setConstant ( "win", 0 );
			//layout.setConstant ( "linux", 0 );

			// Set up window
			setUsingNativeTitleBar ( true );

			auto	ultra = new GUI_ultraSID;

			Z_INFO ( "TIMING " << juce::Time::getCurrentTime ().toISO8601 ( true ) << " GUI_ultraSID constructed" );

			setContentOwned ( ultra, false );
			StartupMark { "content attached" };

			setResizeLimits ( 1'280, 700, 100'000, 100'000 );

			setResizable ( true, false );
			setWantsKeyboardFocus ( false );

			// The hidden peer exists before the state restore (a saved maximised
			// state needs one) and shows only after it, at its final bounds
			addToDesktop ();

			// Restore state
			{
				const auto	pos = settings->get<juce::String> ( "ui/window-position" );
				restoreWindowStateFromString ( pos );

				// First start, center window and set size
				if ( pos.isEmpty () )
				{
					const auto&	displays = juce::Desktop::getInstance ().getDisplays ();
					const auto*	display = displays.getDisplayForRect ( getScreenBounds () );

					if ( display )
					{
						const auto	b = display->userBounds.toNearestIntEdges ();
						centreWithSize ( std::clamp ( b.getWidth () - 100, 890, 1280 ),
										 std::clamp ( b.getHeight () - 25, 700, 100'000 ) );
					}
				}
				else
				{
					// If window is out of screen to the top or left, center it
					if ( const auto rect = getBounds (); rect.getX () < 0 || rect.getY () < 0 )
						centreWithSize ( rect.getWidth (), rect.getHeight () );
				}
			}

			StartupMark { "window sized" };
			msg::RestoreState {}.send ();

			setVisible ( true );
			StartupMark { "MainWindow visible" };
			bringWindowToForeground ( getWindowHandle () );

			#if JUCE_LINUX
				// JUCE embeds no icon on Linux, task bars and docks take it
				// from the window; 256 px covers every dock size
				if ( auto peer = getPeer () )
				{
					const auto	png = datasource::loadData ( "UI/png/about-icon.png" );
					peer->setIcon ( juce::ImageFileFormat::loadFrom ( png.getData (), png.getSize () ).rescaled ( 256, 256 ) );
				}
			#endif
		}

		~MainWindow () override
		{
			lime::Logger::getInstance ()->closeLoggingWindow ();
		}

		#if JUCE_WINDOWS || JUCE_MAC
			void parentHierarchyChanged () override
			{
				juce::DocumentWindow::parentHierarchyChanged ();
				setBorderColor ();
			}
		#endif

		void colourChanged () override
		{
			juce::DocumentWindow::colourChanged ();
			setBorderColor ();
		}

		void broughtToFront () override
		{
			juce::DocumentWindow::broughtToFront ();

			// A title-bar activation leaves JUCE's focus empty until a click
			// inside (it defers the update to that click): restore it once
			// the activation is through, so keys work right away
			juce::MessageManager::callAsync ( [ safe = juce::Component::SafePointer<MainWindow> ( this ) ]
			{
				if ( safe == nullptr || juce::Component::getCurrentlyFocusedComponent () != nullptr || ! juce::Process::isForegroundProcess () )
					return;

				if ( auto peer = safe->getPeer () )
					if ( auto last = peer->getLastFocusedSubcomponent () )
						last->grabKeyboardFocus ();
			} );
		}

		void closeButtonPressed () override
		{
			auto	content = dynamic_cast<GUI_ultraSID*> ( getContentComponent () );
			content->saveState ();

			// Exports and installs never coexist, so stopping the installer
			// before the quit dialog is safe
			content->prepareToQuit ();
			JUCEApplication::getInstance ()->systemRequestedQuit ();
		}

		void resized () override
		{
			juce::DocumentWindow::resized ();

			if ( ! isVisible () )
				return;

			saveState ();
		}

		void moved () override
		{
			juce::DocumentWindow::moved ();

			// Pre-visible moves are construction artifacts (macOS pushes the
			// window below the menu bar); saving one would clobber the stored
			// position before the constructor restores it
			if ( ! isVisible () )
				return;

			saveState ();
		}

	private:
		void saveState ()
		{
			settings->set ( "ui/window-position", getWindowStateAsString () );
		}

		void setBorderColor ()
		{
			if ( auto peer = getPeer () )
				setWindowProperties ( peer->getNativeHandle (), getBackgroundColour ().getARGB () );
		}

		juce::SharedResourcePointer<Settings>	settings;

		juce::Colour	titleColor { 0xFF10141C };

		JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR ( MainWindow )
	};

private:
	#if JUCE_WINDOWS
		// First, so it runs while everything else is constructed
		Direct2DWarmUp	direct2D;
	#endif

	std::unique_ptr<MainWindow> mainWindow;
	GUI_AppLookAndFeel			laf;

	juce::SharedResourcePointer<TuneExporter>	tuneExporter;
	juce::SharedResourcePointer<Strings>		strings;

	juce::ScopedMessageBox	quitBox;
};
//-----------------------------------------------------------------------------

JUCE_BEGIN_IGNORE_WARNINGS_GCC_LIKE ( "-Wmissing-prototypes" )
JUCE_CREATE_APPLICATION_DEFINE ( ultraSIDApp )

// An installed update relaunches once JUCE has released the instance lock
JUCE_MAIN_FUNCTION
{
	juce::JUCEApplicationBase::createInstance = &juce_CreateApplication;

	const auto	result = juce::JUCEApplicationBase::main ( JUCE_MAIN_FUNCTION_ARGS );

	AppUpdater::relaunchIfInstalled ();

	return result;
}
JUCE_END_IGNORE_WARNINGS_GCC_LIKE
