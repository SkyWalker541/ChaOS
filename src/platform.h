/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef TORTOS_PLATFORM_H
#define TORTOS_PLATFORM_H

#include "portsticks.h"
#include <SDL.h>
#include <stdbool.h>
#include <time.h>

#include "power.h"

/* Everything that knows which device it is running on sits behind this file:
 * the display, the buttons, the panel backlight, the codec, the battery, and
 * the pipe to the resident emulator. The rest of TortOS talks to this file and
 * to SDL, and to nothing else.
 *
 * Behind it: platform.c and resident.c, which every device shares, and one
 * device file, src/device/<name>.c, chosen by DEVICE= at build time (the
 * Brick's is brick.c). device.h is the seam between those two halves. */

#define TORTOS_SCREEN_W 1024
#define TORTOS_SCREEN_H 768

/* launch.sh polls for this and powers the device down when it appears. */
#define TORTOS_POWEROFF_FLAG "/tmp/tortos_poweroff"
/* ChaOS: with the power-off flag, launch.sh reboots instead (an update
 * installing at the next boot, src/update.h) */
#define CHAOS_REBOOT_FLAG "/tmp/chaos_reboot"

/* Overridable at runtime so the launcher can be pointed at a test tree. */
extern const char *P_ROOT;     /* /mnt/SDCARD/TortOS      */
extern const char *P_CARD;     /* /mnt/SDCARD             */
extern const char *P_ROMS;     /* /mnt/SDCARD/Roms        */
extern const char *P_USERDATA; /* /mnt/SDCARD/.userdata/brick or pixel2 */
extern const char *P_SHARED;   /* /mnt/SDCARD/.userdata/shared */
extern const char *P_WEB;      /* /mnt/SDCARD/TortOS/res/web - Hare's page */
extern const char *P_FONT;     /* the UI typeface          */
void paths_init(void);

typedef enum {
	IN_LEFT, IN_RIGHT, IN_UP, IN_DOWN,
	IN_ACCEPT, IN_BACK, IN_X, IN_Y,
	IN_L1, IN_R1, IN_START, IN_SELECT, IN_MENU,
	IN_VOLUP, IN_VOLDN, IN_BRIGHTUP, IN_BRIGHTDN,
	IN_POWER,
	IN_L2, IN_R2,      /* ChaOS: the letter scrub on the shelves */
	IN_F1, IN_F2,      /* ChaOS: the Brick's front keys - rewind and fast forward
	                    * in games; with both held, Muse's pocket lock */
	IN_L3, IN_R3,      /* ChaOS: the Brick Pro's stick clicks; nothing in the
	                    * launcher's menus asks for them but Hardware Test */
	IN_HOME,      /* ChaOS: the Brick Pro's own: what it does is the player's (homekey.h) */
	IN_COUNT,
	IN_NONE = -1,
} in_button;

typedef struct {
	bool   down[IN_COUNT];
	bool   pressed[IN_COUNT];   /* this frame only */
	Uint32 down_since[IN_COUNT];
	Uint32 last_repeat[IN_COUNT];
	bool   quit_requested;
} in_state;

bool plat_video_init(void);
void plat_video_quit(void);
SDL_Renderer *plat_renderer(void);
unsigned plat_now_ms(void);
/* ChaOS: now, to be kept as "since when", 0 meaning not. Never later than now:
 * "| 1" was a millisecond ahead half the time, and asked about in that same
 * millisecond "now - then" went round to 49 days (a MENU + F1 taken for an old
 * one, a stopping game for a stuck one: 2027-01-01). */
static inline unsigned ms_mark(unsigned now) { return now ? now : 1; }

/* The screen, as TortOS draws it: always TORTOS_SCREEN_W x TORTOS_SCREEN_H,
 * landscape. Every frame is shown with plat_present, and drawing goes back to
 * the screen from an offscreen texture with plat_draw_to_screen - never
 * SDL_RenderPresent or SDL_SetRenderTarget(r, NULL) directly. On the Brick
 * the screen is the window and those two are exactly the SDL calls. A device
 * whose panel is another size or turned draws into a texture of this size
 * instead, and fits it to the panel at present. */
void plat_present(void);
/* ChaOS: what the next frame is of ("glass, a menu"), for a line in the
 * log of how smoothly they came, every twenty seconds of them; NULL for none */
void plat_frames_of(const char *what);
/* ChaOS: what goes over every frame as it is shown (Appearance > UI CRT
 * Filter), and into a screenshot of it. And the same for the pictures the CPU
 * shows by itself: what each of its pixels goes through (crt_through), the screen's
 * size, of which the first `lines` come over and over; NULL for none. The Brick's alone */
