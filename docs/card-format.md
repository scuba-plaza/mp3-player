# Card format

The library tool writes the music files and a `PLAYER/` folder at the root of the card. The player reads only `PLAYER/`, and opens a music file only to play it. Any tool that writes this folder can feed the player.

Version 1.2: the library with covers, tints and mosaics. Text is UTF-8 in logical order, Arabic included; the player shapes Arabic and lays out right-to-left runs itself, with glyphs built into its fonts.

## Rules for every file

- Little-endian, no padding except where a record lists it.
- The files in `PLAYER/` have 8.3 upper-case names. The music files keep the long names the library tool gives them, and a track record holds that path.
- An index is a `u16` position in a record file. `0xFFFF` means none.
- A string is a `u32` byte offset into `STRINGS.BIN`. At that offset is one `u8` byte length, then that many bytes of UTF-8. The tool cuts longer text at a character boundary, and keeps paths short enough that they are never cut.
- Names and titles hold only characters the player draws: printable ASCII, U+00A1 to U+017F without the soft hyphen, the Arabic comma, semicolon and question mark (U+060C, U+061B, U+061F), the Arabic letters U+0621 to U+063A and U+0640 to U+064A, and the Arabic-Indic digits U+0660 to U+0669. The tool writes typographic dashes and quotes as `-`, `'` and `"`, Persian letters and digits as their Arabic forms, any space as one plain space, and folds other Latin letters to their plain form. It drops harakat, since the player cannot place a mark over its letter, and drops invisible and other characters. Paths are written as they are.
- A list is a `u32` entry position and a `u16` count in `LISTS.BIN`, which is one array of `u16` indexes.
- A length is a `u32` in milliseconds. A date is a `u16` count of days since 1970-01-01. A year is a `u16`, `0` when unknown.

## Files

| File | Content |
|---|---|
| `HEADER.BIN` | 18 bytes: `PKPL`, `u16` major, `u16` minor, then `u16` counts of tracks, albums, artists, genres and playlists |
| `STRINGS.BIN` | The string pool |
| `TRACKS.BIN` | 24-byte track records |
| `ALBUMS.BIN` | 24-byte album records |
| `ARTISTS.BIN` | 24-byte artist records |
| `GENRES.BIN` | 20-byte genre records |
| `PLAYLIST.BIN` | 16-byte playlist records, in the order they were made |
| `LISTS.BIN` | The `u16` entries that every list points into |
| `*.ORD` | One order: every index of a record file once, as `u16`, in display order |
| `*.LET` | The letter index of an A to Z order: 28 `u16` positions |
| `TRKCOV.BIN` | For each track, the `u16` cover index, or `0xFFFF` for none |
| `ALBCOV.BIN` | For each album, the cover of its first song that has one, or `0xFFFF` |
| `TINTS.BIN` | For each cover, its tint as R, G, B and a zero byte |
| `COV22.BIN`, `COV32.BIN`, `COV36.BIN`, `COV38.BIN`, `COV104.BIN` | Every cover at that edge in pixels, square, RGB565 little-endian, one after another |
| `MOSAIC.BIN` | For each playlist, a 38 px RGB565 tile of four different covers of its songs, or of one |
| `ARTMOS.BIN` | The same tile for each artist |
| `GENMOS.BIN` | The same tile for each genre; the player does not read it, a genre row carries a note glyph |

The player refuses a card whose major version is newer than its own, and shows "No library found". A newer minor version only adds files or fields the player can ignore.

### Records

| Record | Fields, in order |
|---|---|
| Track | `u32` title, `u32` music file path from the card root, `u16` artist, `u16` album, `u16` genre, `u8` track number, `u8` track total, `u32` length, `u16` year, `u16` date added |
| Album | `u32` name, `u16` artist, `u16` genre, `u16` year, `u16` date added, `u32` length, `u32` + `u16` songs, `u16` zero |
| Artist | `u32` name, `u16` genre, `u16` album count, `u32` length, `u32` + `u16` songs, `u16` zero, `u32` albums (the count is the album count) |
| Genre | `u32` name, `u16` artist count, `u16` album count, `u32` length, `u32` + `u16` songs, `u16` zero |
| Playlist | `u32` name, `u32` length, `u32` + `u16` songs, `u16` zero |

- An album is one album name by one artist. Its songs are in track number order. Its year is the earliest of its songs, its date added the latest, and its genre the most common one.
- An artist's songs are in the order album A to Z, then track number. Its albums are A to Z. Its genre is the most common one.
- A genre's songs are A to Z.
- A playlist's songs are in the order they were put in it.
- Track number and total are `0` when unknown; the total is capped at 255.

### Orders

| File | Records | Order |
|---|---|---|
| `SONGAZ.ORD` | tracks | A to Z |
| `SONGART.ORD` | tracks | artist A to Z, album A to Z, track number |
| `SONGADD.ORD` | tracks | date added, newest first |
| `SONGYEAR.ORD` | tracks | year, newest first |
| `ALBAZ.ORD` | albums | A to Z |
| `ALBART.ORD` | albums | artist A to Z, then year |
| `ALBADD.ORD` | albums | date added, newest first |
| `ALBYEAR.ORD` | albums | year, newest first |
| `ARTAZ.ORD` | artists | A to Z |
| `ARTMOST.ORD` | artists | most songs first |
| `GENAZ.ORD` | genres | A to Z |
| `GENMOST.ORD` | genres | most songs first |

Ties fall back to A to Z.

A to Z compares the Latin sort spelling of the name, upper case. The spelling is the one set in the library, or one worked out from the name; it is never written to the card. A name whose spelling does not start with a letter from A to Z goes under `#`, after Z.

`SONGAZ.LET`, `ALBAZ.LET`, `ARTAZ.LET` and `GENAZ.LET` hold, for A to Z and then `#`, the position in the matching `.ORD` of the first name under that letter, followed by the total count. The names under a letter run from its position to the next one, so a letter with no names has two equal positions.

## Covers and tints

A cover is stored once however many tracks share it, centre-cropped to a square and averaged down to each size. Its tint is the most vivid hue of the image, moved in lightness until dark text on the tint and secondary text on the 20% and 14% tinted surfaces both reach 4.5 : 1. A cover with no vivid colour gets the neutral tint `F0EFE8`.

A mosaic, for a playlist, an artist or a genre, puts the covers of its first four songs that have different covers in its quarters. With one to three different covers it is the first of them, whole; with none it is the plain neutral surface.
