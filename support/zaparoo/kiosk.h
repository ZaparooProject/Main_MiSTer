#pragma once

#include <stdbool.h>

// The lock behind Zaparoo Core's kiosk mode: the OSD is unreachable, and so
// are the reset keys, the USER button and new console leases. Core sets it
// with a zaparoo_kiosk command on /dev/MiSTer_cmd; nothing in the OSD does.
bool zaparoo_kiosk_active(void);

// Persists, then applies immediately. Enabling closes the OSD: the input gates
// go live at once, so an open OSD would be stranded with ESC already dead.
// Returns false when the setting could not be written, in which case nothing
// changed.
bool zaparoo_kiosk_set(bool on);