extern void (*plat_over_hook)(SDL_Renderer *r);
extern const uint32_t *(*plat_over_soft)(int *lines);
/* ChaOS: the frame on show now kept there: every plat_present after does
 * nothing. Power off's logo, which a screen still running under it (a menu
 * returning, the shelf's next frame) drew over again for a moment before
 * the power went (Aquilus, 2.7.9-test5). */
void plat_present_freeze(void);
extern bool plat_frozen;
/* ChaOS: power off's last frame shown, kept on the panel after the launcher
 * has gone, and frozen as plat_present_freeze. On the Brick the frame goes
 * into every page of the framebuffer (src/fbhold.h says why). */
void plat_present_hold(void);
void plat_draw_to_screen(void);

bool plat_input_init(void);
void plat_input_quit(void);
void plat_input_poll(in_state *st);
void plat_input_flush(void);
/* Once, just before the shelf's first frame: throw away whatever input the
 * boot produced, so nothing pressed while the device came up is honored, and
 * leave `st` empty. How long that takes depends on the device - on one whose
 * input arrives in bursts as it starts, settling means waiting them out. */
void plat_input_settle(in_state *st);
bool in_repeat(in_state *st, in_button b);

/* Tell the input layer the process is going away. The next plat_input_poll
 * raises quit_requested, which every loop already checks. */
void plat_terminate(void);

/* Run a child to completion, watching the power button while it runs.
 * envkv is a NULL-terminated array of "KEY=value" strings added to this
 * process's own environment, or NULL for that environment alone. */
int  plat_run(char *const argv[], const char *const envkv[], const char *workdir);
bool plat_run_power_pressed(void);
/* ChaOS: a port (src/ports.h), run like plat_run but in a process group of its
 * own, since a port is a script that starts programs of its own. While it runs
 * the volume keys work, and Select+Start ends it: the whole group, SIGTERM and
 * then SIGKILL. Power freezes it (SIGSTOP to the group) and asks `on_power`
 * what now: 1 power off (the port ended, *how PORT_POWER), 2 close it (PORT_QUIT),
 * 0 go on (SIGCONT),
 * -1 couldn't ask - then the screen goes off and the next press brings the
 * port back, and power held three seconds powers off. How it ended goes in
 * *how. */
/* PORT_BATTERY: ended for an empty battery; the Brick powers off as for
 * PORT_POWER, and the log says which */
enum { PORT_ENDED, PORT_POWER, PORT_QUIT, PORT_BATTERY };
/* For on_power, which runs while the port is frozen and the launcher has no
 * window: the buttons, read without SDL, and the power key's presses */
void plat_child_input(in_state *st);
/* ChaOS: a program run beside the launcher rather than waited on: a process
 * group of its own, started (its pid, or -1), looked at (true while it runs),
 * and ended: up to grace_ms to end by itself, then as a port is. Its exit
 * code, -1 for none. */
int  plat_group_start(char *const argv[], const char *const envkv[]);
bool plat_group_runs(int pid);
int  plat_group_finish(int pid, unsigned grace_ms);
void plat_child_grab(bool on);   /* the buttons kept from the port while it asks */
bool plat_power_event(bool *down);
bool plat_child_held(void);      /* any button down now */
/* Whether a panel nobody asked for takes buttons yet, `ms` after it opened: a
 * second to be seen, and nothing held from the game, whose letting go the port
 * has to see too. A stuck button holds it five seconds at most. */
static inline bool port_panel_ready(unsigned ms, bool held) { return ms >= 5000 || (ms >= 1000 && !held); }
int  plat_run_port(char *const argv[], const char *const envkv[], const char *workdir,
                   int *how, int (*on_power)(void *ctx), void *ctx);
/* ChaOS: called after the volume keys move the level while a port runs, when
 * set - the port's sound on a Bluetooth headset, whose volume the codec's
 * level doesn't reach (main.c port_launch) */
extern void (*plat_port_volume_hook)(void);
/* ChaOS: the battery while a port or PICO-8 runs, asked in the wait loop and
 * answered from a reading at most every five seconds, as for a game. Nothing
 * asked until 2.8.12-test: the power chip cut a port off in the middle of
 * whatever it was writing. PORT_BATT_LOW freezes the port and asks `on_power`,
 * once a port (where it can't ask, the port goes on); PORT_BATT_EMPTY ends it
 * as Power Off does, *how PORT_BATTERY, and so does on_power answering 3. */
enum { PORT_BATT_OK, PORT_BATT_LOW, PORT_BATT_EMPTY };
extern int (*plat_port_battery_hook)(void);
/* Set while on_power is asked because the battery is low, not for a press */
extern bool plat_port_battery_asks;
/* ChaOS: whether the Brick Pro's Home asks as power does, over a port: to
 * resume it or close it. Never closed outright: a port keeps its own saves */
