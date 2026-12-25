/* SPDX-License-Identifier: GPL-3.0-or-later */
/* ChaOS: RomM - see romm.h */
#define _DEFAULT_SOURCE   /* timegm */
#include "romm.h"
#include "net.h"
#include "rajson.h"
#include "fits.h"

#include <ctype.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#define ROMM_REPLY (1 << 20)   /* a page of games, with their files, fits */
/* ChaOS: the sync plan, which lists every save RomM knows for the device,
 * those with nothing to do too, always in the same order: in 1 MB (some
 * 2,500 entries) it was cut, and the same tail was missed at every sync
 * (STATE.md, 2026-12-09). 16 MB: some 40,000; held only while it's read. */
#define ROMM_PLAN_REPLY (16 << 20)
#define CLIENT "ChaOS"

/* The last refusal's reason, as RomM gave it, for the message on screen */
static char g_reason[160];

static void say(char *why, size_t wn, const char *s) { if (why && wn) snprintf(why, wn, "%s", s); }

/* A reply's status, as a person would read it */
static void http_why(int http, char *why, size_t wn)
{
	if (http == 0) say(why, wn, "Couldn't reach the server");
	else if (http == 401 || http == 403) say(why, wn, "The server said no: sign in again");
	else if (http == 404) say(why, wn, "The server doesn't have that");
	else {
		char m[220];

		if (g_reason[0]) snprintf(m, sizeof m, "RomM refused it (%d): %s", http, g_reason);
		else snprintf(m, sizeof m, "The server answered %d", http);
		say(why, wn, m);
	}
}

/* ---- the connection, on the card ------------------------------------------ */

static bool read_line(const char *path, char *out, size_t n)
{
	FILE *f = fopen(path, "r");

	out[0] = '\0';
	if (!f) return false;
	if (!fgets(out, (int)n, f)) out[0] = '\0';
	fclose(f);
	out[strcspn(out, "\r\n")] = '\0';
	return out[0] != '\0';
}

static bool write_line(const char *path, const char *s, int mode)
{
	char tmp[600];
	int fd;
	size_t l = strlen(s);
	bool ok;

	snprintf(tmp, sizeof tmp, "%s.new", path);
	fd = open(tmp, O_WRONLY | O_CREAT | O_TRUNC, mode);
	if (fd < 0) return false;
	ok = write(fd, s, l) == (ssize_t)l && write(fd, "\n", 1) == 1;
	close(fd);
	return ok && rename(tmp, path) == 0;
}

bool romm_load(romm_conn *c, const char *dir)
{
	char p[512];

	memset(c, 0, sizeof *c);
	snprintf(p, sizeof p, "%s/server", dir);  read_line(p, c->url, sizeof c->url);
	snprintf(p, sizeof p, "%s/token", dir);   read_line(p, c->token, sizeof c->token);
	snprintf(p, sizeof p, "%s/device", dir);  read_line(p, c->device_id, sizeof c->device_id);
	snprintf(p, sizeof p, "%s/user", dir);    read_line(p, c->user, sizeof c->user);
	snprintf(p, sizeof p, "%s/identifier", dir); read_line(p, c->ident, sizeof c->ident);
	return c->url[0] && c->token[0];
}

bool romm_save(const romm_conn *c, const char *dir)
{
	char p[512];
	bool ok = true;

	mkdir(dir, 0700);
	snprintf(p, sizeof p, "%s/server", dir); ok &= write_line(p, c->url, 0644);
	snprintf(p, sizeof p, "%s/token", dir);
	if (c->token[0]) ok &= write_line(p, c->token, 0600); else unlink(p);
	snprintf(p, sizeof p, "%s/device", dir);
	if (c->device_id[0]) ok &= write_line(p, c->device_id, 0644); else unlink(p);
	snprintf(p, sizeof p, "%s/user", dir);
	if (c->user[0]) ok &= write_line(p, c->user, 0644); else unlink(p);
	if (c->ident[0]) {
		snprintf(p, sizeof p, "%s/identifier", dir);
		ok &= write_line(p, c->ident, 0644);
	}
	return ok;
}

void romm_forget(romm_conn *c, const char *dir)
{
	c->token[0] = c->device_id[0] = c->user[0] = '\0';
	romm_save(c, dir);
}

bool romm_same_server(const char *a, const char *b)
{
	const char *x = strstr(a, "://"), *y = strstr(b, "://");
	size_t hx, hy;

	if (!x || !y) return !strcmp(a, b);
	x += 3; y += 3;
	hx = strcspn(x, "/"); hy = strcspn(y, "/");
	return hx == hy && !strncasecmp(x, y, hx) && !strcmp(x + hx, y + hy);
}

bool romm_set_url(romm_conn *c, const char *typed)
{
	char u[ROMM_STR];
	const char *p = typed;
	size_t l;

	while (*p == ' ') p++;
	if (!*p) return false;
	if (strncasecmp(p, "http://", 7) && strncasecmp(p, "https://", 8))
		snprintf(u, sizeof u, "http://%s", p);
	else
		snprintf(u, sizeof u, "%s", p);
	l = strlen(u);
	while (l > 0 && (u[l - 1] == '/' || u[l - 1] == ' ')) u[--l] = '\0';
	/* RomM's API is at <server>/api: an address typed with it on the end
	 * would ask for /api/api/... and be told 404 */
	if (l > 4 && !strcasecmp(u + l - 4, "/api") && strstr(u, "://") + 3 < u + l - 4) {
		u[l -= 4] = '\0';
		while (l > 0 && u[l - 1] == '/') u[--l] = '\0';
	}
	if (strchr(u, ' ') || strlen(u) < 10) return false;
	/* another server: none of this one's sign-in is any good there. Nor
	 * the same one from https:// down to http://, where its token would go
	 * unencrypted (the review, 2026-12-11); up to https:// it stays. */
	if (!romm_same_server(c->url, u) || (!strncasecmp(c->url, "https://", 8) && !strncasecmp(u, "http://", 7))) {
		c->token[0] = c->device_id[0] = c->user[0] = '\0';
	}
	snprintf(c->url, sizeof c->url, "%s", u);
	return true;
}

static char *reply_buf(void);

bool romm_answers(const char *url)
{
	char u[1024], *body;
	net_req r;
	int http = 0;
	long n;
	bool ok;

	if (!url[0] || snprintf(u, sizeof u, "%s/api/heartbeat", url) >= (int)sizeof u) return false;
	if (!(body = reply_buf())) return false;
	memset(&r, 0, sizeof r);
	r.url = u;
	r.timeout_s = 6;
	/* a redirect isn't RomM there: http:// sent on to https:// is where a
	 * sign-in's POST arrives a GET */
	r.no_follow = true;
	n = net_request(&r, body, ROMM_REPLY - 1, &http);
	if (n > 0) body[n] = '\0';
	/* RomM's own heartbeat, which every version's has: not another server's
	 * page or 404 on the same host */
	ok = n > 0 && http >= 200 && http < 300 && strstr(body, "\"SYSTEM\"");
	free(body);
	return ok;
}

/* ---- requests ------------------------------------------------------------- */

static char *reply_buf(void) { return malloc(ROMM_REPLY); }

/* An HTTP date ("Wed, 25 Nov 2026 23:05:09 GMT") as seconds, or -1 */
time_t romm_http_date(const char *s)
{
	static const char mon[] = "JanFebMarAprMayJunJulAugSepOctNovDec";
	char m[4] = "";
	int d, y, hh, mm, ss;
	const char *p;
	struct tm tm;

	if (!s || !(p = strchr(s, ','))) return -1;
	if (sscanf(p + 1, " %d %3s %d %d:%d:%d", &d, m, &y, &hh, &mm, &ss) != 6) return -1;
	if (strlen(m) != 3 || !(p = strstr(mon, m)) || (p - mon) % 3) return -1;
	memset(&tm, 0, sizeof tm);
	tm.tm_mday = d; tm.tm_mon = (int)(p - mon) / 3; tm.tm_year = y - 1900;
	tm.tm_hour = hh; tm.tm_min = mm; tm.tm_sec = ss;
	return timegm(&tm);
}

