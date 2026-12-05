Hardware test record
====================

What the owner of this player has observed on real hardware, 2026-12-03 to
2026-12-05. Use it as the factual floor for a review: anything not listed as
attested here has not been shown to work on hardware, whatever the host tests
or the README say.


How to read this
----------------

- **Attested** means the owner performed it and reported the result.
- **Log** marks a supporting fact read from the board's serial output during
  the same test. The owner did not observe it directly.
- Each section names the firmware it was run on. Later code changes can
  invalidate an earlier result; nothing was re-run unless a later section says
  so.
- A reply such as "all tests passed" is recorded against the numbered list it
  answered. The owner did not describe each item separately.


Setup
-----

- ESP32-DevKitC WROVER, 4 MB flash, 4 MB PSRAM.
- 1.69" 240x280 ST7789 display module.
- Bare microSD breakout, pins soldered by the owner, with a FAT32 card.
  Log: SDHC, 29818 MB.
- The owner's own music library on the card, 203 tracks.
- Bose QuietComfort 35 II headphones, several years old. They play normally
  from an iPhone 12 mini and from a store-bought MP3 player.
- Input came from the laptop over USB serial: first `pio device monitor`, then
  the remote window (GNOME on Wayland). The board's own EN and BOOT buttons
  were used. No test used buttons wired to the GPIO pins.


The current firmware
--------------------

It differs from the firmware of section 12 in three ways: after a lost link the
player stops calling within 20 seconds, there is no serial logging, and it
prints the restart reason at startup. Host tests cover the 20 second limit; the
owner has not tested it, or seen the restart line, on hardware.
A boot check of commit 0ad6ae1, which lacks that line, showed the card mounted,
Bluetooth ready, 58768 bytes of internal heap free and no reset loop (log).
What the owner has seen on commit 0ad6ae1 is in sections 13 and 14. Section 15
was run on commit 3d2cbf6 and on the fix made on top of it.


1. Display wiring
-----------------

Firmware: display test (`wrover_display`).

Attested:

- With display SDA wired to IO13 instead of IO23 the screen stayed dark with
  only the backlight on, both with the player and with the display test.
- With SDA on IO23: test frame visible, "RGBW 240x280" in the middle, red top
  left, green top right, blue bottom left, white bottom right, "TOP" at the
  top and "Bottom" at the bottom.

The display test has changed since: it now writes "TOP", "R G", "B W",
"BOTTOM" and the size, and steps the backlight, which the owner has not seen.


2. Player with serial keys
--------------------------

Firmware: commit 2e7580a. Keys typed into `pio device monitor`.

Attested:

- The main menu is shown (the power key toggles the screen if it is dark).
- Down and Center open a list.
- Down and Up move the highlight one row per press.
- Back goes back.
- Holding the power key turns the player off. The laptop keyboard cannot turn
  it on again.
- `pio device monitor` filled the terminal with junk characters after an
  upload.


3. SD card
----------

Firmware: SD check (`wrover_sd`), not yet committed at the time.

Log: card mounted, type and size reported, `PLAYER/HEADER.BIN` read
repeatedly. The owner reported the wiring done and did not report a separate
observation.


4. SD card with incremental drawing
-----------------------------------

Firmware: the combination that preceded commit e48c074, without the remote
window. Audio and Bluetooth were simulated.

Attested, as "all tests worked great" against this list:

1. Menus show the owner's own artists and albums from 203 tracks.
2. Cursor movement is much quicker than before.
3. Covers and text have correct colours.
4. Fast scrolling through a long list, and closing the volume bar and pop-ups,
   leaves no garbled bands or leftover pixels.
5. Several quick presses of Down are not missed.
6. A changed setting survives pressing EN.

Also attested: almost no lag when holding Down in a very long list.

Found: pressing any other key while holding Down stopped the scrolling, and it
did not resume.


5. Remote window and held keys
------------------------------

Firmware and remote program: the state committed as e48c074. Audio and
Bluetooth were simulated.

Found first: the remote window appeared in the window switcher but could not
take keyboard focus. After a fix it received keys.

Attested, as "all tests passed" against this list:

1. Holding Down in All Songs fast-scrolls with the letter bubble.
2. Tapping volume up while holding Down shows the volume bar and scrolling
   continues.
3. Holding volume down while holding Down keeps lowering the volume while the
   list scrolls.
4. Releasing volume but not Down: scrolling continues.
5. Releasing Down stops at once and the bubble disappears.
6. The same with Up from near the bottom.
7. Holding Center on a song opens the context menu.
8. Holding Back deep in a list returns to the main menu.
9. On Now Playing, holding Right or Left seeks and stops on release
   (simulated playback).
