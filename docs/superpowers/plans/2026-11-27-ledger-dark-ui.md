# Ledger dark UI: implementation plan

## Context

The design "Pocket player UI / Ledger dark" (a canvas of 9 boards, 68 screens and states at 240 × 280 px, the key map, the playback rules and a data list for the library tool) has to become the UI of this player. Today the repo is a 500-line proof of concept: an ESP32-C3 firmware that sends `UP`/`DOWN`/`LEFT`/`RIGHT` lines over USB serial, and an LVGL 9.6 + SDL simulator with a two-row placeholder menu.

The design is a contract between three things, and none of them is ready:

| Needs | Today |
|---|---|
| 10 keys with short, long and repeat presses | 4 keys, press only |
| A library on the card: records, order files, letter index, covers in five sizes, tints, Arabic text in logical order | `music-manager` writes MP3 files, tags, `cover.jpg` and `.m3u8` playlists, and nothing else |
| Queue, repeat, shuffle, sleep timer, Bluetooth, settings, persistence | none |

## How this plan is to be executed

- **Use the `tdd` skill for every step.** Each milestone below lists the first failing tests. Write one test, watch it fail, make it pass, then move on.
- **Use the `laws-of-simplicity` skill for every design choice.** Reduce first: one list component, one menu-page model and one key-routing table serve all 68 screens. Organize, then hide what is not needed. Do not add a setting, layer or abstraction that a screen in the design does not ask for.
- Code conventions from the user: no comments in code, and never `any` in TypeScript.
- Nothing is committed or pushed until asked. Work happens on `claude/awesome-pascal-c1hawj` in this repo; `music-manager` is read-only from this session until it is attached with push access.

## Decisions already made

1. First deliverable is the **UI in the desktop simulator**, reading a real card folder. Playback, Bluetooth, battery and the display driver sit behind small interfaces with fakes.
2. The final chip is an **ESP32-WROVER**. It has classic Bluetooth (A2DP source for headphones, which the C3 cannot do) and PSRAM, so a 134 KB frame buffer is not a problem. Firmware bring-up is a separate, later plan; this plan only keeps `core/` free of Arduino and LVGL so it ports unchanged.
3. The library format is defined by this repo, not by `music-manager`: the design says the player must not depend on a particular music manager.

## What the design asks for (the parts that drive the work)

- **Keys:** Up, Down, Left, Right, Center, Back, Context, Vol +, Vol −, Power. Long press 500 ms. Key meaning depends on the screen type (browsing, now playing, menu page, letter jump). The key map table on the "Buttons and behavior" board is the specification for the router.
- **Screens:** start-up (S01–S08), library (S09–S25), now playing and queue (S26–S37, S68), context menus (S38–S58), settings and Bluetooth (S59–S67). Status header on every screen. Toasts and the volume bar draw over the current screen.
- **Components:** three row heights (30, 40, 48 px), list row with cover and two lines, menu row, subject strip, details row, letter grid, letter bubble, progress bar, volume bar, toast, empty state.
- **Colour:** fixed ground and ink, plus one tint per cover that drives focus bars, subject strips and the Now playing ground.
- **Text:** IBM Plex Sans (Latin) and IBM Plex Sans Arabic. Arabic never mirrors the layout. Digits are Western.
- **Playback rules:** starting a song replaces the queue with the rest of its list; Play next; Add to queue goes after hand-queued songs; Repeat is global; Shuffle never stops; sleep timer; headphones lost pauses; power off saves the position.

## Architecture in `mp3-player`

Keep the three layers the repo already has, and add one:

```
src/core/       pure C++23, no LVGL, no Arduino, unit-tested on the host
src/ui/         LVGL views and components; no logic beyond drawing and forwarding keys
src/platform/   interfaces + fakes: Clock, Card (files), Audio, Bluetooth, Battery, Storage
src/simulator/  SDL window, keyboard map, scenario runner, screenshot mode
src/device/     firmware (later plan)
```

`core/` grows these units, each small and independently testable:

