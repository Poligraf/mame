MAME 0.139 (2010) for the Pandory DX
====================================

An arcade emulator with every game driver of MAME 0.139 (about 8,800 sets, see games.txt) and a built-in self test that
needs no ROM. Built from the official MAME 0.139 source with a small set of Pandory patches (see "Source" below).

INSTALL
  Copy the two folders in this zip onto the card root (usb / sd card), keeping the layout:
      <card>/pandory/mame/                 the emulator (do not rename)
      <card>/roms_pandory/scripts/mame.sh  start the game list
      <card>/roms_pandory/scripts/mame_test.sh  start the self test
  Put your ROM zips in:   <card>/roms/mame2010/        (the launcher creates this folder if it is missing)
  Games that need a BIOS (Neo Geo: neogeo.zip) need it in the same folder. Use ROM sets that match MAME 0.139.

START
  mame.sh       opens MAME's game list. Choose a game with up/down and accept with A (or K).
  mame_test.sh  starts "Pandory DX Test": colour bars, a moving box, a square per button that lights when pressed,
                and a beep while a button is held. Use it first to check picture, sound and buttons. Needs no ROM.

CONTROLS
  Player 1:  arrows = move          A B C D E F = buttons 1-6
             1 = Start 1            I = Coin 1  (Start also adds a coin, so a game can be started without Select)
  Player 2:  PageUp PageDown Home End = up down left right      K L M N O P = buttons 1-6
             2 = Start 2            9 = Coin 2  (Start 2 also adds a coin)
  Service credit: backslash (\), Service/test mode: F2
  Menu:      press 1 and 2 together to open or close MAME's menu (inputs, dip switches, reset ...)
  Pause:     the Pause key (P is player 2 button 6). Quit / back: the device menu button (or Esc on a keyboard).
  Players 3 and 4 have no keys. Games with a second joystick per player (twin stick) cannot use it with these keys.

GAMES
  All arcade drivers of MAME 0.139 (2010). games.txt lists every short name and title. Use ROM sets that match 0.139.
  Heavy late-90s boards (3D polygons, 32 bit CPUs) will not run at full speed on this CPU; 8 and 16 bit games mostly do.

IF SOMETHING DOES NOT WORK
  * Black screen or nothing starts:  open mame.log in this folder and send it. Games whose ROMs do not match 0.139 show
    "ROM ... not found".
  * A game runs slowly:  press F11 to show the speed. The 1.2 GHz CPU runs most 8 and 16 bit games at full speed; the heaviest
    Neo Geo and CPS-1 games may skip frames. Frame skipping is automatic.
  * Config, high scores and saves are in this folder (cfg, nvram, sta).
  * Video: "video soft" is the tested default. "-video opengl" (gl4es) is included but untested; run it from a shell:
    ./mame -video opengl <game>

FILES CREATED
  mame.log (kept small), cfg/ nvram/ sta/ snap/ diff/ memcard/ comment/  (high scores, settings, saves, screenshots)

SOURCE AND LICENSES
  MAME 0.139 (c) the MAME team, license: LICENSE.txt (non-commercial; do not sell). Source: https://github.com/mamedev/mame (tag mame0139).
  The patch that adds the Pandory build is in the Pandory repo; changes: a "pandory" driver set, a self-test driver, two portability fixes,
  and build flags (-fno-delete-null-pointer-checks, -fsigned-char) needed by GCC 6.
  libs/libSDL-1.2.so.0 is sdl12-compat 1.2.64 (zlib license) with two Pandory patches; libs/libGL.so.1 is gl4es (MIT).
  See the licenses folder.
