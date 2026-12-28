#include "DesktopIntegration.h"

#include <JuceHeader.h>

#if JUCE_LINUX
	#include <cstdlib>
	#include <dlfcn.h>

	#include "ultra-shared/Config/DataSource.h"
#endif

//-----------------------------------------------------------------------------

#if JUCE_LINUX

namespace
{
	[[ nodiscard ]] juce::String environment ( const char* name )
	{
		return juce::SystemStats::getEnvironmentVariable ( name, {} );
	}
	//-----------------------------------------------------------------------------

	// Quoted as the desktop entry format wants it: a string escape on top of the
	// shell-like one, and % starts a field code
	[[ nodiscard ]] juce::String quotedForExec ( const juce::String& path )
	{
		return "\"" + path.replace ( "\\", "\\\\\\\\" )
						  .replace ( "\"", "\\\\\"" )
						  .replace ( "`", "\\\\`" )
						  .replace ( "$", "\\\\$" )
						  .replace ( "%", "%%" ) + "\"";
	}
}
//-----------------------------------------------------------------------------

// Wayland desktops take a window's icon from the desktop entry named after
// the app, which also puts the AppImage into the app menu
void desktopintegration::installDesktopEntry ()
{
	const auto	appImage = environment ( "APPIMAGE" );
	if ( appImage.isEmpty () )
		return;

	constexpr auto	marker = "X-ultraSID-AppImage=true";

	const auto	dataHome = environment ( "XDG_DATA_HOME" );
	const auto	data = dataHome.isNotEmpty () ? juce::File ( dataHome )
											  : juce::File::getSpecialLocation ( juce::File::userHomeDirectory ).getChildFile ( ".local/share" );

	const auto	name = juce::String ( ProjectInfo::projectName );
	const auto	icon = data.getChildFile ( "icons/hicolor/256x256/apps/" + name + ".png" );
	const auto	entry = data.getChildFile ( "applications/" + name + ".desktop" );

	const auto	oldText = entry.loadFileAsString ();

	// Someone else's entry stays as it is
	if ( entry.existsAsFile () && ! oldText.contains ( marker ) )
		return;

	const auto	text = juce::String ( "[Desktop Entry]\n"
									  "Type=Application\n"
									  "Name=" ) + name + "\n"
									  "Comment=Commodore 64 SID music player\n"
									  "Exec=" + quotedForExec ( appImage ) + "\n"
									  "TryExec=" + appImage.replace ( "\\", "\\\\" ) + "\n"
									  "Icon=" + name + "\n"
									  "Categories=AudioVideo;Audio;Player;Music;\n"
									  "Terminal=false\n"
									  + marker + "\n";

	if ( ! icon.existsAsFile () )
	{
		const auto	png = datasource::loadData ( "UI/png/about-icon.png" );
		const auto	image = juce::ImageFileFormat::loadFrom ( png.getData (), png.getSize () ).rescaled ( 256, 256 );

		juce::MemoryOutputStream	out;

		if ( ! juce::PNGImageFormat ().writeImageToStream ( image, out ) || icon.getParentDirectory ().createDirectory ().failed ()
			 || ! icon.replaceWithData ( out.getData (), out.getDataSize () ) )
			Z_ERR ( "Could not write " << icon.getFullPathName () );
	}

	if ( text != oldText && ( entry.getParentDirectory ().createDirectory ().failed () || ! entry.replaceWithText ( text, false, false, "\n" ) ) )
		Z_ERR ( "Could not write " << entry.getFullPathName () );
}
//-----------------------------------------------------------------------------

bool desktopintegration::isWaylandSession ()
{
	return environment ( "WAYLAND_DISPLAY" ).isNotEmpty ();
}
//-----------------------------------------------------------------------------

// JUCE opens libdecor by name and gets the copy that is already loaded. The
// distro's own comes first, its plugin matches the desktop
void desktopintegration::loadTitleBars ()
{
	constexpr auto	library = "libdecor-0.so.0";

	if ( ! isWaylandSession () || ::dlopen ( library, RTLD_LAZY | RTLD_LOCAL ) != nullptr )
		return;

	const auto	appDir = environment ( "APPDIR" );
	if ( appDir.isEmpty () )
		return;

	const auto	folder = appDir + "/usr/lib/";

	::setenv ( "LIBDECOR_PLUGIN_DIR", ( folder + "plugins" ).toRawUTF8 (), 1 );

	if ( ::dlopen ( ( folder + library ).toRawUTF8 (), RTLD_LAZY | RTLD_LOCAL ) == nullptr )
		Z_ERR ( "Bundled libdecor failed to load: " << ::dlerror () );
}
//-----------------------------------------------------------------------------

#else

bool desktopintegration::isWaylandSession ()
{
	return false;
}
//-----------------------------------------------------------------------------

void desktopintegration::loadTitleBars ()
{
}
//-----------------------------------------------------------------------------

void desktopintegration::installDesktopEntry ()
{
}
//-----------------------------------------------------------------------------

#endif
