#include <JuceHeader.h>

#include "UI_Menus.h"

#include "ultra-shared/Config/BuildInfo.h"
#include "ultra-shared/Resources/Icons.h"
#include "ultra-shared/Resources/Strings.h"
#include "ultra-shared/UI/UI_Helpers.h"

#include "App/UndoManager.h"
#include "Config/FilePaths.h"
#include "Data/Playlists.h"
#include "Data/Tags.h"
#include "Database/Similarity.h"
#include "Helpers/Messages.h"

//-----------------------------------------------------------------------------

void UI::menu_AddToPlaylist ( juce::PopupMenu& m, const juce::StringArray& tunes )
{
	const juce::SharedResourcePointer<Strings>	strings;
	const juce::SharedResourcePointer<Icons>	icons;

	juce::PopupMenu	submenu;

	// Add to new playlist
	submenu.addItem ( UI::newMenuItem ( strings->get ( "menu/new_playlist" ), icons->get ( "menu/add_to_playlist" ), [ tunes ]
	{
		const juce::SharedResourcePointer<Playlists>	playlists;

		auto	newName = playlists->addToPlaylist ( "", tunes );
		msg::PlaylistNew { newName }.send ();
	} ) );

	submenu.addSeparator ();

	// Add to existing playlist
	{
		const juce::SharedResourcePointer<Playlists>	playlists;

		for ( auto cnt = 0; const auto& name : playlists->getPlaylistNames () )
		{
			submenu.addItem ( UI::newMenuItem ( name, icons->get ( "menu/playlist" ), [ name, tunes ]
			{
				const juce::SharedResourcePointer<Playlists>	playlists;

				playlists->addToPlaylist ( name, tunes );
				msg::PlaylistAddTo { name }.send ();
			} ) );

			if ( ++cnt % 10 == 0 )
				submenu.addColumnBreak ();
		}
	}

	m.addSubMenu ( strings->get ( "menu/add_to_playlist" ), submenu, true, UI::getMenuIcon ( icons->get ( "menu/add_to_playlist" ) ) );
}
//-----------------------------------------------------------------------------

void UI::menu_RemoveFromPlaylist ( juce::PopupMenu& m, const juce::String& plName, const juce::SparseSet<int>& rows )
{
	const juce::SharedResourcePointer<Playlists>	playlists;
	const juce::SharedResourcePointer<Strings>		strings;
	const juce::SharedResourcePointer<Icons>		icons;

	auto	plItems = playlists->getPlaylistItems ( plName.toStdString () );

	// Remove items from playlist
	m.addItem ( UI::newDangerousMenuItem ( strings->get ( "menu/remove_from_playlist" ), icons->get ( "menu/delete" ), [ plName, rows ]
	{
		const juce::SharedResourcePointer<Playlists>	playlists;

		auto	plItems = playlists->getPlaylistItems ( plName.toStdString () );
		if ( ! plItems )
			return;

		// Row, custom-order slot and entry for undo re-insertion
		struct Removed
		{
			int			row;
			int			entryIndex;
			std::string	entry;
		};

		std::vector<Removed>	removed;
		removed.reserve ( size_t ( rows.size () ) );

		for ( auto i = 0; i < rows.size (); ++i )
			removed.push_back ( { rows[ i ], plItems->getEntryIndex ( rows[ i ] ), plItems->getEntry ( rows[ i ] ) } );

		// Undo re-inserts ascending, every entry lands back at its old slot
		std::ranges::sort ( removed, {}, &Removed::entryIndex );

		for ( auto i = rows.size () - 1; i >= 0; --i )
			plItems->removeItem ( rows[ i ], true );

		plItems->saveAndNotify ();

		const juce::SharedResourcePointer<Strings>		strings;
		const juce::SharedResourcePointer<UndoManager>	undoManager;

		const auto	text = rows.size () == 1
						 ? strings->get ( "toast/tune_removed" )
						 : strings->get ( "toast/tunes_removed" ).replace ( "{}", juce::String ( rows.size () ) );

		undoManager->arm ( {
			.text = text,
			.undo = [ plName, removed ]
			{
				const juce::SharedResourcePointer<Playlists>	playlists;

				auto	plItems = playlists->getPlaylistItems ( plName.toStdString () );
				if ( ! plItems )
					return;

				for ( const auto& [ row, entryIndex, entry ] : removed )
					plItems->addItem ( entry, row, entryIndex );

				// Sorted, the view rows come from a re-sort
				if ( plItems->isSorted () )
					plItems->resort ();

				plItems->saveAndNotify ();
			},
		} );

	} ).setEnabled ( plItems && plItems->hasWriteAccess () ) );
}
//-----------------------------------------------------------------------------

