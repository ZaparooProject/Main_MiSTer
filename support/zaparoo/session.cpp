#include "session.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "cfg.h"
#include "fpga_io.h"
#include "user_io.h"

static const char s_env[] = "ZAPAROO_SESSION";
static bool s_active = false;
static bool s_ended = false;
static bool s_handed_back = false;

bool zaparoo_session_keeps_main(void)
{
	const char *env = getenv(s_env);
	if (!env || strcmp(env, "1")) return false;

	// Active even when this core names its own Main: the built-in
	// RetroAchievements support keeps this process running for its cores.
	s_active = true;

	// A game core that names its own Main still gets it. "MiSTer" is the
	// default for a core with no main= line, and that is the one replaced.
	bool keep = is_menu() || !strcasecmp(cfg.main, "MiSTer");
	printf("zaparoo_session: active, %s (main=%s)\n", keep ? "keeping this Main" : "core has its own Main", cfg.main);
	return keep;
}

bool zaparoo_session_active(void)
{
	return s_active;
}

void zaparoo_session_end(void)
{
	if (!s_active) return;
	printf("zaparoo_session: ended\n");
	unsetenv(s_env);
	s_active = false;
	s_ended = true;
}

void zaparoo_session_resume(void)
{
	if (!s_ended || s_handed_back) return;
	printf("zaparoo_session: resumed\n");
	setenv(s_env, "1", 1);
	s_active = true;
	s_ended = false;
}

bool zaparoo_session_ended(void)
{
	return s_ended;
}

void zaparoo_session_hand_back(void)
{
	if (s_handed_back) return;
	s_handed_back = true;
	printf("zaparoo_session: loading the stock menu\n");
	fpga_load_rbf("menu.rbf");
}