extern bool plat_port_home_asks;
/* ChaOS: told when the port is frozen (true) and when it goes on again
 * (false), when set: the clock floor raised for it rests meanwhile
 * (main.c port_cpu_rest). Not told when it is ended: its end puts the clock
 * back anyway. */
extern void (*plat_port_rest_hook)(bool rest);
/* Say that something equivalent to a power press has happened, for the paths
 * the evdev watchdog cannot see: a screen the launcher is drawing over a
 * paused game, where plat_resident_wait is not running and so nothing is
 * reading the power key. Auto Off expiring in the in-game menu is exactly
 * that. Cleared with the flag, at the start of the next game. */
void plat_note_power_pressed(void);

/* Start a child and forget it: it outlives this process and leaves no zombie
 * behind. This is how a resident emulator that has died gets started again. */
bool plat_spawn_detached(char *const argv[], const char *const envkv[],
                         const char *workdir);

/* The resident emulator. plat_resident_send() hands over a game and returns
 * at once - the launcher draws nothing over the load, because it and the
 * emulator presenting together wedges the display (see launch() in main.c),
 * and a warm launch leaves nothing to cover anyway; plat_resident_wait()
 * blocks until the game is over - or, on the Diatom transport, until the
 * player opens the in-game menu, which the launcher draws (the emulator hands
 * the display over rather than drawing its own).
 *
 * One transport: Diatom's socket protocol, where peer death is EOF, the stop
 * signal is a message, and the reply is a line saying what actually happened.
 * TORTOS_DIATOM_SOCKET overrides the path for tests. */
#define RES_DEAD   0   /* emulator missing, dead, or the game never started */
#define RES_EXIT   1   /* the game ran and is over */
#define RES_PAUSED 2   /* Diatom only: menu open, the launcher owns the display */
const char *plat_resident_socket(void);
bool plat_resident_ready(void);
/* ChaOS: end an idle resident emulator, for a port (src/ports.h) */
void plat_resident_end(void);
/* ChaOS: another program that speaks Diatom's protocol (Deadcast), at a
 * socket of its own, for the rest of this process: nothing it says is of a
 * game before it, and its STOP may take stop_ms (a state to write). */
void plat_resident_other(const char *socket, unsigned stop_ms);
/* ChaOS: its options (OPTIONS): the choices, `|` between, and which is set */
typedef struct {
	char key[48], name[40], desc[80], values[96], labels[160];
	int  value;
	bool flag;
} plat_option;
bool plat_resident_redraw(int row, int rows, bool *fresh, int timeout_ms);
int  plat_resident_options(plat_option *out, int max, int timeout_ms);
/* plat_resident_ready, waiting up to max_ms for a Diatom that is running but
 * not answering yet (still starting); false at once when none is running. */
bool plat_resident_await(unsigned max_ms, unsigned *waited_ms);
/* `console` is a RetroAchievements console id and `cheevos` a set file for
 * Diatom to watch; 0 and NULL mean the game has no achievements, which is the
 * ordinary case.
 *
 * Eight positional arguments, five of them paths, is one past comfortable -
 * the call already passes the same state path twice in a row. A struct is the
 * next change to this function, not a further parameter. */
bool plat_resident_send(const char *tag, const char *core, const char *rom,
                        const char *resume, const char *exit_state,
                        const char *preview,
                        int console, const char *cheevos);
int  plat_resident_wait(void);

/* Called from inside plat_resident_wait when Diatom reports an achievement
 * unlocked. A callback rather than a queue because the wait blocks: anything
 * buffered would have to be sized against a play session, and this has nothing
 * to size. NULL to stop. */
void plat_resident_on_unlock(void (*fn)(int id));

/* Called from inside plat_resident_wait when Diatom reports its fast-forward
 * step, 1 to 4: on every F2, and again when a game resumes fast. A
 * callback for the unlock's reason. NULL to stop. */
void plat_resident_on_speed(void (*fn)(int x));
/* ChaOS: MENU+X in a game - Diatom wrote the frame to `path`, a BMP. */
void plat_resident_on_shot(void (*fn)(const char *path));
/* ChaOS: F1 held, rewinding - said as it starts and once a second. */
void plat_resident_on_rewind(void (*fn)(void));

/* Called from inside plat_resident_wait roughly ten times a second, which is
 * the rate its socket poll already runs at. For work the launcher wants to do
 * WHILE a game is running and cannot do anywhere else, because this process is
 * blocked here for the whole session.
 *
 * Must not block. This loop is also the power button's watchdog, and the one
 * control that always has to work stops working for as long as anything here
 * takes. NULL to stop. */
void plat_resident_on_tick(void (*fn)(void));
/* ChaOS: asked as often: true pauses the game (PAUSED comes back as for MENU):
 * the slider, for Muse's and Lore's drawer */
