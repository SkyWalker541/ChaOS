// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * ChaOS: the TrimUI Brick's and Brick Pro's lights.
 *
 * 22 addressable lights on the A133's LED controller. The kernel's own driver
 * (leds-sunxi, built in) has each as three brightnesses, and sends the whole
 * wire again for every one written: a color on all of them is 66 sendings,
 * each waited for. This sends a picture of all 22 at once, and moves it by
 * itself: the launcher says what each part of the device should do and has
 * nothing to do from then on, in a game or out of one.
 *
 * It is a module so that it is only here while the lights are on, and so that
 * nothing else depends on it. It sits beside leds-sunxi, which has the
 * controller's clock and pin from boot and, as long as nothing writes its
 * files, does nothing more: this only writes the controller's registers, with
 * its interrupts left off. All 22 fit in the controller's FIFO of 32.
 *
 * /sys/kernel/brick_leds/scene, a line a part of the device (src/lightfx.h):
 *	zone effect color color speed brightness level
 *	0 7 FF8000 000000 5 255 0
 * A part with no line is off. /sys/kernel/brick_leds/flash: "ms" on a line of
 * its own, then the same: shown for that long over the scene. `state` reads
 * back what is lit, for the log.
 *
 * Still lights cost nothing: a timer runs only while one moves, 30 times a
 * second, some ten microseconds each. The buttons and sticks are listened to
 * only while an effect answers to them.
 *
 * /sys/kernel/brick_leds/sticks: each axis, left X, left Y, right X, right Y,
 * as "axis rest end end" on a line: the launcher's calibration.
 *
 * Power: the lights have a 5 V supply of their own, switched by PD11, on only
 * while something is lit. TrimUI's kernel turns it on as its own driver of
 * them starts, on the Brick Pro too. Here nothing else does: taking the Pro's
 * to be on already left all of its lights dark (the maintainer's, 2027-01-01).
 * The sticks are said to share it there, so on a Pro it is never driven low,
 * only let go of, as it was before.
 *
 * /sys/kernel/brick_leds/health: that pin as it was found, and what the
 * controller says of the last picture, for the log.
 */
#include <linux/module.h>
#include <linux/delay.h>
#include <linux/gpio.h>
#include <linux/input.h>
#include <linux/io.h>
#include <linux/jiffies.h>
#include <linux/ktime.h>
#include <linux/kobject.h>
#include <linux/mutex.h>
#include <linux/of.h>
#include <linux/of_address.h>
#include <linux/reboot.h>
#include <linux/slab.h>
#include <linux/sysfs.h>
#include <linux/workqueue.h>

#include "lightfx.h"

#define PD11 (3 * 32 + 11)

/* The controller's registers, as leds-sunxi.h has them */
#define LEDC_CTRL	0x00
#define LEDC_T01	0x04
#define LEDC_FINISH	0x08
#define LEDC_RESET	0x0c
#define LEDC_WAIT0	0x10
#define LEDC_DATA	0x14
#define LEDC_DMA	0x18
#define LEDC_INT	0x1c
#define LEDC_STATUS	0x20
/* the pins' and the clocks' own registers, only ever read: for `health` */
#define PIO_AT	0x0300b000
#define CCU_AT	0x03001000

#define LEDC_RGB	(2 << 6)	/* the order TrimUI's tree asks for */

#define FRAME	msecs_to_jiffies(33)
#define FADE	280		/* ms from one scene to the next */

static void __iomem *base;
static struct kobject *dir;
static DEFINE_MUTEX(lock);		/* everything below but the listening */
static struct delayed_work tick;
static bool have_gpio, powered, pro;
static void __iomem *pio, *ccu;
static u32 found_cfg, found_dat;	/* PD11 before this touched it */
static u32 was[LFX_COUNT], lit[LFX_COUNT];	/* before the fade, and on the wire, 0xRRGGBB as sent */
static unsigned int fade_from;
static bool fading, closing;
static lfx_set scene[LFX_ZONES], over[LFX_ZONES];
static unsigned int over_until;
static bool flashing;

/* what the buttons and sticks last did: written from interrupts */
static unsigned int pressed;
static int any, stick, axis[4] = { 2048, 2048, 2048, 2048 };
/* each axis's rest, and its two ends. A Brick Pro's goes some 700 to 830 each
 * way of a rest of its own, not 2048 (src/portsticks.h): what broke, found in
 * review, is that a stick pushed all the way came out as a third of it */
static int which[4] = { 0, 1, 2, 3 }, rest[4] = { 2048, 2048, 2048, 2048 }, ends[4][2] = { { 2698, 1398 }, { 2698, 1398 }, { 2698, 1398 }, { 2698, 1398 } };

static u32 ns(const struct device_node *np, const char *name, u32 usual)
{
	u32 v;

	if (of_property_read_u32(np, name, &v) || v < 84)
		v = usual;
	return (v - 42) / 42;
}

static u32 t01, finish, wait0, gap;

static void timings(const struct device_node *np)
{
	t01 = (ns(np, "t1h_ns", 800) & 0x3f) << 21 | (ns(np, "t1l_ns", 450) & 0x1f) << 16 |
	      (ns(np, "t0h_ns", 400) & 0x1f) << 6 | (ns(np, "t0l_ns", 850) & 0x3f);
	finish = (ns(np, "wait_data_time_ns", 600000) & 0x3fff) << 16;
	wait0 = 1 << 8 | (ns(np, "wait_time0_ns", 84) & 0xff);
	/* the quiet after a picture that has the lights take it: 300 us, which
	 * every kind of them is content with */
	gap = ((300000 - 42) / 42 & 0x1fff) << 16;
}

/* All 22 onto the wire. 0.7 ms of it, by itself, and 0.3 of quiet for the
 * lights to take it: one sooner after the last than that waits for it, or the
 * two would run together and the first lights keep the older picture. The writes are kept together: a FIFO left empty for 0.6 ms
 * midway would end the picture there. */
static void send(void)
{
	static ktime_t last;
	unsigned long flags;
	s64 ago = ktime_us_delta(ktime_get(), last);
	u32 ctrl;
	int i;

	if (ago >= 0 && ago < 1300)
		usleep_range(1300 - ago, 1800 - ago);
	writel(0, base + LEDC_INT);
	writel(readl(base + LEDC_CTRL) | 1 << 1, base + LEDC_CTRL);	/* afresh, as leds-sunxi does */
	for (i = 0; i < 100 && readl(base + LEDC_CTRL) & 1 << 1; i++)
		cpu_relax();
	writel(readl(base + LEDC_STATUS) & ~0x1f, base + LEDC_STATUS);
	writel(t01, base + LEDC_T01);
	writel(finish, base + LEDC_FINISH);
	writel(gap | (LFX_COUNT - 1), base + LEDC_RESET);
	writel(wait0, base + LEDC_WAIT0);
	writel(readl(base + LEDC_DMA) & ~(1 << 5), base + LEDC_DMA);	/* by hand, not by DMA */
	ctrl = readl(base + LEDC_CTRL) & ~(0x1fffu << 16 | 7 << 6);
	ctrl |= LFX_COUNT << 16 | LEDC_RGB;
	local_irq_save(flags);
	writel(ctrl, base + LEDC_CTRL);
	writel(ctrl | 1, base + LEDC_CTRL);
	for (i = 0; i < LFX_COUNT; i++) {
		const u32 c = lit[i];

		/* the Pro's last four take green first, as TrimUI's driver knows */
		writel(i < LFX_AT[LFX_REAR].at ? c : (c >> 8 & 0xff) << 16 | (c >> 16) << 8 | (c & 0xff), base + LEDC_DATA);
	}
	local_irq_restore(flags);
	last = ktime_get();
}

static void power(bool on)
{
	if (on == powered)
		return;
	if (have_gpio && pro) {
		if (on)
			gpio_direction_output(PD11, 1);
		else
			gpio_direction_input(PD11);
	} else if (have_gpio) {
		gpio_set_value_cansleep(PD11, on);
	}
	powered = on;
	if (on)
		usleep_range(2000, 4000);	/* for the 5 V to be there */
}

/* 256ths of the way to its end an axis is, less than nothing to the first of
 * the two, which is left or up */
static int along(int i)
{
	const int from = READ_ONCE(axis[which[i]]) - rest[i], a = ends[i][0] - rest[i], b = ends[i][1] - rest[i];
	const int way = (from >= 0) == (a >= 0) ? a : b;	/* (never 0, and of either sign) */

	const int far = clamp(from * 256 / way, 0, 256);

	return way == a ? -far : far;
}

static int pushed(int s)
{
	return lfx_push(along(2 * s), along(2 * s + 1));
}

/* A picture of now. With the lock. */
static void draw(void)
{
	const unsigned int now = jiffies_to_msecs(jiffies);
	const lfx_set *s;
	lfx_in in = { .now = now, .pressed = READ_ONCE(pressed), .any = READ_ONCE(any), .push = { pushed(0), pushed(1) },
		      .lean = { { along(0), along(1) }, { along(2), along(3) } } };
	bool again = false, any_lit = false, same = true;
	int z, i, w = 256;

	if (flashing && (int)(now - over_until) >= 0) {
		flashing = false;
		memcpy(was, lit, sizeof was);
		fade_from = now;
		fading = true;
	}
	s = flashing ? over : scene;
	if (fading) {
		w = (now - fade_from) * 256 / FADE;
		if (w >= 256)
			fading = false;
	}
	for (z = 0; z < LFX_ZONES; z++) {
		for (i = 0; i < LFX_AT[z].n; i++) {
			const int at = LFX_AT[z].at + i;
			u32 c = lfx_sent(lfx_color(&s[z], z, i, &in), s[z].bright);

			if (fading)
				c = lfx_mix(was[at], c, w);
			if (c != lit[at])
				same = false;
			lit[at] = c;
			any_lit |= c != 0;
		}
		if (s[z].bright && lfx_moves(s[z].effect))
			again = true;
		/* a press still fading; a stick moves it by itself (event) */
		if (s[z].bright && s[z].effect == LFX_PRESS && in.any && now - in.pressed < 1100)
			again = true;
	}
	if (any_lit)
		power(true);
	if (powered && (!same || closing))	/* (with no supply they are dark, and there is nobody to tell) */
		send();
	if (!any_lit && !again && !fading && !flashing && powered) {
		msleep(2);			/* the dark picture's own time on the wire */
		power(false);
	}
	if ((again || fading || flashing) && !closing)
		mod_delayed_work(system_wq, &tick, !again && !fading ? msecs_to_jiffies(max_t(int, over_until - now, 1)) : FRAME);
}

static void ticked(struct work_struct *w)
{
	mutex_lock(&lock);
	draw();
	mutex_unlock(&lock);
}

/* ---- the buttons and sticks, while an effect answers to them --------------- */

static void event(struct input_handle *h, unsigned int type, unsigned int code, int value)
{
	if (type == EV_KEY && value == 1) {
		WRITE_ONCE(pressed, jiffies_to_msecs(jiffies));
		WRITE_ONCE(any, 1);
	} else if (type == EV_ABS && h->private && READ_ONCE(stick) && (code == ABS_X || code == ABS_Y || code == ABS_RX || code == ABS_RY)) {
		const int i = code == ABS_X ? 0 : code == ABS_Y ? 1 : code == ABS_RX ? 2 : 3;

		WRITE_ONCE(axis[i], value);
	} else {
		return;
	}
	/* (no sooner than a frame after the last; one that is waiting stands) */
	schedule_delayed_work(&tick, type == EV_KEY ? 0 : FRAME);
}

static int joined(struct input_handler *handler, struct input_dev *dev, const struct input_device_id *id)
{
	struct input_handle *h = kzalloc(sizeof(*h), GFP_KERNEL);
	int err;

	if (!h)
		return -ENOMEM;
	h->dev = dev;
	h->handler = handler;
	h->name = "brick-leds";
	/* a pad's sticks aren't the Brick's, nor is their rest or their reach */
	if (dev->name && !strcmp(dev->name, "Brick Gamepad") && test_bit(ABS_RX, dev->absbit)) {
		h->private = h;
		WRITE_ONCE(axis[0], input_abs_get_val(dev, ABS_X));	/* (one at rest says nothing) */
		WRITE_ONCE(axis[1], input_abs_get_val(dev, ABS_Y));
		WRITE_ONCE(axis[2], input_abs_get_val(dev, ABS_RX));
		WRITE_ONCE(axis[3], input_abs_get_val(dev, ABS_RY));
	}
	err = input_register_handle(h);
	if (!err) {
		err = input_open_device(h);
		if (!err)
			return 0;
		input_unregister_handle(h);
	}
	kfree(h);
	return err;
}

static void left(struct input_handle *h)
{
	input_close_device(h);
	input_unregister_handle(h);
	kfree(h);
}

static const struct input_device_id pads[] = {
	{	/* anything with an A button: the Brick's own, and a pad's */
		.flags = INPUT_DEVICE_ID_MATCH_EVBIT | INPUT_DEVICE_ID_MATCH_KEYBIT,
		.evbit = { BIT_MASK(EV_KEY) },
		.keybit = { [BIT_WORD(BTN_SOUTH)] = BIT_MASK(BTN_SOUTH) },
	},
	{ }
};

static struct input_handler ears = {
	.event = event, .connect = joined, .disconnect = left, .name = "brick-leds", .id_table = pads,
};
static bool listening;

static void listen(bool on)
{
	if (on == listening)
		return;
	if (on) {
		if (input_register_handler(&ears))
			return;
	} else {
		input_unregister_handler(&ears);
	}
	listening = on;
}

/* ---- what is asked --------------------------------------------------------- */

static int parse(const char *p, lfx_set *to)
{
	int z;

	memset(to, 0, sizeof(*to) * LFX_ZONES);
	while (*p) {
		unsigned int zone, effect, a, b, speed, bright, level;

		while (*p == '\n' || *p == ' ')
			p++;
		if (!*p)
			break;
		if (sscanf(p, "%u %u %x %x %u %u %u", &zone, &effect, &a, &b, &speed, &bright, &level) != 7 ||
		    zone >= LFX_ZONES || effect >= LFX_EFFECTS || a > 0xffffff || b > 0xffffff ||
		    speed < 1 || speed > 10 || bright > 255 || level > 100)
			return -EINVAL;
		to[zone] = (lfx_set){ .effect = effect, .speed = speed, .bright = bright, .level = level, .a = a, .b = b };
		while (*p && *p != '\n')
			p++;
	}
	for (z = 0; z < LFX_ZONES; z++)
		if (to[z].effect == LFX_OFF)
			to[z].bright = 0;
	return 0;
}

static void changed(void)
{
	bool hear = false, push = false;
	int z;

	for (z = 0; z < LFX_ZONES; z++) {
		hear |= scene[z].bright && lfx_listens(scene[z].effect);
		push |= scene[z].bright && lfx_sticks(scene[z].effect);
	}
	WRITE_ONCE(stick, push);
	listen(hear);
	memcpy(was, lit, sizeof(was));
	fade_from = jiffies_to_msecs(jiffies);
	fading = true;
	draw();
}

static ssize_t scene_store(struct kobject *k, struct kobj_attribute *at, const char *buf, size_t n)
{
	lfx_set to[LFX_ZONES];
	int err = parse(buf, to);

	if (err)
		return err;
	mutex_lock(&lock);
	if (!closing) {
		memcpy(scene, to, sizeof(scene));
		changed();
	}
	mutex_unlock(&lock);
	return n;
}

static ssize_t flash_store(struct kobject *k, struct kobj_attribute *at, const char *buf, size_t n)
{
	lfx_set to[LFX_ZONES];
	unsigned int ms;
	const char *p = strchr(buf, '\n');
	int err;

	if (!p || sscanf(buf, "%u", &ms) != 1 || ms > 60000)
		return -EINVAL;
	err = parse(p, to);
	if (err)
		return err;
	mutex_lock(&lock);
	if (!closing) {
		memcpy(over, to, sizeof(over));
		over_until = jiffies_to_msecs(jiffies) + ms;
		flashing = ms > 0;
		changed();
	}
	mutex_unlock(&lock);
	return n;
}

static ssize_t sticks_store(struct kobject *k, struct kobj_attribute *at, const char *buf, size_t n)
{
	int v[4][4], i;

	if (sscanf(buf, "%d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d", &v[0][0], &v[0][1], &v[0][2], &v[0][3],
		   &v[1][0], &v[1][1], &v[1][2], &v[1][3], &v[2][0], &v[2][1], &v[2][2], &v[2][3],
		   &v[3][0], &v[3][1], &v[3][2], &v[3][3]) != 16)
		return -EINVAL;
	for (i = 0; i < 4; i++) {	/* an end each way, and a way to it */
		const int *a = v[i];

		if (a[0] < 0 || a[0] > 3 || abs(a[1]) > 8192 || abs(a[2]) > 8192 || abs(a[3]) > 8192 ||
		    a[2] == a[1] || a[3] == a[1] || (a[2] > a[1]) == (a[3] > a[1]))
			return -EINVAL;
	}
	mutex_lock(&lock);
	for (i = 0; i < 4; i++) {
		which[i] = v[i][0];
		rest[i] = v[i][1];
		ends[i][0] = v[i][2];
		ends[i][1] = v[i][3];
	}
	mutex_unlock(&lock);
	return n;
}

static ssize_t state_show(struct kobject *k, struct kobj_attribute *at, char *buf)
{
	int i, n;

	mutex_lock(&lock);
	n = scnprintf(buf, PAGE_SIZE, "%s %s %s", pro ? "pro" : "brick", powered ? "lit" : "dark",
		      delayed_work_pending(&tick) ? "moving" : "still");
	for (i = 0; i < LFX_COUNT; i++)
		n += scnprintf(buf + n, PAGE_SIZE - n, " %06x", lit[i]);
	n += scnprintf(buf + n, PAGE_SIZE - n, "\n");
	mutex_unlock(&lock);
	return n;
}

/* PD11 (its function, 1 an output; its level) found and now; PE5, the wire's
 * (5 the controller's); the controller's clock and gate, and it: its control
 * and its status, whose first bit says a picture went out whole */
static ssize_t health_show(struct kobject *k, struct kobj_attribute *at, char *buf)
{
	int n;

	mutex_lock(&lock);
	n = scnprintf(buf, PAGE_SIZE, "pd11 %u/%u found, %u/%u now, %s; pe5 %u; clock %08x gate %08x; ctrl %08x status %08x\n",
		      found_cfg, found_dat, pio ? readl(pio + 0x70) >> 12 & 15 : 99, pio ? readl(pio + 0x7c) >> 11 & 1 : 99,
		      have_gpio ? "ours" : "not ours", pio ? readl(pio + 0x90) >> 20 & 15 : 99,
		      ccu ? readl(ccu + 0xbf0) : 0, ccu ? readl(ccu + 0xbfc) : 0, readl(base + LEDC_CTRL), readl(base + LEDC_STATUS));
	mutex_unlock(&lock);
	return n;
}

static struct kobj_attribute health_at = __ATTR_RO(health);
static struct kobj_attribute scene_at = __ATTR_WO(scene), flash_at = __ATTR_WO(flash), state_at = __ATTR_RO(state), sticks_at = __ATTR_WO(sticks);
static struct attribute *files[] = { &scene_at.attr, &flash_at.attr, &state_at.attr, &sticks_at.attr, &health_at.attr, NULL };
static const struct attribute_group group = { .attrs = files };

/* Dark, and nothing more: as it is unloaded, and as the Brick goes off */
static void dark(void)
{
	mutex_lock(&lock);
	closing = true;
	listen(false);
	mutex_unlock(&lock);
	cancel_delayed_work_sync(&tick);
	mutex_lock(&lock);
	memset(scene, 0, sizeof(scene));
	flashing = fading = false;
	draw();
	mutex_unlock(&lock);
}

static int going_off(struct notifier_block *nb, unsigned long what, void *arg)
{
	dark();
	return NOTIFY_DONE;
}
static struct notifier_block off_nb = { .notifier_call = going_off };

static void unmap(void)
{
	iounmap(base);
	if (pio)
		iounmap(pio);
	if (ccu)
		iounmap(ccu);
	pio = ccu = NULL;
}

static int __init brick_leds_init(void)
{
	struct device_node *np = of_find_compatible_node(NULL, NULL, "allwinner,sunxi-leds");
	int err;

	if (!np)
		return -ENODEV;
	if (!of_device_is_available(np)) {
		of_node_put(np);
		return -ENODEV;
	}
	timings(np);
	base = of_iomap(np, 0);
	of_node_put(np);
	if (!base)
		return -ENOMEM;
	INIT_DELAYED_WORK(&tick, ticked);
	pro = of_machine_is_compatible("trimui,brick-pro");
	pio = ioremap(PIO_AT, 0x400);
	ccu = ioremap(CCU_AT, 0x1000);
	found_cfg = pio ? readl(pio + 0x70) >> 12 & 15 : 99;
	found_dat = pio ? readl(pio + 0x7c) >> 11 & 1 : 99;
	/* one a Pro already drives high is somebody's, and is left to them */
	if (!pro || !(found_cfg == 1 && found_dat == 1)) {
		err = gpio_request_one(PD11, pro ? GPIOF_IN : GPIOF_OUT_INIT_LOW, "lights 5 V");
		if (err)
			pr_warn("brick-leds: their 5 V (PD11) isn't to be had: %d\n", err);
		have_gpio = !err;
	}
	dir = kobject_create_and_add("brick_leds", kernel_kobj);
	err = dir ? sysfs_create_group(dir, &group) : -ENOMEM;
	if (err) {
		if (dir)
			kobject_put(dir);
		if (have_gpio)
			gpio_free(PD11);
		have_gpio = false;
		unmap();
		return err;
	}
	register_reboot_notifier(&off_nb);
	mutex_lock(&lock);
	power(true);		/* whatever they came up as, dark */
	send();
	draw();
	mutex_unlock(&lock);
	return 0;
}

static void __exit brick_leds_exit(void)
{
	unregister_reboot_notifier(&off_nb);
	sysfs_remove_group(dir, &group);
	kobject_put(dir);
	dark();
	if (have_gpio)
		gpio_free(PD11);
	have_gpio = false;
	unmap();
}

module_init(brick_leds_init);
module_exit(brick_leds_exit);
MODULE_DESCRIPTION("TrimUI Brick and Brick Pro lights");
MODULE_LICENSE("GPL");
#ifdef CHAOS_SOURCES	/* what it was built from, for make check-brickleds */
MODULE_INFO(chaos, CHAOS_SOURCES);
#endif
