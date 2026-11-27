MP3 Player
==========

Firmware and desktop simulator for a pocket MP3 player. The simulator runs
the whole player interface in a 240x280 window over a library card folder
made by music-manager, with fake audio and a fake Bluetooth. The ESP32-C3
Super Mini board sends its button presses over USB serial so the simulator
can be driven from real buttons.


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


Layout
------

    platformio.ini     build environments: device and simulator
    unflags.py         applies build_unflags to the framework's flags
    flake.nix          development shell
    .envrc             loads the development shell through direnv
    src/core/          keys, protocol, library reader, queue, player, menus
                       and the App controller that turns keys into a View
    src/platform/      card, storage, audio, clock and Bluetooth interfaces
                       with their fakes and folder-backed versions
    src/ui/            draws a View with LVGL; fonts and the cover cache
    src/device/        firmware
    src/simulator/     desktop program and serial port
    test/              host tests of src/core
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
