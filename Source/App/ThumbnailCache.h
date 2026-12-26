#pragma once

#include <JuceHeader.h>

#include <chrono>
#include <optional>

#include "std_lime/lime_string_utils.h"

#include "ultra-shared/Video/VIC2_Render.h"

//-----------------------------------------------------------------------------

// Renders on its own low-priority thread, never competing with the message thread
class ThumbnailCache final : private juce::Thread, private juce::AsyncUpdater
{
public:
	ThumbnailCache ();
	~ThumbnailCache ();

	// The mip-map sharpening and saturation lift tuned for the VIC2 renders; anything
	// composed from them should use the same
	static constexpr gin::MipMap::Enhance	vic2Enhance { 1.0f, 1.0f };

	// this
	void reset ();
	void setCacheLimit ( const int maxEntries );

	// Renders in the background, onDefaultImageChanged tells when it is there
	void refreshDefaultImage ();
	std::function<void ()>	onDefaultImageChanged;

	// Use the returned reference immediately, never store it. It stays valid only while
	// nothing evicts or reassigns that entry
	[[ nodiscard ]] gin::MipMap& getThumbnail ( std::string_view tunename, const bool isNTSC, std::function<void()> callback = nullptr );

	// The same for one art file (Screenshots-relative name), whichever tune it
	// belongs to; the screenshot browser's rows
	[[ nodiscard ]] gin::MipMap& getArtThumbnail ( const std::string& artName, const bool isNTSC, std::function<void()> callback = nullptr );

	void removeCacheEntry ( const std::string& tunename );

	// A screenshot changed on disk: its own thumbnail and those of the tune it belongs to
	void removeArtEntries ( const std::string& artName );

	// Picture facts known once its thumbnail is cached: false, or unknown, before.
	// Only art thumbnails carry the analyzer's flags
	[[ nodiscard ]] bool isInterlaced ( const std::string& key ) const;
	[[ nodiscard ]] bool isScrolling ( const std::string& key ) const;
	[[ nodiscard ]] std::optional<uint16_t> getPictureFlags ( const std::string& key ) const;

	// Invalid until the first default image is rendered
	[[ nodiscard ]] juce::Image& getDefaultScreen () { return defaultScreen; }
	[[ nodiscard ]] int getCacheSize () const;
	[[ nodiscard ]] bool isDefaultImage ( const gin::MipMap& img ) const { return std::addressof ( img ) == std::addressof ( defaultImage ); }

	// Bumped by refreshDefaultImage, so consumers can drop baked copies
	[[ nodiscard ]] int getDefaultImageVersion () const { return defaultImageVersion; }

private:
	void clearCache ();
	void removeStaleEntries ();
	[[ nodiscard ]] bool hasCacheEntry ( const std::string& tunename );

	// The cache entry under key, rendered from artName when missing
	[[ nodiscard ]] gin::MipMap& getOrRender ( const std::string& key, const std::string& artName, const bool isNTSC, const bool analyze, std::function<void()> callback );

	struct CacheEntry
	{
		gin::MipMap	image;
		std::string	artName;
		std::chrono::steady_clock::time_point	lastAccess;
		bool	interlaced = false;
		bool	scrolling = false;
		std::optional<uint16_t>	pictureFlags;
	};

	[[ nodiscard ]] CacheEntry renderThumbnail ( VIC2_Render& vic2, const std::string& artName, const bool isNTSC, const bool analyze );
	[[ nodiscard ]] static juce::Image postProcess ( juce::Image img, const int reduceX, const int reduceY );
	[[ nodiscard ]] static juce::Image createImage ( VIC2_Render& vic2, const std::string& artName, std::optional<uint16_t>* pictureFlags );

	VIC2_Render::settings	vic2Set { .standard = VIC2_Render::settings::PAL, .contrast = 110.0f };
	VIC2_Render				vic2Thumb { false };
	VIC2_Render				vic2Job { false };	// The render thread's own renderer, lock-free

	mutable juce::CriticalSection	cacheCs;
	std::unordered_map<std::string, CacheEntry, lime::str::TransparentHash, std::equal_to<>>	cache;

	// One waiting render per key, newest at the back and taken first: what is on screen
	// renders before rows scrolled past. Guarded by cacheCs
	struct Request
	{
		std::string		key;
		std::string		artName;
		bool			isNTSC = false;
		bool			analyze = false;
		std::vector<std::function<void ()>>	callbacks;
	};

	std::vector<Request>	pending;

	// Above any screenful of thumbnails; older requests belong to rows scrolled past and
	// get asked again when their row comes back
	static constexpr size_t	maxPendingRenders = 200;

	void run () override;

	void renderDefaultImage ( const juce::String& layoutFile );

	// juce::AsyncUpdater: a new default image is ready
	void handleAsyncUpdate () override;

	int	cacheMaxEntries = 200;

	gin::MipMap	defaultImage;
	juce::Image	defaultScreen;
	int			defaultImageVersion = 0;

	// The layout to render the default image from, and the result on its way to the
	// message thread. Guarded by cacheCs
	std::optional<juce::String>	pendingDefault;
	gin::MipMap					renderedImage;
	juce::Image					renderedScreen;

	JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR ( ThumbnailCache )
};
//-----------------------------------------------------------------------------