int romm_clock_skew(const romm_conn *c, long *skew)
{
	char url[1024], hp[] = "/tmp/chaos-romm-hdr-XXXXXX", line[256], body[512];
	net_req r;
	int http = 0, fd, found = -1;
	time_t before = time(NULL), after;
	FILE *f;

	if ((fd = mkstemp(hp)) < 0) return -1;
	close(fd);
	memset(&r, 0, sizeof r);
	snprintf(url, sizeof url, "%s/api/heartbeat", c->url);
	r.url = url;
	r.timeout_s = 15;
	r.headers_to = hp;
	net_request(&r, body, sizeof body, &http);
	after = time(NULL);
	if (http && (f = fopen(hp, "r"))) {
		while (fgets(line, sizeof line, f))
			if (!strncasecmp(line, "Date:", 5)) {
				time_t t = romm_http_date(line + 5);

				/* ours is the middle of the request, as theirs was */
				if (t > 0) { *skew = (long)(before + (after - before) / 2 - t); found = 0; }
			}
		fclose(f);
	}
	unlink(hp);
	return found;
}

static long call(const romm_conn *c, const char *method, const char *path, const char *json,
                 char *out, size_t outn, int *http, int timeout)
{
	char url[1024];
	net_req r;
	long n;

	memset(&r, 0, sizeof r);
	snprintf(url, sizeof url, "%s%s", c->url, path);
	r.method = method;
	r.url = url;
	r.bearer = c->token[0] ? c->token : NULL;
	r.json = json;
	r.timeout_s = timeout;
	n = net_request(&r, out, outn, http);
	g_reason[0] = '\0';
	/* A refusal goes in the log, so a report of one can be read there: the
	 * request's path without its query, its status, and for a refusal
	 * RomM's own reason. Never the server's address, the token or what was
	 * sent, which can carry a username; a 422's reason names a field and
	 * says what is wrong with it, never its value (2026-11-23: a 422 reached
	 * a user's screen and no log). */
	if (n < 0 || *http < 200 || *http >= 300) {
		size_t pl = strcspn(path, "?"), i;

		/* nor this Brick's device id, which /api/devices/<id> carries */
		if (!strncmp(path, "/api/devices/", 13)) { path = "/api/devices/(this Brick)"; pl = strlen(path); }

		if (n > 0 && *http >= 400 && *http < 500 && outn) {
			jsv d;

			if ((size_t)n >= outn) n = (long)outn - 1;
			if (js_member(js_root(out, (size_t)n), "detail", &d) &&
			    !js_str(d, g_reason, sizeof g_reason)) {
				/* FastAPI's validation answer is a list; its first entry's
				 * field (the last of its "loc") and "msg" say enough */
				jsv it = {0}, e, loc, msg, lit = {0}, part;
				char m[120] = "", f[64] = "";

				if (js_next(d, &it, &e)) {
					if (js_member(e, "msg", &msg)) js_str(msg, m, sizeof m);
					if (js_member(e, "loc", &loc))
						while (js_next(loc, &lit, &part)) js_str(part, f, sizeof f);
				}
				cut_ok(snprintf(g_reason, sizeof g_reason, "%s%s%s", f, f[0] && m[0] ? ": " : "", m));
			}
			for (i = 0; g_reason[i]; i++)
				if ((unsigned char)g_reason[i] < 0x20) g_reason[i] = ' ';
		}
		/* pairing's polls answer "not yet" every few seconds by design */
		if (!strcmp(g_reason, "authorization_pending") || !strcmp(g_reason, "slow_down"))
			;
		else if (*http)
			fprintf(stderr, "romm: %s %.*s answered %d%s%s\n", method ? method : "GET",
			        (int)pl, path, *http, g_reason[0] ? ": " : "", g_reason);
		else
			fprintf(stderr, "romm: %s %.*s: no answer\n", method ? method : "GET", (int)pl, path);
	}
	return n;
}

/* A string as JSON wants it, quotes and all */
static void jesc(char *out, size_t n, const char *s)
{
	size_t o = 0;

	if (n < 3) { if (n) out[0] = '\0'; return; }
	out[o++] = '"';
	for (; *s && o + 7 < n; s++) {
		unsigned char ch = (unsigned char)*s;

		if (ch == '"' || ch == '\\') { out[o++] = '\\'; out[o++] = (char)ch; }
		else if (ch < 0x20) o += (size_t)snprintf(out + o, n - o, "\\u%04x", ch);
		else out[o++] = (char)ch;
	}
	out[o++] = '"';
	out[o] = '\0';
}

static void jstr(jsv v, const char *k, char *out, size_t n)
{
	jsv x;

	out[0] = '\0';
	if (js_member(v, k, &x)) js_str(x, out, n);
}

static long jint(jsv v, const char *k)
{
	jsv x;

	return js_member(v, k, &x) ? js_int(x) : 0;
}

/* ---- signing in ----------------------------------------------------------- */

/* "chaos-" and 32 random hex digits; from the clock and pid if /dev/urandom
 * can't be read, which on a Brick it always can */
void romm_new_ident(char *out, size_t n)
{
	unsigned char b[16];
	FILE *f = fopen("/dev/urandom", "rb");
	size_t got = f ? fread(b, 1, sizeof b, f) : 0, i, o;

	if (f) fclose(f);
	if (got != sizeof b) {
		unsigned long x = (unsigned long)time(NULL) ^ ((unsigned long)getpid() << 16);

		for (i = 0; i < sizeof b; i++) {
			x = x * 6364136223846793005UL + 1442695040888963407UL;
			b[i] = (unsigned char)(x >> 56);
		}
	}
	o = (size_t)snprintf(out, n, "chaos-");
	for (i = 0; i < sizeof b && o + 2 < n; i++) o += (size_t)snprintf(out + o, n - o, "%02x", b[i]);
}

int romm_pair_begin(romm_conn *c, const char *device_name, romm_pair *p, char *why, size_t wn)
{
	static const char *const scopes =
		"[\"me.read\",\"platforms.read\",\"roms.read\",\"firmware.read\",\"assets.read\","
		"\"assets.write\",\"devices.read\",\"devices.write\"]";
	char body[1024], name[200], *buf = reply_buf(), path[ROMM_STR];
	int http = 0;
	long n;
	jsv root;

	memset(p, 0, sizeof *p);
	if (!buf) return -1;
	jesc(name, sizeof name, device_name);
	/* RomM requires client_device_identifier (RomM 5.4.1 and 5.5's beta both
	 * answer 422 without it) and finds this Brick's device record by it when
	 * it pairs again. A Brick already paired keeps sending the id it always
	 * has, RomM's own id for it; a new one names itself with a random id,
	 * kept on the card, which says nothing about the Brick or its owner. */
	if (!c->ident[0]) {
		if (c->device_id[0]) snprintf(c->ident, sizeof c->ident, "%s", c->device_id);
		else romm_new_ident(c->ident, sizeof c->ident);
	}
	{
		char id[120], ver[64];

		jesc(id, sizeof id, c->ident);
		jesc(ver, sizeof ver, CHAOS_VERSION);
		snprintf(body, sizeof body,
		         "{\"client_device_identifier\":%s,\"name\":%s,\"client\":\"" CLIENT "\","
		         "\"client_version\":%s,\"platform\":\"TrimUI Brick\",\"requested_scopes\":%s}",
		         id, name, ver, scopes);
	}
	n = call(c, "POST", "/api/auth/device/init", body, buf, ROMM_REPLY, &http, 20);
	if (http == 404 || http == 405) { free(buf); return 0; }
	if (n < 0 || http < 200 || http >= 300) { http_why(http, why, wn); free(buf); return -1; }
	root = js_root(buf, (size_t)n);
	jstr(root, "device_code", p->device_code, sizeof p->device_code);
	jstr(root, "user_code", p->user_code, sizeof p->user_code);
	jstr(root, "verification_path_complete", path, sizeof path);
	if (!path[0]) jstr(root, "verification_path", path, sizeof path);
	/* A page cut short is some other page: the server's own then, where the
	 * code can still be typed. */
	if (!fits(snprintf(p->verify, sizeof p->verify, "%s%s", path[0] == '/' ? c->url : "", path),
	          sizeof p->verify))
		snprintf(p->verify, sizeof p->verify, "%s", c->url);
	p->interval = (int)jint(root, "interval");
	p->expires = (int)jint(root, "expires_in");
	if (p->interval <= 0) p->interval = 5;
	if (p->expires <= 0) p->expires = 600;
	free(buf);
	if (!p->device_code[0] || !p->user_code[0]) {
		say(why, wn, "The server's pairing answer made no sense");
		return -1;
	}
	return 1;
}

