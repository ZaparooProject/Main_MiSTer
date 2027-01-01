#pragma once

// 960x540p60 for HD CRTs while the frontend owns the screen. These sets sync
// to 1080i, and 540p is the same 33.75 kHz line rate without the interlace,
// which the scaler cannot produce. Nothing is written to MiSTer.ini, and a
// game core starts a new Main that reads the user's own mode.

// {hact, hfp, hs, hbp, vact, vfp, vs, vbp}: 1100 x 562 at 37.125 MHz is
// 33.75 kHz and 60.05 Hz. Half of 1080i's 2200 pixels at 74.25 MHz.
static const int HD_CRT_MODE[8] = { 960, 44, 22, 74, 540, 2, 5, 15 };
static const double HD_CRT_FPIX = 37.125;

// Switch the scaler's output to or from the HD CRT mode (hd_crt.inc, built
// into video.cpp). Never applies under Direct Video, whose output is not the
// scaler's.
void video_set_hd_crt(bool on);
