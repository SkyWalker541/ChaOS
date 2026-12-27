/* SPDX-License-Identifier: GPL-3.0-or-later */
/* ChaOS: mute's two keys during a game, through src/device/brick.c itself with
 * pipes for its input devices. What broke: the first build read them from
 * "sunxi-keyboard", which declares the volume keys and never sends them; they
 * come from the gamepad, so mute was deaf in every game. And a key let go of
 * in a menu, read there, was thought held in the game after it. */
#include <linux/input.h>
#include <string.h>
#include <sys/ioctl.h>
/* what the kernel would say is held, for a pipe that can't */
static int held_code = -1;
static int pad_ioctl(int fd, unsigned long req, void *p)
{
	if (_IOC_TYPE(req) == 'E' && _IOC_NR(req) == 0x18 && held_code >= 0) {
		memset(p, 0, _IOC_SIZE(req));
		((unsigned long *)p)[held_code / (8 * sizeof(long))] |= 1ul << (held_code % (8 * sizeof(long)));
		return 0;
	}
	return ioctl(fd, req, p);
}
#define ioctl(fd, req, ...) pad_ioctl(fd, req, (void *)(__VA_ARGS__))
#include "../src/device/brick.c"
#undef ioctl

static int fails, stored = -1;
#define ck(c, w) do { if (!(c)) { fails++; printf("  FAIL %s\n", w); } } while (0)

db  *db_dev(void) { return NULL; }
bool db_set_int(db *d, const char *k, int v) { (void)d; if (!strcmp(k, "volume.mute")) stored = v; return true; }

/* platform.c's, which isn't linked here */
void plat_set_btn(in_state *st, in_button b, bool down)
{
	if (b == IN_NONE) return;
	if (down && !st->down[b]) st->pressed[b] = true;
	st->down[b] = down;
}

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
	{
		/* What broke (2.9.6-test, a Brick Pro): the queue ran over while a
		 * screen was slow, the letting go was in what was lost, and the
		 * d-pad went on being held by itself. These pipes say nothing is
		 * held, as the kernel would. */
		static const int codes[] = { BTN_DPAD_RIGHT, BTN_DPAD_LEFT, BTN_DPAD_UP, BTN_DPAD_DOWN, BTN_SOUTH, BTN_EAST,
		                             BTN_NORTH, BTN_TL, BTN_TR2, BTN_THUMBL, KEY_VOLUMEUP };
		static const in_button as[] = { IN_RIGHT, IN_LEFT, IN_UP, IN_DOWN, IN_ACCEPT, IN_BACK,
		                                IN_X, IN_L1, IN_R2, IN_F1, IN_VOLUP };
		struct input_event d = { .type = EV_SYN, .code = SYN_DROPPED };
		static in_state st;

		for (i = 0; i < (int)(sizeof codes / sizeof codes[0]); i++) {
			memset(&st, 0, sizeof st);
			plat_mute_keys_begin();
			g_pad_dirs = 0;
			key(in[1], codes[i], 1);
			poll_fd(fd_pad, &st);
			ck(st.down[as[i]], "a button down is down");
			if (write(in[1], &d, sizeof d) != (ssize_t)sizeof d) fails++;
			key(in[1], BTN_WEST, 1);          /* what is left after a gap */
			memset(st.pressed, 0, sizeof st.pressed);
			poll_fd(fd_pad, &st);
			ck(!st.down[as[i]], "let go of in the gap: not held on");
			ck(!st.pressed[as[i]] && !st.pressed[IN_MENU], "and nothing pressed by it");
			ck(st.pressed[IN_Y], "a press after the gap still counts");
			key(in[1], BTN_WEST, 0);
			key(in[1], codes[i], 1);
			poll_fd(fd_pad, &st);
			ck(st.pressed[as[i]], "the next press is one");
			key(in[1], codes[i], 0);
			poll_fd(fd_pad, &st);
			ck(!st.down[as[i]], "and is let go of");
			/* still held as a screen opened, which threw it away: no press */
			memset(&st, 0, sizeof st);
			held_code = codes[i];
			if (write(in[1], &d, sizeof d) != (ssize_t)sizeof d) fails++;
			poll_fd(fd_pad, &st);
			ck(!st.pressed[as[i]] && !st.down[as[i]], "held over a gap and a new screen: not pressed again");
			key(in[1], codes[i], 1);
			poll_fd(fd_pad, &st);
			memset(st.pressed, 0, sizeof st.pressed);
			if (write(in[1], &d, sizeof d) != (ssize_t)sizeof d) fails++;
			poll_fd(fd_pad, &st);
			ck(st.down[as[i]] && !st.pressed[as[i]], "really held over a gap: held, once");
			held_code = -1;
			key(in[1], codes[i], 0);
			poll_fd(fd_pad, &st);
		}
		key(in[1], BTN_MODE, 1);
		poll_fd(fd_pad, &st);
		if (write(in[1], &d, sizeof d) != (ssize_t)sizeof d) fails++;
		memset(&st, 0, sizeof st);
		poll_fd(fd_pad, &st);
		ck(!st.pressed[IN_MENU] && !menu_held, "MENU let go of in the gap is no tap");
		key(in[1], BTN_MODE, 1);
		poll_fd(fd_pad, &st);
		held_code = BTN_MODE;
		if (write(in[1], &d, sizeof d) != (ssize_t)sizeof d) fails++;
		poll_fd(fd_pad, &st);
		held_code = -1;
		key(in[1], BTN_MODE, 0);
		poll_fd(fd_pad, &st);
		ck(!st.pressed[IN_MENU], "nor held over it");
		menu_release_next = false;
		key(in[1], BTN_MODE, 1); key(in[1], BTN_MODE, 0);
		poll_fd(fd_pad, &st);
		ck(st.pressed[IN_MENU], "and the next tap is one");
	}
	if (fails) { printf("mute's keys: %d failed\n", fails); return 1; }
	printf("ok: mute's two keys work in a game, from the gamepad; a gap in its queue leaves nothing held\n");
	return 0;
}