int romm_pair_poll(romm_conn *c, const romm_pair *p, char *why, size_t wn)
{
	char body[400], code[240], *buf = reply_buf(), detail[64];
	int http = 0;
	long n;
	jsv root;

	if (!buf) return ROMM_PAIR_ERROR;
	jesc(code, sizeof code, p->device_code);
	snprintf(body, sizeof body, "{\"device_code\":%s}", code);
	n = call(c, "POST", "/api/auth/device/token", body, buf, ROMM_REPLY, &http, 20);
	if (n < 0 || http == 0) { free(buf); say(why, wn, "Couldn't reach the server"); return ROMM_PAIR_ERROR; }
	root = js_root(buf, (size_t)n);
	if (http >= 200 && http < 300) {
		jstr(root, "access_token", c->token, sizeof c->token);
		jstr(root, "device_id", c->device_id, sizeof c->device_id);
		free(buf);
		if (!c->token[0]) { say(why, wn, "The server sent no token"); return ROMM_PAIR_ERROR; }
		return ROMM_PAIR_OK;
	}
	jstr(root, "detail", detail, sizeof detail);
	free(buf);
	if (!strcmp(detail, "authorization_pending")) return ROMM_PAIR_WAIT;
	if (!strcmp(detail, "slow_down")) return ROMM_PAIR_SLOW;
	if (!strcmp(detail, "access_denied")) { say(why, wn, "Pairing was turned down"); return ROMM_PAIR_DENIED; }
	if (!strcmp(detail, "expired_token")) { say(why, wn, "The code ran out: start again"); return ROMM_PAIR_EXPIRED; }
	http_why(http, why, wn);
	return ROMM_PAIR_ERROR;
}

bool romm_exchange(romm_conn *c, const char *code, char *why, size_t wn)
{
	char body[200], q[120], *buf = reply_buf();
	int http = 0;
	long n;
	romm_conn anon = *c;

	if (!buf) return false;
	anon.token[0] = '\0';
	jesc(q, sizeof q, code);
	snprintf(body, sizeof body, "{\"code\":%s}", q);
	n = call(&anon, "POST", "/api/client-tokens/exchange", body, buf, ROMM_REPLY, &http, 20);
	if (n < 0 || http < 200 || http >= 300) {
		if (http == 400 || http == 404) say(why, wn, "That code isn't right, or ran out");
		else http_why(http, why, wn);
		free(buf);
		return false;
	}
	jstr(js_root(buf, (size_t)n), "raw_token", c->token, sizeof c->token);
	free(buf);
	if (!c->token[0]) { say(why, wn, "The server sent no token"); return false; }
	return true;
}

bool romm_whoami(romm_conn *c, char *why, size_t wn)
{
	char *buf = reply_buf();
	int http = 0;
	long n;

	if (!buf) return false;
	n = call(c, NULL, "/api/users/me", NULL, buf, ROMM_REPLY, &http, 20);
	if (n < 0 || http < 200 || http >= 300) { http_why(http, why, wn); free(buf); return false; }
	jstr(js_root(buf, (size_t)n), "username", c->user, sizeof c->user);
	free(buf);
	return true;
}

bool romm_register(romm_conn *c, const char *device_name, char *why, size_t wn)
{
	char body[600], name[200], *buf;
	int http = 0;
	long n;
	jsv root;

	if (c->device_id[0]) return true;
	if (!(buf = reply_buf())) return false;
	jesc(name, sizeof name, device_name);
	snprintf(body, sizeof body,
	         "{\"name\":%s,\"platform\":\"TrimUI Brick\",\"client\":\"" CLIENT "\","
	         "\"sync_mode\":\"api\"}", name);
	n = call(c, "POST", "/api/devices", body, buf, ROMM_REPLY, &http, 20);
	if (n < 0 || http < 200 || http >= 300) { http_why(http, why, wn); free(buf); return false; }
	root = js_root(buf, (size_t)n);
	jstr(root, "device_id", c->device_id, sizeof c->device_id);
	if (!c->device_id[0]) jstr(root, "id", c->device_id, sizeof c->device_id);
	free(buf);
	if (!c->device_id[0]) { say(why, wn, "The server gave this Brick no id"); return false; }
	return true;
}

static void seg(char *out, size_t n, const char *s);

bool romm_set_api_mode(const romm_conn *c)
{
	char path[300], dev[200], *buf;
	int http = 0;
	long n;

	if (!c->device_id[0] || !(buf = reply_buf())) return false;
	seg(dev, sizeof dev, c->device_id);
	snprintf(path, sizeof path, "/api/devices/%s", dev);
	n = call(c, "PUT", path, "{\"sync_mode\":\"api\"}", buf, ROMM_REPLY, &http, 20);
	free(buf);
	return n >= 0 && http >= 200 && http < 300;
}

/* ---- the library ---------------------------------------------------------- */

/* RomM's platform slugs (IGDB's) and fs_slugs (its folder names), each to
 * the ChaOS system it is: from RomM's own list as Grout maps it */
static const struct { const char *slug, *tag; } g_map[] = {
	{ "nes", "NES" }, { "famicom", "NES" }, { "fds", "NES" },
	{ "sms", "SMS" }, { "master-system", "SMS" },
	{ "gb", "GB" }, { "gbc", "GBC" }, { "gba", "GBA" },
	{ "genesis", "MD" }, { "genesis-slash-megadrive", "MD" }, { "megadrive", "MD" },
	{ "tg16", "PCE" }, { "turbografx-16-slash-pc-engine", "PCE" }, { "pce", "PCE" },
	{ "pc-engine", "PCE" }, { "turbografx-cd", "PCE" }, { "pcecd", "PCE" },
	{ "turbografx-16-slash-pc-engine-cd", "PCE" }, { "supergrafx", "PCE" },
	{ "gamegear", "GG" }, { "gg", "GG" },
	{ "snes", "SFC" }, { "sfam", "SFC" }, { "super-famicom", "SFC" },
	{ "neo-geo-pocket", "NGP" }, { "ngp", "NGP" },
	{ "neo-geo-pocket-color", "NGPC" }, { "ngpc", "NGPC" },
	{ "ps", "PS" }, { "psx", "PS" }, { "playstation", "PS" },
	{ "dc", "DC" }, { "dreamcast", "DC" },
};

const char *romm_tag_for(const char *slug, const char *fs_slug)
{
	size_t i;

	for (i = 0; i < sizeof g_map / sizeof g_map[0]; i++)
		if ((slug && !strcasecmp(slug, g_map[i].slug)) || (fs_slug && !strcasecmp(fs_slug, g_map[i].slug)))
			return g_map[i].tag;
	return NULL;
}

int romm_platforms(const romm_conn *c, romm_platform *out, int max, char *why, size_t wn)
{
	char *buf = reply_buf();
	int http = 0, k = 0;
	long n;
	jsv root, it = { 0 }, e;

	if (!buf) return -1;
	n = call(c, NULL, "/api/platforms", NULL, buf, ROMM_REPLY, &http, 30);
	if (n < 0 || http < 200 || http >= 300) { http_why(http, why, wn); free(buf); return -1; }
	root = js_root(buf, (size_t)n);
	while (js_next(root, &it, &e)) {
		romm_platform one, *p = &one;
		char custom[96];
		int j;

		memset(p, 0, sizeof *p);
		p->id = (int)jint(e, "id");
		jstr(e, "slug", p->slug, sizeof p->slug);
		jstr(e, "fs_slug", p->fs_slug, sizeof p->fs_slug);
		jstr(e, "name", p->name, sizeof p->name);
		jstr(e, "custom_name", custom, sizeof custom);
		if (custom[0]) snprintf(p->name, sizeof p->name, "%s", custom);
		p->roms = (int)jint(e, "rom_count");
		p->firmware = (int)jint(e, "firmware_count");
		p->tag = romm_tag_for(p->slug, p->fs_slug);
		if (!p->id) continue;
		if (k < max) { out[k++] = one; continue; }
		/* full: one of ChaOS's consoles takes the place of the last that
		 * isn't. RomM knows over 400, by name, and a big collection's
		 * first 64 had none of ChaOS's: no games at all (RomM 5.5.2 with
		 * 108, until 2.9.3-test) */
		if (!p->tag) continue;
		for (j = max - 1; j >= 0 && out[j].tag; j--) { }
		if (j < 0) break;
		memmove(&out[j], &out[j + 1], (size_t)(max - 1 - j) * sizeof *out);
		out[max - 1] = one;
	}
	free(buf);
	return k;
}

/* RomM's file categories that aren't the game itself */
static bool file_extra(jsv f)
{
	static const char *const extra[] = { "manual", "walkthrough", "soundtrack", "screenshot",
	                                     "cheat", "patch", "update", "dlc", NULL };
	char cat[32];
	int i;

	jstr(f, "category", cat, sizeof cat);
	for (i = 0; extra[i]; i++) if (!strcasecmp(cat, extra[i])) return true;
	return false;
}

