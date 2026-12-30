// Standalone host test: g++ -Wall -Wextra -o /tmp/t scaler_trim_test.cpp && /tmp/t
#include "../scaler_trim.h"
#include <assert.h>
#include <stdio.h>

static ScalerGeometry issue_mode(void)
{
	// video_mode=640,21,60,79,288,0,4,20,12587
	return { 640, 21, 60, 79, 288, 0, 4, 20, 0 };
}

static int htotal(const ScalerGeometry &g) { return g.hact + g.hfp + g.hs + g.hbp; }
static int vtotal(const ScalerGeometry &g) { return g.vact + g.vfp + g.vs + g.vbp; }

int main()
{
	const double crt = 12587000.0 / 800;
	const ScalerGeometry base = issue_mode();

	ScalerGeometry g = scaler_trim_apply(base, { 0, 0, 0, 2 }, crt);
	assert(g.hact == 640 && g.hfp == 21 && g.hbp == 79 && g.vfp == 0 && g.vbp == 20 && !g.max_width);

	// Every setting on every standard keeps the totals and the sync widths.
	for (int mode = 0; mode < 3; mode++)
		for (int h = -8; h <= 8; h++)
			for (int v = -8; v <= 2; v++)
				for (int s = -8; s <= 2; s++)
				{
					g = scaler_trim_apply(base, { h, v, s, mode }, crt);
					assert(htotal(g) == htotal(base) && vtotal(g) == vtotal(base));
					assert(g.hs == base.hs && g.vs == base.vs && g.vact == base.vact);
					assert(g.hfp >= 2 && g.hbp >= 2 && g.vfp >= 0 && g.vbp >= 1);
				}

	// Narrowing leaves the mode alone; the core centers the window.
	g = scaler_trim_apply(base, { 0, 0, -8, 0 }, crt);
	assert(g.hact == 640 && g.hfp == 21 && g.max_width == 560);
	int last = 640;
	for (int s = -1; s >= -8; s--)
	{
		g = scaler_trim_apply(base, { 0, 0, s, 0 }, 31469);
		assert(g.max_width < last);
		last = g.max_width;
	}

	// Widening takes the porches evenly, and only at a CRT line rate.
	g = scaler_trim_apply(base, { 0, 0, 2, 0 }, crt);
	assert(g.hact == 660 && g.hfp == 11 && g.hbp == 69 && !g.max_width);
	g = scaler_trim_apply(base, { 0, 0, 2, 0 }, 31469);
	assert(g.hact == 640 && g.hfp == 21 && !g.max_width);
	g = scaler_trim_apply(base, { 0, 0, 2, 0 }, 0);
	assert(g.hact == 640);

	// A width limit from the video settings holds, and the trim works from it.
	ScalerGeometry border = base;
	border.max_width = 600;
	assert(scaler_trim_apply(border, { 0, 0, 0, 0 }, crt).max_width == 600);
	assert(scaler_trim_apply(border, { 0, 0, -8, 0 }, crt).max_width == 525);
	g = scaler_trim_apply(border, { 0, 0, 2, 0 }, crt);
	assert(g.hact == 660 && g.max_width == 620);

	// Right is a shorter front porch, left a longer one.
	g = scaler_trim_apply(base, { 4, 0, 0, 0 }, crt);
	assert(g.hfp == 14 && g.hbp == 86);
	g = scaler_trim_apply(base, { -4, 0, 0, 0 }, crt);
	assert(g.hfp == 28 && g.hbp == 72);
	// Past the porch it stops.
	g = scaler_trim_apply(base, { 100, 0, 0, 0 }, crt);
	assert(g.hfp == 2);

	// No vertical front porch: nothing to move down into, but up works.
	g = scaler_trim_apply(base, { 0, 2, 0, 2 }, crt);
	assert(g.vfp == 0 && g.vbp == 20);
	g = scaler_trim_apply(base, { 0, -3, 0, 2 }, crt);
	assert(g.vfp == 3 && g.vbp == 17);

	ScalerTrim t;
	const uint32_t stopped[3] = { 0, 0x5A510000u, 0x5A520000u };
	const uint32_t blank[3] = { 0, 0, 0 };
	const uint32_t junk[3] = { 5, 0x12345678u, 0 };
	assert(!scaler_trim_decode(stopped, &t));
	assert(!scaler_trim_decode(blank, &t));
	assert(!scaler_trim_decode(junk, &t));

	// Frontend: h -3, v -8, PAL, size -5.
	const uint32_t extended[3] = { 4, 0x5A510000u | (0xFDu << 8) | ((0x38u) << 2) | 2u, 0x5A5200FBu };
	assert(scaler_trim_decode(extended, &t));
	assert(t.h == -3 && t.v == -8 && t.mode == 2 && t.size == -5);

	// Main's OSD: h +8, v -8, 480i, size +2.
	const uint32_t legacy[3] = { 4, 0x5A500000u | (8u << 8) | (8u << 4) | 1u, 0x5A520002u };
	assert(scaler_trim_decode(legacy, &t));
	assert(t.h == 8 && t.v == -8 && t.mode == 1 && t.size == 2);

	// A frontend that predates word2 leaves the width alone.
	const uint32_t no_size[3] = { 4, 0x5A510000u, 7 };
	assert(scaler_trim_decode(no_size, &t) && t.size == 0);

	printf("scaler_trim_test: ok\n");
	return 0;
}
