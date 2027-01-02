/* SPDX-License-Identifier: GPL-3.0-or-later */
/* ChaOS: the lights' kernel module (dist/brick/plastron/source/brick-leds.c)
 * as it is, on a stand-in kernel: its registers, its clock, its work queue and
 * its pins are here, so that what reaches the wire, when, and what is left
 * behind can be looked at with no Brick. That the lights are where LFX_AT says,
 * and that the real controller takes this, only a Brick can show. */
#define _GNU_SOURCE
#include <errno.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>

typedef uint32_t u32;
typedef uint8_t u8;
#define __iomem
#define __init
#define __exit
#define HZ 250
#define PAGE_SIZE 4096
#define GFP_KERNEL 0
static unsigned long jiffies = 0xFFFFF000ul;      /* (near the wrap, as a kernel starts) */
#define jiffies_to_msecs(j) ((unsigned int)((j) * (1000 / HZ)))
#define msecs_to_jiffies(m) ((unsigned long)(((m) + 1000 / HZ - 1) / (1000 / HZ)))
#define max(a, b) ((a) > (b) ? (a) : (b))
#define ktime_get() ((ktime_t)(clock_us + (s64)jiffies * 4000))
#define ktime_us_delta(a, b) ((a) - (b))
#define min(a, b) ((a) < (b) ? (a) : (b))
#define max_t(t, a, b) ((t)(a) > (t)(b) ? (t)(a) : (t)(b))
#define clamp(v, a, b) ((v) < (a) ? (a) : (v) > (b) ? (b) : (v))
#define READ_ONCE(x) (x)
#define WRITE_ONCE(x, v) ((x) = (v))
#define cpu_relax() ((void)0)
#define local_irq_save(f) ((f) = 0, irqs_off = true)
#define local_irq_restore(f) ((void)(f), irqs_off = false)
#define pr_warn(...) ((void)0)
#define scnprintf snprintf
static bool irqs_off;
typedef int64_t s64, ktime_t;
static s64 clock_us, sent_at = -100000;

struct mutex { int held; };
#define DEFINE_MUTEX(m) struct mutex m
static void die(const char *s) { printf("FAIL: %s\n", s); exit(1); }
static void mutex_lock(struct mutex *m) { if (m->held) die("the lock taken twice"); m->held = 1; }
static void mutex_unlock(struct mutex *m) { m->held = 0; }

struct work_struct { int x; };
struct delayed_work { struct work_struct work; void (*fn)(struct work_struct *); bool pending; unsigned long at; };
static struct delayed_work *queued;
#define INIT_DELAYED_WORK(w, f) ((w)->fn = (f), (w)->pending = false)
#define system_wq 0
static void arm(struct delayed_work *w, unsigned long in) { w->pending = true; w->at = jiffies + in; queued = w; }
#define mod_delayed_work(q, w, in) arm(w, in)
static bool schedule_delayed_work(struct delayed_work *w, unsigned long in) { if (w->pending) return false; arm(w, in); return true; }
static bool delayed_work_pending(struct delayed_work *w) { return w->pending; }
static void cancel_delayed_work_sync(struct delayed_work *w) { w->pending = false; }
static void msleep(unsigned ms) { jiffies += msecs_to_jiffies(ms); }
static void usleep_range(unsigned a, unsigned b) { (void)b; clock_us += a; }

struct device_node { int x; };
static struct device_node node;
static bool have_node = true, is_pro;
static struct device_node *of_find_compatible_node(void *a, void *b, const char *c) { (void)a; (void)b; return have_node && !strcmp(c, "allwinner,sunxi-leds") ? &node : NULL; }
static bool of_device_is_available(struct device_node *n) { (void)n; return true; }
static void of_node_put(struct device_node *n) { (void)n; }
static bool of_machine_is_compatible(const char *c) { return is_pro && !strcmp(c, "trimui,brick-pro"); }
static int of_property_read_u32(const struct device_node *n, const char *name, u32 *v)
{
	static const struct { const char *n; u32 v; } P[] = { { "t0h_ns", 0x190 }, { "t0l_ns", 0x352 }, { "t1h_ns", 0x320 }, { "t1l_ns", 0x1c2 }, { "wait_data_time_ns", 0x927c0 }, { "wait_time0_ns", 0x54 } };
	unsigned i;

	(void)n;
	for (i = 0; i < sizeof P / sizeof *P; i++) if (!strcmp(P[i].n, name)) { *v = P[i].v; return 0; }
	return -EINVAL;
}

/* The controller: what goes into its FIFO is a picture once it is started and
 * as long as its length says */
