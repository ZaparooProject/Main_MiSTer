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
// OSD and the core keep going. enter() starts the write and leave() gives up
// on it; render() only draws. tick() must run on every pass while the page is
// open: it returns true when the page has to be drawn again, and a page that
// stops ticking counts as closed. The single row is cancel or back.
void token_write_page_enter(void);
void token_write_page_render(int menusub, uint64_t *menumask);
bool token_write_page_tick(void);
void token_write_page_leave(void);

// leave(), then a short wait for Core to drop the write. For a core load,
// which restarts this process and takes the thread with it.
void token_write_abort(void);
