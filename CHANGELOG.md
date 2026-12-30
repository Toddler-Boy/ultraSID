# Changelog

Headline changes only: small fixes and internal work are not listed.

## 86.3.0

- Tunes render more than 10 times faster and start without a delay.
- The equalizer has a Reset button.
- EPIC is the default audio quality now.
- Links in the notes show the title of the tune they lead to, and a click finds it in
  the search.
- Five tunes that didn't play right are fixed.
- Catalysis and Church of 64 show their digis.

## 86.2.0 (2026-12-28)

- The notes are easier to read: a calmer look, and quotes name the tune they're about.
- Native Wayland support on Linux: ultraSID follows the display scale of your desktop,
  so it's no longer too small at 125% or 150%.
- On Linux, ultraSID adds itself to the app menu, with its icon.
- On Linux, tunes you add show up under Local right away, without a restart.
- Fixed a crash when starting ultraSID while it's already running. Thanks to Daniel
  Lundell.

## 86.1.2 (2026-12-27)

- Find similar tunes now goes by how a tune sounds, with new data for every tune in
  HVSC 86.
- Summer Song by Glenn Rune Gallefoss plays now, it was silent before.
- 25 more tunes carry the Winners tag, nine of them from 2026.

## 86.1.0 (2026-12-25)

- The sound follows your system's output device: connect headphones and the music
  moves to them, disconnect them and it comes back. With a device picked in the
  settings, ultraSID returns to it as soon as it's available again.
- ultraSID starts a lot faster. On some Windows computers, the first start after a
  reboot took over ten seconds, now the window is there in about half a second.
- A cover that only plays for a moment no longer names the whole tune: Empty Promises
  was listed as "One Horse Open Sleigh" because of its five-second intro.

## 86.0.0 (2026-12-25)

- Built for HVSC 86: 61,722 tunes, your collection updates itself.
- FM tunes: the SFX Sound Expander and the FM-YAM are emulated, so tunes that use an
  FM chip next to the SID play as intended.
- Tunes that the HVSC has moved keep their place in your playlists, likes and history.
- Export to MP3, at the best variable bitrate setting.
- A heart in the footer likes the playing tune.
- Local, a new search filter next to Gems and Winners, shows only the tunes you've added
  yourself.
- Tunes that talk without samples show their speech as a waveform, like 64 Forever and
  Ithaka.
- Find similar tunes: right-click any tune or subtune to find the tunes that sound like it.
- Search got a lot smarter: "hero" finds H.E.R.O., "turrican 2" finds Turrican II, a
  typo still finds the tune, results come in relevance order with the matched text
  highlighted, and has:digi, has:screenshot, is:ntsc, is:6581 or sids:2 narrow the
  list by what a tune is.
- stil: searches the STIL: stil:jarre lists every cover of his music, each row pointing
  at the subtune that plays it.
- Around 600 screenshots of demo scene productions, and tunes now show their loading
  screen by default.
- Drag a public DeepSID playlist link from the browser onto ultraSID and it becomes a
  playlist, in the order DeepSID shows it.

## 85.3.0 (2026-09-22)

- The CRT now has a browser and shows any C64 screenshot (320x200 or 384x272).
- Search is smarter about years: only 1982 to today and decades like "198?" filter by
  year, any other number is searched as text.
- Fixed the menu shadow covering the menu on Linux (Wayland).

## 85.2.5 (2026-09-20)

- Fixed the menus showing up black on macOS, the previous fix did not reach the
  release build.

## 85.2.4 (2026-09-19)

- Fixed the menus showing up black on macOS.

## 85.2.3 (2026-09-19)

- Fixed the auto-update on Windows. This version has to be downloaded and installed
  by hand once.

## 85.2.2 (2026-09-18)

- Search by year: "1987", "198?", "1985-1989", "-1990" or "1990-" narrows the results
  to those release years.
- A search word can be limited to one field with a prefix: name:, author:, path:,
  publisher: or year:. Quotes keep a phrase together.

## 85.2.1 (2026-09-17)

- Fixed a potential crash while closing ultraSID. The window now closes instantly.

## 85.2.0 (2026-09-17)

- Playlists sort by name, release, chip or length with a click on the column header.
  "Keep this order" in the playlist menu makes the sorting permanent.
- Playlists: the playlist menu can remove duplicates and shuffle the order.
- The update check can run at every start.
- Screen reader support: tune lists, the STIL subtune list, buttons, search results,
  playlist cards, tags and chip names are announced properly.

## 85.1.2 (2026-09-14)

- The equalizer moved from the settings page into a popup in the footer, next to the
  volume control (Ctrl+Shift+E or Ctrl+G toggles it).

## 85.1.1 (2026-09-12)

- Linux: fixed menus and dropdowns showing up as a black box under KDE Plasma.
- Fixed the HVSC update getting stuck on the progress page after it had finished.

## 85.1.0 (2026-09-10)

- Linux version, as an AppImage for Ubuntu 22.04 or later (and other distributions
  from that era on). Same features, same self-update as Windows and macOS.
- Repeat all now loops a single tune when no playlist is playing.
- Camera: a camera that fails to open is retried quietly, and one plugged in later is
  picked up.

## 85.0.2 (2026-09-07)

- Fixed some unexpected jumps in the playlist overview.

## 85.0.1 (2026-09-07)

- Fixed the last page not being restored at startup. It always landed on search.
- Chip profiles and bug reports without a portrait show a placeholder instead of
  nothing.
- Fixed a crash when the program was moved while running.

## 85.0.0 (2026-09-05)

- Initial release, built against HVSC 85.
- The High Voltage SID Collection installs itself and stays up to date. Nothing to
  download by hand.
- Search as you type: title, author or game, the whole collection narrows down while
  you type.
- STIL notes right next to what's playing: who wrote it, what it was for, what the
  author remembers.
- Playlists, favorites and history. Drag tunes in, drag them around, select a bunch
  at once.
- Scrubbing and song lengths: jump to any point, tunes end when they should.
- Title screens and game screenshots on an emulated CRT, matched to the tune. Nearly
  all screenshots come from Lemon64.com, with their kind permission.
- Live chip view: three voices, the filter and the digi samples on a chip you can
  see.
- Chip profiles for the most popular authors, so their tunes sound the way they did
  on their own C64. Several composers signed off on theirs.
- Same perceived loudness for every tune. Optional.
- Audio enhancements in three doses, Magic, Epic or Mythic: stereo width, delay,
  reverb and bass. Optional.
- Curated stereo placement for multi-chip tunes that suit it. Optional.
- No chip limit: exotic tunes play as written, even the ten-chip ones.
- Export to WAV, FLAC or OGG, single tunes or whole playlists, rendered in the
  background.
- Cycle-exact SID and CPU emulation, curated 6581 profiles, PAL and NTSC timing.