static void parse_rom(jsv e, romm_rom *r)
{
	jsv files, x, it = { 0 }, f;

	memset(r, 0, sizeof *r);
	r->id = (int)jint(e, "id");
	r->platform_id = (int)jint(e, "platform_id");
	jstr(e, "name", r->name, sizeof r->name);
	jstr(e, "fs_name", r->fs_name, sizeof r->fs_name);
	if (!r->name[0]) jstr(e, "fs_name_no_ext", r->name, sizeof r->name);
	if (!r->name[0]) cut_ok(snprintf(r->name, sizeof r->name, "%s", r->fs_name));   /* shown only */
	r->size = jint(e, "fs_size_bytes");
	r->multi = js_member(e, "has_multiple_files", &x) && js_is_true(x);
	jstr(e, "path_cover_small", r->cover, sizeof r->cover);
	if (!r->cover[0]) jstr(e, "url_cover", r->cover, sizeof r->cover);
	if (js_member(e, "files", &files)) {
		bool chosen = false;

		/* the first playable one: RomM can list a manual ahead of the game;
		 * and how many there are, for the file picker */
		while (js_next(files, &it, &f)) {
			bool skip = file_extra(f);

			if (!skip) r->nplay++;
			if (r->multi || chosen || (skip && r->file_id)) continue;
			r->file_id = (int)jint(f, "id");
			jstr(f, "file_name", r->file_name, sizeof r->file_name);
			chosen = !skip;
		}
		if (r->multi) { r->file_id = 0; r->file_name[0] = '\0'; }
	}
	if (!r->file_name[0]) snprintf(r->file_name, sizeof r->file_name, "%s", r->fs_name);
}

/* A name RomM gives that ChaOS writes to the card as it is (a game's file or
 * folder, a BIOS): one plain name that stays in its folder. A server could
 * send "../../.tortos/x" or "/etc/..."; written as given, that is a file
 * anywhere on the card. A leading dot would also hide it from the shelf. */
bool romm_name_ok(const char *s)
{
	if (!s || !s[0] || s[0] == '.') return false;
	for (; *s; s++)
		if (*s == '/' || *s == '\\' || (unsigned char)*s < 0x20) return false;
	return true;
}

int romm_rom_files(const romm_conn *c, int rom_id, romm_file *out, int max, char *why, size_t wn)
{
	char path[64], *buf = reply_buf();
	int http = 0, k = 0;
	long n;
	jsv root, files, it = { 0 }, f;

	if (!buf) { snprintf(why, wn, "Not enough memory"); return -1; }
	snprintf(path, sizeof path, "/api/roms/%d", rom_id);
	n = call(c, NULL, path, NULL, buf, ROMM_REPLY, &http, 30);
	if (n < 0 || http < 200 || http >= 300) { http_why(http, why, wn); free(buf); return -1; }
	if (n >= ROMM_REPLY - 1) { snprintf(why, wn, "RomM's answer was too long to read"); free(buf); return -1; }
	root = js_root(buf, (size_t)n);
	if (js_member(root, "files", &files))
		while (js_next(files, &it, &f) && k < max) {
			romm_file *o = &out[k];

			if (file_extra(f)) continue;
			memset(o, 0, sizeof *o);
			o->id = (int)jint(f, "id");
			jstr(f, "file_name", o->name, sizeof o->name);
			o->size = jint(f, "file_size_bytes");
			/* a name that could leave the shelf folder isn't offered */
			if (o->id && romm_name_ok(o->name))
				k++;
		}
	free(buf);
	return k;
}

bool romm_rom_get(const romm_conn *c, int rom_id, romm_rom *out, char *slug, size_t sn,
                  char *fs_slug, size_t fn, int *http, char *why, size_t wn)
{
	char path[64], *buf = malloc(ROMM_PLAN_REPLY);
	long n;
	jsv root;

	*http = 0;
	if (!buf) { say(why, wn, "Not enough memory"); return false; }
	snprintf(path, sizeof path, "/api/roms/%d", rom_id);
	n = call(c, NULL, path, NULL, buf, ROMM_PLAN_REPLY, http, 30);
	if (n < 0 || *http < 200 || *http >= 300) { http_why(*http, why, wn); free(buf); return false; }
	root = js_root(buf, (size_t)n);
	parse_rom(root, out);
	if (slug) jstr(root, "platform_slug", slug, sn);
	if (fs_slug) jstr(root, "platform_fs_slug", fs_slug, fn);
	free(buf);
	if (out->id != rom_id) { say(why, wn, "RomM's answer made no sense"); return false; }
	return true;
}

int romm_roms(const romm_conn *c, int platform_id, int offset, int limit, romm_rom *out,
              int max, int *total, char *why, size_t wn)
{
	char path[200], *buf = reply_buf();
	int http = 0, k = 0;
	long n;
	jsv root, items, it = { 0 }, e;

	*total = 0;
	if (!buf) return -1;
	snprintf(path, sizeof path,
	         "/api/roms?platform_ids=%d&platform_id=%d&offset=%d&limit=%d&order_by=name&order_dir=asc&with_files=true",
	         platform_id, platform_id, offset, limit);
	n = call(c, NULL, path, NULL, buf, ROMM_REPLY, &http, 60);
	if (n < 0 || http < 200 || http >= 300) { http_why(http, why, wn); free(buf); return -1; }
	/* A page that filled the buffer was cut off, and with it the "total"
	 * after the list: 42 of a PlayStation library's 282 games, each listing
	 * every disc's file, filled it, and the list ended there with nothing
	 * said (2026-11-25). Said, so the caller asks for a smaller page. */
	if (n >= ROMM_REPLY - 1) {
		snprintf(why, wn, "RomM's list was too long to read");
		free(buf);
		return ROMM_PAGE_TOO_BIG;
	}
	root = js_root(buf, (size_t)n);
	/* a page ({items, total}), or before RomM 3.5, the list itself, whole */
	if (js_member(root, "items", &items)) {
		jsv t;

		*total = js_member(root, "total", &t) ? (int)jint(root, "total") : -1;
	} else {
		items = root;
		*total = -2;
	}
	while (js_next(items, &it, &e) && k < max) {
		parse_rom(e, &out[k]);
		if (out[k].id) k++;
	}
	if (*total == -2) *total = offset + k;
	free(buf);
	return k;
}

int romm_roms_all(const romm_conn *c, int platform_id, int expect, romm_rom **out, int *n,
                  bool (*progress)(void *ctx, int have, int total), void *ctx,
                  char *why, size_t wn)
{
	int limit = 100, total = 0, cap = 0, got;
	/* far past any library, so a server that never says it has finished
	 * can't keep this asking */
	int ceiling = (expect > 0 ? expect : 0) + 20000;

	*out = NULL;
	*n = 0;
	for (;;) {
		if (*n + limit > cap) {
			romm_rom *more;

			cap = cap ? cap * 2 : 256;
			while (cap < *n + limit) cap *= 2;
			more = realloc(*out, (size_t)cap * sizeof **out);
			if (!more) { snprintf(why, wn, "Not enough memory for the list"); return -1; }
			*out = more;
		}
		if (progress && !progress(ctx, *n, total > 0 ? total : expect)) return ROMM_LIST_PARTIAL;
		got = romm_roms(c, platform_id, *n, limit, *out + *n, limit, &total, why, wn);
		if (got == ROMM_PAGE_TOO_BIG && limit > 5) { limit /= 2; continue; }
		/* a page that fails after others came: keep what came, and say so */
		if (got < 0) {
			if (!*n) return -1;
			snprintf(why, wn, "RomM stopped after %d of %d games", *n, total > 0 ? total : expect);
			return ROMM_LIST_PARTIAL;
		}
		*n += got;
		if (got == 0) break;                        /* the server's end */
		if (total > 0 && *n >= total) break;        /* all it said it had */
		if (total < 0 && got < limit) break;        /* no total: a short page ends it */
		if (*n >= ceiling) break;
	}
	/* fewer than the server said: it stopped answering part-way */
	if (total > 0 && *n < total) {
		snprintf(why, wn, "RomM sent %d of its %d games", *n, total);
		return ROMM_LIST_PARTIAL;
	}
	return 0;
}