void plat_resident_on_ask_pause(bool (*fn)(void));
/* ChaOS: the state chords - HOTKEY lines - and every answer to SAVE, LOAD and
 * UNDOLOAD (SAVED, LOADED, UNDONE, or their ERROR), each line whole; and the
 * protocol number Diatom's READY gave */
void plat_resident_on_hotkey(void (*fn)(const char *line));
void plat_resident_on_state(void (*fn)(const char *line));
int  plat_resident_proto(void);
/* Asked from the same loop: whether the battery is too low to go on. When it
 * says so the game is ended exactly as by the power button: STOP, so it saves
 * on its way out, and the launcher's after-the-game check powers the device
 * off. Must not block, for the same reason. NULL to stop. */
void plat_resident_on_battery_empty(bool (*fn)(void));
/* Diatom only: one protocol line (RESUME, STOP, SAVE\tpath=...), newline added. */
bool plat_resident_line(const char *fmt, ...);
unsigned plat_resident_told(void);       /* ChaOS: how many lines it has been sent */
/* Whether the game should be heard - Diatom's QUIET. Sent when it changes, and
 * before every RUN whether it changed or not, so it is safe to call as often
 * as the answer might have moved. */
void plat_resident_quiet(bool on);
/* Whether Diatom draws the low-battery disc over the game - its LOWBATTERY:
 * 0 none, 1 steady, 2 blinking. Sent like quiet: on a change, and before
 * every RUN. */
void plat_resident_low_battery(int level);
/* Which ears hear what - Diatom's CHANNELS: "stereo", "mono", "left" or
 * "right", already decided for where Diatom's sound goes (src/audioout.h).
 * Sent like quiet: on a change, and before every RUN. */
void plat_resident_channels(const char *mode);
/* Where Diatom says its sound actually is, which may not be where it was asked
 * to put it - a sink that will not open, or one that died, makes the port fall
 * back and report the fallback. False until it has said. */
bool plat_resident_audio(char *out, size_t cap);
/* Forget that report: a SETAUDIO has just gone, and until Diatom answers it -
 * its audio_set always does - what it said last describes the moment before. */
void plat_resident_audio_asked(void);
/* The volume Diatom last reported while a game runs - an index on its own
 * ladder, with the ladder's length in *count - or -1 when it has said nothing
 * since the game started. It is applied to this side only when the game ends
 * (see d_apply_levels), so a headset that has to follow the keys DURING a game
 * reads it here. */
int  plat_resident_volume(int *count);
/* Increments each time the launcher connects to a resident emulator. Anything
 * the launcher pushed into the last one has to be pushed into a new one. */
unsigned plat_resident_generation(void);
/* Path from the most recent PREVIEW message, or "" - the menu's backdrop. */
const char *plat_resident_last_preview(void);
/* ChaOS: why the last game sent didn't start, as Diatom said it ("" if it
 * started or said nothing). A game it couldn't open fails the same way when
 * run again, so the launcher says so rather than retrying. */
const char *plat_resident_error(void);

/* ChaOS: the panel as it stood at the last pause - the game with its
 * shader and overlay, no menu - or "" when Diatom sent none. */
const char *plat_resident_last_glass(void);
/* ChaOS: the same, for a game whose program doesn't write one (Dreamcast) */
void plat_resident_set_glass(const char *path);
/* ChaOS. The shader settings file and the overlay file the next game is sent
 * before its RUN (SETSHADER and SETBEZEL), "" or NULL for none. */
/* `dx`, `dy`: an off-centre overlay's window, the picture drawn there;
 * `over`: the overlay is laid over the picture too (a grid, a filter).
 * Diatom's proto=12; 0, 0, false for none */
void plat_resident_set_look(const char *shader_cfg, const char *bezel, int dx, int dy, bool over);
/* ChaOS: the next RUN's button map (a SETMAP line, NULL for the console's
 * turbo default) and whether it keeps states to rewind to */
void plat_resident_set_play(const char *map, bool rewind);
/* ChaOS: the next RUN's Display Mode, by Diatom's name ("integer",
 * "aspect", "stretch"); NULL or "" for Diatom's own */
void plat_resident_set_display(const char *mode);
/* ChaOS: the next RUN's cheats, a file for Diatom (src/cheats.h), "" none */
void plat_resident_set_cheats(const char *path);
/* ChaOS: cheats now, to the paused game; true when Diatom took them */
bool plat_resident_sync_cheats(const char *path, int timeout_ms);
/* ChaOS: a game's discs, while it is paused: set >= 0 puts that one in (from
 * 0), -1 only asks. count 0 for a game on one disc, or a Diatom without discs.
 * False when Diatom did not answer. */
bool plat_resident_disc(int set, int *count, int *index, int timeout_ms);
/* ChaOS: the Brick Pro's Left Stick as D-Pad for the next game: 1, 0, or -1
 * for a device without sticks */
