/* SPDX-License-Identifier: GPL-3.0-or-later */
/* See radio.h. */
#include "radio.h"

#include <errno.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

static pthread_mutex_t mx = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t  wifi_go, bt_go, answered;
static _Atomic bool quit;
static bool wifi_thread, bt_thread;   /* running; else answered in place */

/* One thing asked about. `gen` moves with _changed; `have` is the gen the
 * held answer was asked for in. */
typedef struct {
	bool     want, busy;
	unsigned gen, have, at;
} question;

static question   qw, qb;
static radio_wifi aw;
static radio_bt   ab;
static bool       b_on, b_list;       /* what the next Bluetooth look is for */

enum { SCAN_OFF, SCAN_ASK, SCAN_RUN };
static struct {
	int      stage;
	unsigned id;                      /* moves with each start and stop */
	bool     saved, done, failed;     /* not told to the screen yet */
	wifi_net net[WIFI_MAX_NETS];
	int      n;
} scan;

static unsigned ms_now(void)
{
	struct timespec t;

	clock_gettime(CLOCK_MONOTONIC, &t);
	return (unsigned)(t.tv_sec * 1000u + (unsigned)(t.tv_nsec / 1000000));
}

static struct timespec in_ms(unsigned ms)
{
	struct timespec t;

	clock_gettime(CLOCK_MONOTONIC, &t);
	t.tv_sec += ms / 1000;
	t.tv_nsec += (long)(ms % 1000) * 1000000;
	if (t.tv_nsec >= 1000000000) { t.tv_sec++; t.tv_nsec -= 1000000000; }
	return t;
}

/* ---- the asking: called with mx held, let go of while the program runs ---- */

static void wifi_ask(void)
{
	radio_wifi r;
	unsigned gen = qw.gen;

	qw.want = false;
	qw.busy = true;
	pthread_mutex_unlock(&mx);
	memset(&r, 0, sizeof r);
	r.st = wifi_status(r.ssid, sizeof r.ssid, r.ip, sizeof r.ip);
	pthread_mutex_lock(&mx);
	qw.busy = false;
	if (gen != qw.gen) return;        /* changed meanwhile: asked again */
	r.seq = aw.seq + 1 ? aw.seq + 1 : 1;
	aw = r;
	qw.have = gen;
	qw.at = ms_now();
	pthread_cond_broadcast(&answered);
}

static void bt_ask(void)
{
	radio_bt r;
	unsigned gen = qb.gen;
	bool on = b_on, list = b_list;

	qb.want = false;
	qb.busy = true;
	pthread_mutex_unlock(&mx);
	memset(&r, 0, sizeof r);
	r.st = bt_status();
	r.starting = r.st == BT_STOPPED && on && bt_start_running("/proc");
	if (r.st == BT_READY) {
		if (list) {
			r.n = bt_visible(r.dev, BT_MAX);
		} else if ((r.n = bt_bonded(r.dev, BT_MAX)) > 0) {
			bt_mark_connected_now(r.dev, r.n);
		}
	}
	r.listed = list;
	pthread_mutex_lock(&mx);
	qb.busy = false;
	if (gen != qb.gen) return;
	r.seq = ab.seq + 1 ? ab.seq + 1 : 1;
	ab = r;
	qb.have = gen;
	qb.at = ms_now();
	pthread_cond_broadcast(&answered);
}

