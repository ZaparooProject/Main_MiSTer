// zaparoo_input: Zaparoo Core presses a button as one of the core's players.
// #included into input.cpp for key_states, grabbed and the input_poll tick.
//
// A press is a key_states entry under a key code no real device produces, so
// build_joy_mask() ORs it into that player's mask like any other controller
// assigned to the player. No input device is created, so no player slot is
// taken and the player's own controller keeps its slot. The masks are ORed:
// releasing an injected button never releases one the player is holding.

#include "support/zaparoo/player_input.h"

// Outside evdev codes, KEY_EMU+n and the 0x8000|i keyboard joystick codes.
#define ZAPAROO_INPUT_KEY 0x5A500000u
#define ZAPAROO_INPUT_TAP_MS 100

static const char s_zp_input_state_path[] = "/tmp/zaparoo_input_state";
static const char s_zp_input_state_tmp_path[] = "/tmp/zaparoo_input_state.tmp";

// Release time of a pending tap, per player and joystick bit. 0 = none.
static unsigned long s_zp_tap_at[NUMPLAYERS][32] = {};
// Taps whose press the core has not been sent yet. Their release time starts
// at the poll that sends the press, so a slow poll cannot release a tap before
// the core ever saw it.
static uint32_t s_zp_tap_unsent[NUMPLAYERS] = {};

// The core's default mapping of each standard button, as the joystick bits a
// stock controller with no saved mapping would set. Main restarts on every
// core load, so the cache never outlives the core it was built for.
static bool s_zp_sys_ready = false;
static uint32_t s_zp_sys_mask[NUMBUTTONS] = {};

static void zp_input_publish(const char *state, const char *nonce)
{
	FILE *fp = fopen(s_zp_input_state_tmp_path, "wt");
	if (!fp)
	{
		printf("zaparoo_input: unable to publish state: %s\n", strerror(errno));
		return;
	}
	int written = fprintf(fp, "1 %d %s %s\n", getpid(), state, nonce && *nonce ? nonce : "-");
	if (fclose(fp) || written < 0)
	{
		unlink(s_zp_input_state_tmp_path);
		return;
	}
	if (rename(s_zp_input_state_tmp_path, s_zp_input_state_path))
	{
		printf("zaparoo_input: unable to replace state: %s\n", strerror(errno));
		unlink(s_zp_input_state_tmp_path);
	}
}

static void zp_input_build_sys_masks()
{
	// A device map where each standard button is its own non-zero code, so
	// the core map map_joystick() builds says which core bits each one drives.
	static const int sys_buttons[] = {
		SYS_BTN_A, SYS_BTN_B, SYS_BTN_X, SYS_BTN_Y, SYS_BTN_L, SYS_BTN_R,
		SYS_BTN_SELECT, SYS_BTN_START, SYS_BTN_L2, SYS_BTN_R2, SYS_BTN_L3, SYS_BTN_R3,
	};
	const uint32_t code_base = 0x5A00;
	uint32_t mmap[NUMBUTTONS] = {};
	uint32_t map[NUMBUTTONS] = {};
	for (int sys : sys_buttons) mmap[sys] = code_base + sys;

	map_joystick(map, mmap, NULL, 0);

	memset(s_zp_sys_mask, 0, sizeof(s_zp_sys_mask));
	// Core button n is joystick bit n + 4, after the four directions.
	for (int bit = 4; bit < 32 && bit < NUMBUTTONS; bit++)
	{
		for (int sys : sys_buttons)
		{
			if (map[bit] == code_base + sys) s_zp_sys_mask[sys] |= 1u << bit;
		}
	}
	s_zp_sys_ready = true;
}

// Why a press cannot land right now, or NULL. input_poll() zeroes every
// player and wipes key_states while input is not grabbed or the OSD is up, so
// a press then would be dropped without a trace.
static const char *zp_input_refusal()
{
	if (user_io_osd_is_visible()) return "osd";
	if (!grabbed || is_menu() || video_fb_state() || alt_launcher_active()) return "unavailable";
	return NULL;
}

static uint32_t zp_input_mask(const zaparoo_player_input::Request &req)
{
	if (req.core_name)
	{
		int bit = zaparoo_player_input::core_button_bit(get_buttons(0), req.button);
		return bit < 0 ? 0 : 1u << bit;
	}
	int dir = zaparoo_player_input::direction_bit(req.button);
	if (dir >= 0) return 1u << dir;
	int sys = zaparoo_player_input::sys_button(req.button);
	if (sys < 0) return 0;
	if (!s_zp_sys_ready) zp_input_build_sys_masks();
	return s_zp_sys_mask[sys];
}

static void zp_input_set(int player, uint32_t mask, bool press)
{
	set_key_state(player, ZAPAROO_INPUT_KEY, press, mask);
	s_zp_tap_unsent[player] &= ~mask;
	for (int bit = 0; bit < 32; bit++)
	{
		if (mask & (1u << bit)) s_zp_tap_at[player][bit] = 0;
	}
}

static void zp_input_release_all()
{
	for (int player = 0; player < NUMPLAYERS; player++) zp_input_set(player, 0xFFFFFFFFu, false);
}

bool zaparoo_player_input_command(const char *args)
{
	zaparoo_player_input::Request req;
	if (!zaparoo_player_input::parse(args, &req))
	{
		printf("zaparoo_input: bad argument: %s\n", args);
		zp_input_publish("bad", req.nonce);
		return false;
	}

	if (req.action == zaparoo_player_input::ACTION_RELEASE)
	{
		zp_input_release_all();
		zp_input_publish("ok", req.nonce);
		return true;
	}

	int player = req.player - 1;
	uint32_t mask = zp_input_mask(req);

	// A release always goes through, so a held button can be let go of
	// whatever happened since it was pressed.
	if (req.action == zaparoo_player_input::ACTION_UP)
	{
		if (mask) zp_input_set(player, mask, false);
		zp_input_publish(mask ? "ok" : "unknown", req.nonce);
		return true;
	}

	const char *refusal = zp_input_refusal();
	if (refusal)
	{
		zp_input_publish(refusal, req.nonce);
		return true;
	}
	if (!mask)
	{
		printf("zaparoo_input: core has no button %s\n", req.button);
		zp_input_publish("unknown", req.nonce);
		return true;
	}

	zp_input_set(player, mask, true);
	if (req.action == zaparoo_player_input::ACTION_TAP) s_zp_tap_unsent[player] |= mask;
	zp_input_publish("ok", req.nonce);
	return true;
}

// From input_poll(), before the player masks are built. A tap's press goes out
// in the mask this poll builds, so its release time starts here.
static void zaparoo_player_input_tick()
{
	for (int player = 0; player < NUMPLAYERS; player++)
	{
		if (s_zp_tap_unsent[player])
		{
			unsigned long release_at = GetTimer(ZAPAROO_INPUT_TAP_MS);
			if (!release_at) release_at = 1;
			for (int bit = 0; bit < 32; bit++)
			{
				if (s_zp_tap_unsent[player] & (1u << bit)) s_zp_tap_at[player][bit] = release_at;
			}
			s_zp_tap_unsent[player] = 0;
		}
		for (int bit = 0; bit < 32; bit++)
		{
			unsigned long at = s_zp_tap_at[player][bit];
			if (!at || !CheckTimer(at)) continue;
			s_zp_tap_at[player][bit] = 0;
			set_key_state(player, ZAPAROO_INPUT_KEY, false, 1u << bit);
		}
	}
}
