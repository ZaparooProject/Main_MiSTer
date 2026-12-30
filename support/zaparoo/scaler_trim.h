#pragma once

#include <stdint.h>

// The CRT position and width trims, applied to the scaler's output mode.
//
// The menu core applies them on its direct analog path, by moving the sync
// and by re-timing the pixels. With vga_scaler=1 the VGA pins carry the
// scaler's output instead, and neither survives the trip: the scaler finds
// the picture by its active area and makes its own sync. The same trims are
// therefore repeated here on the scaler's own geometry.

struct ScalerTrim
{
	int h;     // native pixels, + = right
	int v;     // native lines (of a field in 480i), + = down
	int size;  // 1/64 of the width, + = wider
	int mode;  // native video standard, CRT_STD_*
};

struct ScalerGeometry
{
	// Active, front porch, sync, back porch; horizontal then vertical.
	int hact, hfp, hs, hbp;
	int vact, vfp, vs, vbp;
	// UIO_SETWIDTH, 0 = the whole active width. On the way in, the limit the
	// video settings ask for (vscale_border).
	int max_width;
};

// Above this line rate a display fed by the same output can lock to the
// standard mode, and a different active width could make it drop the picture.
// The scaler can narrow the picture without touching the mode, so only
// widening depends on it.
static const double SCALER_TRIM_WIDEN_MAX_LINE_HZ = 20000.0;

static inline int scaler_trim_round_div(int n, int d)
{
	return (n >= 0) ? (n + d / 2) / d : -((-n + d / 2) / d);
}

// Move `shift` from the front porch to the back porch, keeping at least
// `floor` of each unless the mode itself has less.
static inline void scaler_trim_shift(int *front, int *back, int shift, int floor)
{
	int front_room = *front > floor ? *front - floor : 0;
	int back_room = *back > floor ? *back - floor : 0;
	if (shift > front_room) shift = front_room;
	if (shift < -back_room) shift = -back_room;
	*front -= shift;
	*back += shift;
}

// Line and frame totals never change, so neither do the sync rates.
static inline ScalerGeometry scaler_trim_apply(ScalerGeometry g, const ScalerTrim &t, double line_hz)
{
	const int porch_h = 2, porch_v = 1;
	const int native_w = (t.mode == 1) ? 720 : 352;
	const int native_h = (t.mode == 2) ? 288 : 240;
	const int hact = g.hact, vact = g.vact;
	const int width = (g.max_width > 0 && g.max_width < hact) ? g.max_width : hact;

	g.max_width = width < hact ? width : 0;
	if (t.size < 0)
	{
		g.max_width = width + scaler_trim_round_div(width * t.size, 64);
	}
	else if (t.size > 0 && line_hz > 0 && line_hz < SCALER_TRIM_WIDEN_MAX_LINE_HZ)
	{
		int side = scaler_trim_round_div(hact * t.size, 128);
		int porch = g.hfp < g.hbp ? g.hfp : g.hbp;
		int room = porch > porch_h ? porch - porch_h : 0;
		if (side > room) side = room;
		g.hact += side * 2;
		g.hfp -= side;
		g.hbp -= side;
		if (g.max_width) g.max_width += side * 2;
	}

	scaler_trim_shift(&g.hfp, &g.hbp, scaler_trim_round_div(t.h * hact, native_w), porch_h);
	scaler_trim_shift(&g.vfp, &g.vbp, scaler_trim_round_div(t.v * vact, native_h), porch_v);
	return g;
}

// Decode the control words the menu core reads (see crt_settings.h). False
// when nothing is publishing a frame or the words are not ones it knows.
static inline bool scaler_trim_decode(const uint32_t w[3], ScalerTrim *t)
{
	const uint32_t magic = w[1] >> 16;
	if (!w[0] || (magic != 0x5A50 && magic != 0x5A51)) return false;

	t->h = (int8_t)(w[1] >> 8);
	if (magic == 0x5A51)
	{
		t->v = (int8_t)(w[1] & 0xFC) >> 2;
		t->mode = w[1] & 3;
	}
	else
	{
		t->v = (int8_t)(w[1] & 0xF0) >> 4;
		t->mode = w[1] & 0xF;
	}

	t->size = ((w[2] >> 16) == 0x5A52) ? (int8_t)w[2] : 0;
	if (t->size < -8) t->size = -8;
	if (t->size > 2) t->size = 2;
	return true;
}

// Repeat `trim` on the scaler's output (scaler_trim.inc, built into video.cpp).
// Writes only what differs from the core's state.
void video_set_scaler_trim(const ScalerTrim &trim);