static u32 reg[64], wire[32], fifo[32];
static int in_fifo, pictures;
static bool mapped;
static void *of_iomap(struct device_node *n, int i) { (void)n; (void)i; mapped = true; return reg; }
static u32 pins[256], clocks[1024];
static void *ioremap(unsigned long at, unsigned long n) { (void)n; return at == 0x0300b000 ? (void *)pins : at == 0x03001000 ? (void *)clocks : NULL; }
static void iounmap(void *p) { if (p == reg) mapped = false; }
static u32 readl(const void *p) { if (((const u32 *)p >= pins && (const u32 *)p < pins + 256) || ((const u32 *)p >= clocks && (const u32 *)p < clocks + 1024)) return *(const u32 *)p; if (!mapped) die("read after it was let go of"); return *(const u32 *)p; }
static bool supply;
static void writel(u32 v, void *p)
{
	const int r = (int)((char *)p - (char *)reg);

	if (!mapped) die("written after it was let go of");
	if (r == 0x1c && v) die("its interrupts were turned on: leds-sunxi would answer them");
	if (r == 0x00 && v & 2) { in_fifo = 0; v &= ~3u; }
	if (r == 0x14) {
		if (!(reg[0] & 1) || !irqs_off) die("a light sent before the controller was started, or with interrupts on");
		if (in_fifo >= 32) die("the FIFO ran over");
		fifo[in_fifo++] = v;
		if (in_fifo == (int)(reg[0] >> 16 & 0x1fff)) {
			if (!supply) die("a picture sent with no supply");
			if ((reg[3] & 0x3ff) != (u32)in_fifo - 1) die("its two lengths don't agree");
			if (ktime_get() - sent_at < 1000) die("a picture sent while the last is still on the wire");
			sent_at = ktime_get();
			memcpy(wire, fifo, sizeof wire);
			pictures++;
			reg[0] &= ~1u;
		}
		return;
	}
	*(u32 *)p = v;
}

static bool gpio_held;
#define GPIOF_OUT_INIT_LOW 0
#define GPIOF_IN 1
/* What broke (2027-01-01): this let the Pro's supply be off, as the driver took
 * it to be on already, and every light of a Brick Pro stayed dark. Its sticks
 * may share it, so there it is raised or let go of, never driven low. */
static int gpio_request_one(int g, int f, const char *n) { (void)n; if (is_pro && f != GPIOF_IN) die("the Pro's supply was driven low"); if (g != 107) die("the wrong pin"); if (supply) die("a supply somebody else has on was taken"); gpio_held = true; supply = false; return 0; }
static int gpio_direction_output(int g, int v) { if (g != 107 || !gpio_held) die("a pin that isn't ours"); if (is_pro && !v) die("the Pro's supply was driven low"); supply = v; return 0; }
static int gpio_direction_input(int g) { if (g != 107 || !gpio_held) die("a pin that isn't ours"); supply = false; return 0; }
static void gpio_free(int g) { (void)g; gpio_held = false; }
static void gpio_set_value_cansleep(int g, int v) { if (is_pro && !v) die("the Pro's supply was driven low"); if (g != 107 || !gpio_held) die("a pin that isn't ours"); supply = v; }

struct kobject { int x; };
struct attribute { const char *name; int mode; };
struct kobj_attribute { struct attribute attr; ssize_t (*show)(struct kobject *, struct kobj_attribute *, char *); ssize_t (*store)(struct kobject *, struct kobj_attribute *, const char *, size_t); };
struct attribute_group { struct attribute **attrs; };
#define __ATTR_WO(n) { .attr = { #n, 0200 }, .store = n##_store }
#define __ATTR_RO(n) { .attr = { #n, 0444 }, .show = n##_show }
static struct kobject k0, *kernel_kobj = &k0;
static int files_up;
static struct kobject *kobject_create_and_add(const char *n, struct kobject *k) { (void)k; return strcmp(n, "brick_leds") ? NULL : &k0; }
static void kobject_put(struct kobject *k) { (void)k; }
static int sysfs_create_group(struct kobject *k, const struct attribute_group *g) { (void)k; (void)g; files_up++; return 0; }
static void sysfs_remove_group(struct kobject *k, const struct attribute_group *g) { (void)k; (void)g; files_up--; }

struct notifier_block { int (*notifier_call)(struct notifier_block *, unsigned long, void *); };
#define NOTIFY_DONE 0
static struct notifier_block *at_off;
static void register_reboot_notifier(struct notifier_block *n) { at_off = n; }
static void unregister_reboot_notifier(struct notifier_block *n) { (void)n; at_off = NULL; }

