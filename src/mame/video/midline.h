/* Pandory: one line of the Midway Y/T-unit frame buffer to the screen bitmap (test: pandory/tests/midline_test.c).
 * dest[x] = ((v & hi) >> 8) | (v & lo) with v = src[(col + x) & 0x1ff]. The Y-unit did this through a table of 65536 pens (256 KB),
 * far more than the cache holds: 16% of all time in Smash TV on the device. */
#ifndef MIDLINE_H
#define MIDLINE_H
#ifdef __ARM_NEON
#include <arm_neon.h>
#endif

static void midway_copy_line(UINT16 *dest, const UINT16 *src, int col, int count, UINT16 hi, UINT16 lo)
{
	while (count > 0)
	{
		const UINT16 *s = src + (col & 0x1ff);
		int n = 0x200 - (col & 0x1ff);			/* up to where the line wraps round */

		if (n > count) n = count;
		col += n; count -= n;
#ifdef __ARM_NEON
		{
			uint16x8_t h = vdupq_n_u16(hi), l = vdupq_n_u16(lo);
			for ( ; n >= 8; n -= 8, s += 8, dest += 8)
			{
				uint16x8_t v = vld1q_u16(s);
				vst1q_u16(dest, vorrq_u16(vshrq_n_u16(vandq_u16(v, h), 8), vandq_u16(v, l)));
			}
		}
#endif
		for ( ; n > 0; n--, s++)
			*dest++ = ((*s & hi) >> 8) | (*s & lo);
	}
}
#endif
