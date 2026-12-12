UI design guide
===============

For agents and people adding or changing screens. Everything here was read
from the code at the time of writing; where the code and this file disagree,
the code wins and this file is wrong. Things the code does not settle are
listed under "Open" at the end, not guessed.

Read this before touching src/ui/ or the describe() functions in
src/core/app.hpp.


Rules that are settled
----------------------

1. Display: 240 x 280 px, 1.69" ST7789V3, RGB565, dark. Non-touch, no rotary
   encoder. Ten inputs only: Up, Down, Left, Right, Center, Back, Context,
   Volume up, Volume down, Power (core::Key). Do not design for anything else.
2. The look is "Ledger dark": near-black ground, off-white ink, thin rules
   between rows, one accent colour per screen taken from the cover art.
3. Cover art is mandatory in the design. Every song, album, artist, genre and
   playlist row has a cover tile; when there is no cover the tile is drawn as
   a plain neutral square, never left out. Artists, genres and playlists show
   the mosaic of their covers (GENMOS.BIN for genres). The one exception is a
   glyph the design boards show on the tile: the "All songs" row, the strip of
   a context menu, a choice page, a confirm page, an empty playlist or the
   genre details, and a genre whose mosaic cannot be read (core::Icon; the
   mosaic, when there is one, wins over the glyph in ui::tile()).
4. The status header (Bluetooth device and battery) is on every screen except
   Layout::Off, which is fully black. Content starts below it.
5. Context replaces Home. There is no Home key. The Context key opens the
   context menu of the focused thing and closes it again. A long press of
   Back goes to the main menu.