enum { EV_KEY = 1, EV_ABS = 3, ABS_X = 0, ABS_Y = 1, ABS_RX = 3, ABS_RY = 4, BTN_SOUTH = 0x130 };
#define INPUT_DEVICE_ID_MATCH_EVBIT 1
#define INPUT_DEVICE_ID_MATCH_KEYBIT 2
#define BIT_MASK(n) (1ul << ((n) % 64))
#define BIT_WORD(n) ((n) / 64)
struct input_dev { const char *name; unsigned long absbit[1]; int at[6]; };
#define test_bit(n, m) ((m)[0] >> (n) & 1)
#define input_abs_get_val(d, c) ((d)->at[c])
struct input_device_id { unsigned long flags, evbit[1], keybit[12]; };
struct input_handle;
struct input_handler {
	void (*event)(struct input_handle *, unsigned, unsigned, int);
	int (*connect)(struct input_handler *, struct input_dev *, const struct input_device_id *);
	void (*disconnect)(struct input_handle *);
	const char *name; const struct input_device_id *id_table;
};
struct input_handle { struct input_dev *dev; struct input_handler *handler; const char *name; void *private; };
static struct input_handler *hearing;
static struct input_handle *heard;
static struct input_dev pad = { "Brick Gamepad", { 0x1b }, { 2005, 2111, 0, 1987, 2060, 0 } };      /* a Pro's sticks, at rest */
static int opened;
static int input_register_handle(struct input_handle *h) { heard = h; return 0; }
static void input_unregister_handle(struct input_handle *h) { (void)h; heard = NULL; }
static int input_open_device(struct input_handle *h) { (void)h; opened++; return 0; }
static void input_close_device(struct input_handle *h) { (void)h; opened--; }
static int input_register_handler(struct input_handler *h) { hearing = h; return h->connect(h, &pad, h->id_table); }
static void input_unregister_handler(struct input_handler *h) { if (heard) h->disconnect(heard); hearing = NULL; }
static void *kzalloc(size_t n, int f) { (void)f; return calloc(1, n); }
#define kfree free

static int (*module_up)(void);
static void (*module_down)(void);
#define module_init(f) static void __attribute__((constructor)) up_##f(void) { module_up = f; }
#define module_exit(f) static void __attribute__((constructor)) down_##f(void) { module_down = f; }
#define MODULE_DESCRIPTION(s) struct unused_description
#define MODULE_LICENSE(s) struct unused_license

#include "../dist/brick/plastron/source/brick-leds.c"
#include "lights.h"

static int bad;
#define CK(c, ...) do { if (!(c)) { printf("FAIL: "); printf(__VA_ARGS__); printf("\n"); bad = 1; } } while (0)

/* `ms` go by */
static void wait(unsigned ms)
{
	const unsigned long end = jiffies + msecs_to_jiffies(ms);

	while ((long)(end - jiffies) > 0) {
		jiffies++;
		if (queued && queued->pending && (long)(jiffies - queued->at) >= 0) { queued->pending = false; queued->fn(&queued->work); }
	}
}
static ssize_t ask(const char *s) { return scene_store(&k0, &scene_at, s, strlen(s)); }
static ssize_t flash(const char *s) { return flash_store(&k0, &flash_at, s, strlen(s)); }
/* a light's color as it is on the wire, whichever order that one takes */
static u32 seen(int i) { const u32 w = wire[i]; return i < 18 ? w : (w >> 8 & 255) << 16 | (w >> 16) << 8 | (w & 255); }
/* the left ring: red at the two lights that way, its own blue at the others */
static bool ring_lit(int x, int y)
{
	int i;

	for (i = 0; i < 4; i++)
		if (seen(10 + i) != (LFX_RING[0][i][0] * x + LFX_RING[0][i][1] * y > 0 ? 0x6E0000u : 0x6Eu)) return false;
	return true;
}
static bool all_dark(void) { int i; for (i = 0; i < 22; i++) if (wire[i]) return false; return true; }

