#pragma once

#include <stdbool.h>
#include <stdint.h>

// Row index on the in-core System page. Navigation follows index order, so
// this puts it right after ALT_LAUNCHER_MENUSUB, the Frontend row above it.
#define TOKEN_WRITE_MENUSUB 32

// Zaparoo Core is on the SD card. Unlike the frontend rows this ignores the
// frontend's own switches: writing a token does not need it.
bool zaparoo_core_installed(void);

// The "Write token" page: writes the running game to the next token held on a
// reader, through Zaparoo Core. The requests run on their own thread, so the
// OSD and the core keep going. enter() starts the write; render() only draws,
// and changed() is true when it has to draw again. The single row is cancel or
// back.
void token_write_page_enter(void);
void token_write_page_render(int menusub, uint64_t *menumask);
bool token_write_page_changed(void);

// Runs on every OSD pass, and gives up on the write once the page is no longer
// open. Hotkeys such as F7 and F11 switch pages without going through the
// page's own state, so no single exit can do it.
void token_write_page_watch(bool open);

// Gives up on the write and waits a moment for Core to drop it. For a core
// load, which restarts this process and takes the thread with it.
void token_write_abort(void);