10. Switching windows while holding Down stops the scrolling.
11. After switching back, one tap of Down moves one row.
12. Tapping the power key twice turns the screen off and on.
13. Holding the power key turns the player off, tapping BOOT wakes it, and a
    changed setting is kept.
14. Artists, Albums and Playlists, including Arabic names, show correct text
    and covers without garbled bands.


6. Bluetooth with the stock libraries
-------------------------------------

Firmware: first Bluetooth build, uncommitted, stock Arduino Bluetooth library.

Attested:

- Scanning found the headphones by name.
- Selecting them showed "Connecting...". The headphones played their
  connection sound exactly 11 times, 1 to 2 seconds apart, starting about a
  second after the selection. After about 30 seconds the player reported that
  it could not connect; the last sound came a few seconds after that.
- A further attempt with different memory settings behaved the same.
- With a small test program trying four Bluetooth startup variants, the
  connection sound kept repeating, with some silences of about 20 seconds, and
  no other sound.

Log: pairing succeeded, the audio connection never completed. The cause was
traced to the library keeping only 3 of the 7 audio endpoints the headphones
list.


7. Test firmware outside the player
-----------------------------------

Firmware: Espressif's A2DP example, built from source with room for 8
endpoints. Not the player.

Attested: loud random noise was heard in the headphones, so audio streamed
from this board to these headphones.

This was a safety incident: the example sends full-scale noise.


8. Player with 8 audio endpoints
--------------------------------

Firmware: player with the rebuilt Bluetooth files (`bt_endpoints.py`),
uncommitted.

Attested, from a fresh pairing:

- "It works great", in answer to steps asking to pair, stay connected for 60
  seconds, then play a song starting at low volume. The steps were not
  reported one by one, and nothing was said about pitch, dropouts or
  duration.
- The headphones' volume buttons change the player's volume correctly.

Found: no volume pop-up for headphone volume changes; the headphones' center
button did nothing.


9. Reconnecting, first attempts
-------------------------------

Firmware: successive uncommitted builds with the pop-up and button fixes and
serial logging.

Found:

- On one build the headphones could not be connected at all: not without
  pairing mode, not with it, and not after Forget and pairing again, although
  the scan listed them. No connection sound. The log of that attempt held no
  connection events, and the cause was not established.
- On the next build the first pairing worked. After switching the headphones
  off and on, connecting without pairing mode failed.

Attested: with the board held in reset while the headphones were switched on
and left for 30 seconds, then released, the player reconnected and playback
worked.


10. Player refusing calls while it calls
----------------------------------------

Firmware: uncommitted; the player called the headphones and took no calls
while doing so.

Attested:

- Off and on again within 10 seconds: reconnects automatically.
- Off for about a minute, then on: did not reconnect by itself; it connected
  after opening Scan, backing out and opening Scan again.
- In a later controlled run, off for over 2 minutes, then on without touching
  the player: connected after roughly 85 seconds. Log: two calls from the
  player were answered but not completed before the third succeeded.