/* One step of the scan. wifi_scan_poll does nothing until its second is due */
static void scan_step(void)
{
	static wifi_net got[WIFI_MAX_NETS];   /* one thread at a time runs this */
	unsigned id = scan.id;
	int stage = scan.stage, n = 0, r = 0;

	if (stage == SCAN_ASK) {
		pthread_mutex_unlock(&mx);
		n = wifi_known(got, WIFI_MAX_NETS);
		pthread_mutex_lock(&mx);
		if (id != scan.id) return;
		scan.n = n > 0 ? n : 0;
		memcpy(scan.net, got, sizeof got);
		scan.saved = true;
		pthread_mutex_unlock(&mx);
		r = wifi_scan_start();
		pthread_mutex_lock(&mx);
		if (id != scan.id) return;
		scan.stage = r ? SCAN_RUN : SCAN_OFF;
		scan.failed = !r;
		return;
	}
	pthread_mutex_unlock(&mx);
	r = wifi_scan_poll();
	if (r == 1) n = wifi_scan_take(got, WIFI_MAX_NETS);
	pthread_mutex_lock(&mx);
	if (id != scan.id || r == 0) return;
	scan.stage = SCAN_OFF;
	if (r == 1) {
		scan.n = n > 0 ? n : 0;
		memcpy(scan.net, got, sizeof got);
		scan.saved = false;           /* the newer list only */
		scan.done = true;
	} else {
		scan.failed = true;
	}
}

static void *wifi_worker(void *arg)
{
	(void)arg;
	wifi_quit_flag(&quit);
	pthread_mutex_lock(&mx);
	while (!quit) {
		if (qw.want) { wifi_ask(); continue; }
		if (scan.stage == SCAN_ASK) { scan_step(); continue; }
		if (scan.stage == SCAN_RUN) {
			struct timespec t = in_ms(200);

			scan_step();
			if (!qw.want && scan.stage == SCAN_RUN)
				pthread_cond_timedwait(&wifi_go, &mx, &t);
			continue;
		}
		pthread_cond_wait(&wifi_go, &mx);
	}
	wifi_thread = false;
	pthread_cond_broadcast(&answered);
	pthread_mutex_unlock(&mx);
	return NULL;
}

static void *bt_worker(void *arg)
{
	(void)arg;
	bt_quit_flag(&quit);
	pthread_mutex_lock(&mx);
	while (!quit) {
		if (qb.want) bt_ask();
		else         pthread_cond_wait(&bt_go, &mx);
	}
	bt_thread = false;
	pthread_cond_broadcast(&answered);
	pthread_mutex_unlock(&mx);
	return NULL;
}

void radio_start(void)
{
	pthread_condattr_t ca;
	pthread_t t;

	if (wifi_thread || bt_thread) return;
	/* The clock that never jumps: the Brick's is set over Wi-Fi */
	pthread_condattr_init(&ca);
	pthread_condattr_setclock(&ca, CLOCK_MONOTONIC);
	pthread_cond_init(&wifi_go, &ca);
	pthread_cond_init(&bt_go, &ca);
	pthread_cond_init(&answered, &ca);
	pthread_condattr_destroy(&ca);
	pthread_mutex_lock(&mx);
	if (pthread_create(&t, NULL, wifi_worker, NULL) == 0) { wifi_thread = true; pthread_detach(t); }
	if (pthread_create(&t, NULL, bt_worker, NULL) == 0)   { bt_thread = true;   pthread_detach(t); }
	pthread_mutex_unlock(&mx);
	if (!wifi_thread || !bt_thread)
		fprintf(stderr, "radio: no thread, Wi-Fi and Bluetooth are asked in place\n");
}

void radio_stop(void)
{
	struct timespec t = in_ms(500);

	pthread_mutex_lock(&mx);
	quit = true;
	if (wifi_thread) pthread_cond_signal(&wifi_go);
	if (bt_thread)   pthread_cond_signal(&bt_go);
	while (wifi_thread || bt_thread)
		if (pthread_cond_timedwait(&answered, &mx, &t) == ETIMEDOUT) break;
	pthread_mutex_unlock(&mx);
}

/* ---- the screen's side ---------------------------------------------------- */

static bool due(const question *q, unsigned seq, unsigned age)
{
	return !q->want && !q->busy &&
	       (!seq || q->have != q->gen || ms_now() - q->at >= age);
}