void plat_resident_set_stick(int on);
/* ChaOS: press the DualShock's ANALOG button as the game goes on (Diatom's
 * PRESSANALOG, proto=13; false with an older one) */
bool plat_resident_press_analog(void);
/* ChaOS: Logging > Emulator Details: every game's RUN carries corelog=1, and
 * ChaOS-diatom 0.9.24 on keeps the core's own messages for it */
void plat_resident_set_corelog(bool on);
/* ChaOS: Logging > Performance: Diatom's RAM and CPU written at each game's
 * RUN and EXIT (perf.h), never during it */
void plat_resident_set_perf(bool on);
/* ChaOS: the last port's peak RAM, average CPU (% of one core) and run time,
 * as the kernel counted them when it ended; false if there is none */
bool plat_port_usage(long *maxrss_kb, int *cpu_pct, unsigned *secs);
void plat_resident_set_zone(const char *tz);
/* The paused frame as the shader draws it, the size of the game's rect, or
 * NULL when the game is not shaded. Written by Diatom on the way into its
 * pause, and again after a SETSHADER with preview=. */
const char *plat_resident_last_shaded(void);
/* After a SETSHADER with preview=, while paused: wait for its answer. */
bool plat_resident_sync_shaded(int timeout_ms);
/* ChaOS's speed check, from the last SHADED: what the shader costs a frame,
 * what the whole frame costs (busy_ms, < 0 when Diatom could not tell), the
 * frame's time at the console's rate, and whether it was measured in play or,
 * just after a change in the pause menu, judged from the paused frame. False
 * when the last SHADED said nothing of speed. */
typedef struct { double shade_ms, busy_ms, frame_ms; bool measured; } plat_shade_speed;
bool plat_resident_shade_speed(plat_shade_speed *out);
/* For screenshots (--speed): as if the last SHADED had said so. */
void plat_resident_demo_speed(const plat_shade_speed *s);
/* Core options the launcher wants applied to every game, read once from
 * the coreopt. namespace. Diatom keeps no per-core knowledge (its register
 * section 12), so the per-core opinions live here. Each entry is a whole
 * "key=value" string; a core that does not declare the key ignores it.
 * Applied BEFORE the game loads, because options marked (Restart) are read at
 * retro_load_game and setting one afterwards does nothing until next launch. */
void        plat_coreopt_reload(void);
int         plat_coreopt_count(const char *tag);
const char *plat_coreopt(const char *tag, int i);
void        plat_coreopt_game(const char kv[][64], int n);
int         plat_coreopt_game_count(void);
const char *plat_coreopt_game_at(int i);
/* The turbo map for this system, or NULL. */
const char *plat_turbo_map(const char *tag);

/* Where Diatom is actually drawing the game, from its DISPLAY message. False
 * until it has said, which is the standalone path and the first moments of a
 * launch. Cached rather than asked for: Diatom reports it from the one place
 * its mode or rect can change, settling included, so the last one heard is
 * current. */
bool plat_resident_rect(SDL_Rect *out);
/* Read replies for up to timeout_ms, stopping as soon as a DISPLAY arrives.
 * For changing the mode from the in-game menu: Diatom answers a SETDISPLAY with
 * the new rect, and the menu wants it now so its backdrop can redraw where the
 * game is about to be, rather than on the next wait after resuming. A missed
 * reply costs a stale backdrop, never a hang. */
bool plat_resident_sync_rect(int timeout_ms);
/* ChaOS: the overlay to the paused game, its rect read back if it moved */
void plat_resident_set_bezel(const char *path, int dx, int dy, bool over);

void plat_request_poweroff(void);

/* The two level scales, stated once. TortOS shares them verbatim with
 * launch.sh and with Diatom, so a level crossing the socket needs no
 * conversion - which only holds while every place that rescales a level agrees
 * on the top of the range, so they live here rather than beside the ladder
 * table that only the settings code can see. */
#define PLAT_VOL_MAX     20   /* 21 positions, 0..20 */
#define PLAT_BRIGHT_MAX  11   /* a 12-rung geometric ladder, 0..11 */
/* ChaOS: and this many quieter rungs under the ladder's floor (volrungs.h;
 * Whisper Mode's until 2.9.7-test), each the width of an ordinary step, so the
 * floor goes down and the steps stay put. */
#define PLAT_VOL_NIGHT_EXTRA 8

/* Levels come from the settings database: seeded from the shipped defaults on
 * first run, then overwritten by every nudge of the rocker. There is no longer
 * a saved value and a fallback to reconcile, which is why this takes nothing -
 * it used to be handed the config defaults so the precedence rule lived in one
 * place, and now the precedence has nowhere to disagree with itself. */
