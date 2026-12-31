#pragma once

#include <stdbool.h>

// Dispatcher for every "zaparoo_" command arriving on /dev/MiSTer_cmd:
//
//   zaparoo_console <action> <nonce> [vt]   (handled by alt_launcher)
//   zaparoo_kiosk    on|off|toggle          (persisted)
//   zaparoo_frontend on|off|toggle          (persisted)
//   zaparoo_frontend_kiosk on|off           (sent by the running frontend)
//   zaparoo_osd      open|close|toggle      (session-only kiosk bypass)
//   zaparoo_save                            (force the core to write its save)
//   zaparoo_mount    <pos> [path]          (disk swap, 1-based, no path ejects)
//   zaparoo_cheat    on|off|toggle <name|index> | clear | list [text]
//   zaparoo_input    <nonce> <player> down|up|tap <button> | <nonce> release
//                                           (press as a player, see player_input.h)
//   zaparoo_mouse    on|off|toggle          (joystick mouse emulation lock)
//
// Returns true when the command was recognised.
bool zaparoo_command(const char *cmd);