- Headphone buttons: volume short and long presses, center to pause and
  resume, double press for the next song, and going to the start of the track
  or to the previous track depending on the position (the owner wrote "double
  center" for this as well).


11. Listen-only experiment
--------------------------

Firmware: throwaway build in which the player never called and only answered.

Attested: after more than 2 minutes off, the headphones connected when switched
on; two further short off-and-on cycles each reconnected immediately.

Log: all four connections were started by the headphones and completed in
about half a second.


12. Reconnect behaviour, acceptance run
---------------------------------------

Firmware: uncommitted; the player listens, and calls only at start, after a
lost link (then still for up to 10 minutes), after an unfinished call from the
headphones, or when selected. With serial logging.

Attested, "works" unless stated:

1. Headphones off for 2 minutes, then on: connect within about 15 seconds
   without touching the player.
2. Off and on within 10 seconds: connect.
3. Pressing EN while connected: the player reconnects.
4. Player started with the headphones off, headphones switched on 2 minutes
   later: connect.
5. Out of range: after about 20 m through a few walls the link was lost (the
   headphones played their disconnect sound). After about 2 minutes away they
   reconnected automatically within about 10 m. The owner required that the
   player search for at most about 20 seconds.
   Log: the player had called seven times without success; the successful
   connection was started by the headphones.
6. Disconnect from the player's menu stays disconnected; selecting the
   headphones again connects.
7. Selecting the headphones while they are off, waiting for "Couldn't
   connect", then switching them on: they connect. The owner required that the
   player not keep calling while that message is shown.
   Log: the player made no further call after the message; the headphones
   started the connection.
8. During playback the headphones' center button, double press and the volume
   pop-up work.


13. Open bug: brief disconnect while browsing
---------------------------------------------

Firmware: commit 0ad6ae1.

Attested: while the owner was browsing the library with the headphones
connected, they disconnected briefly and then reconnected. Seen once. The
owner did not try to reproduce it.

The cause is unknown and may lie in the headphones. No log exists, because
this firmware has no serial logging. Whether music was playing, and which side
started the reconnection, was not reported.


14. Open bug: restart when playing a song
-----------------------------------------

Firmware: commit 0ad6ae1, first upload of it.

Attested: with the headphones connected, pressing Center on a track turned the
screen off and the headphones played their disconnect sound; about half a
second later the screen came back, the headphones reconnected, and the player
was in the main menu with a different current song. It happened for each of a
handful of songs. Input came from the remote window.

Then a new build of the same source was uploaded, and it did not happen again:
many songs played from All Songs, Artists, Albums, Genres and Playlists with
the serial monitor, and several more with the remote window.

The cause is unknown. No crash report was captured at the time: the remote
window used for that run discarded what the board prints. Neither later run
showed a restart or error in its output (log). The brief disconnect of section
13 may be the same fault; this is not established.

Log: a dump read later from the board's flash records an integer divide by zero
on the Bluetooth task, written by a firmware (`d84bdd173`) whose image was not
kept. Inferred by decoding it with the saved image of commit 0ad6ae1: the fault
is in the Bluetooth audio encoder (`SBC_Encoder_Init`) while the audio stream
was being opened, with a zero divisor register. That the dump comes from this
restart is not established.

Reading the ESP-IDF source of the pinned revision, not hardware: the divisor can
only be the encoder's block count or sub-band count, and only if its settings
structure is all zero when the encoder starts, for example after an unchecked
allocation failure or a setup that raced a teardown. Nothing in the player's
decoder, resampler or streamer runs on that task. This is a hypothesis.

Section 15 has a crash with the same fault, its cause and its fix. That the
restart described here was that crash is likely, not established.


15. Crash when playing after a reset
------------------------------------

Firmware: release build of commit 3d2cbf6.

Attested: after a song had played at volume 45 for a few minutes, the owner
pressed EN. The player restarted and the headphones disconnected and connected
again. Choosing the first track in Songs showed Now Playing for a moment, then
the player crashed. The same steps crashed it a second time.

Log: both crashes were an integer divide by zero on the Bluetooth task.
Decoded with the image of that build, it is in `SBC_Encoder_Init` while the
audio stream was being opened.

Firmware: debug build with trace lines added inside the Bluetooth library, not
committed.

Log: after the reset the headphones set up the audio while the player was still
asking what they can play. The library's next question was refused as busy, it
took the older answer in its place, and so never recorded that they play SBC.
Setting up the codec then failed, and the encoder started with all its settings
zero.

Firmware: the same traced debug build with `patches/bta_av_aact.patch`, the
fix. The owner replied "done", reporting no failure, to this list:

1. Start the player, wait for the headphones, play the first song for about a
   minute.
2. Press EN while it plays, wait for the headphones, play the first song.
3. Repeat step 2 twice.

Log: four starts, no crash and no new crash dump. In three of them the
headphones interrupted as before, and the library asked again and recorded SBC.
Audio streaming started in all four and ran for about a minute in the first
three and about 10 seconds in the last.


Not attested
------------

No hardware observation by the owner exists for any of the following.

- The current firmware as a release build, including the fix of section 15.
- The debug build (`wrover_debug`) beyond the runs of section 15.
- Audio quality: pitch and speed, including tracks resampled from other sample
  rates; dropouts; playback over long periods or while scrolling.
- Real playback controlled from the player: pause and resume, next and
  previous, seeking, queue, shuffle and repeat, end-of-track advance, sleep
  timer, ReplayGain.
- Power off and wake on any firmware with Bluetooth.
- Forget device followed by pairing on the final reconnect behaviour.
- Cancelling a connection with Back before it gives up.
- Any other headphones or speaker, a second paired device, or devices listing
  more than 8 audio endpoints.
- Physical buttons wired to the GPIO pins, and use without the laptop.
- Battery operation. The battery level shown is a placeholder.
- Behaviour with the card removed or inserted while running, a damaged card or
  damaged files.
- Memory use and stability over hours.
- Uploading reliably: several uploads failed partway with "No more data to
  read from the serial port", at 460800, 230400 and 115200 baud. A retry or
  reflash recovered the board each time. The cause is not established.