| Unit | Responsibility |
|---|---|
| `key`, `key_recognizer` | 10 keys; turns down/up edges and timestamps into Short, Long and Repeat events |
| `library` | read-only view of the card index: counts, rows, orders, letter index, details |
| `queue` | current song, hand-queued marker, Play next, Add to queue, replace on start, Repeat 1 / all / Shuffle, previous-restarts-after-3 s |
| `player` | play state, position, sleep timer, headphones-lost rule; talks to `Audio` |
| `menu_page` | subject strip + actions + the player group, built per subject type from data |
| `router` | `(screen kind, key event) -> command`, one table copied from the key map board |
| `navigation` | screen stack, Back, hold Back to main menu, menu open/close rules |
| `tint` | mix, contrast ratio, 20% / 14% derived colours |
| `settings`, `session` | brightness, screen-off time, per-list sort, queue, position, Bluetooth pairings; saved through `Storage` |

`ui/` stays thin:

- **One `RowList` component** draws every list screen. Rows have a fixed height, so it creates only the visible rows plus one and refills them as focus moves. That gives virtual scrolling for free and is the same shape the device needs for cover pre-decoding.
- **One `MenuPageView`** draws every context page, choice page and settings page from a `menu_page` value.
- Components are the ones listed on the Foundations board; their sizes are constants in `ui/theme.hpp` transcribed from that board.
- LVGL focus groups are not used for navigation. `router` decides, `RowList` draws the focus bar. This replaces the current `move_focus` code in `src/ui/menu.cpp`.

## The card format (the contract)

Written once in `docs/card-format.md` in this repo, before either side is built. Principles:

- Binary, little-endian, fixed-size records plus a string pool, so the player reads only what is on screen and never parses text. A JSON library would not fit the device's RAM at a few thousand songs.
- Display strings are UTF-8 in logical order. The player shapes Arabic and lays out right-to-left runs with LVGL's own bidi and Arabic processing, and its fonts carry the Arabic glyphs. Latin sort spellings decide the order files and are never shown.
- Everything in the "From the library tool to the card" table on the last board has a file: track records, orders (songs and albums: A–Z, artist, recently added, release year; artists and genres: A–Z, most songs), letter index per A–Z order, counts and lengths, playlists, covers at 22 / 32 / 36 / 38 / 104 px plus the 19 px mosaic parts, tint, crop.
- A format version number in a small header file; the player refuses a newer major version with the "No library found" screen.
- The file layout and byte layout are agreed in Milestone 1 and checked on both sides by the same fixture card (see below).

## Changes in `music-manager`

Read from `scuba-plaza/music-manager`: records are the truth and nothing device-specific is stored; a `Target` renders a tree per track (`Tags`, `Cover`, `Playlist`, `Diagnose`); `PlanSync` builds the desired tree and `scanTree` only sees `.mp3 .jpg .png .m3u .m3u8` files. The pocket player needs aggregate output (indexes, fonts) and a few extra per-cover values. Proposed changes, smallest first:

