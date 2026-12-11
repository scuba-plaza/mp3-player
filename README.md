MP3 Player
==========

Firmware and desktop simulator for a pocket MP3 player. The simulator runs
the whole player interface in a 240x280 window over a library card folder
made by music-manager, with fake audio and a fake Bluetooth. The WROVER
firmware runs the same interface on a real 1.69" display, over a library on
a microSD card.


WROVER, display and SD card
---------------------------

ESP32-DevKitC WROVER with the 1.69" 240x280 ST7789 display module and a
microSD module. Pin names are the ones printed on the board.

    display GND    GND
    display VCC    3V3
    display SCL    IO18
    display SDA    IO23
    display RES    IO22
    display DC     IO21
    display CS     IO5
    display BLK    IO4

The microSD module sits on its own SPI bus. A bare breakout takes 3V3 on
VCC; a module with its own voltage regulator takes 5V.

    SD GND         GND
    SD VCC         3V3 or 5V
    SD SCK         IO14
    SD MOSI        IO13
    SD MISO        IO19
    SD CS          IO15

Keep MISO off IO12, whose level at reset selects the flash voltage. IO2, IO5
and IO15 also set boot options when the board resets: a button on IO2 must not
be held while it resets, and IO15, the card's CS, wants its module's pull-up to
keep the boot messages on.

Buttons connect a GPIO to GND and use the internal pull-ups:

    IO32   up
    IO33   down
    IO25   left
    IO26   right
    IO27   center
    IO2    back
    IO0    power, the BOOT button on the board

IO16 and IO17 belong to the board's PSRAM.

BLK is the backlight. The player dims it to the Brightness setting and
switches it off whenever the screen is off or the player is powered off.

Check the display wiring first with the display test, which draws a white
frame, four coloured corner squares and the words TOP and BOTTOM, then steps
the backlight from full to off, two seconds each:

    pio run -e wrover_display -t upload

Format the card as FAT32 and copy a PLAYER folder to its root, one made by
music-manager or the demo library in fixtures/card. Then run the card
check, which prints every few seconds whether the card mounts, its type and
size, and whether PLAYER/HEADER.BIN reads:

    pio run -e wrover_sd -t upload
    pio device monitor

Then build and flash the player:

    pio run -e wrover -t upload
    pio device monitor

Without a card the player shows "No memory card"; insert one and press
center to try again. The battery level is still fake.

The player never writes to the card. It keeps its settings, with the volume
and the repeat mode, shuffle included, in the board's flash. It saves them
when they have not changed for five seconds, and when it is powered off, and
only if they differ from what is saved. It starts with nothing playing.

At startup it prints why the board last restarted, for example
`restart reason: crash (4)`.

The screen goes dark after 30 seconds without a key (Settings, Screen off).
While it is dark only Power and the volume keys do anything, so wake it with
Power first; the arrow keys and Center are ignored until then.


Keys over USB serial
--------------------

`pio device monitor` sends what you type to the board, which reads it as keys:

    arrows             Up, Down, Left, Right (Shift+arrow holds the key)
    Return, Space      Center (Tab holds it)
    Backspace, Esc     Back
    c, C               Context, held Context
    = or +, - or _     volume up and down
    p, P               Power, held Power (power off)

A typed key is pressed and let go on its own, 80 ms later, or after a second
for a held one, and keys cannot be held together; the remote window below can.
Caps Lock turns p and c into holds. Holding p itself also works: the terminal
repeats it, and a repeat within 0.7 s turns it into one held Power that lasts
as long as the repeats come. A single p therefore acts 0.7 s late, because
until then it could still be the start of a hold; the other keys act at once. Opening the port can reset the board, so
wait for it to start before typing, and wake a dark screen with p.

The board's USB-serial chip (CP2102) can get stuck repeating one block of what
arrived while no program had the port open, which fills the terminal with
junk. So `pio device monitor` resets the chip before it opens the port
(monitor/filter_reset_usb_serial.py). This does not restart the board, but
what it printed before the monitor opened is not shown; press EN to see a
start from the beginning. The reset needs write access to the USB device,
which PlatformIO's udev rules give. The remote window below does not reset the
chip: if it fills with junk, close it and run `pio device monitor` once.


Music and headphones
--------------------

The WROVER firmware plays the MP3 file each track record names, from the
root of the card, over Bluetooth (A2DP with SBC) to headphones or a
speaker. A song whose file is missing is skipped after two seconds.

To pair, put the headphones in pairing mode, open Settings, Bluetooth,
"Scan for new devices", and press Center on their name. Context on
a device offers Disconnect and Forget device.