void UI::menu_MoveItems ( juce::PopupMenu& m, const juce::String& plName, const juce::SparseSet<int>& rows )
{
	const juce::SharedResourcePointer<Playlists>	playlists;
	const juce::SharedResourcePointer<Strings>		strings;
	const juce::SharedResourcePointer<Icons>		icons;

	auto	plItems = playlists->getPlaylistItems ( plName.toStdString () );

	// Move to top
	m.addItem ( UI::newMenuItem ( strings->get ( "menu/move_to_top" ), icons->get ( "menu/move_to_top" ), [ plName, rows ]
	{
		const juce::SharedResourcePointer<Playlists>	playlists;

		if ( auto plItems = playlists->getPlaylistItems ( plName.toStdString () ) )
		{
			plItems->moveItems ( rows, 0 );
			plItems->saveAndNotify ();
		}
	} ).setEnabled ( plItems && plItems->hasWriteAccess () && ! plItems->isSorted () ) );

	// Move to bottom
	m.addItem ( UI::newMenuItem ( strings->get ( "menu/move_to_bottom" ), icons->get ( "menu/move_to_bottom" ), [ plName, rows ]
	{
		const juce::SharedResourcePointer<Playlists>	playlists;

		if ( auto plItems = playlists->getPlaylistItems ( plName.toStdString () ) )
		{
			plItems->moveItems ( rows, plItems->getNumItems () );
			plItems->saveAndNotify ();
		}
	} ).setEnabled ( plItems && plItems->hasWriteAccess () && ! plItems->isSorted () ) );
}
//-----------------------------------------------------------------------------

// Taken before an entry rewrite, puts entries and sort back
static UndoManager::Op orderUndo ( const playlist& plItems, const juce::String& text )
{
	return {
		.text = text,
		.undo = [ plName = plItems.getName (), oldEntries = plItems.getEntries (), key = plItems.getSortKey (), forwards = plItems.isSortedForwards () ]
		{
			const juce::SharedResourcePointer<Playlists>	playlists;

			if ( auto plItems = playlists->getPlaylistItems ( plName.toStdString () ) )
			{
				plItems->restoreOrder ( oldEntries, key, forwards );
				plItems->saveAndNotify ();
			}
		},
	};
}
//-----------------------------------------------------------------------------

void UI::menu_KeepOrder ( juce::PopupMenu& m, const juce::String& plName )
{
	const juce::SharedResourcePointer<Playlists>	playlists;
	const juce::SharedResourcePointer<Strings>		strings;
	const juce::SharedResourcePointer<Icons>		icons;

	auto	plItems = playlists->getPlaylistItems ( plName.toStdString () );

	// The column sort becomes the playlist's own order
	m.addItem ( UI::newDangerousMenuItem ( strings->get ( "menu/keep_order" ), icons->get ( "menu/keep_order" ), [ plName ]
	{
		const juce::SharedResourcePointer<Playlists>	playlists;

		auto	plItems = playlists->getPlaylistItems ( plName.toStdString () );
		if ( ! plItems || ! plItems->isSorted () )
			return;

		const juce::SharedResourcePointer<Strings>	strings;
		const auto	undo = orderUndo ( *plItems, strings->get ( "toast/order_kept" ) );

		plItems->keepOrder ();
		plItems->saveAndNotify ();

		juce::SharedResourcePointer<UndoManager> ()->arm ( undo );

	} ).setEnabled ( plItems && plItems->hasWriteAccess () && plItems->isSorted () ) );
}
//-----------------------------------------------------------------------------

void UI::menu_RemoveDuplicates ( juce::PopupMenu& m, const juce::String& plName )
{
	const juce::SharedResourcePointer<Playlists>	playlists;
	const juce::SharedResourcePointer<Strings>		strings;
	const juce::SharedResourcePointer<Icons>		icons;

	auto	plItems = playlists->getPlaylistItems ( plName.toStdString () );

	m.addItem ( UI::newDangerousMenuItem ( strings->get ( "menu/remove_duplicates" ), icons->get ( "menu/remove_duplicates" ), [ plName ]
	{
		const juce::SharedResourcePointer<Playlists>	playlists;

		auto	plItems = playlists->getPlaylistItems ( plName.toStdString () );
		if ( ! plItems )
			return;

		auto	undo = orderUndo ( *plItems, {} );

		const auto	numRemoved = plItems->removeDuplicates ();
		if ( numRemoved == 0 )
			return;

		plItems->saveAndNotify ();

		const juce::SharedResourcePointer<Strings>	strings;

		undo.text = numRemoved == 1
				  ? strings->get ( "toast/duplicate_removed" )
				  : strings->get ( "toast/duplicates_removed" ).replace ( "{}", juce::String ( numRemoved ) );

		juce::SharedResourcePointer<UndoManager> ()->arm ( undo );

	} ).setEnabled ( plItems && plItems->hasWriteAccess () && plItems->hasDuplicates () ) );
}
//-----------------------------------------------------------------------------