int romm_firmware_list(const romm_conn *c, int platform_id, romm_firmware *out, int max,
                  char *why, size_t wn)
{
	char path[100], *buf = reply_buf();
	int http = 0, k = 0;
	long n;
	jsv root, it = { 0 }, e;

	if (!buf) return -1;
	snprintf(path, sizeof path, "/api/firmware?platform_id=%d", platform_id);
	n = call(c, NULL, path, NULL, buf, ROMM_REPLY, &http, 30);
	if (n < 0 || http < 200 || http >= 300) { http_why(http, why, wn); free(buf); return -1; }
	root = js_root(buf, (size_t)n);
	while (js_next(root, &it, &e) && k < max) {
		romm_firmware *f = &out[k];

		memset(f, 0, sizeof *f);
		f->id = (int)jint(e, "id");
		jstr(e, "file_name", f->file_name, sizeof f->file_name);
		jstr(e, "md5_hash", f->md5, sizeof f->md5);
		f->size = jint(e, "file_size_bytes");
		/* a name with a path in it goes nowhere near Bios/ */
		if (f->id && f->file_name[0] && !strchr(f->file_name, '/') && strcmp(f->file_name, "..")) k++;
	}
	free(buf);
	return k;
}

/* Percent-encoded, as a path segment */
static void seg(char *out, size_t n, const char *s)
{
	size_t o = 0;

	for (; *s && o + 4 < n; s++) {
		unsigned char ch = (unsigned char)*s;

		if (isalnum(ch) || strchr("-._~", ch)) out[o++] = (char)ch;
		else o += (size_t)snprintf(out + o, n - o, "%%%02X", ch);
	}
	out[o] = '\0';
}

void romm_rom_url(const romm_conn *c, const romm_rom *r, char *out, size_t n)
{
	char name[ROMM_STR * 3];

	if (r->multi) {
		seg(name, sizeof name, r->fs_name);
		snprintf(out, n, "%s/api/roms/%d/content/%s", c->url, r->id, name);
	} else {
		seg(name, sizeof name, r->file_name);
		snprintf(out, n, "%s/api/roms/%d/content/%s%s%d", c->url, r->id, name,
		         r->file_id ? "?file_ids=" : "", r->file_id);
		if (!r->file_id) out[strlen(out) - 1] = '\0';   /* no id after all */
	}
}

/* An address as a server gives it, for curl: what an address can't have in it
 * as it is (a space, a letter beyond ASCII) escaped, and what is escaped
 * already left. RomM ends every cover's with when the game last changed,
 * "?ts=2026-12-24 07:29:19", a space in it, which a browser escapes by itself
 * and curl refuses whole ("URL rejected"): no cover ever came from a real
 * RomM until 2.9.3-test, and no game got its box art from one. */
static void url_escaped(const char *in, char *out, size_t n)
{
	size_t k = 0;

	for (; *in; in++) {
		unsigned char ch = (unsigned char)*in;
		bool bad = ch <= ' ' || ch >= 127 || strchr("\"<>\\^`{|}", ch) != NULL;

		if (k + (bad ? 3 : 1) >= n) { k = 0; break; }   /* never a part of one */
		if (bad) k += (size_t)snprintf(out + k, n - k, "%%%02X", ch);
		else out[k++] = (char)ch;
	}
	out[k] = '\0';
}

void romm_cover_url(const romm_conn *c, const romm_rom *r, char *out, size_t n)
{
	char u[ROMM_STR * 2 + 8];

	if (!r->cover[0]) { out[0] = '\0'; return; }
	if (!strncmp(r->cover, "http://", 7) || !strncmp(r->cover, "https://", 8))
		snprintf(u, sizeof u, "%s", r->cover);
	else if (!strncmp(r->cover, "//", 2))
		snprintf(u, sizeof u, "https:%s", r->cover);
	else
		snprintf(u, sizeof u, "%s%s%s", c->url, r->cover[0] == '/' ? "" : "/", r->cover);
	url_escaped(u, out, n);
}

void romm_firmware_url(const romm_conn *c, const romm_firmware *f, char *out, size_t n)
{
	char name[600];

	seg(name, sizeof name, f->file_name);
	snprintf(out, n, "%s/api/firmware/%d/content/%s", c->url, f->id, name);
}

/* ---- games.tsv ------------------------------------------------------------ */

/* A name as matching sees it: no extension (a short one, without spaces),
 * lower case, letters and digits only. "Zelda (USA).gb" and "zelda_usa.GB"
 * agree; "Zelda (Europe)" doesn't, as its saves may not be the same game's. */
static void match_key(const char *name, char *out, size_t n)
{
	const char *dot = strrchr(name, '.'), *end = name + strlen(name);
	size_t k = 0;

	if (dot && dot != name && end - dot <= 6 && !strchr(dot, ' ')) end = dot;
	for (; name < end && k + 1 < n; name++)
		if (isalnum((unsigned char)*name)) out[k++] = (char)tolower((unsigned char)*name);
	out[k] = '\0';
}

int romm_match_file(const romm_rom *g, int n, const char *file)
{
	char want[ROMM_STR], key[ROMM_STR];
	int i, hit = -1;

	/* exactly the name RomM has: what a download would have written */
	for (i = 0; i < n; i++)
		if (!strcmp(file, g[i].multi ? g[i].fs_name : g[i].file_name)) return i;
	for (i = 0; i < n; i++)
		if (!strcmp(file, g[i].fs_name) || !strcmp(file, g[i].file_name)) return i;
	/* then loosely, only when one game answers */
	match_key(file, want, sizeof want);
	if (!want[0]) return -1;
	for (i = 0; i < n; i++) {
		bool same;

		match_key(g[i].fs_name, key, sizeof key);
		same = !strcmp(key, want);
		if (!same) {
			match_key(g[i].file_name, key, sizeof key);
			same = !strcmp(key, want);
		}
		if (!same) continue;
		if (hit >= 0 && g[hit].id != g[i].id) return -1;
		hit = i;
	}
	return hit;
}

bool romm_map_add(const char *dir, int rom_id, const char *folder, const char *file)
{
	char p[512];
	FILE *f;

	if (romm_map_find(dir, folder, file) == rom_id) return true;
	mkdir(dir, 0700);
	snprintf(p, sizeof p, "%s/games.tsv", dir);
	if (!(f = fopen(p, "a"))) return false;
	fprintf(f, "%d\t%s\t%s\n", rom_id, folder, file);
	return fclose(f) == 0;
}

typedef struct { const char *folder, *file; int found; } find_ctx;

static bool find_one(int rom_id, const char *folder, const char *file, void *ctx)
{
	find_ctx *f = ctx;

	if (!strcmp(folder, f->folder) && !strcmp(file, f->file)) f->found = rom_id;
	return true;
}

int romm_map_find(const char *dir, const char *folder, const char *file)
{
	find_ctx f = { folder, file, 0 };

	romm_map_each(dir, find_one, &f);
	return f.found;
}

void romm_map_each(const char *dir, romm_map_fn fn, void *ctx)
{
	char p[512], line[1200];
	FILE *f;

	snprintf(p, sizeof p, "%s/games.tsv", dir);
	if (!(f = fopen(p, "r"))) return;
	while (fgets(line, sizeof line, f)) {
		char *a = strchr(line, '\t'), *b;

		if (!a) continue;
		*a++ = '\0';
		if (!(b = strchr(a, '\t'))) continue;
		*b++ = '\0';
		b[strcspn(b, "\r\n")] = '\0';
		if (atoi(line) > 0 && !fn(atoi(line), a, b, ctx)) break;
	}
	fclose(f);
}

/* ---- saves ---------------------------------------------------------------- */

static void iso(time_t t, char *out, size_t n)
{
	struct tm tm;

	gmtime_r(&t, &tm);
	strftime(out, n, "%Y-%m-%dT%H:%M:%SZ", &tm);
}

/* "2026-11-21T08:32:30.646Z", or with +00:00: as UTC seconds, 0 if not */
static time_t iso_time(const char *s)
{
	struct tm tm;
	int y, mo, d, h, mi, se;

	if (sscanf(s, "%d-%d-%dT%d:%d:%d", &y, &mo, &d, &h, &mi, &se) != 6) return 0;
	memset(&tm, 0, sizeof tm);
	tm.tm_year = y - 1900; tm.tm_mon = mo - 1; tm.tm_mday = d;
	tm.tm_hour = h; tm.tm_min = mi; tm.tm_sec = se;
	return timegm(&tm);
}

/* A whole answer, starting with `open`, [ or {. A list a dropped connection cut short read as "nothing there",
 * and what was there was then written over (the review of 2026-12-06). */
