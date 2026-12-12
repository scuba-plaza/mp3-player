Screen catalogue
================

The 68 designed screens, S01 to S68, as text. They come from the "Ledger
dark screens" design boards (a claude.ai artifact of the owner, 68 design
pictures next to 68 simulator pictures) and are written here so an agent can
read, search and diff them. The pictures are not in the repository.

- docs/design/screens.json is the machine-readable list: id, name, board,
  layout, and the key script that reaches the screen.
- The key scripts are the lines of scenarios/screens.txt. Run them with the
  simulator to see what the code draws today:
  `.pio/build/simulator/program --scenarios scenarios/screens.txt out`
- DESIGN.md has the rules, tokens and geometry. This file only says what each
  screen contains.

Where the boards and the code disagree, the code is the current truth. Each
disagreement is listed once below, with what the board wanted, so that nobody
rebuilds something that was removed on purpose, or loses something that is
still wanted.

The boards were drawn with example data: 213 songs, 41 artists, 64 albums,
12 genres, 7 playlists, Aria Buds 2 as the connected headphones, Latin and
Arabic titles. Treat all names and numbers as placeholders.

I checked the code by reading it and looked at the design pictures and a
sample of the simulator pictures on the boards. I did not build the simulator
for this file. The simulator pictures on the boards were taken before commit
cea0c3d: they still show the key hints, so they are older than the code and
cannot be used to say what the code draws today. They show none of the
glyphs below either.


Board and code differences
--------------------------

Outdated: the code is right.

1. Key hints. The boards show text that explains keys: "then press Center to
   check again" (S02), "then press Center to scan again" (S03), the row detail
   "Center connects" (S64), "New, Center pairs" (S65), "Press Back to cancel"
   (S66), "then press Center to try again" (S67). Commit cea0c3d
   removed all of them on purpose. The code says "Connected", "Paired" or
   "New" on Bluetooth rows and has no sentence about keys on any screen. Do
   not bring the hints back. Issue #2 asks for designs that carry the
   meaning without text.

Design the code does not have yet. These appear only on the design side of
the boards. In the eight simulator pictures I opened (S01, S02, S12, S27,
S33, S34, S48, S64) none of them is drawn, and no commit, branch or asset in
the repository has them. The owner's earlier intent; ask before
treating it as settled.

Glyphs the code does draw, all from lv_font_montserrat_12 as LV_SYMBOL_*:
Bluetooth (status header), play, pause and next (Now playing state line, the
"Now playing" strip on the main menu), chevron (Menu rows), speaker (volume
panel). There is no other icon font, glyph asset or image in src/ui.

Glyphs on the boards that the code does not have:

2. Message screens: a 24 px outline glyph above the heading, with heading and
   body left-aligned at the edge margin instead of centred. Music note on
   S01, S03 and S18, SD card on S02, power on S08, queue list on S33,
   Bluetooth on S66 and S67. The code draws heading and body only, centred
   (empty_state).
3. Tile glyphs, drawn on a tinted tile where an item has no cover:
   - music note for a genre: S12, S16, S24, S41
   - list lines for "All songs": S14, S18; for the Songs and Playlists
     context menus: S45, S47
   - record for Albums: S46
   - sun for Brightness: S48
   - Bluetooth symbol for a device: S49, S50, S57
   - repeat arrows: S51
   - moon for Sleep timer: S52
   - sort arrows: S53, S54, S55, S56
   - queue list: S58
   The code draws a plain neutral tile or the cover mosaic there.
4. Toast glyph, left of the text: queue-add on S34, Bluetooth on S35 and
   S68, power on S36, moon on S37. The code toast is text only.
5. Bluetooth list S64, S65: a Bluetooth glyph on every device row and a plus
   on "Scan for new devices". The code uses the Cover row look with a
   neutral tile on every row.
6. Now playing: a repeat glyph on the state line for the repeat mode (S27)
   where the code writes "Repeat 1", "Repeat all" or "Shuffle"; a
   double-arrow glyph for seeking (S30) where the code uses LV_SYMBOL_NEXT.
   Play, pause and volume glyphs on the boards are the ones the code has.

Other differences that are not glyphs:

7. Starting. S01 shows a progress bar and "Reading 213 songs from the card".
   The code shows "Reading songs from the card" and no bar.
8. Powering off. S08 says "Your place in <song> is saved." The code body is
   empty.
9. Info pages. S63 About lists Version, Card, Free and Battery; the code
   lists Version and Battery. S62 Library lists Updated as a date; the code
   has no such row. Card size, free space and update date are not read by
   the firmware today.

