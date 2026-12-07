// Zaparoo mouse emulation lock, see mouse_emulation.h. #included in input.cpp
// for its file-static mouse state.

bool zaparoo_mouse_emulation_locked()
{
	return (mouse_emu & 2) != 0;
}

void zaparoo_mouse_emulation_set(bool on)
{
	if (zaparoo_mouse_emulation_locked() == on) return;

	// The same reset the button plus OSD combo does before it flips the lock.
	mouse_sniper = 0;
	mouse_timer = 0;
	mouse_btn = 0;
	mouse_emu_x = 0;
	mouse_emu_y = 0;
	mouse_cb();
	mouse_btn_req();

	if (on) mouse_emu |= 2;
	else mouse_emu &= ~2;
	printf("zaparoo_mouse: mouse emulation lock %s\n", on ? "on" : "off");
	if (hasAPI1_5()) Info(on ? "Mouse mode ON" : "Mouse mode OFF");
	else InfoMessage(on ? "\n\n       Mouse mode lock\n             ON" :
		"\n\n       Mouse mode lock\n             OFF");
}
