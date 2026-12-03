#pragma once

// zaparoo_mouse: lock joystick mouse emulation on or off, the same lock the
// mouse emulation button plus OSD combo toggles. Defined in
// mouse_emulation.inc inside input.cpp, which owns the mouse state.

// Whether the mouse emulation lock is on.
bool zaparoo_mouse_emulation_locked();

// Turns the lock on or off. Does nothing when it is already in that state, so
// a repeated command neither resets the pointer state nor shows the popup.
void zaparoo_mouse_emulation_set(bool on);