Everything else on the boards matches the code in structure, text and order:
main menu, lists, pages, details rows, queue, the letter grid and its footer,
now playing, volume panel, context menus and their rows, choice pages,
confirm pages, settings, brightness, screen off.


Layout names
------------

Message, MainMenu, List, Page, MenuPage, NowPlaying, LetterJump, Off are
core::Layout values, described in DESIGN.md.


Start
-----

| ID  | Screen | Layout | Contents |
|-----|--------|--------|----------|
| S01 | Starting | Message | Header "Connecting…". Heading "Loading library", body "Reading songs from the card". Board adds a glyph and progress bar. |
| S02 | No memory card | Message | Heading "No memory card", body "Insert the microSD card with your music." |
| S03 | No library found | Message | Heading "No library found", body "Copy your music library to the card." |
| S04 | Main menu | MainMenu | "Now playing" strip (cover, song title, play glyph) above rows Songs, Artists, Albums, Genres, Playlists, Settings with counts. First row focused. |
| S05 | Main menu, strip in focus | MainMenu | Same, the strip filled with the tint and focused, reached by Up from Songs. |
| S06 | Main menu, nothing playing | MainMenu | No strip. Songs focused, filled with the neutral tint (off-white). |
| S07 | Screen off | Off | Black, nothing drawn, no header. |
| S08 | Powering off | Message | Heading "Powering off". |


Library
-------

| ID  | Screen | Layout | Contents |
|-----|--------|--------|----------|
| S09 | Songs | List | Title bar "Songs", position "n / total". Large Cover rows: cover, title, artist. |
| S10 | Artists | List | Title bar "Artists". Rows: cover or mosaic, name, "n songs". |
| S11 | Albums | List | Rows: cover, album, artist. |
| S12 | Genres | List | Rows: tile, genre, "n songs". |
| S13 | Playlists | List | Rows: 2 x 2 mosaic of covers, name, "n songs". |
| S14 | Artist | Page | Strip: name, "Artist, n songs". First row "All songs" with count, then the albums, Large Cover rows. |
| S15 | Album | Page | Strip: album, "Album, n songs". Medium Track rows: number, title, duration. |
| S16 | Genre | Page | Strip: genre, "Genre, n songs". Songs with cover, title, artist. |
| S17 | Playlist | Page | Strip with mosaic: name, "Playlist, n songs". Songs with cover, title, artist. |
| S18 | Playlist with no songs | Page | Strip, then Empty "No songs yet" / "Add songs to this playlist on your computer, then copy the library again." |
| S19 | Letter jump | LetterJump | Title "Jump to letter", position text is the list name. 7 columns of A to Z then #. Focused cell filled with the tint, letters with no entries dimmed. Footer: big letter, "n songs" or "n names", two preview rows. |
| S20 | Fast scroll | List | Held Up or Down: the same list with the letter bubble at the bottom right. |
| S21 | Song details | Page | Strip "Song details". Details rows: Artist, Album, Genre, Track "n of m", Length, Added. |
| S22 | Album details | Page | Artist, Songs, Length, Genre, Released, Added. |
| S23 | Artist details | Page | Songs, Albums, Length, Genre. |
| S24 | Genre details | Page | Songs, Artists, Albums, Length. |
| S25 | Playlist details | Page | Songs, Length, Made on "Computer", Order "As made". |


Now playing
-----------