int main(void)
{
	int i, n;

	have_node = false;
	CK(module_up() == -ENODEV, "it came up with no controller");
	have_node = true;
	for (is_pro = false, n = 0; n < 2; n++, is_pro = true) {
		const char *who = is_pro ? "Brick Pro" : "Brick";

		supply = false;
		memset(wire, 0xFF, sizeof wire);
		if (module_up()) { printf("FAIL: it didn't come up on a %s\n", who); return 1; }
		CK(all_dark(), "%s: not dark to begin with", who);
		wait(500);
		CK(!supply, "%s: the supply on with nothing lit", who);
		CK(!tick.pending, "%s: something runs with nothing lit", who);

		/* one color on the bar, green on the last four */
		CK(ask("0 1 FF0000 000000 5 255 0\n5 1 00FF00 000000 5 255 0\n") > 0, "a scene refused");
		wait(150);
		CK(seen(0) > 0 && seen(0) < 0x6E0000, "%s: no fade into a new scene (%06X)", who, seen(0));
		wait(400);
		for (i = 0; i < 22; i++) CK(seen(i) == (i < 8 ? 0x6E0000u : i >= 18 ? 0x006E00u : 0u), "%s: light %d is %06X", who, i, seen(i));
		CK(supply, "%s: lit with no supply", who);
		i = pictures;
		wait(20000);
		CK(pictures == i && !tick.pending, "%s: still lights, and %d pictures sent in 20 s", who, pictures - i);

		/* moving: thirty a second, no more */
		CK(ask("0 7 FF0000 000000 5 255 0\n") > 0, "a scene refused");
		wait(1000);
		i = pictures;
		wait(10000);
		CK(pictures - i > 200 && pictures - i <= 312, "%s: a wave sent %d pictures in 10 s", who, pictures - i);

		/* a flash, and the scene again after it by itself */
		ask("0 1 0000FF 000000 5 255 0\n");
		wait(500);
		CK(flash("1000\n0 1 FFFFFF 000000 5 255 0\n") > 0, "a flash refused");
		wait(600);
		CK(seen(3) == 0x6E6E6E, "%s: no flash (%06X)", who, seen(3));
		wait(1200);
		CK(seen(3) == 0x00006E && !tick.pending, "%s: after a flash %06X", who, seen(3));

		/* a press */
		CK(!hearing, "%s: the buttons listened to with no need", who);
		ask("0 11 FFFFFF 0000FF 5 255 0\n");
		wait(1000);
		CK(hearing && opened == 1, "%s: the buttons aren't listened to", who);
		i = pictures;
		wait(3000);
		CK(pictures == i, "%s: waiting for a press isn't still", who);
		hearing->event(heard, EV_KEY, BTN_SOUTH, 1);
		wait(40);
		CK(seen(0) > 0x400000, "%s: a press lit %06X", who, seen(0));
		hearing->event(heard, EV_KEY, BTN_SOUTH, 0);
		wait(1500);
		CK(seen(0) == 0x00006E && !tick.pending, "%s: a second after a press %06X", who, seen(0));

		/* a stick */
		ask("3 12 FF0000 000000 5 255 0\n");
		wait(1000);
		CK(all_dark(), "%s: a stick at rest lights it", who);
		/* with the maintainer's own Pro's rest and ends (src/portsticks.h): what
		 * broke was a full push at 2048 each way, which no stick goes */
#define STICKS "0 2005 2834 1272\n1 2111 2900 1415\n2 1987 2800 1200\n3 2060 2850 1300\n"
		CK(sticks_store(&k0, &sticks_at, STICKS, strlen(STICKS)) > 0, "the sticks' calibration refused");
		CK(sticks_store(&k0, &sticks_at, "0 1 2", 5) < 0 && sticks_store(&k0, &sticks_at, "4 2005 2834 1272 1 2 3 1 2 2 3 1 3 2 3 1", 39) < 0 &&
		   sticks_store(&k0, &sticks_at, "0 2005 2834 2900 1 2 3 1 2 2 3 1 3 2 3 1", 40) < 0, "what is no calibration was taken");
		for (i = 2005; i >= 1290; i -= 5) hearing->event(heard, EV_ABS, ABS_X, i);
		wait(60);
		CK(seen(10) == 0x6E0000, "%s: the stick pushed right is %06X", who, seen(10));
		hearing->event(heard, EV_ABS, ABS_X, 2810);
		wait(60);
		CK(seen(10) == 0x6E0000, "%s: and left %06X", who, seen(10));
		hearing->event(heard, EV_ABS, ABS_X, 1640);
		wait(60);
		CK(seen(10) > 0x080000 && seen(10) < 0x400000, "%s: half way %06X", who, seen(10));
		hearing->event(heard, EV_ABS, ABS_X, 2040);
		wait(60);
		CK(seen(10) == 0, "%s: let go it is %06X", who, seen(10));
		/* Direction: right is the axis going down on this Pro, as is down */
		ask("3 16 FF0000 0000FF 5 255 0\n");
		wait(1000);
		CK(seen(10) == 0x6E && seen(11) == 0x6E && seen(12) == 0x6E && seen(13) == 0x6E, "%s: a ring at rest %06X", who, seen(11));
		hearing->event(heard, EV_ABS, ABS_X, 1290);
		wait(60);
		CK(ring_lit(1, 0), "%s: pushed right: %06X %06X %06X %06X", who, seen(10), seen(11), seen(12), seen(13));
		hearing->event(heard, EV_ABS, ABS_X, 2005);
		hearing->event(heard, EV_ABS, ABS_Y, 2890);
		wait(60);
		CK(ring_lit(0, -1), "%s: pushed up: %06X %06X %06X %06X", who, seen(10), seen(11), seen(12), seen(13));
		hearing->event(heard, EV_ABS, ABS_Y, 2111);
		ask("3 12 FF0000 000000 5 255 0\n");
		wait(1000);
		heard->private = NULL;         /* a pad of someone's, its sticks at 128 of 255 */
		hearing->event(heard, EV_ABS, ABS_X, 128);
		wait(60);
		CK(seen(10) == 0 && !tick.pending, "%s: another pad's stick is taken for the Brick's: %06X", who, seen(10));
		heard->private = heard;
		ask("3 11 FF0000 000000 5 255 0\n");
		wait(1000);
		i = pictures;
		hearing->event(heard, EV_ABS, ABS_X, 1300);
		CK(!tick.pending, "%s: a stick moved wakes On Press", who);
		hearing->event(heard, EV_ABS, ABS_X, 2005);

		/* what isn't a scene changes nothing */
		ask("0 1 FF0000 000000 5 255 0\n");
		wait(500);
		CK(!hearing && !opened, "%s: the buttons still listened to", who);
		{
			static const char *const NO[] = { "x", "0 1 FF0000\n", "6 1 FF0000 0 5 255 0\n", "0 99 FF0000 0 5 255 0\n", "0 1 1FF0000 0 5 255 0\n",
			                                  "0 1 FF0000 0 0 255 0\n", "0 1 FF0000 0 5 256 0\n", "0 1 FF0000 0 5 255 101\n", "0 1 FF0000 0 5 255 0\n9" };

			for (i = 0; i < (int)(sizeof NO / sizeof *NO); i++) CK(ask(NO[i]) < 0, "%s: \"%s\" taken for a scene", who, NO[i]);
			CK(flash("99999999\n") < 0 && flash("") < 0 && flash("100") < 0, "%s: a flash that is none was taken", who);
		}
		wait(500);
		CK(seen(0) == 0x6E0000, "%s: a refused scene changed it to %06X", who, seen(0));

		/* every style there is, in a game or not, is a scene it takes */
		{
			lights_cfg c;
			lights_now now = { .pct = 50, .menu = 0xFF7A2F, .console = 0x39C5D6 };
			lfx_set s[LFX_ZONES];
			char t[512];

			lights_defaults(&c);
			c.on = true;
			for (c.style = 0; c.style < LIGHTS_STYLES; c.style++)
				for (c.from = 0; c.from < LIGHTS_FROM_COUNT; c.from++)
					for (now.pct = 4; now.pct <= 104; now.pct += 20) {
						now.charging = now.pct % 40 == 4;
						lights_scene(&c, &now, is_pro, s);
						lights_text(s, t, sizeof t);
						CK(ask(t) == (ssize_t)strlen(t), "%s: %s refused: %s", who, LIGHTS_STYLE[c.style].id, t);
						wait(90);
					}
			i = lights_cheer(&c, &now, is_pro, s);
			strcpy(t, "");
			sprintf(t, "%d\n", i);
			lights_text(s, t + strlen(t), sizeof t - strlen(t));
			CK(flash(t) > 0, "%s: an achievement's flash refused", who);
			wait(50);
			CK(state_show(&k0, &state_at, t) > 22 * 7 && strlen(t) < sizeof t, "%s: no state", who);
		}

		/* dark again: by a scene, as the Brick goes off, and as it is taken out */
		CK(ask("") == 0, "an empty scene refused");
		flash("0\n");
		wait(600);
		CK(all_dark() && !tick.pending && !supply, "%s: not dark with an empty scene", who);
		ask("0 7 FF0000 000000 5 255 0\n");
		wait(700);
		while (ktime_get() != sent_at) wait(4);      /* just as a picture goes out */
		if (n) at_off->notifier_call(at_off, 0, NULL);
		module_down();
		CK(all_dark() && !tick.pending && !files_up && !gpio_held && !mapped && !at_off && !opened, "%s: something left behind", who);
		CK(!supply, "%s: the supply left on", who);
		closing = have_gpio = powered = false; in_fifo = any = 0;     /* (a module starts with its own memory) */
		for (i = 0; i < 4; i++) axis[i] = 2048;
	}
	if (!bad) printf("ok: the lights' module sends whole pictures, rests when nothing moves, and leaves nothing behind\n");
	return bad;
}
