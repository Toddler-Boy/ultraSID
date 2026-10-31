#include "Config/FilePaths.h"
#include "Database/Database.h"
#include "Helpers/Messages.h"

#include "GUI_ultraSID.h"

//-----------------------------------------------------------------------------

void GUI_ultraSID::startFullInstall ()
{
	// A zip is replaced whole, a folder is emptied first; only an existing
	// install warrants the warning
	const auto	occupied = roots.hvsc.hasFileExtension ( "zip" )
						 ? roots.hvsc.existsAsFile ()
						 : roots.hvsc.isDirectory () && roots.hvsc.getNumberOfChildFiles ( juce::File::findFilesAndDirectories ) > 0;

	if ( ! occupied )
	{
		hvscInstaller.downloadFull ();
		return;
	}

	replaceBox = juce::NativeMessageBox::showScopedAsync ( juce::MessageBoxOptions ()
															.withIconType ( juce::MessageBoxIconType::WarningIcon )
															.withTitle ( strings->get ( "install/replace_title" ) )
															.withMessage ( strings->get ( "install/replace_message" ).replace ( "{}", roots.hvsc.getFullPathName () ) )
															.withButton ( TRANS ( "Yes" ), 1 )
															.withButton ( TRANS ( "No" ), 0 )
															.withAssociatedComponent ( this ),
		[ this ] ( int r )
		{
			if ( r == 1 )
				hvscInstaller.downloadFull ();
		}
	);
}
//-----------------------------------------------------------------------------

void GUI_ultraSID::downloadScreenshot ( const juce::String& dlUrl )
{
	downloader.startAsyncDownload ( dlUrl, [ this ] ( gin::DownloadManager::DownloadResult res )
	{
		if ( res.ok )
		{
			auto	filename = res.url.getSubPath ().fromLastOccurrenceOf ( "/", false, false );

			if ( filename.endsWithIgnoreCase ( ".png" ) )
			{
				auto	tempFile = juce::File::getSpecialLocation ( juce::File::tempDirectory ).getChildFile ( filename );

				gin::overwriteWithData ( tempFile, res.data );

				addScreenshots ( { tempFile.getFullPathName () } );
			}
		}
		else
		{
			Z_ERR ( "Download failed HTTP/" << res.httpCode << " for " << res.url.toString ( true ) );
		}
	} );
}
//-----------------------------------------------------------------------------

void GUI_ultraSID::downloadCoverImage ( const juce::String& targetPlaylist, juce::StringArray dlUrls )
{
	if ( dlUrls.isEmpty () )
		return;

	const auto	dlUrl = dlUrls[ 0 ];
	dlUrls.remove ( 0 );

	downloader.startAsyncDownload ( dlUrl, [ this, targetPlaylist, dlUrls ] ( gin::DownloadManager::DownloadResult res )
	{
		if ( res.ok )
		{
			auto	filename = res.url.getSubPath ().fromLastOccurrenceOf ( "/", false, false );

			if ( filename.endsWithIgnoreCase ( ".png" ) || filename.endsWithIgnoreCase ( ".jpg" ) )
			{
				auto	tempFile = juce::File::getSpecialLocation ( juce::File::tempDirectory ).getChildFile ( filename );

				gin::overwriteWithData ( tempFile, res.data );

				playlists->setPlaylistCover ( targetPlaylist, tempFile.getFullPathName () );
				msg::PlaylistUpdateInfo { targetPlaylist }.send ();

				tempFile.deleteFile ();
			}
		}
		else if ( dlUrls.isEmpty () )
		{
			Z_ERR ( "Download failed HTTP/" << res.httpCode << " for " << res.url.toString ( true ) );
		}
		else
		{
			downloadCoverImage ( targetPlaylist, dlUrls );
		}
	} );
}
//-----------------------------------------------------------------------------

void GUI_ultraSID::downloadPlaylist ( const juce::URL& dlUrl )
{
	downloader.startAsyncDownload ( dlUrl, [ this ] ( gin::DownloadManager::DownloadResult res )
	{
		if ( ! res.ok )
		{
			Z_ERR ( "Download failed HTTP/" << res.httpCode << " for " << res.url.toString ( true ) );
			return;
		}

		const auto	name = juce::URL::removeEscapeChars ( res.url.getFileName () ).upToLastOccurrenceOf ( ".", false, false );
		const auto	imported = playlists->importPlaylist ( name, res.data.toString () );

		if ( imported.name.isEmpty () )
		{
			Z_ERR ( "Not an M3U playlist: " << res.url.toString ( true ) );
			return;
		}

		if ( imported.created )
			msg::PlaylistNew { imported.name }.send ();

		msg::ShowPlaylist { imported.name }.send ();

		const auto	base = res.url.getSubPath ().upToLastOccurrenceOf ( ".", false, false );

		downloadCoverImage ( imported.name, { res.url.withNewSubPath ( base + ".jpg" ).toString ( false ),
											  res.url.withNewSubPath ( base + ".png" ).toString ( false ) } );
	} );
}
//-----------------------------------------------------------------------------