void UI::menu_Shuffle ( juce::PopupMenu& m, const juce::String& plName )
{
	const juce::SharedResourcePointer<Playlists>	playlists;
	const juce::SharedResourcePointer<Strings>		strings;
	const juce::SharedResourcePointer<Icons>		icons;

	auto	plItems = playlists->getPlaylistItems ( plName.toStdString () );

	m.addItem ( UI::newDangerousMenuItem ( strings->get ( "menu/shuffle" ), icons->get ( "menu/shuffle" ), [ plName ]
	{
		const juce::SharedResourcePointer<Playlists>	playlists;

		auto	plItems = playlists->getPlaylistItems ( plName.toStdString () );
		if ( ! plItems )
			return;

		const juce::SharedResourcePointer<Strings>	strings;
		const auto	undo = orderUndo ( *plItems, strings->get ( "toast/shuffled" ) );

		plItems->shuffleEntries ();
		plItems->saveAndNotify ();

		juce::SharedResourcePointer<UndoManager> ()->arm ( undo );

	} ).setEnabled ( plItems && plItems->hasWriteAccess () && plItems->getNumItems () > 1 ) );
}
//-----------------------------------------------------------------------------

void UI::menu_GoToFolder ( juce::PopupMenu& m, const juce::String& folder, const juce::String& tune )
{
	const juce::SharedResourcePointer<Strings>	strings;
	const juce::SharedResourcePointer<Icons>	icons;

	// TODO: re-implment this differently
	auto	authorStr = strings->get ( "menu/go_to_folder" );

	if ( folder.isEmpty () )
		authorStr += " <multiple>";
	else
		authorStr += " " + folder;

	m.addItem ( UI::newMenuItem ( authorStr, icons->get ( "menu/go_to_folder" ), [ folder, tune ]
	{
		msg::GoToFolder { folder, tune }.send ();

	} ).setEnabled ( folder.isNotEmpty () ) );
}
//-----------------------------------------------------------------------------

void UI::menu_FindSimilar ( juce::PopupMenu& m, const juce::StringArray& tunes )
{
	const juce::SharedResourcePointer<Strings>		strings;
	const juce::SharedResourcePointer<Icons>		icons;
	const juce::SharedResourcePointer<Similarity>	similarity;

	const auto	tune = tunes.size () == 1 ? tunes[ 0 ] : juce::String ();
	const auto	entry = tune.isEmpty () ? nullptr : db::findDatabaseEntry ( tune.upToLastOccurrenceOf ( ",", false, false ).toStdString () );

	m.addItem ( UI::newMenuItem ( strings->get ( "menu/find_similar" ), icons->get ( "menu/find_similar" ), [ tune ]
	{
		msg::FindSimilar { tune }.send ();

	} ).setEnabled ( entry && similarity->contains ( *entry ) ) );
}
//-----------------------------------------------------------------------------

void UI::menu_ExportTrack ( juce::PopupMenu& m, const juce::StringArray& tunes )
{
	const juce::SharedResourcePointer<Strings>	strings;
	const juce::SharedResourcePointer<Icons>	icons;

	m.addItem ( UI::newMenuItem ( strings->get ( tunes.size () > 1 ? "menu/export_tunes" : "menu/export_tune" ), icons->get ( "menu/export_tune" ), [ tunes ]
	{
		msg::ExportTune { tunes }.send ();
	} ) );
}
//-----------------------------------------------------------------------------

void UI::menu_ExportPlaylist ( juce::PopupMenu& m, const juce::String& plName )
{
	const juce::SharedResourcePointer<Playlists>	playlists;
	const juce::SharedResourcePointer<Strings>		strings;
	const juce::SharedResourcePointer<Icons>		icons;

	auto	plItems = playlists->getPlaylistItems ( plName.toStdString () );

	// Queue every playlist entry for export
	m.addItem ( UI::newMenuItem ( strings->get ( "menu/export_playlist" ), icons->get ( "menu/export_tune" ), [ plName ]
	{
		const juce::SharedResourcePointer<Playlists>	playlists;

		auto	plItems = playlists->getPlaylistItems ( plName.toStdString () );
		if ( ! plItems )
			return;

		juce::StringArray	tunes;

		for ( auto i = 0; i < plItems->getNumItems (); ++i )
			tunes.add ( plItems->getEntry ( i ) );

		msg::ExportTune { tunes }.send ();

	} ).setEnabled ( plItems && plItems->getNumItems () > 0 ) );
}
//-----------------------------------------------------------------------------

