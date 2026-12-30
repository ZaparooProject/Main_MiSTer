// Included by video.cpp ahead of video_set_mode(), whose statics it needs.

// The geometry words of the last full mode set (flag bits included), the ones
// in the core now, the width limit the video settings ask for, and the one in
// the core now.
static uint16_t s_trim_mode[8] = {}, s_trim_live[8] = {};
static uint16_t s_trim_base_width = 0, s_trim_width = 0;

// Called by video_set_mode() once it has sent `v`: that dropped any move. The
// width limit is separate and stays.
static void scaler_trim_mode_sent(const vmode_custom_t &v)
{
	for (int i = 0; i < 8; i++) s_trim_mode[i] = v.item[i + 1] & 0xFFF;
	s_trim_mode[0] |= (v_cur.param.pr << 15) | ((use_vrr ? 1 : 0) << 14);
	s_trim_mode[2] |= !!v_cur.param.hpol << 15;
	s_trim_mode[6] |= !!v_cur.param.vpol << 15;
	memcpy(s_trim_live, s_trim_mode, sizeof(s_trim_live));
}

// Called by video_scaling_adjust() once it has sent the width limit `width`,
// which replaced a trimmed one. It runs whenever the core's video changes.
static void scaler_trim_width_sent(uint16_t width)
{
	s_trim_base_width = s_trim_width = width;
}

void video_set_scaler_trim(const ScalerTrim &trim)
{
	int m[8];
	for (int i = 0; i < 8; i++) m[i] = s_trim_mode[i] & 0xFFF;
	if (!m[0]) return;

	const double line_hz = v_cur.Fpix * 1000000.0 / (m[0] + m[1] + m[2] + m[3]);
	const ScalerGeometry g = scaler_trim_apply({ m[0], m[1], m[2], m[3], m[4], m[5], m[6], m[7], s_trim_base_width }, trim, line_hz);

	const int item[8] = { g.hact, g.hfp, g.hs, g.hbp, g.vact, g.vfp, g.vs, g.vbp };
	uint16_t words[8];
	for (int i = 0; i < 8; i++) words[i] = (s_trim_mode[i] & 0xF000) | item[i];

	if (memcmp(words, s_trim_live, sizeof(words)))
	{
		// Bit 13 of the first word asks for the geometry alone. A menu core
		// that predates it takes this as the start of a full mode set and
		// waits for the buttons word, then restarts the PLL on the settings
		// it has: the picture drops out for a moment but ends up the same.
		spi_uio_cmd_cont(UIO_SET_VIDEO);
		for (int i = 0; i < 8; i++) spi_w(words[i] | (i ? 0 : 0x2000));
		DisableIO();
		user_io_send_buttons(1);
		memcpy(s_trim_live, words, sizeof(words));
	}

	if (g.max_width != s_trim_width)
	{
		spi_uio_cmd16(UIO_SETWIDTH, g.max_width);
		s_trim_width = g.max_width;
	}
}