bool radio_wifi_get(radio_wifi *out, unsigned age_ms)
{
	bool known;

	pthread_mutex_lock(&mx);
	if (due(&qw, aw.seq, age_ms)) {
		if (wifi_thread) { qw.want = true; pthread_cond_signal(&wifi_go); }
		else             wifi_ask();
	}
	*out = aw;
	known = aw.seq != 0;
	pthread_mutex_unlock(&mx);
	return known;
}

bool radio_bt_get(radio_bt *out, bool meant_on, bool list, unsigned age_ms)
{
	bool known;

	pthread_mutex_lock(&mx);
	if (due(&qb, ab.seq, age_ms) || (list && !ab.listed && !qb.want && !qb.busy)) {
		b_on = meant_on;
		b_list = list;
		if (bt_thread) { qb.want = true; pthread_cond_signal(&bt_go); }
		else           bt_ask();
	}
	*out = ab;
	known = ab.seq != 0 && (!list || ab.listed);
	pthread_mutex_unlock(&mx);
	return known;
}

void radio_wifi_changed(void)
{
	pthread_mutex_lock(&mx);
	qw.gen++;
	if (wifi_thread) { qw.want = true; pthread_cond_signal(&wifi_go); }
	else             wifi_ask();
	pthread_mutex_unlock(&mx);
}

void radio_bt_changed(bool meant_on, bool list)
{
	pthread_mutex_lock(&mx);
	qb.gen++;
	b_on = meant_on;
	b_list = list;
	if (bt_thread) { qb.want = true; pthread_cond_signal(&bt_go); }
	else           bt_ask();
	pthread_mutex_unlock(&mx);
}

static bool fresh(const question *q, unsigned seq) { return seq && q->have == q->gen; }

bool radio_wifi_fresh(void)
{
	bool f;

	pthread_mutex_lock(&mx);
	f = fresh(&qw, aw.seq);
	pthread_mutex_unlock(&mx);
	return f;
}

bool radio_bt_fresh(void)
{
	bool f;

	pthread_mutex_lock(&mx);
	f = fresh(&qb, ab.seq);
	pthread_mutex_unlock(&mx);
	return f;
}

static bool wait_for(const question *q, const unsigned *seq, bool threaded, unsigned ms)
{
	struct timespec t = in_ms(ms);
	bool f;

	pthread_mutex_lock(&mx);
	while (!(f = fresh(q, *seq)) && threaded)
		if (pthread_cond_timedwait(&answered, &mx, &t) == ETIMEDOUT) { f = fresh(q, *seq); break; }
	pthread_mutex_unlock(&mx);
	return f;
}

bool radio_wifi_wait(unsigned ms) { return wait_for(&qw, &aw.seq, wifi_thread, ms); }
bool radio_bt_wait(unsigned ms)   { return wait_for(&qb, &ab.seq, bt_thread, ms); }

void radio_scan_start(void)
{
	pthread_mutex_lock(&mx);
	scan.id++;
	scan.stage = SCAN_ASK;
	scan.saved = scan.done = scan.failed = false;
	if (wifi_thread) pthread_cond_signal(&wifi_go);
	else             scan_step();
	pthread_mutex_unlock(&mx);
}

void radio_scan_stop(void)
{
	pthread_mutex_lock(&mx);
	scan.id++;
	scan.stage = SCAN_OFF;
	scan.saved = scan.done = scan.failed = false;
	pthread_mutex_unlock(&mx);
}

int radio_scan_poll(wifi_net *out, int *n)
{
	int what = RADIO_SCAN_NONE;

	pthread_mutex_lock(&mx);
	if (!wifi_thread && scan.stage == SCAN_RUN && !scan.saved) scan_step();
	if (scan.saved || scan.done) {
		what = scan.done ? RADIO_SCAN_DONE : RADIO_SCAN_SAVED;
		scan.saved = scan.done = false;
		*n = scan.n;
		memcpy(out, scan.net, sizeof scan.net);
	} else if (scan.failed) {
		what = RADIO_SCAN_FAILED;
		scan.failed = false;
	}
	pthread_mutex_unlock(&mx);
	return what;
}