6. No on-screen text explains keys or how to operate the player ("press
   Center to ..."). Commit cea0c3d removed all of it. A screen must carry its
   meaning in its layout and focus. Issue #2 lists four screens that suffer
   from this and need a design that does not bring the text back.
7. The interface is English only. The library (titles, artists, albums,
   genres, playlists) may be English or Arabic. No transliteration of
   library text, and Arabic is shaped and ordered but never mirrors the
   layout: labels, rows and icons stay where they are, text stays
   left-aligned.
8. Code style of this repository: no comments, braces on every if, while and
   for. Copy the style of the neighbouring files.
9. The name of the stock player this replaces must not appear on any
   screen, in any string, font or asset.


How a screen gets on the display
--------------------------------

    key press -> core::route() -> Command -> App::dispatch() -> App state
    App::view() -> core::View -> ui::Renderer::render() -> ui::Scene parts
    -> components (LVGL objects) -> flush

- src/core knows nothing about LVGL. It turns keys into a plain value, the
  View (src/core/view.hpp). All wording, counts, ordering and focus are
  decided there.
- src/ui turns a View into LVGL objects and nothing else. It never decides
  what a screen says, only how it looks.
- The Renderer skips an equal View. It rebuilds nothing when the Layout is
  the same: Scene keeps one slot per Part and replaces only parts that
  compare unequal. This is why a cursor move sends only two rows and the
  title bar to the panel (tested in test/test_render).

Consequences for any change:

- Every Part struct and every field of View and ViewRow needs
  `operator==`. A field left out of the comparison shows stale pixels.
- Parts are placed in a fixed order per Layer. Inserting a part in the
  middle of a layout shifts every later slot and repaints them; append or
  keep the order stable.
- Pixels come from core::View only. Do not read App or Library state inside
  src/ui.


Screen catalogue
----------------

docs/design/SCREENS.md lists the 68 designed screens (S01 to S68) with their
contents, and where the original design boards differ from the code.
docs/design/screens.json is the same list for tools: id, name, board, layout
and key script. The key scripts are the lines of scenarios/screens.txt. When
you add or change a screen, update both files and the scenario.


Files
-----

    src/core/view.hpp       View, ViewRow, Layout, RowLook, RowSize
    src/core/icon.hpp       Icon: the glyphs the UI can draw
    src/core/tint.hpp       palette, Tinted, mix, contrast
    src/core/router.hpp     Screen, Command, route(): key -> command
    src/core/key.hpp        Key, Press
    src/core/key_recognizer.hpp  short, long (500 ms), repeat (125 ms)
    src/core/navigation.hpp stack of screens; home() keeps the root
    src/core/menu.hpp       context menu: Topic, Action, MenuPage, Menu
    src/core/app.hpp        App: AppScreen variant, act(), describe()
    src/ui/theme.hpp        sizes, Color to lv_color_t, font declarations
    src/ui/components.cpp   box, text, status_header, title_bar, strips,
                            row_box and every RowLook
    src/ui/icon.cpp         ui::icon(): the stroke list of every Icon
    src/ui/scene.cpp        one paint() per Part
    src/ui/render.cpp       compose(): Layout to Parts, background colour
    src/ui/covers.cpp       cover cache (96 entries) from the library
    src/ui/text_font.cpp    "tall" font swap for text with marks
    scripts/fonts.sh        builds src/ui/fonts/*.c from IBM Plex
    scenarios/screens.txt   key script that reaches each designed screen


Screens
-------

Each AppScreen in app.hpp is described into one Layout. A new screen is a
new AppScreen alternative with an act() and a describe().

| AppScreen            | Layout    | Rows                                   |
|----------------------|-----------|----------------------------------------|
| MainMenuScreen       | MainMenu  | 6 rows, Small, RowLook::MainMenu       |
| ListScreen (top)     | List      | Large, Cover; Medium, Track in songs   |
| ListScreen (parent)  | Page      | strip + members, same looks            |
| DetailsScreen        | Page      | Small, Details                         |
| LetterScreen         | LetterJump| 7 x 4 grid of A-Z and #                |
| NowPlayingScreen     | NowPlaying| no rows                                |
| QueueScreen          | List      | Large, Cover, plus a Label row         |
| SettingsScreen       | List      | Medium, Menu, with chevrons            |
| ChoiceScreen         | List      | Medium, Choice (brightness, screen off)|
| InfoScreen           | List      | Small, Details (About, Library)        |
| BluetoothScreen      | List      | Large, Cover look, last row action     |
| ConnectScreen        | Message   | Empty text only                        |
| context menu         | MenuPage  | strip + Menu or Choice rows            |
| Message (App state)  | Message   | Loading, No card, No library, Powering off |
| screen off           | Off       | black, nothing drawn                   |

Layouts, from the code in render.cpp:

- Message: one left-aligned Empty (24 px glyph, heading, wrapped body) from
  y 78. Empty states on List and Page layouts use the same block below the
  rows.
- MainMenu: optional "Now playing" strip at y 34 (52 px, tinted, focusable
  with Up from the first row), then rows.
- List: title bar (y 32, 34 px, left title, right "n / total"), rows from
  y 68.
- Page: subject strip at y 34 (46 px, tinted surface, cover tile, name,
  kind line), rows from y 80. Used when the screen is about one item.
- MenuPage: subject strip, optional wrapped note, rows, an optional thin
  separator before the player group (view.group_at).
- NowPlaying: cover 104 px, artist and genre on the right, 32 px title
  (falls to 22 px on two lines when too wide), state line, progress bar at
  y 238. Hidden under the volume panel while it is shown.
- LetterJump: title "Jump to letter", grid, footer with the focused
  letter, count and two preview rows.
- Off: black, no header.


Layers and overlays
-------------------

Scene stacks five layers, drawn bottom to top:

    Content, Header, Bubble, Volume, Toast

- Header: always, except Off. 14 px from the edge, 18 px tall at y 12.
  Bluetooth symbol and device name on the left (or "No headphones", dimmed),
  battery icon and percent on the right. At 10 percent or less the battery
  turns ink instead of secondary.
- Bubble: the large letter at the bottom right while fast-scrolling a top
  level list sorted A-Z (not playlists), the same lists that allow letter
  jump.
- Volume: panel at the bottom, 36 px, shown for 1500 ms after a volume key.
- Toast: one-line pill at the bottom, 1500 ms (App::overlay_ms), set with
  App::show(). Used for battery warnings at 10 and 5 percent, "Added to
  queue", "Headphones disconnected", "Connect headphones to play", "Sleep
  timer ended" and a setting reset. A toast may carry a 16 px glyph
  (View.toast_icon). Use it for transient results, never for instructions.

Overlays are fields on View (volume, toast, bubble). To add an overlay, add
a Part, a Layer entry and a field, and keep it above Content.


Colour
------

Colours are defined once in core::palette (tint.hpp) and mirrored into
ui::theme as lv_color_t.

| Name       | Value   | Use                                         |
|------------|---------|---------------------------------------------|
| ground     | #121413 | background of every screen but Now playing  |
| ink        | #F0EFE8 | primary text, title rule                    |
| secondary  | #A3A7A2 | second lines, header, timestamps            |
| rule       | #2B2E2C | row separators, toast and volume panels     |
| inactive   | #5E625D | disabled letters, disconnected Bluetooth    |
| on_tint    | #101211 | text on a focused (tint-filled) row         |
| neutral    | #F0EFE8 | tint when there is no cover                 |

Tint. Every cover has a tint stored on the card (TINTS.BIN, see
docs/card-format.md). core::tinted(tint) derives the rest:

- surface: tint at 20 percent over ground (strips)
- now_playing: tint at 14 percent over ground (Now playing background)
- secondary: ink at 68 percent over surface (text on strips)
- progress_track: ink at 18 percent over ground

Focused rows are filled with the full tint and use on_tint text. View.tint is
set per screen: the cover of the item the screen is about, or of the focused
row (focus_tint), or of the playing song, or neutral. The card guarantees
4.5 : 1 contrast for dark text on the tint and for secondary text on surface;
new colour uses must keep that, and core::contrast exists to test it.

Never write a colour literal in src/ui. Add it to palette and theme.


Geometry
--------

All numbers live in ui::theme (theme.hpp): edge margin 14, header at 12,
title bar at 32, strip at 34, list from 68. Row heights: Small 30, Medium 40,
Large 48, Label 24. The list area is 280 - 68 = 212 px, and
App::visible_rows() divides it by the row height; rows are drawn one extra
so the next one peeks in. Keep core and ui in agreement: App has its own copy
of the row heights (row_pixels) and of list_height.

Cover edges are fixed by the card format: 22, 32, 36, 38 and 104 px
(COV22, COV32, COV36, COV38, COV104). The theme names are list_cover 38,
strip_cover 32, main_strip_cover 36, now_playing_cover 104, and 22 for letter
previews. A cover at a new size needs a new file in music-manager and the
card format, not just a constant here.


Typography
----------

IBM Plex Sans, generated by scripts/fonts.sh into src/ui/fonts. Every Latin
font falls back to a matching IBM Plex Sans Arabic size, so mixed text works
in one label. Sizes in use:

| Font             | Where                                         |
|------------------|-----------------------------------------------|
| plex_12          | header, row hints, timestamps, Label rows     |
| plex_13          | second lines, counts, state, toast, body      |
| plex_14          | main menu counts, wrapped note                |
| plex_16_medium   | row titles                                    |
| plex_17_medium   | artist on Now playing                         |
| plex_18_semibold | strip title, empty heading, disabled letters  |
| plex_18_bold     | enabled letters in the letter grid            |
| plex_20_medium   | main menu rows, "Now playing"                 |
| plex_20_bold     | title bar                                     |
| plex_22_bold     | long song title, letter footer                |
| plex_28_bold     | bubble letter                                 |
| plex_32_bold     | song title                                    |

Rules:

- Create text only through ui::text() (components.hpp). It picks the "tall"
  variant when the string contains two-byte UTF-8, so Arabic marks and
  accented Latin are not clipped, sets base direction to automatic and
  alignment to left.
- Single-line labels use line_label(): fixed width, dot ellipsis. Wrap only
  where the layout already allows it (note, empty body, artist, genre).
- Size a label with text_height(), not font.line_height, whenever the text
  may be non-Latin.
- Latin range is U+0020-007E, U+00A0-017F, the ellipsis and the minus sign.
  Any new character in an interface string needs a glyph in every font;
  test/test_glyphs checks it. Do not add Arabic strings to the interface.
- Symbols (Bluetooth in the header, play, pause, next, chevron, volume) come
  from lv_font_montserrat_12 as LV_SYMBOL_*.
- Every other glyph is a core::Icon (src/core/icon.hpp) drawn as strokes on a
  24 unit grid by ui::icon() (src/ui/icon.cpp), in any size and colour. To add
  one: add the enumerator before Icon::Count and its stroke list. test_render
  draws every icon below Count, so the new glyph is checked without a new test.


Rows
----

A row is a core::ViewRow with a RowLook. A look is a case in fill_row()
(components.cpp).

| Look     | Shape                                                        |
|----------|--------------------------------------------------------------|
| Cover    | 38 px tile, 16 title, 12/13 detail; for Large rows           |
| Track    | number, title, duration; for Medium rows in an album         |
| MainMenu | 20 title, count at the right; Small                          |
| Menu     | title, optional hint, value, chevron; no bottom rule         |
| Choice   | title, optional hint, radio ring at the right; no bottom rule|
| Details  | label (13, secondary) and value (16) in two columns          |
| Label    | 12 secondary caption at the bottom of a 24 px row            |
| Device   | 16 px bare glyph, 16 title, optional 12/13 detail; Bluetooth |

Cover, Track, MainMenu, Details and Device get a 1 px rule underneath. Menu and
Choice do not. Focus fills the whole row with the tint.

To add a look: add the enumerator, a case in fill_row(), the rule decision
in row_box(), and a row in a scenario. Prefer an existing look; most screens
need only a different RowSize and different strings.


Input
-----

All routing is in router.hpp (route()), per Screen kind. Do not read keys
anywhere else.

| Key        | Browsing                     | Now playing          | Menu page   | Letter jump |
|------------|------------------------------|----------------------|-------------|-------------|
| Up / Down  | row; held: fast scroll       | volume               | row         | letter row  |
| Left       | open letter jump             | previous; held: seek | none        | letter left |
| Right      | open details                 | next; held: seek     | none        | letter right|
| Center     | activate; long: context menu | play or pause; long: context menu | activate | activate |
| Back       | back; long: main menu        | same                 | previous page, then close | same as Browsing |
| Context    | open context menu            | open context menu    | close menu  | open context menu |
| Vol +/-    | volume overlay               | volume overlay       | same        | same        |
| Power      | short: screen off or on; long: power off | same     | same        | same        |

- Message screens react only to Center (retry loading; ignored while
  powering off) and a long Power.
- With the screen off, volume keys still work; a long volume key skips
  track.
- Held Up and Down fast-scroll only in ListScreen; elsewhere they step one
  row at a time.
- Every screen must be completable with these keys alone. If an action has
  no home, put it in the context menu (menu.hpp): add a Topic or an Action,
  then handle it in App.
- Always provide a way back: Back must leave any screen you add, and the
  main menu must stay reachable by a long Back.

The context menu content is data: context_page() builds the rows from the
Subject, always ending with the player group (Repeat, Sleep timer).
Choice pages (Repeat, Sleep, Sort) and Confirm pages (Clear queue, Forget
device) are PageKinds; a confirm page lists Cancel first so the first row is
the safe one.


Wording
-------

- Sentence case, short. Titles are nouns: "Songs", "Settings".
- Counts use songs_text(): "1 song", "n songs". Durations use clock() and
  length_text(); the minus sign (U+2212) marks time left.
- Empty states are a short heading and one sentence of what is the case,
  not what to press.
- Names that come from the library are shown as stored. Never add, rewrite
  or transliterate them.


Adding or changing UI
---------------------

New screen:

1. Add the AppScreen struct and push it from the parent act().
2. Add act(Screen&, Command) for the commands it uses; route() already
   yields the commands, so add keys there only if a new Command is needed.
3. Add describe(const Screen&, View&). Choose a Layout, RowSize and RowLook
   from the tables above; set view.focus, view.tint, view.empty when there
   are no rows.
4. If the layout is new, add the Part structs, paint() overloads and the case
   in compose().
5. Add a line to scenarios/screens.txt that reaches the screen, and look at
   the picture the simulator renders.
6. Add or extend tests (see below).

Change to an existing look: edit components.cpp or scene.cpp and the theme
number, not a copy of the number. Run the scenarios and compare the
rendered pictures before and after.

Do not: draw from App code, branch on hardware in src/ui, add timers to the
renderer (time-based state belongs in App, like volume_until_ and
toast_until_), or keep LVGL pointers across renders (Scene owns them).


Checking a change
-----------------

    pio test -e test -e test_ui
    pio run -e simulator -t exec
    .pio/build/simulator/program --scenarios scenarios/screens.txt out

- scenarios/screens.txt renders one picture per designed screen on a fake
  clock without a window. Look at the ones your change touches, and at the
  Arabic card (fixtures/arabic-card) for any text change.
- test_render checks that unchanged views send nothing, that small changes
  send small areas, and that step-by-step drawing equals drawing from
  scratch. A new Part must keep these tests green.
- test_glyphs checks that every interface and library character has a glyph
  in every font.
- test_menu, test_router, test_app cover the logic side: add cases there for
  new commands, screens and menu rows.

Hardware behaviour of the display is recorded in docs/hardware-tests.md.
Treat anything not recorded there as untested on the real panel.


Open
----

These are not settled by the code or the project decisions. Do not invent an
answer in a change; ask.

- The style is called "Ledger dark v1.5b Page" in the project notes. None of
  that name is in the repository, and Layout::Page here means a screen with
  a subject strip, not the style. Whether the repository should carry the
  design source (mockups) is undecided.
- Screens without a key-hint-free design: no memory card, no library found,
  could not connect, empty queue (issue #2). Proposals must be shown before
  implementing.
- Page layouts (details, album, artist, genre, playlist) have no
  "n / total" indicator; only top-level lists and the queue do.
- Many pixel positions are literals in scene.cpp and components.cpp (for
  example 38, 148, 152, 206, 72, 186, 214 and the 130 px side column), not in
  theme.hpp. Moving them into the theme is wanted but not done.
- The Now playing screen shows no queue position, volume level at rest, or
  battery beyond the header; whether it should is undecided.
- Letter jump knows A-Z and #. How Arabic titles are bucketed is decided by
  the card, and the interface has no Arabic letters.
- Storage other than SD is undecided, so no screen may assume it.
- Settings has five entries (Bluetooth, Brightness, Screen off, Library,
  About). Anything new there, such as equaliser or sleep defaults, is not
  designed.
- The context menu opens from a short Context and from a long Center. The
  design does not say whether both should stay.
- Hardware: current firmware on the real panel with real buttons is thinly
  tested (docs/hardware-tests.md). Colours and contrast are known from the
  simulator render, not from the physical module.
