MP3 Player
==========

Firmware and desktop simulator for a pocket MP3 player. The simulator runs
the whole player interface in a 240x280 window over a library card folder
made by music-manager, with fake audio and a fake Bluetooth. The ESP32-C3
Super Mini board sends its button presses over USB serial so the simulator
can be driven from real buttons. The WROVER firmware runs the same
interface on a real 1.69" display, over a library on a microSD card.


Hardware
--------

ESP32-C3 Super Mini on native USB, seen as /dev/ttyACM0. Buttons connect a
GPIO to GND and use the internal pull-ups:

    GPIO 5     up
    GPIO 6     right
    GPIO 20    down
    GPIO 21    left

A press sends +UP, +RIGHT, +DOWN or +LEFT and a release sends the same name
after a minus, each with a newline, at 115200 baud.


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
    display BLK    3V3

The microSD module sits on its own SPI bus. A bare breakout takes 3V3 on
VCC; a module with its own voltage regulator takes 5V.

    SD GND         GND
    SD VCC         3V3 or 5V
    SD SCK         IO14
    SD MOSI        IO13
    SD MISO        IO19
    SD CS          IO15

Keep MISO off IO12, whose level at reset selects the flash voltage.

Buttons connect a GPIO to GND and use the internal pull-ups:

    IO32   up
    IO33   down
    IO25   left
    IO26   right
    IO27   center
    IO4    back
    IO0    power, the BOOT button on the board

IO16 and IO17 belong to the board's PSRAM.

Check the display wiring first with the display test, which draws a white
frame, four coloured corner squares and the words TOP and BOTTOM:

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

The player keeps its session and settings in a STATE folder on the card.
Without a card it shows "No memory card"; insert one and press center to
try again. The audio, the Bluetooth devices and the battery level are still
fake.


Remote control
--------------

A small window on the laptop drives the WROVER player over USB serial with
real presses and releases, so keys can be held together and a long press is
just holding the key. Close the serial monitor first, then run:

    pio run -e remote -t exec

It uses /dev/ttyUSB0. Pass another port to the built program:

    .pio/build/remote/program /dev/ttyUSB1

The window has to have the keyboard focus; losing it releases every key.
Its keys are the simulator's: arrows, Return or Space, Backspace or Esc,
c, = and -, and p.


Layout
------

    platformio.ini     build environments: device, wrover, wrover_display,
                       wrover_sd, simulator, remote, test and test_ui
    unflags.py         applies build_unflags to the framework's flags
    flake.nix          development shell
    .envrc             loads the development shell through direnv
    src/core/          keys, protocol, library reader, queue, player, menus
                       and the App controller that turns keys into a View
    src/platform/      card, storage, audio, clock and Bluetooth interfaces
                       with their fakes and folder-backed versions, and the
                       block cache for card reads
    src/ui/            draws a View with LVGL; fonts and the cover cache
    src/device/        ESP32-C3 key sender
    src/wrover/        WROVER firmware: display, buttons, SD card
    src/wrover_display/ WROVER display test
    src/wrover_sd/     WROVER SD card check
    src/simulator/     desktop program and serial port
    src/remote/        laptop window that sends key presses to the WROVER
    test/              host tests of src/core and src/platform
    fixtures/card/     library card used by the tests and the simulator
    fixtures/arabic-card/ the same card with two Arabic albums
    scenarios/         key scripts that reach each screen of the design
    docs/card-format.md the PLAYER/ folder the player reads
    scripts/fonts.sh   converts IBM Plex Sans into the LVGL fonts


Building
--------

direnv loads the development shell when you enter the folder. Allow it once:

    direnv allow

Without direnv, enter it with:

    nix develop

Build and upload the firmware:

    pio run -e device -t upload

Build and run the simulator:

    pio run -e simulator -t exec

Run the host tests:

    pio test -e test

The simulator reads /dev/ttyACM0 and the card in fixtures/card. Pass a port
and a card folder to use others:

    .pio/build/simulator/program /dev/null fixtures/arabic-card

Without a port it runs with the keyboard only. Its keys:

    arrows             Up, Down, Left, Right
    Return, Space      Center
    Backspace, Esc     Back
    c                  Context
    = and -            volume up and down
    p                  Power
    h                  drop the headphones
    b                  lower the battery by 5%

Render every screen of the design to PNG, one per line of
scenarios/screens.txt, on a fake clock and without a window:

    .pio/build/simulator/program --scenarios scenarios/screens.txt out

The simulator keeps the session and settings in .pio/simulator-state.
Regenerate the fixture cards from music-manager with
`go run ./cmd/pocket-fixture fixtures/card` and
`go run ./cmd/pocket-fixture -arabic fixtures/arabic-card`, then run
scripts/fonts.sh after changing the fonts.
