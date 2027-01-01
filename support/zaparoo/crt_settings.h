#pragma once

#include <stdbool.h>
#include <stdint.h>

// Native CRT settings shared with the Zaparoo frontend. The frontend owns
// these normally; this side duplicates just enough for the OSD fallback page
// (support/zaparoo/launcher_pages.cpp) so a user whose frontend cannot show
// a picture on the CRT can still fix the standard and centering.
//
// Video standard ids are the DDR word1 mode nibble and byte 1 of
// zaparoo_launcher_crt.bin: 0 NTSC 352x240p60, 1 480i 720x480i60,
// 2 PAL 352x288p50. The frontend persists the standard and the H/V
// centering trims under [settings] in zaparoo/frontend.toml and treats that
// file as authoritative on its next start.

#define CRT_STD_NTSC 0
#define CRT_STD_480I 1
#define CRT_STD_PAL  2

// Picture shape, byte 2 of zaparoo_launcher_crt.bin and bit 8 of word2. 16:9
// widens the raster to 468 pixels so they keep their shape on a wide tube.
// NTSC and PAL only: 480i has no wide raster.
#define CRT_ASPECT_4_3  0
#define CRT_ASPECT_16_9 1

struct CrtState
{
	bool enabled;
	uint8_t standard; // CRT_STD_*
	uint8_t aspect;   // CRT_ASPECT_*
};

// The aspect a standard actually runs at.
static inline bool crt_state_wide(const CrtState &s)
{
	return s.aspect == CRT_ASPECT_16_9 && s.standard != CRT_STD_480I;
}

void crt_state_load(CrtState *s);
bool crt_state_save(const CrtState &s);

// The HD CRT (540p) output, zaparoo_launcher_hdcrt.bin: one byte, 0/1. Owned
// by the frontend, separate from the 15 kHz settings above.
bool crt_hd_load(void);

// Record the settings a display change is about to replace, so the frontend
// can ask whether to keep the new picture and put the old one back if nobody
// answers (see display_previous in the frontend). An unanswered record from
// this boot is left alone: it holds the last settings known to work.
void crt_previous_save(void);

void crt_native_dims(uint8_t standard, bool wide, int *w, int *h);

#define CRT_H_OFFSET_MIN -8
#define CRT_H_OFFSET_MAX  8
#define CRT_V_OFFSET_MIN -8
#define CRT_V_OFFSET_MAX  2

// Analog H size (width stretch), steps of 1/64 pixel period. 0 = unity
// (retimer bypassed). Positive limit +2: the retimer drains each line
// before the incoming HSYNC and NTSC's 12 px front porch caps the growth.
#define CRT_H_SIZE_MIN -8
#define CRT_H_SIZE_MAX  2

const char *crt_standard_name(uint8_t mode);
uint8_t crt_standard_next(uint8_t mode);

// frontend.toml [settings] mirror. Writes edit one line in place and keep
// everything else in the file untouched.
bool crt_toml_set_standard(uint8_t mode);
bool crt_toml_set_aspect(uint8_t aspect);
void crt_toml_get_offsets(int *h, int *v);
bool crt_toml_set_offsets(int h, int v);
void crt_toml_get_hsize(int *s);
bool crt_toml_set_hsize(int s);

// Live centering: rewrites DDR control word1. Only meaningful while the
// menu core is scanning a published frame (frontend --crt or the test
// pattern below).
void crt_offsets_apply_live(int h, int v, uint8_t mode);

// Interim word2 contract (analog H size). The core's per-vblank control
// poll reads two 64-bit beats at 0x3A000000: beat 1 is the unchanged v2
// word0/word1 (magics 0x5A50/0x5A51); beat 2's low word ("word2", bytes
// 0x08-0x0B) is [31:16] magic 0x5A52, [15:9] reserved 0, [8] wide (16:9
// raster), [7:0] signed h_size (core-clamped to -8..+2; anything without the
// magic reads as 0).
// Word2 ownership matches word1's offsets exactly: a running frontend owns it
// and re-asserts both words on every frame (saved h_size at arm, live
// calibration nudges, aspect), so word2 self-heals after alt_launcher's
// pre-spawn 3 MB blank the same way word0's counter does -- Main does not
// restore it. Main only authors word2 from this page's live apply and the
// test pattern (while the frontend is not the writer). Main's OSD save
// respawns the frontend so the two writers never run stale side by side.
// h_size applies only while word1's magic is valid. The deferred v3 plan
// (plans/menu-crt-video-plan.md sec. 7) repurposes byte 0x08 and moves
// 0x5A52 into word1; matched releases will replace this layout wholesale.
void crt_hsize_apply_live(int s, bool wide);

// With vga_scaler=1 the analog pins carry the scaler's output, which none of
// the words above reach. Follows them, whoever wrote them, and repeats the
// trims on the scaler's own mode (scaler_trim.h).
void crt_scaler_trim_poll(void);

// Main-drawn alignment pattern published into DDR slot 0 so centering can
// be adjusted without a running frontend. unpublish returns the core to
// its default pattern.
bool crt_test_pattern_publish(uint8_t mode, bool wide, int h, int v);
void crt_test_pattern_unpublish(void);
bool crt_test_pattern_active(void);