void GUI_ultraSID::downloadDeepSIDPlaylist ( const juce::URL& pageUrl )
{
	const auto	folder = pageUrl.getParameterValues ()[ pageUrl.getParameterNames ().indexOf ( "file" ) ];
	const auto	apiUrl = juce::URL ( "https://deepsid.chordian.net/php/music.php" ).withParameter ( "folder", folder );

	// The endpoint only answers requests that look like the page's own XHR
	downloader.startAsyncDownload ( apiUrl, [ this, folder ] ( gin::DownloadManager::DownloadResult res )
	{
		if ( ! res.ok )
		{
			Z_ERR ( "Download failed HTTP/" << res.httpCode << " for " << res.url.toString ( true ) );
			return;
		}

		const auto	json = juce::JSON::parse ( res.data.toString () );
		const auto*	fileArray = json.getProperty ( "files", {} ).getArray ();

		if ( ! fileArray )
		{
			Z_ERR ( "Not a DeepSID playlist: " << res.url.toString ( true ) );
			return;
		}

		// DeepSID has no manual order, its page sorts by renamed title, else by path
		auto	files = *fileArray;

		std::ranges::stable_sort ( files, [] ( const juce::var& a, const juce::var& b )
		{
			const auto	title = [] ( const juce::var& f )
			{
				const auto	renamed = f[ "substname" ].toString ();
				return ( renamed.isNotEmpty () ? renamed : f[ "filename" ].toString () ).toLowerCase ();
			};

			return title ( a ) < title ( b );
		} );

		const auto	name = folder.trimCharactersAtStart ( "/$" );
		const auto	hvsc = filepaths::markerFor ( filepaths::root::hvsc );

		juce::String	m3u = "#EXTM3U\n#PLAYLIST:" + name + "\n\n";
		int				known = 0;

		for ( const auto& file : files )
		{
			// "_High Voltage SID Collection/MUSICIANS/..." -> "$HVSC$/MUSICIANS/..."
			const auto	key = hvsc + file[ "filename" ].toString ().fromFirstOccurrenceOf ( "/", true, false );
			const auto*	dbEnt = db::findDatabaseEntry ( key.toStdString () );

			if ( ! dbEnt )
				continue;

			m3u += key;

			if ( const int subtune = file[ "startsubtune" ]; subtune > 0 && subtune != dbEnt->startTune )
				m3u += "," + juce::String ( subtune );

			m3u += "\n";
			++known;
		}

		if ( known < files.size () )
			Z_LOG ( "DeepSID playlist \"" << name << "\": " << files.size () - known << " of " << files.size () << " entries are not in the database" );

		if ( ! known )
			return;

		const auto	imported = playlists->importPlaylist ( name, m3u );

		if ( imported.created )
			msg::PlaylistNew { imported.name }.send ();

		msg::ShowPlaylist { imported.name }.send ();
	}, nullptr, "X-Requested-With: XMLHttpRequest" );
}
//-----------------------------------------------------------------------------

// The HVSC install/update flow and image downloads
void GUI_ultraSID::registerDownloadActions ()
{
	router.on<msg::DownloadHVSC> ( [ this ] ( const auto& e )
	{
		switch ( e.what )
		{
			using enum msg::DownloadHVSC::action;
			case update:		hvscInstaller.downloadUpdate ();	break;
			case full:			startFullInstall ();				break;
			case cancel:		hvscInstaller.cancelFullInstall ();	break;
			case cancelUpdate:	hvscInstaller.cancelUpdate ();		break;
		}
	} );

	// The installed collection against the release this build targets
	router.on<msg::HvscCheck> ( [ this ]
	{
		if ( updateHVSCScreen.isUpdating () )
		{
			// Up to date = finished update, otherwise back to the update page
			updateHVSCScreen.startOver ();
			showPage ( installState->hvsc.needsUpdate () ? "updateHVSC" : lastPage );
			return;
		}

		// Too old to patch: onboarding offers the full reinstall
		if ( installState->hvsc.needsFullInstall () )
		{
			onboardingScreen.startOver ();
			showPage ( "onboarding" );
			return;
		}

		// Installed but behind the release this build ships for
		if ( installState->hvsc.needsUpdate () )
		{
			showPage ( "updateHVSC" );
			return;
		}

		// Installed and current
		showPage ( lastPage );
	} );

	router.on<msg::DownloadScreenshot> ( [ this ] ( const auto& e )	{	downloadScreenshot ( e.url.trim () );	} );
	router.on<msg::DownloadCover> ( [ this ] ( const auto& e )		{	downloadCoverImage ( e.playlist, { e.url } );	} );
}
//-----------------------------------------------------------------------------