void plat_settings_init(void);
int  plat_volume_get(void);
/* The top rung of the ladder in use: PLAT_VOL_MAX and the quiet ones. */
int  plat_volume_max(void);
/* ChaOS: the Brick's top USB-C port, a host with a 5 V switch of its own: whether
 * this kernel has it, and powered or not (the player's, "usb.top"). Off to
 * begin with: nothing tells a plug is in, so on is on for good. */
bool plat_top_usb_ok(void);
/* ChaOS: the Brick's lights, through their kernel module (brick-leds.ko,
 * lights.h): whether this device has them; the module put in, or taken out with
 * them dark; what they are to do, and for `ms` something else. */
bool plat_lights_ok(void);
bool plat_lights_load(bool on);
bool plat_lights_up(void);             /* whether it is in, from a launcher before this one too */
bool plat_lights_scene(const char *scene);
void plat_lights_note(void);           /* into the log: whether they have power and were sent */
bool plat_lights_flash(int ms, const char *scene);
void plat_top_usb(bool on);

int  plat_brightness_get(void);
void plat_volume_nudge(int delta);
void plat_brightness_nudge(int delta);
void plat_volume_set_pct(int pct);
void plat_brightness_set(int level);
void plat_brightness_show(int level);   /* ChaOS: for now, not kept */

/* The panel's backlight off or on, leaving the brightness level as it was -
 * Muse's pocket lock. Off is the display engine's own switch, not a black
 * frame: measured 2026-09-30, it takes a book playing from about 470 mA to
 * 300, where a dark picture would leave the light burning. On comes back at
 * the level it had. Nothing on the host. */
void plat_backlight(bool on);
/* Headphones and the speaker want different volume ladders - the jack covers
 * 61 dB where the speaker covers 45 - so the level has to be re-applied when a
 * plug goes in or comes out, not merely at the next volume press. Call from a
 * periodic path; it is one ioctl and writes nothing unless the state changed.
 * A no-op on the host. */
void plat_audio_jack_poll(void);

/* Mute is the slider switch, where a device has one (the maintainer,
 * 2026-12-31; TortOS's way, and ChaOS's until 2.9.4): where it is says whether
 * the sound is cut, at start and at wake too, and nothing else does.
 * plat_mute_poll reads it, and returns true on the frame it changed, so a
 * caller can tell a running game. A volume key while it is down moves nothing
 * and says so (PLAT_MUTED_SAY). */
#define PLAT_MUTED_SAY "Mute switch is on\nTurn it off first"
/* `own_volume` is false while a game is running: Diatom owns the level then,
 * so only the speaker switch may be touched and never the gain. */
bool plat_mute_poll(bool own_volume);
bool plat_muted(void);
/* ChaOS: MENU is held now: a button pressed with it is a chord's */
bool plat_menu_held(void);
bool plat_chord_held(void);          /* MENU or F1, as the kernel has them */
/* Button Test: the volume keys are buttons like any other, muted or not */
void plat_keys_plain(bool on);

/* Is a cable in the headphone jack? SW_HEADPHONE_INSERT on the codec's input
 * node, the same switch the volume ladder above already follows.
 *
 * Exposed because Diatom puts the choice of OUTPUT in the launcher, and a
 * cable outranks everything else (src/audioout.c). The port keeps reading the
 * switch for its own reason - which volume window to use - so both halves ask
 * the hardware rather than one telling the other something it could get wrong. */
bool plat_headphones_present(void);

/* A USB sound card is plugged in: a USB-C DAC, where the port can be a host.
 * False on a device whose port can't be one safely (the Brick). */
bool plat_usb_audio_present(void);

/* Files move over the USB cable rather than Wi-Fi: the device's USB port is a
 * network link to a computer (the GKD Pixel 2). True, with the address a
 * browser opens (addr may be NULL); false on a device that moves files over
 * Wi-Fi. */
bool plat_cable_link(char *addr, size_t n);
/* A fresh connection over that cable, as if it were plugged in again: the
 * transfer screen asks for one as it opens, since a computer can drop the
 * link while the device goes on believing it is up. Nothing on a device with
 * no cable link. */
void plat_cable_reconnect(void);
/* The charger held to a gentle rate while files move over that cable (on),
 * and back to what it was (off): for a device whose data over the cable breaks
 * while it charges hard (the Brick). Nothing elsewhere. */
void plat_cable_slow_charge(bool on);

/* This device's name as TortOS's releases spell it in their file names:
 * "brick", "pixel2". */
const char *plat_device_name(void);

/* Hand the device to the updater once .update/request is written: init runs
 * the shutdown and then the updater in its place (tools/tortos-update). True
 * once init has been told; false, with nothing done, where there is no
 * updater to hand to (a system from before it, or the desktop build). */
