/* SPDX-License-Identifier: GPL-3.0-or-later */
/* ChaOS: mute's two keys during a game, through src/device/brick.c itself with
 * pipes for its input devices. What broke: the first build read them from
 * "sunxi-keyboard", which declares the volume keys and never sends them; they
 * come from the gamepad, so mute was deaf in every game. And a key let go of
 * in a menu, read there, was thought held in the game after it. */
#include "../src/device/brick.c"

static int fails, stored = -1;
#define ck(c, w) do { if (!(c)) { fails++; printf("  FAIL %s\n", w); } } while (0)

db  *db_dev(void) { return NULL; }
bool db_set_int(db *d, const char *k, int v) { (void)d; if (!strcmp(k, "volume.mute")) stored = v; return true; }

static int in[2], old[2];
static void key(int fd, int code, int v)
{
	struct input_event e[2];

	memset(e, 0, sizeof e);
	e[0].type = EV_KEY; e[0].code = (unsigned short)code; e[0].value = v;
	e[1].type = EV_SYN;
	if (write(fd, e, sizeof e) != (ssize_t)sizeof e) fails++;
}

int main(void)
{
	int i;

	if (pipe2(in, O_NONBLOCK) || pipe2(old, O_NONBLOCK)) return 1;
	fd_pad = in[0];
	fd_keys = old[0];
	plat_mute_keys_begin();
	key(in[1], KEY_VOLUMEUP, 1); key(in[1], KEY_VOLUMEDOWN, 1);
	ck(plat_mute_keys() && plat_muted() && stored == 1, "both on the gamepad: muted, and kept");
	key(in[1], KEY_VOLUMEUP, 0); key(in[1], KEY_VOLUMEDOWN, 0);
	ck(!plat_mute_keys() && plat_muted(), "let go of: still muted");
	for (i = 0; i < 300; i++) key(in[1], i & 1 ? BTN_SOUTH : BTN_EAST, i & 2 ? 1 : 0);
	ck(!plat_mute_keys() && plat_muted(), "the game's own buttons do nothing");
	key(in[1], BTN_MODE, 1); key(in[1], KEY_VOLUMEUP, 1); key(in[1], KEY_VOLUMEUP, 0); key(in[1], BTN_MODE, 0);
	ck(!plat_mute_keys() && plat_muted(), "MENU and Volume Up is brightness: still muted");
	key(in[1], KEY_VOLUMEUP, 1); key(in[1], KEY_VOLUMEUP, 0);
	ck(plat_mute_keys() && !plat_muted() && stored == 0, "Volume Up alone: the sound back");
	key(in[1], KEY_VOLUMEUP, 1);
	plat_mute_keys();
	plat_mute_keys_begin();          /* let go of in the menu meanwhile */
	key(in[1], KEY_VOLUMEDOWN, 1); key(in[1], KEY_VOLUMEDOWN, 0);
	ck(!plat_mute_keys() && !plat_muted(), "a key held as the last game ended isn't half of the chord");
	{
		/* a press after a gap in the queue is not half of a chord begun
		 * before it: these pipes say nothing is held now */
		struct input_event d = { .type = EV_SYN, .code = SYN_DROPPED };

		key(in[1], KEY_VOLUMEUP, 1);
		if (write(in[1], &d, sizeof d) != (ssize_t)sizeof d) fails++;
		key(in[1], KEY_VOLUMEDOWN, 1);
		ck(!plat_mute_keys() && !plat_muted(), "after a gap, a press isn't the chord");
	}
	if (fails) { printf("mute's keys: %d failed\n", fails); return 1; }
	printf("ok: mute's two keys work in a game, from the gamepad\n");
	return 0;
}