static bool whole(const char *b, size_t n, char open)
{
	bool str = false;
	int depth = 0;
	size_t i;

	while (n && isspace((unsigned char)b[n - 1])) n--;
	while (n && isspace((unsigned char)*b)) { b++; n--; }
	if (!n || *b != open) return false;
	for (i = 0; i < n; i++) {
		if (str) { if (b[i] == '\\') i++; else if (b[i] == '"') str = false; continue; }
		if (b[i] == '"') str = true;
		else if (b[i] == '[' || b[i] == '{') depth++;
		else if ((b[i] == ']' || b[i] == '}') && --depth == 0) return i == n - 1;
	}
	return false;
}

/* The number of every game RomM shows this player, sorted; NULL when it
 * couldn't be had whole */
static int by_number(const void *a, const void *b)
{
	int x = *(const int *)a, y = *(const int *)b;

	return (x > y) - (x < y);
}

static int *rom_numbers(const romm_conn *c, int *count)
{
	char *buf = malloc(ROMM_PLAN_REPLY);
	int http = 0, *ids = NULL, n = 0, cap = 0;
	jsv root, it = { 0 }, e;
	long got;

	*count = 0;
	if (!buf) return NULL;
	got = call(c, NULL, "/api/roms/identifiers", NULL, buf, ROMM_PLAN_REPLY, &http, 60);
	if (got < 0 || http < 200 || http >= 300 || !whole(buf, (size_t)got, '[')) { free(buf); return NULL; }
	root = js_root(buf, (size_t)got);
	while (js_next(root, &it, &e)) {
		if (n == cap) {
			void *m = realloc(ids, (size_t)(cap = cap ? cap * 2 : 1024) * sizeof *ids);

			if (!m) { free(ids); free(buf); return NULL; }
			ids = m;
		}
		ids[n++] = (int)js_int(e);
	}
	free(buf);
	/* none at all: a library being read again, not one to go by */
	if (!n) { free(ids); return NULL; }
	qsort(ids, (size_t)n, sizeof *ids, by_number);
	*count = n;
	return ids;
}

/* Whether game `id` is on RomM still, and is the one here: `name` is one of its
 * names (the game's, or any of its files', since one of several can be
 * downloaded alone) with the same ending (NES's Tetris isn't Game Boy's), or a
 * file of its holds the same bytes as `path` (renamed on RomM since). 1 and 0;
 * -1 it has no such game; -2 no answer; -3 this one alone RomM fails to give
 * (500); -4 signed out. */
#define SAME_MOST (64l << 20)      /* not a disc's hundreds of MB */
static bool same_end(const char *a, const char *b)
{
	const char *x = strrchr(a, '.'), *y = strrchr(b, '.');

	return x && y ? !strcasecmp(x, y) : x == y;
}

static int is_it(const romm_conn *c, int id, const char *name, const char *path, romm_md5_fn md5)
{
	char at[64], mine[40] = "", theirs[40], *buf = malloc(ROMM_PLAN_REPLY);
	int http = 0, r = 0;
	long n;
	jsv root, files, it = { 0 }, f;
	struct stat st;
	romm_rom g;

	if (!buf) return -2;
	snprintf(at, sizeof at, "/api/roms/%d", id);
	n = call(c, NULL, at, NULL, buf, ROMM_PLAN_REPLY, &http, 30);
	if (http == 404) { free(buf); return -1; }
	if (http == 500) { free(buf); return -3; }
	if (http == 401 || http == 403) { free(buf); return -4; }
	if (n < 0 || http < 200 || http >= 300 || !whole(buf, (size_t)n, '{')) { free(buf); return -2; }
	root = js_root(buf, (size_t)n);
	parse_rom(root, &g);
	r = romm_match_file(&g, 1, name) == 0 && same_end(g.file_name, name);
	if (!r && js_member(root, "files", &files)) {
		if (stat(path, &st) != 0 || !S_ISREG(st.st_mode) || st.st_size > SAME_MOST || !md5(path, mine)) mine[0] = '\0';
		while (!r && js_next(files, &it, &f)) {
			jstr(f, "file_name", g.file_name, sizeof g.file_name);
			jstr(f, "md5_hash", theirs, sizeof theirs);
			r = (romm_match_file(&g, 1, name) == 0 && same_end(g.file_name, name)) || (mine[0] && !strcasecmp(mine, theirs));
		}
	}
	free(buf);
	return r;
}

int romm_map_check(const romm_conn *c, const char *dir, const char *roms, romm_md5_fn md5,
                   romm_check_fn step, void *ctx)
{
	char p[512], t[520], of[512], had[80], line[1200], top[ROMM_STR], path[1400];
	int n, *ids, dropped = 0, done = 0, lines = 0;
	bool other;
	FILE *f, *o;

	if (!c->device_id[0]) return -1;
	snprintf(p, sizeof p, "%s/games.tsv", dir);
	snprintf(t, sizeof t, "%s.new", p);
	snprintf(of, sizeof of, "%s/games-of", dir);
	/* never held against any (a card from before this) is as another's: the
	 * library may have been set up again before the update */
	read_line(of, had, sizeof had);
	other = strcmp(had, c->device_id) != 0;
	if (!(f = fopen(p, "r"))) return write_line(of, c->device_id, 0644) ? 0 : -1;
	while (fgets(line, sizeof line, f)) lines++;
	rewind(f);
	if (!(ids = rom_numbers(c, &n))) { fclose(f); return other && lines ? -3 : -1; }
	if (!(o = fopen(t, "w"))) { free(ids); fclose(f); return other ? -3 : -1; }
	while (fgets(line, sizeof line, f)) {
		int id = atoi(line), is = 1;
		char *folder = strchr(line, '\t'), *file = folder ? strchr(folder + 1, '\t') : NULL;
		const bool listed = bsearch(&id, ids, (size_t)n, sizeof *ids, by_number) != NULL;

		/* one not in the list is asked for before it goes: a game the player
		 * hides on RomM leaves the list and is there all the same */
		if (file && (!listed || other)) {
			if (step && !step(ctx, done, lines)) { dropped = -2; break; }
			snprintf(top, sizeof top, "%.*s", (int)strcspn(file + 1, "/\r\n"), file + 1);
			snprintf(path, sizeof path, "%s/%.*s/%.*s", roms, (int)(file - folder - 1), folder + 1,
			         (int)strcspn(file + 1, "\r\n"), file + 1);
			is = is_it(c, id, top, path, md5);
			if (is == -4 && other) { dropped = -4; break; }
			if (is == -2 || is == -4) { dropped = other ? -3 : -1; break; }
			/* one broken there: it alone waits, not every game's saves */
			if (is == -3 && !other) is = 1;
			if (is == 0 && !other) is = 1;             /* only renamed there */
		}
		done++;
		if (is == 1) fputs(line, o); else dropped++;
	}
	free(ids);
	fclose(f);
	if (fclose(o) != 0 && dropped >= 0) dropped = other ? -3 : -1;
	if (dropped < 0 || rename(t, p) != 0) { unlink(t); return dropped < 0 ? dropped : other ? -3 : -1; }
	if (other) write_line(of, c->device_id, 0644);
	if (dropped) fprintf(stderr, "romm: %d of %d games here looked for again by name: RomM's number isn't theirs\n", dropped, lines);
	return dropped;
}

