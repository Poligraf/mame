MAME 0.139 (2010) for the Pandory DX, CRT build
===============================================

The same emulator and the same ROM sets as the normal Pandory MAME. The difference: on a 15 kHz CRT TV every game gets
its own resolution, so no lines and no text are lost. It can be installed next to the normal one.

CRT TV
  Set the box to 384x224 (the CRT setting of the button on its back). HDMI must be unplugged.
  * Games with up to 244 lines: every line shown, at the game's own speed (Capcom, Neo Geo, Konami, Sega ...).
  * Games with 245 to about 297 lines, such as Pac-Man (288): every line shown, but the TV runs slower, down to 50 Hz.
    The game keeps its speed; some pictures are left out.
  * Games with more lines (1941, DoDonPachi, Paperboy ...) are fitted into 288 lines. Lines are mixed, none is dropped, so
    the text can be read; it is a little softer than on the original screen.
  * A TV that only takes 60 Hz may roll with the last two kinds: set MAME_CRT_MINHZ=57 in mame_crt.sh.
  The TV hides the edges? Set MAME_CRT_WIDTH, MAME_CRT_X and MAME_CRT_Y in mame_crt.sh.
  Leaving a game puts the old mode back. This build only ever sets modes a 15 kHz TV can show, so it is not for VGA monitors:
  use the normal MAME there.
  STATUS: not yet tested on a real CRT. All modes keep the line frequency of the box's own CRT mode.
With HDMI connected it shows the normal picture.

INSTALL
  Copy the two folders in this zip onto the card root (usb / sd card), keeping the layout:
      <card>/pandory/mame_crt/                 the emulator (do not rename)
      <card>/roms_pandory/scripts/mame_crt.sh  start the game list
  Artwork layers (backdrops, overlays, bezels) are off for speed; set use_* to 1 in mame.ini to turn them on.
  Put your ROM zips in:   <card>/roms/mame2010/        (the launcher creates this folder if it is missing)
  Games that need a BIOS (Neo Geo: neogeo.zip) need it in the same folder. Use ROM sets that match MAME 0.139.

START
  mame_crt.sh       opens MAME's game list. Choose a game with up/down and accept with A (or K).

CONTROLS
  Player 1:  arrows = move          A B C D E F = buttons 1-6
             1 = Start 1            I = Coin 1  (Start also adds a coin, so a game can be started without Select)
  Player 2:  PageUp PageDown Home End = up down left right      K L M N O P = buttons 1-6
             2 = Start 2            9 = Coin 2  (Start 2 also adds a coin)
  Service credit: backslash (\), Service/test mode: F2
  Menu:      press Select (I) + Start (1), or 1 and 2 together, to open or close MAME's menu (inputs, dip switches, reset ...)
  Pause:     the Pause key (P is player 2 button 6). Quit the game: hold Select (or Start) and press button 4, or press both coin buttons (I and 9) together, or Esc on a keyboard. Menus: A/K = select. Show speed and frameskip on screen: press 1 and \ (service) together; it shows "speed 100%" and "auto 2/10" (frameskip in use).
  USB pad:   in a game chosen with the pad in EmulationStation: Xbox button or Back + Start = menu, Back + button 4 (Y) = quit.
  Free play: Start also puts in a coin. EmulationStation can switch that off for cabinets with a coin button (hold Start while a game starts: FREE PLAY).
  Game list: Up/Down scroll through all your games (sorted by name), Left/Right jump a page of 15. "Exit" is the last entry (Up from the first game goes to it). The volume is set in mame.ini (volume 0 = full, -32 = lowest).
  Players 3 and 4 have no keys. Games with a second joystick per player (twin stick) cannot use it with these keys.

GAMES
  All arcade drivers of MAME 0.139 (2010). games.txt lists every short name and title. Use ROM sets that match 0.139.
  Heavy late-90s boards (3D polygons, 32 bit CPUs) will not run at full speed on this CPU; 8 and 16 bit games mostly do.

IF SOMETHING DOES NOT WORK
  * Black screen or nothing starts:  open mame_crt.log in this folder and send it. Games whose ROMs do not match 0.139 show
    "ROM ... not found".
  * A game runs slowly:  press F11 to show the speed. The 1.2 GHz CPU runs most 8 and 16 bit games at full speed; the heaviest
    Neo Geo and CPS-1 games may skip frames. Frame skipping is automatic.
  * Speed: MAME draws each frame at the game's own size (window 1, maximize 0 in mame.ini) and leaves the scaling to the
    device's graphics chip. If the picture comes out small or not centred, set "window 0" and "maximize 1" in mame.ini to
    go back to MAME's own (slower) scaling.
  * Leave "multithreading 0" in mame.ini: on a TV this build draws on a second core in its own way.
  * Config, high scores and saves are in this folder (cfg, nvram, sta).
  * Video: "video soft" is the tested default. "-video opengl" (gl4es) is included but untested; run it from a shell:
    ./mame -video opengl <game>

FILES CREATED
  mame_crt.log (kept small), cfg/ nvram/ sta/ snap/ diff/ memcard/ comment/  (high scores, settings, saves, screenshots)

SOURCE AND LICENSES
  MAME 0.139 (c) the MAME team, license: LICENSE.txt (non-commercial; do not sell). Source: https://github.com/mamedev/mame (tag mame0139).
  The patch that adds the Pandory build is in the Pandory repo; changes: a "pandory" driver set, a self-test driver, two portability fixes,
  and build flags (-fno-delete-null-pointer-checks, -fsigned-char) needed by GCC 6.
  libs/libSDL-1.2.so.0 is sdl12-compat 1.2.64 (zlib license) with two Pandory patches; libs/libGL.so.1 is gl4es (MIT).
  See the licenses folder.
