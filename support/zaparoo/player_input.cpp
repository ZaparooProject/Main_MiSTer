#include "player_input.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include <stddef.h>

#include "../../input.h"

namespace zaparoo_player_input
{

static const char *skip_space(const char *p)
{
	while (*p == ' ' || *p == '\t') p++;
	return p;
}

// Copies the next space-delimited word into dst. Returns the text after it, or
// NULL when there is no word or it does not fit.
static const char *next_word(const char *p, char *dst, size_t size)
{
	p = skip_space(p);
	size_t n = 0;
	while (p[n] && p[n] != ' ' && p[n] != '\t' && p[n] != '\r' && p[n] != '\n') n++;
	if (!n || n >= size) return NULL;
	memcpy(dst, p, n);
	dst[n] = 0;
	return p + n;
}

static bool valid_nonce(const char *nonce)
{
	for (const char *p = nonce; *p; p++)
	{
		if (!(isalnum((unsigned char)*p) || *p == '-')) return false;
	}
	return *nonce != 0;
}

// The rest of the line, trimmed: a core button name may contain spaces.
static bool rest_of_line(const char *p, char *dst, size_t size)
{
	p = skip_space(p);
	size_t n = strlen(p);
	while (n && (p[n - 1] == ' ' || p[n - 1] == '\t' || p[n - 1] == '\r' || p[n - 1] == '\n')) n--;
	if (!n || n >= size) return false;
	memcpy(dst, p, n);
	dst[n] = 0;
	return true;
}

bool parse(const char *args, Request *req)
{
	memset(req, 0, sizeof(*req));

	char word[max_button + 1];
	const char *p = next_word(args, word, sizeof(word));
	if (!p || strlen(word) > (size_t)max_nonce || !valid_nonce(word)) return false;
	strcpy(req->nonce, word);

	p = next_word(p, word, sizeof(word));
	if (!p) return false;
	if (!strcmp(word, "release"))
	{
		req->action = ACTION_RELEASE;
		return *skip_space(p) == 0 || *skip_space(p) == '\r' || *skip_space(p) == '\n';
	}

	char *end = NULL;
	long player = strtol(word, &end, 10);
	if (*end || player < 1 || player > NUMPLAYERS) return false;
	req->player = (int)player;

	p = next_word(p, word, sizeof(word));
	if (!p) return false;
	if (!strcmp(word, "down")) req->action = ACTION_DOWN;
	else if (!strcmp(word, "up")) req->action = ACTION_UP;
	else if (!strcmp(word, "tap")) req->action = ACTION_TAP;
	else return false;

	if (!rest_of_line(p, req->button, sizeof(req->button))) return false;
	if (!strncasecmp(req->button, "core:", 5))
	{
		memmove(req->button, req->button + 5, strlen(req->button + 5) + 1);
		req->core_name = true;
		const char *name = skip_space(req->button);
		if (!*name) return false;
		memmove(req->button, name, strlen(name) + 1);
		return true;
	}
	// An unrecognized button name is well-formed: the command replies
	// "unknown" for it, as it does for a core button the core lacks.
	return true;
}

int direction_bit(const char *name)
{
	if (!strcasecmp(name, "right")) return SYS_BTN_RIGHT;
	if (!strcasecmp(name, "left")) return SYS_BTN_LEFT;
	if (!strcasecmp(name, "down")) return SYS_BTN_DOWN;
	if (!strcasecmp(name, "up")) return SYS_BTN_UP;
	return -1;
}

int sys_button(const char *name)
{
	static const struct
	{
		const char *name;
		int sys;
	} buttons[] = {
		{ "a", SYS_BTN_A },
		{ "b", SYS_BTN_B },
		{ "x", SYS_BTN_X },
		{ "y", SYS_BTN_Y },
		{ "l", SYS_BTN_L },
		{ "r", SYS_BTN_R },
		{ "l2", SYS_BTN_L2 },
		{ "r2", SYS_BTN_R2 },
		{ "l3", SYS_BTN_L3 },
		{ "r3", SYS_BTN_R3 },
		{ "select", SYS_BTN_SELECT },
		{ "start", SYS_BTN_START },
	};
	for (const auto &b : buttons)
	{
		if (!strcasecmp(name, b.name)) return b.sys;
	}
	return -1;
}

// Strips a "(...)" suffix and surrounding spaces, as read_buttons() does.
static void core_name(char *dst, size_t size, const char *src, size_t len)
{
	if (len >= size) len = size - 1;
	memcpy(dst, src, len);
	dst[len] = 0;
	char *paren = strchr(dst, '(');
	if (paren) *paren = 0;
	char *start = dst;
	while (*start == ' ' || *start == '\t') start++;
	size_t n = strlen(start);
	while (n && (start[n - 1] == ' ' || start[n - 1] == '\t')) n--;
	memmove(dst, start, n);
	dst[n] = 0;
}

int core_button_bit(const char *list, const char *name)
{
	if (!list || !name || !*name) return -1;

	char want[max_button + 1];
	core_name(want, sizeof(want), name, strlen(name));
	if (!want[0] || !strcmp(want, "-")) return -1;

	const char *p = list;
	for (int index = 0; index < max_core_buttons && *p; index++)
	{
		const char *comma = strchr(p, ',');
		size_t len = comma ? (size_t)(comma - p) : strlen(p);
		char have[max_button + 1];
		core_name(have, sizeof(have), p, len);
		if (have[0] && strcmp(have, "-") && !strcasecmp(have, want)) return index + 4;
		if (!comma) break;
		p = comma + 1;
	}
	return -1;
}

} // namespace zaparoo_player_input
