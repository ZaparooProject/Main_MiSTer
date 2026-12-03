// g++ -std=c++17 -I../../.. player_input_test.cpp ../player_input.cpp -o /tmp/player_input_test && /tmp/player_input_test
#include <stddef.h>
#include "../player_input.h"
#include "../../../input.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

using namespace zaparoo_player_input;

static void parse_check()
{
	Request req;

	assert(parse("abc-123 1 down start", &req));
	assert(!strcmp(req.nonce, "abc-123"));
	assert(req.player == 1 && req.action == ACTION_DOWN && !req.core_name);
	assert(!strcmp(req.button, "start"));

	assert(parse("n 6 tap core:Start 1P\r\n", &req));
	assert(req.player == 6 && req.action == ACTION_TAP && req.core_name);
	assert(!strcmp(req.button, "Start 1P"));

	assert(parse("n 2 up LEFT", &req));
	assert(req.action == ACTION_UP && !strcmp(req.button, "LEFT"));

	assert(parse("n release", &req));
	assert(req.action == ACTION_RELEASE);

	// The nonce is kept for the reply even when the rest is malformed.
	assert(!parse("n 7 down a", &req));
	assert(!strcmp(req.nonce, "n"));
	assert(!parse("n 0 down a", &req));
	assert(!parse("n 1x down a", &req));
	assert(!parse("n 1 press a", &req));
	assert(!parse("n 1 down", &req));
	assert(parse("n 1 down menu", &req));
	assert(!req.core_name && !strcmp(req.button, "menu"));
	assert(!parse("n 1 down core:", &req));
	assert(!parse("n release now", &req));
	assert(!parse("bad/nonce 1 down a", &req));
	assert(!parse("", &req));

	char long_name[200];
	memset(long_name, 'x', sizeof(long_name));
	long_name[sizeof(long_name) - 1] = 0;
	char cmd[256];
	snprintf(cmd, sizeof(cmd), "n 1 down core:%s", long_name);
	assert(!parse(cmd, &req));
}

static void button_check()
{
	assert(direction_bit("right") == 0);
	assert(direction_bit("Up") == 3);
	assert(direction_bit("a") == -1);
	assert(sys_button("A") == SYS_BTN_A);
	assert(sys_button("l2") == SYS_BTN_L2);
	assert(sys_button("select") == SYS_BTN_SELECT);
	assert(sys_button("menu") == -1);
}

static void core_button_check()
{
	const char *neogeo = "A,B,C,D,Start,Select,Coin,ABC,A+B,C+D";
	assert(core_button_bit(neogeo, "coin") == 10);
	assert(core_button_bit(neogeo, "A") == 4);
	assert(core_button_bit(neogeo, "Fire") == -1);

	const char *pacman = "Fire,Start 1P,Start 2P,Coin,Cheat,Pause";
	assert(core_button_bit(pacman, "Coin") == 7);
	assert(core_button_bit(pacman, "start 2p") == 6);

	// Placeholders hold their position but never match.
	assert(core_button_bit("A,-,Coin", "Coin") == 6);
	assert(core_button_bit("A,-,Coin", "-") == -1);
	// A "(...)" suffix is ignored, as the default mapping ignores it.
	assert(core_button_bit("Shoot(A),Coin (Select)", "Coin") == 5);

	assert(core_button_bit(NULL, "Coin") == -1);
	assert(core_button_bit("", "Coin") == -1);

	// Only 28 buttons fit in the 32-bit mask after the directions.
	char list[512] = {};
	for (int i = 0; i < 30; i++) strcat(list, i ? ",B" : "B");
	strcat(list, ",Coin");
	assert(core_button_bit(list, "Coin") == -1);
}

int main()
{
	parse_check();
	button_check();
	core_button_check();
	puts("PASS: zaparoo_input parsing and button lookup");
}
