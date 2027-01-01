// Included by video.cpp ahead of video_init(), whose statics it needs.

static bool s_hd_crt = false;        // wanted
static bool s_hd_crt_active = false; // v_def holds the HD CRT mode
static bool s_hd_crt_loaded = false; // video_mode_load() has run
static vmode_custom_t s_hd_crt_user = {};
static int s_hd_crt_flags[3] = {};

// Called whenever video_mode_load() has rebuilt the user's modes.
static void hd_crt_mode_loaded(void)
{
	s_hd_crt_loaded = true;
	s_hd_crt_active = false;
	if (!s_hd_crt || video_is_direct()) return;

	s_hd_crt_user = v_def;
	s_hd_crt_flags[0] = vmode_def;
	s_hd_crt_flags[1] = vmode_pal;
	s_hd_crt_flags[2] = vmode_ntsc;

	memset(&v_def, 0, sizeof(v_def));
	v_def.item[0] = 1;
	for (int i = 0; i < 8; i++) v_def.item[i + 1] = HD_CRT_MODE[i];
	v_def.param.hpol = 1;
	v_def.param.vpol = 1;
	v_def.param.rb = 1;
	setPLL(HD_CRT_FPIX, &v_def);
	vmode_def = 1;
	vmode_pal = 0;
	vmode_ntsc = 0;
	s_hd_crt_active = true;
	printf("hd_crt: 960x540p60 output\n");
}

// The first mode of a menu core the frontend is about to start on. Chosen here
// so a return from a game never sends an HD CRT the user's own mode on the way.
static void hd_crt_init(void)
{
	s_hd_crt = alt_launcher_starts_hd_crt();
	hd_crt_mode_loaded();
}

void video_set_hd_crt(bool on)
{
	s_hd_crt = on;
	if (!s_hd_crt_loaded) return;

	if (on)
	{
		if (s_hd_crt_active || video_is_direct()) return;
		hd_crt_mode_loaded();
	}
	else
	{
		if (!s_hd_crt_active) return;
		v_def = s_hd_crt_user;
		vmode_def = s_hd_crt_flags[0];
		vmode_pal = s_hd_crt_flags[1];
		vmode_ntsc = s_hd_crt_flags[2];
		s_hd_crt_active = false;
		printf("hd_crt: output back to the user's mode\n");
	}

	video_set_mode(&v_def, 0);
	user_io_send_buttons(1);
	video_mode_adjust(1);
	// The wallpaper buffers are the old output's size.
	video_menu_bg(-1);
}
