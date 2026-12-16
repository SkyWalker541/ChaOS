/* SPDX-License-Identifier: GPL-3.0-or-later */
/* ChaOS: wpa_supplicant's saved networks, kept readable. See wificonf.h. */
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "wificonf.h"

/* ---- what wpa_supplicant's reader keeps of a line ----------------------- */

/* wpa_config_get_line (hostap src/utils/config.c, 2.11), its comment rule and
 * its trimming, on a copy: a "#" is a comment's start unless the quote
 * pairing before it, counted from the line's start, leaves it inside a pair. */
static void get_line_like(const char *in, char *out, size_t n)
{
	char *pos, *end, *sstart;

	snprintf(out, n, "%s", in);
	pos = out;
	while (*pos == ' ' || *pos == '\t' || *pos == '\r') pos++;
	if (*pos == '#') { *pos = '\0'; memmove(out, pos, 1); return; }
	sstart = pos;
	end = strchr(sstart, '#');
	while (end) {
		sstart = strchr(sstart, '"');
		if (!sstart || sstart > end) break;
		sstart = strchr(sstart + 1, '"');
		if (!sstart) break;
		sstart++;
		if (sstart > end) end = strchr(sstart, '#');
	}
	if (end) *end-- = '\0';
	else end = pos + strlen(pos) - 1;
	while (end > pos && (*end == '\n' || *end == ' ' || *end == '\t' || *end == '\r'))
		*end-- = '\0';
	memmove(out, pos, strlen(pos) + 1);
}

bool wificonf_line_survives(const char *line)
{
	char kept[1024], whole[1024], *p, *e;

	if (strlen(line) >= sizeof whole) return false;
	get_line_like(line, kept, sizeof kept);
	snprintf(whole, sizeof whole, "%s", line);
	p = whole;
	while (*p == ' ' || *p == '\t' || *p == '\r') p++;
	e = p + strlen(p);
	while (e > p && (e[-1] == '\n' || e[-1] == ' ' || e[-1] == '\t' || e[-1] == '\r')) *--e = '\0';
	return !strcmp(kept, p);
}

/* ---- SHA-1, HMAC and PBKDF2, enough for one key ------------------------- */

typedef struct { uint32_t h[5]; uint64_t len; unsigned char buf[64]; size_t n; } sha1;

static uint32_t rol(uint32_t v, int s) { return (v << s) | (v >> (32 - s)); }