| ID  | Screen | Layout | Contents |
|-----|--------|--------|----------|
| S26 | Now playing | NowPlaying | Background is the 14 percent tint. Cover 104 px at the left, artist and genre at the right, 32 px title, state line "Playing" with glyph, progress bar and elapsed and remaining times. |
| S27 | Latin song, Repeat all | NowPlaying | Same with a Latin title and the repeat mode at the right of the state line. |
| S28 | Long title | NowPlaying | Title too wide for one line at 32 px drops to 22 px on two lines. Arabic example, cover present. |
| S29 | Paused | NowPlaying | State "Paused" with the pause glyph. |
| S30 | Seeking | NowPlaying | State "Seeking", thicker bar with a round knob. |
| S31 | Volume | NowPlaying | Volume panel at the bottom replaces the progress bar for 1.5 s: speaker glyph, track, number 0 to 100. |
| S32 | Queue | List | Title "Queue", position "n / total". Rows: playing song ("Playing now"), queued songs ("Queued"), a Label row "Next from <source>", then the rest with artist. |
| S33 | Queue, nothing after this song | List | Playing row, then Empty "Nothing is next". Board has a glyph and the sentence "Use Play next or Add to queue to line up more songs." (a hint, see difference 1; issue #2). |
| S34 | Added to queue | List | Songs list with the toast "Added to queue". |
| S35 | Headphones disconnected | NowPlaying | Header shows "No headphones" and a dimmed Bluetooth symbol; toast "Headphones disconnected". |
| S36 | Low battery | NowPlaying | Header battery 10 percent in ink; toast "Battery low: 10%". Same at 5 percent. |
| S37 | Sleep timer ended | NowPlaying | Paused, toast "Sleep timer ended". |
| S68 | Play refused | List | Songs list, header "No headphones", toast "Connect headphones to play". |


Context menus
-------------

Subject strip (cover or mosaic, title, kind line) then Menu rows, then a rule,
then the player group Repeat and Sleep timer with their values and chevrons.

| ID  | Screen | Kind line | Rows before the group |
|-----|--------|-----------|-----------------------|
| S38 | Song | "Song" | Play next, Add to queue, Go to album, Go to artist |
| S39 | Album | "Album" | Play album, Play next, Add to queue, Go to artist |
| S40 | Artist | "Artist" | Play all, Play next, Add to queue |
| S41 | Genre | "Genre" | Play all, Play next, Add to queue |
| S42 | Playlist | "Playlist" | Play, Play next, Add to queue |
| S43 | Playing song | "Song, now playing" | Go to album, Go to artist, Details, Queue |
| S44 | Queued song | "Song, in the queue" | Remove from queue, Go to album, Go to artist, Clear queue |
| S45 | Songs row | "List, n songs" | Sort (value "A to Z"), Play all |
| S46 | Albums, Artists, Genres | "List, n albums" | Sort (value) |
| S47 | Playlists | "List, n playlists" | none, only the group |
| S48 | Setting | "Setting, 60%" | Reset to default |
| S49 | Paired device | "Device, paired" | Connect, Forget device |
| S50 | Connected device | "Device, connected" | Disconnect, Forget device |

Choice pages: strip with title and a sentence, Choice rows with a radio ring
at the right, the current value marked, optional hint under a row.

| ID  | Screen | Title, strip sentence | Rows |
|-----|--------|-----------------------|------|
| S51 | Repeat | "Repeat", "Applies to every list" | Repeat off "Stop after the last song"; Repeat 1 "Loop the current song"; Repeat all "Loop the whole list"; Shuffle "Random order, never stops" |
| S52 | Sleep timer | "Sleep timer", "Pauses after the time" | Off, 15 minutes, 30 minutes, 45 minutes, 1 hour, End of song |
| S53 | Sort songs | "Sort songs", "Songs list" | A to Z, Artist, Recently added, Release year |
| S54 | Sort albums | "Sort albums", "Albums list" | same four |
| S55 | Sort artists | "Sort artists", "Artists list" | A to Z, Most songs |
| S56 | Sort genres | "Sort genres", "Genres list" | A to Z, Most songs |

Confirm pages: strip, a wrapped note, then Cancel (first, focused) and the
action.

| ID  | Screen | Strip | Note | Rows |
|-----|--------|-------|------|------|
| S57 | Forget device? | "Forget device?", device name | "You will need to pair it again before it connects." | Cancel, Forget device |
| S58 | Clear queue? | "Clear queue?", "n songs after this one" | "Everything after the current song is removed." | Cancel, Clear queue |


Settings and Bluetooth
----------------------

| ID  | Screen | Layout | Contents |
|-----|--------|--------|----------|
| S59 | Settings | List | Medium Menu rows with values and chevrons: Bluetooth (device), Brightness (60%), Screen off (30 s), Library (n songs), About. |
| S60 | Brightness | List | Choice rows: 20%, 40%, 60%, 80%, 100%. |
| S61 | Screen off | List | Choice rows: 15 s, 30 s, 1 minute, 2 minutes, Never. |
| S62 | Library | List | Small Details rows: Songs, Artists, Albums, Genres, Playlists; the board adds Updated. |
| S63 | About | List | Small Details rows: Version, Battery; the board adds Card and Free. |
| S64 | Bluetooth | List | Large rows: each device with "Connected" or "Paired", then "Scan for new devices". |
| S65 | Bluetooth, scanning | List | Paired devices, found devices with "New", last row "Scanning…" as a dimmed Label. |
| S66 | Connecting | Message | Header "Connecting…". Heading "Connecting", body is the device name. |
| S67 | Couldn't connect | Message | Heading "Couldn't connect", body "Check that the headphones are on and close by." Header "No headphones". |