int romm_negotiate(const romm_conn *c, const romm_local_save *s, int n, int *session,
                   romm_sync_op **ops, bool *cut, char *why, size_t wn)
{
	size_t cap = 512 + (size_t)n * 700, o = 0;
	char *body = malloc(cap), *buf, id[120];
	int http = 0, k = 0, cap_ops = 0, i;
	long got;
	jsv root, arr, it = { 0 }, e;

	*session = 0;
	*ops = NULL;
	*cut = false;
	if (!body) return -1;
	jesc(id, sizeof id, c->device_id);
	o += (size_t)snprintf(body + o, cap - o, "{\"device_id\":%s,\"saves\":[", id);
	for (i = 0; i < n && o + 700 < cap; i++) {
		char name[ROMM_STR + 40], when[32];

		jesc(name, sizeof name, s[i].file_name);
		iso(s[i].mtime, when, sizeof when);
		o += (size_t)snprintf(body + o, cap - o,
		                      "%s{\"rom_id\":%d,\"file_name\":%s,\"slot\":\"" ROMM_SLOT "\","
		                      "\"content_hash\":\"%s\",\"updated_at\":\"%s\",\"file_size_bytes\":%ld}",
		                      i ? "," : "", s[i].rom_id, name, s[i].md5, when, s[i].size);
	}
	snprintf(body + o, cap - o, "]}");
	if (!(buf = malloc(ROMM_PLAN_REPLY))) { free(body); return -1; }
	got = call(c, "POST", "/api/sync/negotiate", body, buf, ROMM_PLAN_REPLY, &http, 60);
	free(body);
	if (got < 0 || http < 200 || http >= 300) {
		if (http == 404) say(why, wn, "Save sync needs RomM 4.9 or newer");
		else http_why(http, why, wn);
		free(buf);
		return -1;
	}
	root = js_root(buf, (size_t)got);
	*session = (int)jint(root, "session_id");
	if (js_member(root, "operations", &arr)) {
		while (js_next(arr, &it, &e)) {
			romm_sync_op *op;
			char when[48];

			if (k == cap_ops) {
				void *m = realloc(*ops, (size_t)(cap_ops = cap_ops ? cap_ops * 2 : 64) * sizeof **ops);

				if (!m) { *cut = true; break; }
				*ops = m;
			}
			op = &(*ops)[k];
			memset(op, 0, sizeof *op);
			jstr(e, "action", op->action, sizeof op->action);
			op->rom_id = (int)jint(e, "rom_id");
			op->save_id = (int)jint(e, "save_id");
			jstr(e, "file_name", op->file_name, sizeof op->file_name);
			jstr(e, "server_updated_at", when, sizeof when);
			op->updated = iso_time(when);
			jstr(e, "server_content_hash", op->md5, sizeof op->md5);
			if (op->action[0] && op->rom_id && strcmp(op->action, "no_op")) k++;
		}
	}
	/* cut short: what was read whole is done, but its last one may be half a
	 * one, a game's number cut to another's */
	if (!whole(buf, (size_t)got, '{')) { *cut = true; if (k) k--; }
	free(buf);
	return k;
}

/* What an upload's answer says of the save or state it made */
static void answered(const char *buf, long n, int http, romm_state *now)
{
	char when[48];
	jsv root;

	if (!now) return;
	memset(now, 0, sizeof *now);
	if (n <= 0 || http < 200 || http >= 300) return;
	root = js_root(buf, (size_t)n);
	now->id = (int)jint(root, "id");
	jstr(root, "updated_at", when, sizeof when);
	now->updated = iso_time(when);
}

bool romm_save_upload(const romm_conn *c, int rom_id, const char *path, bool over, romm_state *now,
                      int *code, char *why, size_t wn)
{
	char url[600], *buf = reply_buf(), dev[200];
	net_req r;
	int http = 0;
	long n;

	if (!buf) return false;
	seg(dev, sizeof dev, c->device_id);
	snprintf(url, sizeof url, "%s/api/saves?rom_id=%d&slot=" ROMM_SLOT "%s%s%s", c->url, rom_id,
	         c->device_id[0] ? "&device_id=" : "", c->device_id[0] ? dev : "", over ? "&overwrite=true" : "");
	memset(&r, 0, sizeof r);
	r.method = "POST";
	r.url = url;
	r.bearer = c->token;
	r.form_name = "saveFile";
	r.form_file = path;
	r.timeout_s = 120;
	n = net_request(&r, buf, ROMM_REPLY, &http);
	answered(buf, n, http, now);
	if (code) *code = http;
	free(buf);
	if (n < 0 || http < 200 || http >= 300) { http_why(http, why, wn); return false; }
	return true;
}

bool romm_save_download(const romm_conn *c, int save_id, const char *path, char *why, size_t wn)
{
	char url[400], part[600];
	net_req r;
	pid_t pid;
	int st = 0;

	snprintf(url, sizeof url, "%s/api/saves/%d/content", c->url, save_id);
	snprintf(part, sizeof part, "%s.part", path);
	memset(&r, 0, sizeof r);
	r.url = url;
	r.bearer = c->token;
	r.timeout_s = 120;
	unlink(part);
	pid = net_request_spawn(&r, part);
	if (pid <= 0) { say(why, wn, "Couldn't start the download"); return false; }
	waitpid(pid, &st, 0);
	net_spawn_done(pid);
	if (!WIFEXITED(st) || WEXITSTATUS(st) != 0) {
		unlink(part);
		say(why, wn, "Couldn't download the save");
		return false;
	}
	if (rename(part, path) != 0) { unlink(part); say(why, wn, "Couldn't write the save"); return false; }
	return true;
}

bool romm_save_got(const romm_conn *c, int save_id)
{
	char p[100], id[200], body[240], *buf = reply_buf();
	int http = 0;

	if (!buf) return false;
	snprintf(p, sizeof p, "/api/saves/%d/downloaded", save_id);
	/* the device in the body: RomM's confirm_download takes it nowhere else.
	 * In the address, as it was until 2.8.12-test, RomM answered 422, never
	 * knew the save had come, and planned it down again at every sync. */
	jesc(id, sizeof id, c->device_id);
	snprintf(body, sizeof body, "{\"device_id\":%s}", id);
	call(c, "POST", p, body, buf, ROMM_REPLY, &http, 20);
	free(buf);
	if (http >= 200 && http < 300) return true;
	fprintf(stderr, "romm: the server wasn't told a save arrived (%d)\n", http);
	return false;
}

bool romm_sync_complete(const romm_conn *c, int session, int done, int failed)
{
	char path[100], body[120], *buf = reply_buf();
	int http = 0;

	if (!buf || !session) { free(buf); return false; }
	snprintf(path, sizeof path, "/api/sync/sessions/%d/complete", session);
	snprintf(body, sizeof body, "{\"operations_completed\":%d,\"operations_failed\":%d}", done, failed);
	call(c, "POST", path, body, buf, ROMM_REPLY, &http, 20);
	free(buf);
	return http >= 200 && http < 300;
}

/* ---- save states (ChaOS 2.7.3) ---------------------------------------------
 *
 * RomM keeps states as it keeps saves, by game (/api/states), but its sync
 * plan is for saves only, so ChaOS plans states itself (main.c's Sync Saves)
 * from these three: the list, up (new or over one), and down. */

#define RAW "/api/raw/assets/"

/* One of them; false for one with no number or a name that can't be a file's */
static bool parse_state(jsv e, romm_state *st)
{
	char when[48], slot[64];

	memset(st, 0, sizeof *st);
	st->id = (int)jint(e, "id");
	st->rom_id = (int)jint(e, "rom_id");
	jstr(e, "file_name", st->file_name, sizeof st->file_name);
	jstr(e, "updated_at", when, sizeof when);
	st->updated = iso_time(when);
	jstr(e, "download_path", st->raw, sizeof st->raw);
	if (strncmp(st->raw, RAW, strlen(RAW))) st->raw[0] = '\0';
	st->size = jint(e, "file_size_bytes");
	jstr(e, "slot", slot, sizeof slot);
	st->slot = slot[0] != '\0';
	st->ours = !strcmp(slot, ROMM_SLOT);
	/* the name becomes a file beside the game's states: a plain one
	 * only, never a folder or a way out of it */
	return st->id && romm_name_ok(st->file_name);
}

static int list_of(const romm_conn *c, const char *kind, int rom_id, romm_state *out, int max, char *why, size_t wn)
{
	char path[64], *buf = reply_buf();
	int http = 0, k = 0;
	long got;
	jsv root, it = { 0 }, e;

	if (!buf) return -1;
	snprintf(path, sizeof path, "/api/%s?rom_id=%d", kind, rom_id);
	got = call(c, NULL, path, NULL, buf, ROMM_REPLY, &http, 30);
	if (got < 0 || http < 200 || http >= 300) { http_why(http, why, wn); free(buf); return -1; }
	if (!whole(buf, (size_t)got, '[')) { say(why, wn, "RomM's answer was cut short"); free(buf); return -1; }
	root = js_root(buf, (size_t)got);
	while (js_next(root, &it, &e)) {
		/* the rest unseen would be taken for not there, and written over */
		if (k == max) { say(why, wn, "Too many on RomM to compare"); k = -1; break; }
		if (parse_state(e, &out[k])) k++;
	}
	free(buf);
	return k;
}

