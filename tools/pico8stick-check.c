/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The Brick Pro's left stick as PICO-8's d-pad (res/pico8/run.sh), through
 * the SDL PICO-8 loads (ports' SDL 2.32, dist/brick/portlibs.tar.xz), under
 * qemu-user (tools/pico8stick-check.sh runs it).
 *
 * What broke (2026-12-12): run.sh's pad for PICO-8 had buttons only, so on a
 * Brick Pro PICO-8 ignored the left stick, where Diatom's games and ChaOS's
 * menus move with it. run.sh now maps each half of the stick's axes, which
 * the launcher has centred on Calibrate Sticks' rest (plat_port_sticks), to a
 * d-pad direction.
 *
 * A virtual joystick stands in for the Brick Pro's pad, given run.sh's own
 * mapping (argv[1]: what run.sh put in SDL_GAMECONTROLLERCONFIG, from its
 * first comma on). argv[2] and argv[3] say which way the stick's x and y run
 * ("+" or "-", as Calibrate Sticks had them), argv[4] whether there are
 * sticks at all ("none": a Brick, where the stick must do nothing). */
#include <SDL2/SDL.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

static int fails;
#define CHECK(c, ...) do { if (!(c)) { fprintf(stderr, "pico8stick-check: " __VA_ARGS__); fputc('\n', stderr); fails++; } } while (0)

static SDL_Joystick *js;
static SDL_GameController *gc;

static void set(int axis, int v)
{
	SDL_JoystickSetVirtualAxis(js, axis, (Sint16)v);
	SDL_JoystickUpdate();
	SDL_GameControllerUpdate();
}

static unsigned dirs(void)
{
	static const SDL_GameControllerButton b[4] = {
		SDL_CONTROLLER_BUTTON_DPAD_LEFT, SDL_CONTROLLER_BUTTON_DPAD_RIGHT,
		SDL_CONTROLLER_BUTTON_DPAD_UP, SDL_CONTROLLER_BUTTON_DPAD_DOWN,
	};
	unsigned m = 0;
	int i;

	SDL_PumpEvents();
	for (i = 0; i < 4; i++)
		if (SDL_GameControllerGetButton(gc, b[i])) m |= 1u << i;
	return m;
}

enum { L = 1, R = 2, U = 4, D = 8 };

int main(int argc, char **argv)
{
	char guid[64], map[1024];
	int dev, xs, ys, i;
	bool none;

	if (argc < 5) { fprintf(stderr, "usage: pico8stick-check MAPPING XDIR YDIR sticks|none\n"); return 2; }
	xs = argv[2][0] == '-' ? -1 : 1;
	ys = argv[3][0] == '-' ? -1 : 1;
	none = !strcmp(argv[4], "none");

	if (SDL_Init(SDL_INIT_GAMECONTROLLER) != 0) { fprintf(stderr, "pico8stick-check: SDL: %s\n", SDL_GetError()); return 1; }
	/* the Brick Pro's pad as SDL numbers it: six axes, buttons to b16 */
	dev = SDL_JoystickAttachVirtual(SDL_JOYSTICK_TYPE_GAMECONTROLLER, 6, 17, 0);
	if (dev < 0) { fprintf(stderr, "pico8stick-check: virtual pad: %s\n", SDL_GetError()); return 1; }
	SDL_JoystickGetGUIDString(SDL_JoystickGetDeviceGUID(dev), guid, sizeof guid);
	snprintf(map, sizeof map, "%s,Brick Gamepad,%s", guid, argv[1]);
	CHECK(SDL_GameControllerAddMapping(map) >= 0, "SDL refused run.sh's mapping: %s", SDL_GetError());
	js = SDL_JoystickOpen(dev);
	gc = SDL_GameControllerOpen(dev);
	if (!js || !gc) { fprintf(stderr, "pico8stick-check: open: %s\n", SDL_GetError()); return 1; }

	set(0, 0); set(1, 0);
	CHECK(dirs() == 0, "the stick at rest holds a direction (%x)", dirs());

	/* x: pushed right is the axis's + end, or its - end where it runs the
	 * other way (the Brick Pro's do: the raw value falls toward right) */
	set(0, 32767 * xs);
	CHECK(dirs() == (none ? 0u : R), "stick right: %x", dirs());
	set(0, -32767 * xs);
	CHECK(dirs() == (none ? 0u : L), "stick left: %x", dirs());
	/* a third of the way: nothing yet, as in ChaOS's menus */
	set(0, -11000 * xs);
	CHECK(dirs() == 0, "a third of the way left held a direction: %x", dirs());
	set(0, -24000 * xs);
	CHECK(dirs() == (none ? 0u : L), "three quarters left: %x", dirs());
	set(0, 0);
	CHECK(dirs() == 0, "let go of left, still held: %x", dirs());

	set(1, 32767 * ys);
	CHECK(dirs() == (none ? 0u : D), "stick down: %x", dirs());
	set(1, -32767 * ys);
	CHECK(dirs() == (none ? 0u : U), "stick up: %x", dirs());
	/* a diagonal is both */
	set(0, 32767 * xs);
	CHECK(dirs() == (none ? 0u : (U | R)), "up and right: %x", dirs());
	set(0, 0); set(1, 0);
	CHECK(dirs() == 0, "let go, still held: %x", dirs());

	/* the right stick moves nothing: PICO-8 has one d-pad */
	for (i = 3; i < 5; i++) {
		set(i, 32767); set(i, -32767);
		CHECK(dirs() == 0, "the right stick (axis %d) moved the d-pad: %x", i, dirs());
		set(i, 0);
	}

	/* and the d-pad's own buttons still are the d-pad (b13 to b16) */
	{
		static const int btn[4] = { 15, 16, 13, 14 };   /* left right up down */

		for (i = 0; i < 4; i++) {
			SDL_JoystickSetVirtualButton(js, btn[i], 1);
			SDL_JoystickUpdate(); SDL_GameControllerUpdate();
			CHECK(dirs() == 1u << i, "d-pad button b%d: %x", btn[i], dirs());
			SDL_JoystickSetVirtualButton(js, btn[i], 0);
			SDL_JoystickUpdate(); SDL_GameControllerUpdate();
		}
	}

	SDL_GameControllerClose(gc);
	SDL_JoystickClose(js);
	SDL_Quit();
	if (!fails) printf("pico8stick-check: %s, x %s, y %s: ok\n", none ? "no sticks" : "sticks", argv[2], argv[3]);
	return fails ? 1 : 0;
}