Headphones reconnect by calling the player, which takes calls whenever no link
is up or being set up. The player calls on its own only when they are unlikely
to: once to the last device when it starts; after a link is lost, for example
out of range, a few times within 20 seconds; and once, over their own link,
when a paired device opens one and nothing is connected 4 seconds later.
Switching the headphones off makes the player only listen. Choosing a device
in the menu calls it until you cancel or the player gives up after 15 seconds.

Play, pause, next and previous on the headphones work, and headphones that
support absolute volume share one volume with the player.

Headphones list their audio endpoints, one per codec and direction, and the
player reads only as many as `custom_bt_stream_endpoints` in platformio.ini
allows. The stock Arduino libraries stop at 3, which can hide SBC, the codec
the player sends, so the build recompiles the affected Bluetooth files with
the higher limit (bt_endpoints.py). Their source comes from the flake, so
build env:wrover and env:wrover_debug inside `nix develop`, or with the sources
that scripts/esp-idf-bt.sh fetches (see Continuous integration). After an update
of the Arduino libraries, set `espIdfRevision` in flake.nix to the full form
of the ESP-IDF revision in their versions.txt and update the source hash next
to it. The build stops if the revision or the list of affected files no
longer fits.

The limit of 8 may be too low for headphones that list more endpoints; such
headphones can fail to connect. It may be raised later: each endpoint costs
about 460 bytes of heap and no IRAM.

The same build applies patches/bta_av_aact.patch to the library. Headphones may
set up audio themselves while the player is still asking what they can play. The
stock library then drops its next question, and the player crashes with a divide
by zero as soon as it plays. The build stops if the patch no longer applies.


Remote control
--------------

A small window on the laptop drives the WROVER player over USB serial with
real presses and releases, so keys can be held together and a long press is
just holding the key. Its terminal shows what the board prints, including crash
reports. Close the serial monitor first, then run:

    pio run -e remote -t exec

It uses /dev/ttyUSB0. Pass another port to the built program:

    .pio/build/remote/program /dev/ttyUSB1

The window has to have the keyboard focus; losing it releases every key.
Its keys are the simulator's: arrows, Return or Space, Backspace or Esc,
c, = and -, and p.

While a key is held the window sends a keep-alive line every 250 ms. If the
board hears nothing from the window for 1.5 seconds, it lets go of every key
the window held, so closing the window by force or pulling the cable cannot
leave a key stuck.


Debug build
-----------

env:wrover_debug is the WROVER player with extra lines on USB serial:

    pio run -e wrover_debug -t upload

Printing takes time, so a timing fault may behave differently in this build.
Every 5 seconds, and after every change of the audio connection, it prints the
free internal memory:

    [mem] internal free 58760, largest block 31732, lowest 52104

Key input is printed as it arrives, before the player turns it into short,
long or repeated presses: the edges read from USB serial, and the raw levels
of the button pins, bounce included.

    [key] serial +CENTER
    [key] pin 27 low

Bluetooth events, and the commands the player sends with their results, carry
the libraries' own state and reason numbers:

    [bt] command connect 4c:87:5d:01:02:03 -> 0
    [bt] a2dp connection 4c:87:5d:01:02:03 state 2 reason 0 mtu 895

The board writes a dump to flash whenever it crashes, in either build, and
keeps it until the next crash. At startup the debug build prints it:

    [crash] stored dump: task BTC_TASK, integer divide by zero at 0x401cc797, address 0x00000000
    [crash] backtrace 0x401cc797 0x401b1f7a 0x401b1419
    [crash] dumped by firmware d84bdd173, this is 711f5122b

These are the addresses of ESP-IDF's crash summary, the same as on the
"Backtrace:" line of a live crash: the first one is 3 bytes before the
instruction that faulted.

To turn those addresses into function names, give them to addr2line with the
ELF of the firmware that dumped, the one whose sha256sum starts with the
"dumped by" value. Any other build gives wrong names. A crash of the release
build is read with .pio/build/wrover/firmware.elf, as long as env:wrover has
not been built again since it was uploaded; for "dumped by this firmware" use
.pio/build/wrover_debug/firmware.elf.

    ~/.platformio/packages/toolchain-xtensa-esp-elf/bin/xtensa-esp32-elf-addr2line \
        -pfiaC -e .pio/build/wrover/firmware.elf 0x401cc797

All debug code is in src/wrover_debug/ and is hooked in from outside by the
linker, so env:wrover, the release build, holds none of it. A release build
that reads any file from that folder fails (debug_guard.py).


