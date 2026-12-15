/***************************************************************************

    pdxtest.c

    Pandory DX self-test "game". Needs NO ROMs.

    * top half: colour bars        -> proves video output and colours
    * bottom: a moving white box   -> proves frames are really updating
    * 4 rows of squares            -> one square per cabinet input; it lights when pressed
    * a text line on the screen    -> names every input that is currently pressed
    * a beep while anything is held-> proves audio output

    Run it with:   mame pdxtest

***************************************************************************/

#include "emu.h"
#include "cpu/z80/z80.h"
#include "sound/beep.h"


/*************************************
 *
 *  Memory map: plain RAM, the Z80 just runs NOPs
 *
 *************************************/

static ADDRESS_MAP_START( pdxtest_map, ADDRESS_SPACE_PROGRAM, 8 )
	AM_RANGE(0x0000, 0xffff) AM_RAM
ADDRESS_MAP_END


/*************************************
 *
 *  Input ports (active high, so a set bit = pressed)
 *
 *************************************/

static INPUT_PORTS_START( pdxtest )
	PORT_START("P1")
	PORT_BIT( 0x01, IP_ACTIVE_HIGH, IPT_JOYSTICK_UP ) PORT_PLAYER(1)
	PORT_BIT( 0x02, IP_ACTIVE_HIGH, IPT_JOYSTICK_DOWN ) PORT_PLAYER(1)
	PORT_BIT( 0x04, IP_ACTIVE_HIGH, IPT_JOYSTICK_LEFT ) PORT_PLAYER(1)
	PORT_BIT( 0x08, IP_ACTIVE_HIGH, IPT_JOYSTICK_RIGHT ) PORT_PLAYER(1)
	PORT_BIT( 0x10, IP_ACTIVE_HIGH, IPT_BUTTON1 ) PORT_PLAYER(1)
	PORT_BIT( 0x20, IP_ACTIVE_HIGH, IPT_BUTTON2 ) PORT_PLAYER(1)
	PORT_BIT( 0x40, IP_ACTIVE_HIGH, IPT_BUTTON3 ) PORT_PLAYER(1)
	PORT_BIT( 0x80, IP_ACTIVE_HIGH, IPT_BUTTON4 ) PORT_PLAYER(1)

	PORT_START("P1B")
	PORT_BIT( 0x01, IP_ACTIVE_HIGH, IPT_BUTTON5 ) PORT_PLAYER(1)
	PORT_BIT( 0x02, IP_ACTIVE_HIGH, IPT_BUTTON6 ) PORT_PLAYER(1)
	PORT_BIT( 0x04, IP_ACTIVE_HIGH, IPT_START1 )
	PORT_BIT( 0x08, IP_ACTIVE_HIGH, IPT_COIN1 )
	PORT_BIT( 0x10, IP_ACTIVE_HIGH, IPT_START2 )
	PORT_BIT( 0x20, IP_ACTIVE_HIGH, IPT_COIN2 )
	PORT_BIT( 0x40, IP_ACTIVE_HIGH, IPT_SERVICE1 )
	PORT_BIT( 0x80, IP_ACTIVE_HIGH, IPT_UNUSED )

	PORT_START("P2")
	PORT_BIT( 0x01, IP_ACTIVE_HIGH, IPT_JOYSTICK_UP ) PORT_PLAYER(2)
	PORT_BIT( 0x02, IP_ACTIVE_HIGH, IPT_JOYSTICK_DOWN ) PORT_PLAYER(2)
	PORT_BIT( 0x04, IP_ACTIVE_HIGH, IPT_JOYSTICK_LEFT ) PORT_PLAYER(2)
	PORT_BIT( 0x08, IP_ACTIVE_HIGH, IPT_JOYSTICK_RIGHT ) PORT_PLAYER(2)
	PORT_BIT( 0x10, IP_ACTIVE_HIGH, IPT_BUTTON1 ) PORT_PLAYER(2)
	PORT_BIT( 0x20, IP_ACTIVE_HIGH, IPT_BUTTON2 ) PORT_PLAYER(2)
	PORT_BIT( 0x40, IP_ACTIVE_HIGH, IPT_BUTTON3 ) PORT_PLAYER(2)
	PORT_BIT( 0x80, IP_ACTIVE_HIGH, IPT_BUTTON4 ) PORT_PLAYER(2)

	PORT_START("P2B")
	PORT_BIT( 0x01, IP_ACTIVE_HIGH, IPT_BUTTON5 ) PORT_PLAYER(2)
	PORT_BIT( 0x02, IP_ACTIVE_HIGH, IPT_BUTTON6 ) PORT_PLAYER(2)
	PORT_BIT( 0xfc, IP_ACTIVE_HIGH, IPT_UNUSED )
INPUT_PORTS_END


/*************************************
 *
 *  Video
 *
 *************************************/

static const char *const input_names[4][8] =
{
	{ "P1-UP", "P1-DOWN", "P1-LEFT", "P1-RIGHT", "P1-B1", "P1-B2", "P1-B3", "P1-B4" },
	{ "P1-B5", "P1-B6", "START1", "COIN1", "START2", "COIN2", "SERVICE", "" },
	{ "P2-UP", "P2-DOWN", "P2-LEFT", "P2-RIGHT", "P2-B1", "P2-B2", "P2-B3", "P2-B4" },
	{ "P2-B5", "P2-B6", "", "", "", "", "", "" }
};