bool plat_update_handoff(void);
/* ChaOS: MENU + X, a screenshot, on every screen of the launcher and in ports
 * (games have Diatom's own). The press is the device's (key_in): it says so
 * with plat_shot_press, and the next frame shown is handed to plat_shot_hook,
 * read back before it goes to the panel. In a port, whose screen it is,
 * plat_run_port copies the panel's instead (device_fb_frame). The hook owns
 * the picture. */
void plat_shot_press(in_state *st);
bool plat_shot_take(void);                       /* asked, and not yet taken */
/* plat_present calls it with all that is shown drawn, UI CRT Filter too: a screenshot
 * is what is on the screen (the maintainer, 2027-01-02). `over`: what the CPU's picture
 * goes through on its way there (plat_over_soft), `lines` of it over and over; NULL for none */
void plat_shot_frame(SDL_Renderer *r, const uint32_t *over, int lines);
extern bool (*plat_shot_hook)(SDL_Surface *s);   /* false: not taken, one is being written */
SDL_Surface *device_fb_frame(void);              /* what the panel shows now; NULL if it can't be read */
/* ChaOS: the volume line over a port, by the display engine (displayer.h);
 * max 0 takes it away. Whether it is there */
bool device_bar(int val, int max, unsigned rgb, int line, int pad);
/* and a popup, w x h of straight-alpha BGRA; NULL takes it away. Whether it is
 * there. Ready: whether this device can show one at all */
bool device_note(const void *bgra, int w, int h);
bool device_note_ready(void);
/* ChaOS: fb0 in the panel's own size, for the power menu over a program that
 * has it smaller (Deadcast draws at 640x480, and the display engine enlarges
 * it). true: its size, page and memory noted, then the panel's size with the
 * frame on show; false: all of it back as it was. Either way what is on the
 * screen is never a page being written. False when it can't. */
bool device_fb_native(bool on);
/* With that menu up, room for the program to draw a frame without it being
 * seen: the menu's picture moved to the page the program's own overlap least,
 * whose rows are given (false: no room, or no menu up); then, with `done`,
 * what the program drew kept as its memory. */
bool device_fb_aside(bool done, int *row, int *rows);
/* ChaOS: the launcher's own screens with no GPU (Dreamcast, whose driver
 * SDL can't draw with): begin makes plat_renderer's renderer SDL's software
 * one, a picture in memory, for as long as the process lives. Shown (on, over
 * a game that is held still), plat_present puts that picture on the panel, on
 * the page not on show; off, drawing reaches no screen. False when it can't. */
bool plat_soft_begin(void);
bool plat_soft_show(bool on);
SDL_Surface *plat_soft_picture(void);   /* what it draws in, ARGB8888; NULL before plat_soft_begin */
unsigned plat_soft_frames(void);   /* pictures shown so since the start */
/* And around such a program: true before it starts notes the panel's size;
 * false after, however it ended, puts it back, the screen black - or, `keep`,
 * with the launcher's own page left on it */
void device_fb_settle(bool before, bool keep);
/* A few words over whatever is drawn, for a moment, from the next frame. From
 * any thread; `words` is kept, not copied. */
void plat_osd_say(const char *words);   /* "Mute\nOn": a heading over them */
void plat_osd_forget(void);             /* the renderer is about to go */

/* kind: 1 = brightness, 2 = volume */
void plat_osd_show(int kind, int val, int max);
void plat_draw_osd(SDL_Renderer *r);
/* ChaOS: the same line while a port, PICO-8 or Dreamcast has the screen: looked
 * at with the keys, and taken away before the launcher draws again */
void plat_osd_port(void);
/* And what plat_osd_say says meanwhile, as the popup it is anywhere else. The
 * launcher's fonts are closed while a port runs, so the words it may say then
 * are drawn before it starts. False when none can be shown there. */
bool plat_osd_port_words(void);
void plat_osd_port_end(void);
/* When the volume or brightness line will next change on its own - the moment
 * it is due to disappear - or UINT32_MAX while none is showing.
 *
 * It does not fade: it is drawn solid until OSD_WINDOW_MS after the last press
 * and then simply not drawn. So a launcher that only redraws when something
 * changes needs exactly one more frame, at that moment, or the line would
 * stay on screen until the next unrelated redraw. */
Uint32 plat_osd_until(void);

/* The battery's percent, and where the power comes from (power.h); false, and
 * both left alone, if the gauge can't be read. */
bool plat_battery(int *pct, power_state *pw);

/* The battery's voltage in mV, false if it can't be read. A voltage written
 * to /tmp/tortos_fake_batt_mv stands in for it, as /tmp/tortos_fake_batt does
 * for the level. */
bool plat_battery_mv(int *mv);

/* The device's last minutes by voltage, in mV: the low-battery dot blinks at
 * or below the first, and the device saves a running game and powers off at
 * or below the second. 0 where the device goes by the gauge's level instead
 * (BATT_CRITICAL_PCT, BATT_EMPTY_PCT in main.c). */