Layout
------

    platformio.ini     build environments: wrover, wrover_debug,
                       wrover_display, wrover_sd, simulator, remote, test
                       and test_ui
    unflags.py         applies build_unflags to the framework's flags
    bt_endpoints.py    rebuilds part of the Bluetooth library for the
                       player builds
    patches/           fixes applied to that library
    debug_guard.py     fails a release build that read a debug file
    monitor/           resets the USB-serial chip for pio device monitor
    flake.nix          development shell
    .envrc             loads the development shell through direnv
    src/core/          keys, protocol, library reader, queue, player, menus
                       and the App controller that turns keys into a View;
                       MP3 streaming and the headphone connection logic
    src/platform/      card, storage, audio, clock, Bluetooth, music file,
                       decoder and radio interfaces with their fakes and
                       folder-backed versions, and the block cache for card
                       reads
    src/ui/            draws a View with LVGL; fonts and the cover cache
    src/wrover/        WROVER firmware: display, buttons, SD card, MP3
                       decoder and Bluetooth audio
    src/wrover_debug/  extra serial output of the WROVER debug build
    src/wrover_display/ WROVER display test
    src/wrover_sd/     WROVER SD card check
    src/simulator/     desktop program
    src/remote/        laptop window that sends key presses to the WROVER
                       and its serial port
    test/              host tests of src/core, src/platform and the debug
                       build's helpers
    fixtures/card/     library card used by the tests and the simulator
    fixtures/arabic-card/ the same card with two Arabic albums
    scenarios/         key scripts that reach each screen of the design
    docs/card-format.md the PLAYER/ folder the player reads
    docs/hardware-tests.md what has been observed on real hardware
    scripts/fonts.sh   converts IBM Plex Sans into the LVGL fonts
    scripts/esp-idf-bt.sh fetches the ESP-IDF Bluetooth sources that flake.nix
                       pins, for builds outside nix develop
    .github/           CI workflows and the setup they share


Building
--------

direnv loads the development shell when you enter the folder. Allow it once:

    direnv allow

Without direnv, enter it with:

    nix develop

Build and upload the firmware:

    pio run -e wrover -t upload

Build and run the simulator:

    pio run -e simulator -t exec

Run the host tests:

    pio test -e test -e test_ui

The simulator reads the card in fixtures/card. Pass a card folder to use
another:

    .pio/build/simulator/program fixtures/arabic-card

Its keys:

    arrows             Up, Down, Left, Right
    Return, Space      Center
    Backspace, Esc     Back
    c                  Context
    = and -            volume up and down
    p                  Power (also wakes a dark screen)
    h                  drop the headphones
    b                  lower the battery by 5%

Render every screen of the design to PNG, one per line of
scenarios/screens.txt, on a fake clock and without a window:

    .pio/build/simulator/program --scenarios scenarios/screens.txt out

The simulator keeps its settings in .pio/simulator-state.
Regenerate the fixture cards from music-manager with
`go run ./cmd/pocket-fixture fixtures/card` and
`go run ./cmd/pocket-fixture -arabic fixtures/arabic-card`, then run
scripts/fonts.sh after changing the fonts.


Continuous integration
----------------------

GitHub Actions builds every environment and runs the host tests on each pull
request, merge queue entry and push to main (.github/workflows/ci.yml). A pull
request that changes only docs/ or Markdown files skips the builds and tests.
`CI` is the check to require in branch protection: it fails unless every
build and test succeeded, or unless the change was docs only and they were
skipped.

CI uses plain PlatformIO with g++ 14 instead of nix develop. PlatformIO is
installed from .github/requirements.txt, which pins every package with its
hash and is generated from .github/requirements.in:

    pip-compile --generate-hashes --no-annotate --no-header --strip-extras \
        --output-file .github/requirements.txt .github/requirements.in

Run it with the Python minor version that .github/actions/setup uses. The
simulator and remote environments are built in one job and are the only ones
that install SDL2 and pkg-config. The wrover job keeps firmware.bin and
firmware.elf as an artifact for seven days.

scripts/esp-idf-bt.sh reads `espIdfRevision` from flake.nix, so the pinned
ESP-IDF revision lives in one place. .github/workflows/flake.yml checks that
the flake's shell evaluates, that it fetches the same revision, that PlatformIO
there is the version pinned in requirements.txt, and that the remote
environment builds with the shell's gcc and SDL2. That job has to lift the
runner's AppArmor restriction on user namespaces for PlatformIO's sandbox.
Dependabot proposes weekly updates of the actions and of requirements.txt
(.github/dependabot.yml). When it raises the PlatformIO pin, the Flake check
fails until nixpkgs ships the same version, on purpose.

To build the firmware the same way on a machine without Nix, install
PlatformIO from requirements.txt and, for the simulator and remote
environments, g++ 14, libsdl2-dev and pkg-config. The wrover environments need
no host compiler:

    scripts/esp-idf-bt.sh fetch ~/esp-idf-bt
    while IFS= read -r line; do export "$line"; done < <(scripts/esp-idf-bt.sh env ~/esp-idf-bt)
    pio run -e wrover

fetch refuses a directory that is not empty unless it already is a checkout of
the ESP-IDF repository.