static void sha1_block(sha1 *c, const unsigned char *b)
{
	uint32_t w[80], a, bb, cc, d, e, t;
	int i;

	for (i = 0; i < 16; i++)
		w[i] = (uint32_t)b[i * 4] << 24 | (uint32_t)b[i * 4 + 1] << 16 |
		       (uint32_t)b[i * 4 + 2] << 8 | b[i * 4 + 3];
	for (; i < 80; i++) w[i] = rol(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
	a = c->h[0]; bb = c->h[1]; cc = c->h[2]; d = c->h[3]; e = c->h[4];
	for (i = 0; i < 80; i++) {
		uint32_t f, k;
		if (i < 20)      { f = (bb & cc) | (~bb & d);           k = 0x5A827999; }
		else if (i < 40) { f = bb ^ cc ^ d;                     k = 0x6ED9EBA1; }
		else if (i < 60) { f = (bb & cc) | (bb & d) | (cc & d); k = 0x8F1BBCDC; }
		else             { f = bb ^ cc ^ d;                     k = 0xCA62C1D6; }
		t = rol(a, 5) + f + e + k + w[i];
		e = d; d = cc; cc = rol(bb, 30); bb = a; a = t;
	}
	c->h[0] += a; c->h[1] += bb; c->h[2] += cc; c->h[3] += d; c->h[4] += e;
}

static void sha1_init(sha1 *c)
{
	static const uint32_t h0[5] = { 0x67452301, 0xEFCDAB89, 0x98BADCFE, 0x10325476, 0xC3D2E1F0 };
	memcpy(c->h, h0, sizeof h0);
	c->len = 0;
	c->n = 0;
}

static void sha1_add(sha1 *c, const unsigned char *p, size_t n)
{
	c->len += n;
	while (n) {
		size_t k = 64 - c->n < n ? 64 - c->n : n;
		memcpy(c->buf + c->n, p, k);
		c->n += k; p += k; n -= k;
		if (c->n == 64) { sha1_block(c, c->buf); c->n = 0; }
	}
}

static void sha1_end(sha1 *c, unsigned char out[20])
{
	uint64_t bits = c->len * 8;
	unsigned char pad = 0x80, z = 0, l[8];
	int i;

	sha1_add(c, &pad, 1);
	while (c->n != 56) sha1_add(c, &z, 1);
	for (i = 0; i < 8; i++) l[i] = (unsigned char)(bits >> (56 - 8 * i));
	sha1_add(c, l, 8);
	for (i = 0; i < 20; i++) out[i] = (unsigned char)(c->h[i / 4] >> (24 - 8 * (i % 4)));
}

static void hmac_sha1(const unsigned char *key, size_t kn, const unsigned char *msg,
                      size_t mn, unsigned char out[20])
{
	unsigned char k[64] = { 0 }, pad[64], inner[20];
	sha1 c;
	int i;

	if (kn > 64) { sha1_init(&c); sha1_add(&c, key, kn); sha1_end(&c, k); }
	else memcpy(k, key, kn);
	for (i = 0; i < 64; i++) pad[i] = k[i] ^ 0x36;
	sha1_init(&c); sha1_add(&c, pad, 64); sha1_add(&c, msg, mn); sha1_end(&c, inner);
	for (i = 0; i < 64; i++) pad[i] = k[i] ^ 0x5c;
	sha1_init(&c); sha1_add(&c, pad, 64); sha1_add(&c, inner, 20); sha1_end(&c, out);
}

void wificonf_psk_hex(const char *passphrase, const unsigned char *ssid,
                      size_t ssid_len, char out[65])
{
	unsigned char key[40], salt[36], u[20], t[20];
	size_t pn = strlen(passphrase);
	int blk, i, j;

	if (ssid_len > 32) ssid_len = 32;
	for (blk = 1; blk <= 2; blk++) {
		memcpy(salt, ssid, ssid_len);
		salt[ssid_len] = 0; salt[ssid_len + 1] = 0;
		salt[ssid_len + 2] = 0; salt[ssid_len + 3] = (unsigned char)blk;
		hmac_sha1((const unsigned char *)passphrase, pn, salt, ssid_len + 4, u);
		memcpy(t, u, 20);
		for (i = 1; i < 4096; i++) {
			hmac_sha1((const unsigned char *)passphrase, pn, u, 20, u);
			for (j = 0; j < 20; j++) t[j] ^= u[j];
		}
		memcpy(key + (blk - 1) * 20, t, 20);
	}
	for (i = 0; i < 32; i++) snprintf(out + i * 2, 3, "%02x", key[i]);
	out[64] = '\0';
}

bool wificonf_psk_arg(const char *ssid, const char *psk, char *out, size_t n)
{
	size_t len = strlen(psk), h = 0;
	char line[96];

	while (h < len && strchr("0123456789abcdefABCDEF", psk[h])) h++;
	if (len == 64 && h == 64) { snprintf(out, n, "%s", psk); return true; }
	snprintf(line, sizeof line, "\tpsk=\"%s\"", psk);
	if (wificonf_line_survives(line)) { snprintf(out, n, "\"%s\"", psk); return false; }
	if (n < 65) { out[0] = '\0'; return true; }
	wificonf_psk_hex(psk, (const unsigned char *)ssid, strlen(ssid), out);
	return true;
}

/* ---- the file ----------------------------------------------------------- */

/* "\tkey=\"value\"": the key and the value between the first quote and the
 * last, as wpa_supplicant wrote it (and as its parser takes it, but for the
 * comment). False for any other kind of line. */
static bool quoted(const char *line, char *key, size_t kn, char *val, size_t vn)
{
	const char *p = line, *eq, *q1, *q2;

	while (*p == ' ' || *p == '\t') p++;
	eq = strchr(p, '=');
	if (!eq || eq == p || (size_t)(eq - p) >= kn) return false;
	q1 = eq + 1;
	if (*q1 != '"') return false;
	q2 = strrchr(q1 + 1, '"');
	if (!q2 || (size_t)(q2 - q1 - 1) >= vn) return false;
	memcpy(key, p, (size_t)(eq - p)); key[eq - p] = '\0';
	memcpy(val, q1 + 1, (size_t)(q2 - q1 - 1)); val[q2 - q1 - 1] = '\0';
	return true;
}

static void hex_of(const char *s, size_t n, char *out)
{
	size_t i;
	for (i = 0; i < n; i++) snprintf(out + i * 2, 3, "%02x", (unsigned char)s[i]);
	out[n * 2] = '\0';
}

/* An unquoted name is its bytes in hex, as wpa_supplicant writes it */
static size_t unhex(const char *s, unsigned char *out, size_t max)
{
	size_t n = 0;
	unsigned v;

	while (s[0] && s[1] && n < max && sscanf(s, "%2x", &v) == 1) { out[n++] = (unsigned char)v; s += 2; }
	return n;
}

int wificonf_repair(const char *path)
{
	FILE *in, *out;
	char line[1024], tmp[1024], key[64], val[512];
	char block[64][1024];
	int nb = 0, fixed = 0, fd, i;
	bool inblock = false, bad = false;
	struct stat st;

	char *mem = NULL;
	size_t memn = 0;

	if (!(in = fopen(path, "r"))) return errno == ENOENT ? 0 : -1;
	if (snprintf(tmp, sizeof tmp, "%s.chaos-tmp", path) >= (int)sizeof tmp) { fclose(in); return -1; }
	/* Into memory first: the card is written only when a line is mended
	 * (the review, 2026-12-16: every save and Wi-Fi start wrote a copy) */
	if (!(out = open_memstream(&mem, &memn))) { fclose(in); return -1; }

	while (fgets(line, sizeof line, in)) {
		size_t l = strlen(line);

		if (l && line[l - 1] != '\n' && !feof(in)) { bad = true; break; }   /* too long to judge */
		if (!inblock) {
			fputs(line, out);
			if (strstr(line, "network={")) { inblock = true; nb = 0; }
			continue;
		}
		if (line[strspn(line, " \t")] != '}') {
			if (nb < (int)(sizeof block / sizeof block[0])) snprintf(block[nb++], sizeof block[0], "%s", line);
			else { bad = true; break; }
			continue;
		}
		/* The block, whole: its name first, for a password's key */
		{
			unsigned char ssid[32];
			size_t sn = 0;

			for (i = 0; i < nb; i++) {
				const char *p = block[i] + strspn(block[i], " \t");
				if (strncmp(p, "ssid=", 5)) continue;
				if (quoted(block[i], key, sizeof key, val, sizeof val)) {
					sn = strlen(val) > 32 ? 32 : strlen(val);
					memcpy(ssid, val, sn);
				} else {
					char h[80];
					snprintf(h, sizeof h, "%s", p + 5);
					h[strcspn(h, "\r\n")] = '\0';
					sn = unhex(h, ssid, sizeof ssid);
				}
			}
			/* A password about to go as its key: WPA3 needs the password
			 * itself, and wpa_supplicant drops a network with SAE and no
			 * password at its next save (the review, 2026-12-16), so that
			 * block's key_mgmt loses SAE */
			bool keyed = false;

			for (i = 0; i < nb && sn; i++) {
				char b2[1024];
				memcpy(b2, block[i], sizeof b2); b2[sizeof b2 - 1] = 0;
				b2[strcspn(b2, "\r\n")] = '\0';
				if (!wificonf_line_survives(b2) && quoted(b2, key, sizeof key, val, sizeof val) &&
				    !strcmp(key, "psk")) keyed = true;
			}
			for (i = 0; i < nb; i++) {
				char nl[1100];
				const char *kp = block[i] + strspn(block[i], " \t");

				if (keyed && !strncmp(kp, "key_mgmt=", 9) && strstr(kp, "SAE")) {
					fprintf(out, "\tkey_mgmt=WPA-PSK\n");
					fixed++;
					continue;
				}
				char *b = block[i];
				size_t bl = strlen(b);
				bool had_nl = bl && b[bl - 1] == '\n';

				if (had_nl) b[bl - 1] = '\0';
				/* Only the fields that take hex in place of quotes, and that
				 * ChaOS writes: any other line is left as it is */
				if (wificonf_line_survives(b) || !quoted(b, key, sizeof key, val, sizeof val) ||
				    (strcmp(key, "ssid") && strcmp(key, "psk") && strcmp(key, "sae_password"))) {
					fprintf(out, "%s\n", b);
					continue;
				}
				if (!strcmp(key, "psk")) {
					char k[65];
					if (!sn) { fprintf(out, "%s\n", b); continue; }   /* no name: leave it */
					wificonf_psk_hex(val, ssid, sn, k);
					snprintf(nl, sizeof nl, "\tpsk=%s", k);
				} else {
					char h[1030];
					hex_of(val, strlen(val), h);
					snprintf(nl, sizeof nl, "\t%s=%s", key, h);
				}
				fprintf(out, "%s\n", nl);
				fixed++;
			}
			fputs(line, out);
			inblock = false;
		}
	}
	if (inblock) for (i = 0; i < nb; i++) fputs(block[i], out);   /* unclosed: as it was */
	if (bad || ferror(in) || fclose(out)) { fclose(in); free(mem); return bad ? 0 : -1; }
	fclose(in);
	if (!fixed) { free(mem); return 0; }
	fd = open(tmp, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0600);
	if (fd < 0) { free(mem); return -1; }
	if (write(fd, mem, memn) != (ssize_t)memn || fsync(fd)) { close(fd); unlink(tmp); free(mem); return -1; }
	close(fd);
	free(mem);
	if (stat(path, &st) == 0) chmod(tmp, st.st_mode & 07777);
	if (rename(tmp, path)) { unlink(tmp); return -1; }
	return fixed;
}