void UI::menu_DeleteCover ( juce::PopupMenu& m, const juce::String& plName )
{
	const juce::SharedResourcePointer<Playlists>	playlists;
	const juce::SharedResourcePointer<Strings>		strings;
	const juce::SharedResourcePointer<Icons>		icons;

	auto	plItems = playlists->getPlaylistItems ( plName.toStdString () );

	m.addItem ( UI::newDangerousMenuItem ( strings->get ( "menu/delete_cover" ), icons->get ( "menu/delete" ), [ plName ]
	{
		const juce::SharedResourcePointer<Playlists>	playlists;

		auto	plItems = playlists->getPlaylistItems ( plName.toStdString () );
		if ( ! plItems || ! plItems->hasCover () )
			return;

		// Only the in-memory cover goes now, the file goes on commit
		const auto	coverFile = plItems->getCoverFile ();
		const auto	cover = plItems->takeCover ();

		msg::PlaylistUpdateInfo { plName }.send ();

		const juce::SharedResourcePointer<Strings>		strings;
		const juce::SharedResourcePointer<UndoManager>	undoManager;

		undoManager->arm ( {
			.text = strings->get ( "toast/cover_deleted" ),
			.commit = [ coverFile ]	{	coverFile.deleteFile ();	},
			.undo = [ plName, cover ]
			{
				const juce::SharedResourcePointer<Playlists>	playlists;

				if ( auto plItems = playlists->getPlaylistItems ( plName.toStdString () ) )
					plItems->restoreCover ( cover );

				msg::PlaylistUpdateInfo { plName }.send ();
			},
		} );

	} ).setEnabled ( plItems && plItems->hasCover () ) );
}
//-----------------------------------------------------------------------------

void UI::menu_DeletePlaylist ( juce::PopupMenu& m, const juce::String& plName )
{
	const juce::SharedResourcePointer<Playlists>	playlists;
	const juce::SharedResourcePointer<Strings>		strings;
	const juce::SharedResourcePointer<Icons>		icons;

	auto	plItems = playlists->getPlaylistItems ( plName.toStdString () );

	m.addItem ( UI::newDangerousMenuItem ( strings->get ( "menu/delete_playlist" ), icons->get ( "menu/delete" ), [ plName ]
	{
		msg::PlaylistDeleteList { plName }.send ();

	} ).setEnabled ( plItems ) );
}
//-----------------------------------------------------------------------------

void UI::menu_ClearOlderThan ( juce::PopupMenu& m, std::function<void ( double days )> clear )
{
	const juce::SharedResourcePointer<Strings>	strings;
	const juce::SharedResourcePointer<Icons>	icons;

	static constexpr struct { const char* name; double days; } periods[] =
	{
		{ "menu/older_1_month",  30.0  },
		{ "menu/older_3_months", 90.0  },
		{ "menu/older_6_months", 180.0 },
		{ "menu/older_1_year",   365.0 },
	};

	juce::PopupMenu	clearOlder;

	for ( const auto& p : periods )
		clearOlder.addItem ( UI::newMenuItem ( strings->get ( p.name ), icons->get ( "menu/clear_older" ), [ clear, days = p.days ]
		{
			clear ( days );
		} ) );

	m.addSubMenu ( strings->get ( "menu/clear_older" ), clearOlder, true, UI::getMenuIcon ( icons->get ( "menu/clear_older" ) ) );
}
//-----------------------------------------------------------------------------

void UI::menu_ToggleTag ( juce::PopupMenu& m, const juce::StringArray& tunes )
{
	const juce::SharedResourcePointer<Tags>		tags;
	const juce::SharedResourcePointer<Strings>	strings;
	const juce::SharedResourcePointer<Icons>	icons;

	for ( const auto& tag : tags->getTagEntries () )
	{
		m.addItem ( UI::newMenuItem ( strings->get ( "menu/toggle_tag" ) + " " + strings->get ( tag.name ), icons->get ( tag.name ), [ name = tag.name, tunes, tags ]
		{
			tags->toggleTags ( name, tunes );
			msg::TagsToggled {}.send ();
		} ) );
	}

	// Copies the tune keys sans location marker, the exact strings the
	// audio/chip-profile CSVs key on
	if ( buildinfo::isDeveloperMode () && ! tunes.isEmpty () )
	{
		m.addSeparator ();
		m.addItem ( "Copy CSV path", [ tunes ]
		{
			juce::StringArray	paths;

			for ( const auto& tune : tunes )
				paths.add ( filepaths::stripLocationMarker ( tune.toStdString () ) );

			juce::SystemClipboard::copyTextToClipboard ( paths.joinIntoString ( "\n" ) );
		} );
	}
}
//-----------------------------------------------------------------------------