int plat_battery_critical_mv(void);
int plat_battery_empty_mv(void);

/* Whether the device has a Wi-Fi or Bluetooth radio at all - not whether it
 * is on. A radio that is off is the player's to turn on; a device without one
 * hides everything that needs it (src/sys_menu.h). */
bool plat_has_wifi(void);
bool plat_has_bluetooth(void);

/* Whether brightness is FUNCTION with the volume keys, the device having no
 * brightness keys of its own. What MENU > Controls calls them (controls.h). */
bool plat_brightness_on_volume(void);

/* Whether the device shows the battery on lights of its own, L2 with R2
 * flashing the level there outside a game (the Pixel 2's four side lights,
 * which plastron's gauge drives). What MENU > Controls says. */
bool plat_battery_lights(void);

/* ChaOS: the Brick Pro's sticks. Raw (0 to 4095) as ABS_X, ABS_Y, ABS_RX,
 * ABS_RY; false on a device without. A direction's calibration, lx, ly, rx,
 * ry: which raw axis it reads, and its raw value at the negative end (left
 * or up), at rest, and at the positive end - sticks.cfg's lines, which
 * Diatom reads too. plat_stick_axis gives a direction, -1 to 1. */
typedef struct { int idx, neg, mid, pos; } plat_stick_cal;
bool  plat_sticks(int raw[4]);
/* ChaOS: this is a Brick Pro, as Pro Detect booted it: the device tree's
 * model ("TrimUI Brick Pro", dist/brick/plastron), and only where there is
 * no device tree to read, two sticks on the pad. Decides whether a release
 * without Pro Detect may be installed (update.h), so not the pad alone: one
 * not found at boot, or another controller found first, would answer wrong. */
bool  plat_is_brick_pro(void);

/* ChaOS: every button press written to the log ("[in] ..."), for Logging >
 * Button Presses; TORTOS_INPUT_DEBUG and the .input_debug marker still work */
void  plat_input_debug(bool on);
bool  plat_sticks_cal(plat_stick_cal out[4]);
void  plat_sticks_reload(void);
/* ChaOS: how each stick feels (portsticks.h) */
void  plat_sticks_feel(stick_feel out[2]);
/* The left stick moves no menu while it is on: the page shows the sticks */
void  plat_sticks_idle(bool on);
float plat_stick_axis(const plat_stick_cal *c, const int raw[4]);
/* ChaOS: the sticks for a port, as PortMaster expects them (portsticks.h):
 * on, the SDL mapping's stick fields ("leftx:a0,..."), the axes' ranges set
 * for the port; off, the ranges put back. NULL with no sticks. */
enum { PORT_STICKS_BACK, PORT_STICKS_PORT, PORT_STICKS_PLAIN };   /* PLAIN: as calibrated, for what shapes them itself (Dreamcast) or only takes directions (PICO-8) */
const char *plat_port_sticks(int how);
/* ChaOS: the screen's layer opaque while a port runs, and as it was after. The
 * display blends the picture by its own alpha, over black: a port that leaves
 * alpha under 255 (many do: nothing showed it where they were made) came out
 * dark or with holes in it. */
void plat_port_opaque(bool on);
/* And kept so, as the port's group `pid` runs, asked every pass of the loop
 * that waits for it. What broke: lighting the screen (FBIOBLANK), which ChaOS's
 * SDL does as a port opens it, puts the layer back to what the kernel made it
 * with, so no port had it opaque: BIOMASS: Growth's darkness leaves alpha 0, and
 * all but its text and health was black (the maintainer, 2026-12-31). */
void plat_port_opaque_keep(int pid);
/* ChaOS: the panel as the display driver has it, for Screen Test: its size,
 * the framebuffer's, its depth and refresh, one line. False with none. */
bool plat_panel_info(char *out, size_t n, double *hz);

/* Date & Time (src/clock.h). Set the clock to `t`, and the hardware clock with
 * it, which keeps the time while the device is off: the Pixel 2 has nothing
 * else to set it from. False if the system clock would not take it. */
bool plat_clock_set(time_t t);
/* ChaOS: true only on the device itself, where the launcher may set the
 * clock at boot (main.c's clock_keep_floor): never on a desktop build */
bool plat_clock_settable(void);

/* ChaOS: this start's launcher has run 20 s (main.c, boot_reached_after),
 * through the shelf's first frame and any first sound, so the kernel works: the fallback kernel's count of starts that didn't (boot.scr) goes
 * back to none. Once a boot; nothing on a desktop, the Pixel 2, or a card
 * whose boot.scr predates the count. */
void plat_boot_reached(void);

/* Times read as local time in zone `id` from now on, in this process: a zone
 * database name such as "America/New_York". The setting itself is the
 * library database's "timezone". */
void plat_clock_zone(const char *id);

#endif
