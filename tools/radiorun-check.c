/* SPDX-License-Identifier: GPL-3.0-or-later */
/* ChaOS: how wifi.c and bt.c run a program, now that two threads do it at
 * once (src/radio.h): the real files, with stand-ins for wpa_cli and
 * bluetoothctl. Found by the separate review: a program that wrote its answer
 * and ended between two looks at it had the answer thrown away, and a joined
 * network read "off". poll is made to miss like that here, every time. */
#include <poll.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#include "../src/bt.h"
#include "../src/wifi.h"

static _Thread_local int late;   /* ms between "nothing yet" and the next look */

int chk_poll(struct pollfd *p, nfds_t n, int ms)
{
	int r = poll(p, n, ms > 20 ? 20 : ms);

	if (r == 0 && ms > 0 && late) usleep((useconds_t)late * 1000);
	return r;
}

static double now_ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1e3 + t.tv_nsec / 1e6; }
static _Atomic int bad, asked;

static void *wifi_side(void *a)
{
	char s[WIFI_SSID_MAX], ip[64];

	late = 80;
	for (int i = 0; i < 25; i++, asked++)
		if (wifi_status(s, sizeof s, ip, sizeof ip) != WIFI_CONNECTED || strcmp(s, "Home")) bad++;
	return a;
}

static void *bt_side(void *a)
{
	bt_device d[BT_MAX];

	late = 80;
	for (int i = 0; i < 25; i++, asked++)
		if (bt_visible(d, BT_MAX) != 1 || strcmp(d[0].name, "My Headset")) bad++;
	return a;
}

int main(void)
{
	pthread_t a, b;
	_Atomic bool quit = false;
	int fail = 0;
	double t;

	pthread_create(&a, NULL, wifi_side, NULL);
	pthread_create(&b, NULL, bt_side, NULL);
	pthread_join(a, NULL); pthread_join(b, NULL);
	if (bad) { printf("FAIL: %d of %d answers lost\n", bad, asked); fail = 1; }
	/* told to end: at once, and the program with it */
	wifi_quit_flag(&quit);
	quit = true; t = now_ms();
	if (wifi_status(NULL, 0, NULL, 0) != WIFI_OFF || now_ms() - t > 400) { printf("FAIL: ending took %.0f ms\n", now_ms() - t); fail = 1; }
	if (waitpid(-1, NULL, WNOHANG) != -1) { printf("FAIL: a program was left behind\n"); fail = 1; }
	if (!fail) printf("radio: %d answers from programs run on two threads, none lost\n", asked);
	return fail;
}