int romm_states_all(const romm_conn *c, romm_state **out, char *why, size_t wn)
{
	char *buf = malloc(ROMM_PLAN_REPLY);
	int http = 0, k = 0, cap = 0;
	long got;
	jsv root, it = { 0 }, e;

	*out = NULL;
	if (!buf) { say(why, wn, "Not enough memory"); return -1; }
	got = call(c, NULL, "/api/states", NULL, buf, ROMM_PLAN_REPLY, &http, 60);
	if (got < 0 || http < 200 || http >= 300) { http_why(http, why, wn); free(buf); return -1; }
	if (!whole(buf, (size_t)got, '[')) { say(why, wn, "RomM's answer was cut short"); free(buf); return -1; }
	root = js_root(buf, (size_t)got);
	while (js_next(root, &it, &e)) {
		if (k == cap) {
			void *m = realloc(*out, (size_t)(cap = cap ? cap * 2 : 256) * sizeof **out);

			if (!m) { say(why, wn, "Not enough memory"); free(*out); *out = NULL; free(buf); return -1; }
			*out = m;
		}
		if (parse_state(e, &(*out)[k])) k++;
	}
	free(buf);
	return k;
}

int romm_states(const romm_conn *c, int rom_id, romm_state *out, int max, char *why, size_t wn)
{
	return list_of(c, "states", rom_id, out, max, why, wn);
}

int romm_saves(const romm_conn *c, int rom_id, romm_state *out, int max, char *why, size_t wn)
{
	return list_of(c, "saves", rom_id, out, max, why, wn);
}

void romm_clean_name(const char *name, char *out, size_t n)
{
	size_t o = 0;

	if (!n) return;
	while (isspace((unsigned char)*name)) name++;
	for (; *name && o + 1 < n; name++) {
		if (strchr("*?\"<>+", *name)) continue;
		out[o++] = strchr("\\/:|", *name) ? '-' : *name;
	}
	while (o && isspace((unsigned char)out[o - 1])) o--;
	out[o] = '\0';
	/* what was dropped at the front can leave a space there */
	for (o = 0; isspace((unsigned char)out[o]); o++) { }
	if (o) memmove(out, out + o, strlen(out + o) + 1);
}

bool romm_content_gone(const romm_conn *c, const char *kind, int id)
{
	char path[80], *buf = reply_buf();
	int http = 0;

	if (!buf) return false;
	snprintf(path, sizeof path, "/api/%s/%d/content", kind, id);
	call(c, NULL, path, NULL, buf, ROMM_REPLY, &http, 20);
	free(buf);
	return http == 404 || http == 410;
}

bool romm_state_upload(const romm_conn *c, int rom_id, int id, const char *path, romm_state *now,
                       char *why, size_t wn)
{
	char url[600], *buf = reply_buf(), dev[200];
	net_req r;
	int http = 0;
	long n;

	if (!buf) return false;
	seg(dev, sizeof dev, c->device_id);
	if (id) snprintf(url, sizeof url, "%s/api/states/%d%s%s", c->url, id,
	                 c->device_id[0] ? "?device_id=" : "", c->device_id[0] ? dev : "");
	else snprintf(url, sizeof url, "%s/api/states?rom_id=%d%s%s", c->url, rom_id,
	              c->device_id[0] ? "&device_id=" : "", c->device_id[0] ? dev : "");
	memset(&r, 0, sizeof r);
	r.method = id ? "PUT" : "POST";
	r.url = url;
	r.bearer = c->token;
	r.form_name = "stateFile";
	r.form_file = path;
	r.timeout_s = 180;
	n = net_request(&r, buf, ROMM_REPLY, &http);
	answered(buf, n, http, now);
	free(buf);
	if (n < 0 || http < 200 || http >= 300) { http_why(http, why, wn); return false; }
	return true;
}

/* Where a state is had, from the server's root. 4.9's is its file's own path,
 * as it is, then "?timestamp=": the path is escaped, its slashes kept. */
static void state_path_of(const romm_state *st, char *out, size_t n)
{
	const char *s = st->raw, *end = NULL, *q;
	size_t o = 0;

	if (!s[0]) { snprintf(out, n, "/api/states/%d/content", st->id); return; }
	for (q = s; (q = strstr(q, "?timestamp=")); q++) end = q;      /* the last: a name can hold one */
	if (!end) end = s + strlen(s);
	for (; s < end && o + 4 < n; s++) {
		unsigned char ch = (unsigned char)*s;

		if (isalnum(ch) || strchr("-._~/", ch)) out[o++] = (char)ch;
		else o += (size_t)snprintf(out + o, n - o, "%%%02X", ch);
	}
	out[o] = '\0';
}

bool romm_state_gone(const romm_conn *c, const romm_state *st)
{
	char path[ROMM_STR * 9 + 32], url[ROMM_STR * 10 + 32], *buf = reply_buf();
	net_req r;
	int http = 0;

	if (!buf) return false;
	state_path_of(st, path, sizeof path);
	snprintf(url, sizeof url, "%s%s", c->url, path);
	memset(&r, 0, sizeof r);
	r.url = url;
	r.bearer = c->token;
	r.timeout_s = 20;
	net_request(&r, buf, ROMM_REPLY, &http);
	free(buf);
	return http == 404 || http == 410;
}

bool romm_state_download(const romm_conn *c, const romm_state *st, const char *path, char *why, size_t wn)
{
	char from[ROMM_STR * 9 + 32], url[ROMM_STR * 10 + 32], part[600];
	net_req r;
	pid_t pid;
	int rc = 0;

	state_path_of(st, from, sizeof from);
	snprintf(url, sizeof url, "%s%s", c->url, from);
	snprintf(part, sizeof part, "%s.part", path);
	memset(&r, 0, sizeof r);
	r.url = url;
	r.bearer = c->token;
	r.timeout_s = 180;
	unlink(part);
	pid = net_request_spawn(&r, part);
	if (pid <= 0) { say(why, wn, "Couldn't start the download"); return false; }
	waitpid(pid, &rc, 0);
	net_spawn_done(pid);
	if (!WIFEXITED(rc) || WEXITSTATUS(rc) != 0) {
		unlink(part);
		say(why, wn, "Couldn't download the state");
		return false;
	}
	if (rename(part, path) != 0) { unlink(part); say(why, wn, "Couldn't write the state"); return false; }
	return true;
}

/* ---- games sent from RomM's page ------------------------------------------- */

void romm_install_say_url(const romm_conn *c, char *out, size_t n)
{
	char dev[200];

	seg(dev, sizeof dev, c->device_id);
	snprintf(out, n, "%s/api/devices/%s", c->url, dev);
}

void romm_install_say_json(bool on, char *out, size_t n)
{
	snprintf(out, n, "{\"capabilities\":{\"remote_install\":%s}}", on ? "true" : "false");
}

bool romm_install_said(const char *json, size_t n, bool on)
{
	jsv cap, v;

	if (!whole(json, n, '{')) return false;
	return js_member(js_root(json, n), "capabilities", &cap) && js_member(cap, "remote_install", &v) &&
	       js_is_true(v) == on;
}

void romm_install_claim_url(const romm_conn *c, char *out, size_t n)
{
	size_t l;

	romm_install_say_url(c, out, n);
	l = strlen(out);
	snprintf(out + l, n - l, "/installs/claim");
}

/* RomM's number for a request goes into an address: a uuid, or nothing */
static bool plain_id(const char *s)
{
	if (!*s) return false;
	for (; *s; s++) if (!isalnum((unsigned char)*s) && *s != '-') return false;
	return true;
}

int romm_install_claimed(const char *json, size_t n, romm_install *out, int max)
{
	jsv it = { 0 }, e;
	int k = 0;

	if (!whole(json, n, '[')) return -1;
	while (k < max && js_next(js_root(json, n), &it, &e)) {
		char status[24];

		memset(&out[k], 0, sizeof out[k]);
		jstr(e, "id", out[k].id, sizeof out[k].id);
		jstr(e, "status", status, sizeof status);
		out[k].rom_id = (int)jint(e, "rom_id");
		if (plain_id(out[k].id) && out[k].rom_id > 0 && !strcmp(status, "taken")) k++;
	}
	return k;
}

bool romm_install_report(const romm_conn *c, const char *id, const char *status, const char *reason)
{
	char path[400], dev[200], body[500], why[300], *buf = reply_buf();
	int http = 0;

	if (!buf) return false;
	seg(dev, sizeof dev, c->device_id);
	snprintf(path, sizeof path, "/api/devices/%s/installs/%s", dev, id);
	jesc(why, sizeof why, reason ? reason : "");
	snprintf(body, sizeof body, "{\"status\":\"%s\",\"reason\":%s}", status, reason && reason[0] ? why : "null");
	call(c, "PUT", path, body, buf, ROMM_REPLY, &http, 20);
	free(buf);
	/* 404 and 409: called off there meanwhile, so there is nothing to answer */
	return (http >= 200 && http < 300) || http == 404 || http == 409;
}