static VIDEO_UPDATE( pdxtest )
{
	static const UINT32 bars[8] = { 0xffffff, 0xffff00, 0x00ffff, 0x00ff00, 0xff00ff, 0xff0000, 0x0000ff, 0x000000 };
	static UINT32 frame = 0;
	static UINT32 last_state = 0xffffffff;
	UINT32 state[4];
	UINT32 packed;
	int any = 0;
	int x, y, row, bit;
	running_device *beep;

	state[0] = input_port_read(screen->machine, "P1");
	state[1] = input_port_read(screen->machine, "P1B");
	state[2] = input_port_read(screen->machine, "P2");
	state[3] = input_port_read(screen->machine, "P2B");
	packed = (state[0] & 0xff) | ((state[1] & 0xff) << 8) | ((state[2] & 0xff) << 16) | ((state[3] & 0xff) << 24);
	any = (packed != 0);

	/* background: bars on top, dark grey below */
	for (y = cliprect->min_y; y <= cliprect->max_y; y++)
	{
		UINT32 *dst = BITMAP_ADDR32(bitmap, y, 0);
		for (x = cliprect->min_x; x <= cliprect->max_x; x++)
			dst[x] = (y < 110) ? bars[(x / 40) & 7] : 0x303030;
	}

	/* moving box: 24x24, 2 pixels per frame, bounces horizontally */
	{
		int pos = (frame * 2) % 592;
		int bx = (pos < 296) ? pos : 592 - pos;
		for (y = 130; y < 154; y++)
			for (x = bx; x < bx + 24; x++)
				if (x >= cliprect->min_x && x <= cliprect->max_x && y >= cliprect->min_y && y <= cliprect->max_y)
					*BITMAP_ADDR32(bitmap, y, x) = 0xffffff;
	}

	/* input squares: 4 rows of 8, 30 px apart; lit = bright green, idle = dark */
	for (row = 0; row < 4; row++)
		for (bit = 0; bit < 8; bit++)
		{
			UINT32 c;
			int sx = 40 + bit * 30, sy = 166 + row * 18;
			if (input_names[row][bit][0] == 0)
				continue;
			c = (state[row] & (1 << bit)) ? 0x00ff40 : 0x505050;
			for (y = sy; y < sy + 12; y++)
				for (x = sx; x < sx + 24; x++)
					if (x >= cliprect->min_x && x <= cliprect->max_x && y >= cliprect->min_y && y <= cliprect->max_y)
						*BITMAP_ADDR32(bitmap, y, x) = c;
		}

	/* text: names of everything pressed (only when the set changes) */
	if (packed != last_state)
	{
		last_state = packed;
		if (any)
		{
			char text[256];
			int len = 0;
			text[0] = 0;
			for (row = 0; row < 4; row++)
				for (bit = 0; bit < 8; bit++)
					if ((state[row] & (1 << bit)) && input_names[row][bit][0] != 0)
						len += snprintf(text + len, sizeof(text) - len, "%s ", input_names[row][bit]);
			popmessage("%s", text);
		}
		else
			popmessage(NULL);

		/* audio: a beep while anything is held */
		beep = screen->machine->device("beep");
		if (beep != NULL)
		{
			beep_set_frequency(beep, 440);
			beep_set_state(beep, any);
		}
	}

	frame++;
	return 0;
}


/*************************************
 *
 *  Machine driver
 *
 *************************************/

static MACHINE_DRIVER_START( pdxtest )

	/* basic machine hardware */
	MDRV_CPU_ADD("maincpu", Z80, 4000000)
	MDRV_CPU_PROGRAM_MAP(pdxtest_map)

	/* video hardware */
	MDRV_SCREEN_ADD("screen", RASTER)
	MDRV_SCREEN_REFRESH_RATE(60)
	MDRV_SCREEN_VBLANK_TIME(ATTOSECONDS_IN_USEC(0))
	MDRV_SCREEN_FORMAT(BITMAP_FORMAT_RGB32)
	MDRV_SCREEN_SIZE(320, 240)
	MDRV_SCREEN_VISIBLE_AREA(0, 319, 0, 239)
	MDRV_VIDEO_UPDATE(pdxtest)

	/* sound hardware */
	MDRV_SPEAKER_STANDARD_MONO("mono")
	MDRV_SOUND_ADD("beep", BEEP, 0)
	MDRV_SOUND_ROUTE(ALL_OUTPUTS, "mono", 0.50)
MACHINE_DRIVER_END


/*************************************
 *
 *  ROM definition: none needed
 *
 *************************************/

ROM_START( pdxtest )
	ROM_REGION( 0x10000, "maincpu", ROMREGION_ERASE00 )
ROM_END


GAME( 2026, pdxtest, 0, pdxtest, pdxtest, 0, ROT0, "Pandory", "Pandory DX Test (video, input, audio; no ROM needed)", 0 )
