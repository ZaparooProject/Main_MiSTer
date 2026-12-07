#pragma once

#include <stdint.h>

// zaparoo_input: press a button as one of the core's players, the same way a
// controller assigned to that player would, without adding an input device.
//
//   zaparoo_input <nonce> <player> down|up|tap <button>
//   zaparoo_input <nonce> release
//
// <button> is a standard controller button (a b x y l r l2 r2 l3 r3 select
// start, using the SNES layout the default core mapping uses) or a direction
// (up down left right), mapped through the running core's default mapping. Or
// it is "core:<name>", one of the core's own button names (core:Coin), which
// may contain spaces and so comes last. The result is written to
// /tmp/zaparoo_input_state as "1 <pid> <state> <nonce>".

namespace zaparoo_player_input
{

constexpr int max_nonce = 64;
constexpr int max_button = 64;
// Core button n is joystick bit n + 4 and the mask is 32 bits wide.
constexpr int max_core_buttons = 28;

enum Action
{
	ACTION_DOWN,
	ACTION_UP,
	ACTION_TAP,
	ACTION_RELEASE,
};

struct Request
{
	char nonce[max_nonce + 1];
	char button[max_button + 1];
	int player; // 1-based
	Action action;
	bool core_name;
};

// Parses the arguments after "zaparoo_input ". The nonce is always taken when
// it is well formed, even if the rest fails, so the failure can be reported
// against it. Returns false for anything malformed.
bool parse(const char *args, Request *req);

// Returns the joystick bit of a direction (0-3), or -1.
int direction_bit(const char *name);

// Returns the SYS_BTN_* index of a standard button name, or -1.
int sys_button(const char *name);

// Looks name up in a core's comma-separated button list (as get_buttons()
// returns it: names only, without the J1 prefix) and returns its joystick bit,
// or -1. Case-insensitive; a "(...)" suffix on a core name is ignored, as the
// default mapping ignores it.
int core_button_bit(const char *list, const char *name);

} // namespace zaparoo_player_input