1. **A new built-in profile, "Pocket player"**, next to `WolfgangWMP01` in `internal/manifest/profile.go`. It reuses the existing flags: `LatinNames` true (file names are ASCII, so the device's FAT driver needs no UTF-8 names), `CoverFormat` keep, `ReplayGain` true, no playlist files. The true names go in the index, not the file names.
2. **A card-index writer** as an optional interface on the target, for example `Indexer` with one method returning extra files (path, build func). `PlanSync` adds them to `desired` and `build` exactly as it does for playlists and cover files. This is the only change to the sync loop.
3. **`scanTree` sees the data folder.** Today stale index files would never be reported or pruned because their extensions are not in `mediaExts`. The player's data folder (`PLAYER/`) is scanned whole.
4. **New packages**, each test-first:
   - `internal/pocket`: record, string pool and order encoders, letter index, counts. Golden-file tests like `sync-wolfgang.golden`.
   - `internal/tint`: most vivid colour of a cover, lightness moved until `#101211` on the tint is at least 4.5:1 and ink at 68% on the 20% and 14% mixes is at least 4.5:1. Property test: every output passes, including the seven tints on the Foundations board as inputs.
   - `internal/fontsubset`: glyphs used by the library only, as an LVGL binary font per size (spike: pure Go with `golang.org/x/image` versus shelling out to `lv_font_conv`).
   - Cover pre-rendering to RGB565 at the five sizes plus the mosaic, using the existing `coverimg` decode.
5. **Crop and tint override per cover** (the Last of Us cover is 16:9, so every square use is a crop). This is user-set truth, not derived, so it belongs in the records. Adding fields to `library.json` means an older `mm` would silently drop them on save, so bump the schema to 4 with a migration in the style of v2 → v3. This is the only schema change and is deferred to the cover slice (Milestone 8).
6. **`Diagnose` warnings** for the new target: a name with no glyph in the font, a name with no Latin sort spelling (goes under `#`), a library over the record limit, a cover too small for the 104 px size.
7. **Web UI:** the Format dialog offers the new profile; the Device tab previews the tint and crop; the crop editor. No `any` in the TypeScript.
8. **Fixture generator:** a small `cmd` that builds a sample library from the existing `webtest` seed and syncs it with the new profile, producing the fixture card used by this repo's tests.

## Milestones

Each milestone ends with all tests green and something visible in the simulator. Work in vertical slices: a text-only library first, then covers and tint, then Arabic, so the riskiest parts arrive when the rest already works.

**M0. Test harness.** Add `[env:test]` (native) to `platformio.ini` with PlatformIO's Unity runner; `pio test -e test` runs `core/` tests. A first test over the existing `Debouncer` and `protocol` code proves the harness. No new features.

**M1. Card format v1 and fixture (both repos).**
- Write `docs/card-format.md`: slice A only (header, tracks, strings, orders, letter index, counts, playlists; covers, tints, fonts reserved).
- `music-manager`: `internal/pocket` encoders and the profile, test-first against golden files; fixture generator produces a card with about 30 tracks (English only for now, silent MP3s).
- This repo: check the fixture into `fixtures/card/`; first reader tests assert counts and a few rows against it. The same fixture is the Go golden output, so a format drift fails on both sides.

**M2. Input.** Replace `core::Button` with the 10 keys. Protocol changes from one line per press to press and release edges (`+UP`, `-UP`) so the long press can be timed on the host and on the device. `key_recognizer` first failing tests: short press at release, long at 500 ms, repeat at 500 ms then steady, two keys at once. Simulator keyboard map for all 10 keys; the serial path keeps working with a `-a` port for the existing board.

**M3. Playback core (fake audio).** `queue`, `player`, sleep timer. Tests come straight from the Playback rules and the "Lists, menus and screen" text: start replaces queue, Play next ordering, Add to queue after hand-queued songs, Repeat modes, end of list pauses on the last song, previous restarts after 3 s, headphones lost pauses, power off saves and restores. `Audio` fake advances with a fake `Clock`.

**M4. Library reader and browse model.** Reads the fixture through the `Card` interface. Rows for songs, artists, albums, genres, playlists; album track lists; details values (S21–S25); letter jump and fast-scroll targets from the letter index; sort per list remembered. Tests: letter `B` lands on the first `B` row, `#` collects names with no Latin spelling, counts match the header.

**M5. Router, navigation, menu pages.** `router` as one table, tested row by row from the key map board (every cell is a test). `menu_page` builders for song, album, artist, genre, playlist, playing song, queued song, library rows, settings rows, devices, plus Repeat, Sleep timer and Sort pages and the two confirm dialogs. Rules tested: menu pages wrap, Back goes up one page then closes, choosing a value closes the whole menu (Settings returns to Settings), Repeat is always Context, Up, Up, Center.

**M6. Theme, components, `RowList` (slice A look, neutral tint).** `ui/theme.hpp` with the colours, text sizes and row sizes of the Foundations board; a test computes the contrast ratios from the constants and compares them with the numbers printed on the board. Build the status header, list row, track row, menu row, details row, subject strip, empty state, letter grid, bubble, progress bar, volume bar, toast. Fonts: IBM Plex Sans converted to LVGL fonts at the sizes in the Text sizes table only.

**M7. Screens, in the board order.**
1. S01–S08 start-up and main menu, including the strip rule (only while a song is playing or paused).
2. S09–S25 library, letter jump (S19), fast scroll (S20), details pages.
3. S26–S37 and S68 now playing, seeking, volume, queue, toasts.
4. S38–S58 context menus.
5. S59–S67 settings and Bluetooth against a fake `Bluetooth` (scan results, connect delay, 15 s timeout).

Persistence (`session`, `settings`) lands with the screens that use it, behind `Storage`, with a file in the simulator.

**M8. Covers and tint (both repos).** Format v1.1 adds covers at five sizes, mosaic parts, tint and crop. `music-manager`: `internal/tint`, cover pre-rendering, schema 4 with the crop field, golden tests. Player: draw covers from the card, tint-driven focus bars, subject strips and Now playing ground, with the neutral tint when nothing is playing. Decode covers ahead of focus, as the build notes ask.

**M9. Arabic (both repos).** Spike first, with a go/no-go before the rest: draw `ألف ليلة وليلة (تسجيل حفل حي)` truncated with an ellipsis in a 48 px row in the simulator with LVGL's bidi and Arabic shaping on. The spike passed: LVGL cuts the logical end and puts the ellipsis on the reading side, so the card keeps plain UTF-8 and the fonts carry IBM Plex Sans Arabic as a fallback. Then add Arabic rows to the fixture and the Arabic sample states (S09, S15, S26, S28).

**M10. Acceptance.** A scenario runner in the simulator takes a script of key events and a state name and writes a PNG. One scenario per row of the screen map (68). Render the design boards to PNG with the preinstalled Chromium and compare each screen side by side; adopt the simulator output as golden images only after the comparison is approved. Update the design's "still open" items (corner radius, Repeat per list) in this file once decided.

**Later plan, not in scope here:** WROVER firmware: ST7789 panel driver, SD over SPI or SDMMC, 10 keys on GPIO (mind the pins PSRAM uses), ESP-IDF with Bluedroid A2DP source, MP3 decode, a task split so audio never waits for drawing, and moving `platformio.ini` off `esp32-c3-devkitm-1`.

## How to verify

- `pio test -e test` runs all `core/` tests on the host; green at the end of every milestone.
- `pio run -e simulator -t exec` opens the simulator on the fixture card. Walk the screen map by hand after each M7 step.
- The scenario runner (M10) renders every state; compare with the design boards.
- In `music-manager`: `go test ./...` including the new golden files; the e2e web tests for the Format dialog.
- Cross-repo check: regenerate the fixture card from `music-manager` and confirm `git diff fixtures/card` is empty; if not, the format drifted.

## Risks, most likely first

1. **Arabic shaping cost on the device.** LVGL shapes Arabic at draw time; measure the redraw cost in the firmware plan.
2. **Font size in flash.** The Arabic fallback fonts are built into the firmware; measure flash use on the WROVER.
3. **Queue is the largest single piece** (the build notes say so). It gets its own milestone and tests before any screen needs it.
4. **Schema bump** for crop. Mitigated by doing it late and with a migration test.
5. **Device memory and decode time** cannot be judged in the simulator. The row-window and cover-ahead design keeps the numbers small; measure in the firmware plan.

## Things I assumed that you can overrule

- The card data folder is called `PLAYER/` and sits beside the music; MP3 files keep the existing tree.
- Names with no Latin spelling at all go under `#`. The design says Arabic names use the Latin spelling from the library; `music-manager` already works out a rough one, so only names it cannot transliterate land in `#`.
- Press and release edges on the serial line, instead of one line per press.
- CI is not added to this repo in this plan.
- The three real covers in the design are not committed; the fixture uses generated stand-ins.
