/* SPDX-License-Identifier: GPL-3.0-or-later */
/* ChaOS: disc games made .chd files (src/cdconv.h), on a card made in /tmp,
 * with a chdman that is a script: what is found, what is left
 * when it goes right, and that the original is whole when it doesn't.
 *
 *   cdconv-check [<chdman>]     the real one too, if there is one to run */
#include "../src/cdconv.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
#include <fcntl.h>

static int fails;
static char R[64], T[300], CD[128];
#define CK(c, ...) do { if (!(c)) { fails++; printf("  FAIL: "); printf(__VA_ARGS__); printf("\n"); } } while (0)

static void sh(const char *fmt, ...)
{
	char c[4096];
	va_list ap;

	va_start(ap, fmt);
	vsnprintf(c, sizeof c, fmt, ap);
	va_end(ap);
	if (system(c) == -1) fails++;
}
static bool there(const char *rel) { char p[1024]; snprintf(p, sizeof p, "%s/%s", R, rel); return access(p, F_OK) == 0; }
static void put(const char *rel, const char *text)
{
	char p[1024];
	FILE *f;

	snprintf(p, sizeof p, "%s/%s", R, rel);
	if ((f = fopen(p, "w"))) { fputs(text, f); fclose(f); } else fails++;
}
static const char *slurp(const char *rel)
{
	static char b[4096];
	char p[1024];
	size_t n = 0;
	FILE *f;

	snprintf(p, sizeof p, "%s/%s", R, rel);
	if ((f = fopen(p, "r"))) { n = fread(b, 1, sizeof b - 1, f); fclose(f); }
	b[n] = '\0';
	return b;
}
static cv_item it[CV_MAX];
static int n;
static cv_item *find(const char *folder, const char *file)
{
	int i;

	n = cv_scan(R, folder, it, CV_MAX);
	for (i = 0; i < n; i++) if (!strcmp(it[i].file, file)) return &it[i];
	return NULL;
}
static char said[8192];
static int work(const char *folder, const char *file)
{
	cv_item *i = find(folder, file);
	char p[80];
	int fd, r;
	FILE *f;
	size_t k;

	if (!i) { CK(false, "%s isn't found", file); return -1; }
	snprintf(p, sizeof p, "%s/said", R);
	fd = open(p, O_WRONLY | O_CREAT | O_TRUNC, 0644);
	r = cv_work(R, i, CD, fd);
	close(fd);
	f = fopen(p, "r");
	k = fread(said, 1, sizeof said - 1, f);
	said[k] = '\0';
	fclose(f);
	CK(there("PlayStation/" CV_WORK) + there("Dreamcast/" CV_WORK) == (r == CV_OK && i->kind == CV_DISC), "%s: only a disc's journal left of the work", file);
	cv_clean(R, folder);
	return r;
}
/* chdman: says how far, writes what its sheet names into one file; its verify
 * fails for one with BAD in it, its createcd for one with FAIL */
static void tools(const char *extra)
{
	FILE *f = fopen(CD, "w");

	fprintf(f, "#!/bin/sh\n%s\n"
	           "case $1 in createcd) i=$4; o=$6; printf 'Compressing, 0.0%%%% complete... \\r' >&2; grep -q FAIL \"$i\" && { echo half > \"$o\"; exit 1; }\n"
	           " printf 'Compressing, 50.5%%%% complete... (ratio=1.0%%%%)\\r' >&2; { echo CHD; cat \"$i\"; } > \"$o\";;\n"
	           "verify) grep -q BAD \"$3\" && exit 1; exit 0;; esac\n", extra);
	fclose(f);
	chmod(CD, 0755);
}
#define CUE "FILE \"Game (USA) (Track 1).bin\" BINARY\r\n  TRACK 01 MODE2/2352\r\nFILE \"Game (USA) (Track 2).bin\" BINARY\r\n"

int main(int argc, char **argv)
{
	char t[4][256];

	snprintf(R, sizeof R, "/tmp/cdconv-check-%d", (int)getpid());
	snprintf(CD, sizeof CD, "%s/chdman", R);
	sh("mkdir -p '%s/PlayStation/Two' '%s/Dreamcast/Crazy Taxi'", R, R);
	tools("");

	printf("what is found\n");
	put("PlayStation/Game (USA).cue", "\xEF\xBB\xBF" CUE);
	put("PlayStation/Game (USA) (Track 1).bin", "11111");
	put("PlayStation/Lost.cue", "FILE \"gone.bin\" BINARY\n");
	sh("printf '\\000\\377\\377\\377\\377\\377\\377\\377\\377\\377\\377\\000iso' > %s/PlayStation/Plain.iso", R);
	put("PlayStation/Cooked.iso", "2048 a sector"); put("PlayStation/Cooked.cue", "FILE \"Cooked.dat\" BINARY\n  TRACK 01 MODE1/2048\n"); put("PlayStation/Cooked.dat", "x");
	put("PlayStation/Done.chd", "x"); put("PlayStation/Done.cue", "FILE \"Done.bin\" BINARY\n"); put("PlayStation/Done.bin", "1");
	put("PlayStation/Packed.7z", "7z");
	put("PlayStation/Up.cue", "FILE \"../Dreamcast/x\" BINARY\nFILE \"/etc/passwd\" BINARY\n");
	CK(!find("PlayStation", "Game (USA).cue"), "a .cue with a track missing is no whole disc");
	put("PlayStation/Game (USA) (Track 2).bin", "222");
	CK(find("PlayStation", "Game (USA).cue") && find("PlayStation", "Game (USA).cue")->bytes == 8, "whole, it is, with its tracks' bytes");
	CK(!find("PlayStation", "Lost.cue") && !find("PlayStation", "Up.cue"), "none with nothing of its own beside it");
	CK(find("PlayStation", "Plain.iso") && find("PlayStation", "Done.cue")->clash, "an .iso; and one done already is not done twice");
	/* the shipped PlayStation core reads 2352 a sector of any .chd: one of
	 * these checked out and didn't play, its original gone (the review) */
	CK(!find("PlayStation", "Cooked.iso") && !find("PlayStation", "Cooked.cue"), "none whose .chd wouldn't play");
	CK(n == 4 && it[n - 1].kind == CV_ELSEWHERE, "a .7z is a computer's job, and last");
	snprintf(T, sizeof T, "%s/PlayStation/Up.cue", R);
	CK(cv_tracks(T, t, 4) == 0, "no path out of the folder is followed");
	put("Dreamcast/Crazy Taxi/disc.gdi", "3\n1 0 4 2352 track01.bin 0\n2 450 0 2352 \"track 02.raw\" 0\r\n3 45000 4 2352 track03.bin 0\n");
	put("Dreamcast/Crazy Taxi/track01.bin", "1"); put("Dreamcast/Crazy Taxi/track 02.raw", "2"); put("Dreamcast/Crazy Taxi/track03.bin", "3");
	CK(find("Dreamcast", "Crazy Taxi/disc.gdi") && it[0].bytes == 3, "a .gdi in its folder, with a quoted track");

	printf("converted\n");
	put("PlayStation/Game (USA) (Track 2) (Alt).bin", "n");
	CK(work("PlayStation", "Game (USA).cue") == CV_OK, "a .cue is converted");
	CK(there("PlayStation/Game (USA).chd") && !there("PlayStation/Game (USA).cue") &&
	   !there("PlayStation/Game (USA) (Track 1).bin") && !there("PlayStation/Game (USA) (Track 2).bin"), "one file in the place of three");
	CK(there("PlayStation/Game (USA) (Track 2) (Alt).bin"), "and nothing it didn't name");
	CK(strstr(said, "P1 50\n") && strstr(said, "DGame (USA).cue\tGame (USA).chd\n") && !strcmp(said + strlen(said) - 3, "E0\n"), "it says how far, and what became what: %s", said);
	CK(work("Dreamcast", "Crazy Taxi/disc.gdi") == CV_OK && there("Dreamcast/Crazy Taxi/disc.chd") && !there("Dreamcast/Crazy Taxi/track03.bin"),
	   "a .gdi in its folder");

	printf("playlists\n");
	put("PlayStation/Two/Two.m3u", "\xEF\xBB\xBF" "Two (Disc 1).cue\r\ntwo (disc 2).CUE\r\n# note");
	put("PlayStation/Two/Two (Disc 1).cue", "FILE \"a.bin\" BINARY\nFILE \"shared.bin\" BINARY\n"); put("PlayStation/Two/a.bin", "a");
	put("PlayStation/Two/Two (Disc 2).cue", "FILE \"b.bin\" BINARY\nFILE \"shared.bin\" BINARY\n"); put("PlayStation/Two/b.bin", "b");
	put("PlayStation/Two/shared.bin", "s"); put("PlayStation/All.m3u", "Two/Two (Disc 1).cue\nOther.chd\n");
	CK(work("PlayStation", "Two/Two (Disc 1).cue") == CV_OK, "the first of two discs");
	CK(!strcmp(slurp("PlayStation/Two/Two.m3u"), "\xEF\xBB\xBF" "Two (Disc 1).chd\r\ntwo (disc 2).CUE\r\n# note"), "its playlist told, the rest of it as it was");
	CK(!strcmp(slurp("PlayStation/All.m3u"), "Two/Two (Disc 1).chd\nOther.chd\n"), "and one outside that names it by its folder");
	CK(there("PlayStation/Two/shared.bin") && !there("PlayStation/Two/a.bin"), "a track the other disc names too stays");
	CK(work("PlayStation", "Two/Two (Disc 2).cue") == CV_OK && !there("PlayStation/Two/shared.bin"), "till the other is done");
	CK(!strcmp(slurp("PlayStation/Two/Two.m3u"), "\xEF\xBB\xBF" "Two (Disc 1).chd\r\nTwo (Disc 2).chd\r\n# note"), "whatever its case there");

	printf("a .zip\n");
	sh("mkdir -p %s/z/Sonic && cd %s/z && printf 'FILE \"t.bin\" BINARY\\n' > Sonic/s.cue && echo t > Sonic/t.bin && echo x > Sonic/s.sbi && echo n > readme.txt && zip -qr '%s/PlayStation/Sonic (USA).zip' . && rm -rf %s/z", R, R, R, R);
	sh("mkdir -p %s/z && cd %s/z && echo a > 'Ship (Disc 1).chd' && echo b > 'Ship (Disc 2).chd' && zip -qr '%s/Dreamcast/Ship.zip' . && rm -rf %s/z", R, R, R, R);
	sh("mkdir -p %s/z && cd %s/z && echo a > a.txt && zip -qr '%s/Dreamcast/Text.zip' . && rm -rf %s/z", R, R, R, R);
	CK(!find("Dreamcast", "Text.zip"), "one with no disc in it isn't a game");
	CK(find("PlayStation", "Sonic (USA).zip") && find("PlayStation", "Sonic (USA).zip")->kind == CV_ZIP, "one with a disc is");
	CK(work("PlayStation", "Sonic (USA).zip") == CV_OK && there("PlayStation/Sonic (USA).chd") && !there("PlayStation/Sonic (USA).zip"),
	   "unzipped and converted, under the .zip's name");
	CK(there("PlayStation/Sonic (USA).sbi"), "with its .sbi");
	CK(work("Dreamcast", "Ship.zip") == CV_OK && there("Dreamcast/Ship (Disc 1).chd") && there("Dreamcast/Ship (Disc 2).chd") && !there("Dreamcast/Ship.zip"),
	   "two discs that are .chd already: only unzipped, under their own names");

	/* every disc in it, however deep and in whatever kind: two of three were
	 * lost with the .zip (the review) */
	sh("mkdir -p %s/z/a/b/c && cd %s/z && printf 'FILE \"1.bin\" BINARY\n' > 'M (Disc 1).cue' && echo 1 > 1.bin && cp '../PlayStation/Plain.iso' 'M (Disc 2).iso' && printf 'FILE \"3.bin\" BINARY\n' > 'a/b/c/M (Disc 3).cue' && echo 3 > a/b/c/3.bin && zip -qr '%s/PlayStation/M.zip' . && mv %s/z %s/zm", R, R, R, R, R);
	CK(work("PlayStation", "M.zip") == CV_OK && there("PlayStation/M (Disc 1).chd") && there("PlayStation/M (Disc 2).chd") && there("PlayStation/M (Disc 3).chd"),
	   "three discs of two kinds, three folders down");
	sh("mkdir -p %s/z && cd %s/z && printf 'FILE \"1.bin\" BINARY\n' > d.cue && echo 1 > 1.bin && head -c 2000000 /dev/zero > other.bin && zip -qr '%s/PlayStation/L.zip' . && mv %s/z %s/zl", R, R, R, R, R);
	CK(work("PlayStation", "L.zip") == CV_MIXED && there("PlayStation/L.zip") && !there("PlayStation/L.chd"), "a disc's worth that no sheet names: left alone");
	sh("mkdir -p %s/z && cd %s/z && printf 'FILE \"1.bin\" BINARY\n TRACK 01 MODE1/2048\n' > d.cue && echo 1 > 1.bin && zip -qr '%s/PlayStation/K.zip' . && mv %s/z %s/zk", R, R, R, R, R);
	CK(work("PlayStation", "K.zip") == CV_KIND && there("PlayStation/K.zip"), "nor one whose .chd wouldn't play");
	sh("mkdir -p '%s/z/One' '%s/z/Two' && cd %s/z && for d in One Two; do printf '1\n1 0 4 2352 t.bin 0\n' > $d/disc.gdi; echo $d > $d/t.bin; done && zip -qr '%s/Dreamcast/Pair.zip' . && mv %s/z %s/zp", R, R, R, R, R, R);
	CK(work("Dreamcast", "Pair.zip") == CV_OK && there("Dreamcast/One.chd") && there("Dreamcast/Two.chd"), "two called disc.gdi: their folders' names");
	sh("mkdir -p '%s/z' && cd %s/z && printf '1\n1 0 4 2352 t.bin 0\n' > disc.gdi && printf 'FILE \"t.bin\" BINARY\n' > Name.cue && echo t > t.bin && zip -qr '%s/Dreamcast/Both.zip' . && mv %s/z %s/zb", R, R, R, R, R);
	CK(work("Dreamcast", "Both.zip") == CV_OK && there("Dreamcast/Both.chd") && !there("Dreamcast/Name.chd"), "one disc with two sheets: once");

	printf("a power cut, and a stop, in the last second\n");
	{
		char was[600], now[600];
		cv_item one;
		pid_t p;
		int st;

		put("PlayStation/Cut.cue", "FILE \"cut.bin\" BINARY\n"); put("PlayStation/cut.bin", "1"); put("PlayStation/Cut.m3u", "Cut.cue\n");
		sh("mkdir -p %s/PlayStation/" CV_WORK " && printf 'Cut.cue\\tCut.chd\\n' > %s/PlayStation/" CV_WORK "/finishing", R, R);
		CK(!cv_recover(R, "PlayStation", was, now, sizeof was) && there("PlayStation/Cut.cue") && there("PlayStation/cut.bin"), "cut before the .chd had its name: nothing is done");
		put("PlayStation/Cut.chd", "x");
		CK(cv_recover(R, "PlayStation", was, now, sizeof was) && !strcmp(was, "Cut.cue") && !strcmp(now, "Cut.chd"), "after: finished, and what became what is told");
		CK(!there("PlayStation/Cut.cue") && !there("PlayStation/cut.bin") && !strcmp(slurp("PlayStation/Cut.m3u"), "Cut.chd\n"), "the original gone, the playlist told");
		CK(cv_recover(R, "PlayStation", was, now, sizeof was), "and told again till it is cleared");
		cv_clean(R, "PlayStation");
		CK(!cv_recover(R, "PlayStation", was, now, sizeof was), "once");
		/* a playlist that can't be written, its tracks half gone: the .chd is
		 * the only whole copy, and was deleted (the review) */
		put("PlayStation/Half.cue", "FILE \"gone.bin\" BINARY\n"); put("PlayStation/Half.chd", "x"); put("PlayStation/O.m3u", "Other.chd\n");
		sh("mkdir -p %s/PlayStation/" CV_WORK " %s/PlayStation/O.m3u.new && printf 'Half.cue\\tHalf.chd\\n' > %s/PlayStation/" CV_WORK "/finishing", R, R, R);
		CK(cv_recover(R, "PlayStation", was, now, sizeof was) == -1 && there("PlayStation/Half.chd") && there("PlayStation/" CV_WORK "/finishing"), "what can't be finished yet keeps its .chd, and is tried again");
		sh("rmdir %s/PlayStation/O.m3u.new", R);
		CK(cv_recover(R, "PlayStation", was, now, sizeof was) == 1 && !there("PlayStation/Half.cue") && there("PlayStation/Half.chd"), "and is finished then");
		cv_clean(R, "PlayStation");
		put("PlayStation/End.cue", "FILE \"end.bin\" BINARY\n"); put("PlayStation/end.bin", "1");
		one = *find("PlayStation", "End.cue");
		tools("[ $1 = verify ] && { (sleep 0.02; kill -TERM $PPID) & }");
		if ((p = fork()) == 0) { int r = cv_work(R, &one, CD, open("/dev/null", O_WRONLY)); _exit(r); }
		waitpid(p, &st, 0);
		usleep(100000);
		CK(there("PlayStation/End.cue") ? there("PlayStation/end.bin") && !there("PlayStation/End.chd") : there("PlayStation/End.chd") && !there("PlayStation/end.bin"),
		   "stopped as it ends: all of one or all of the other");
		cv_clean(R, "PlayStation");
		tools("");
	}

	printf("when it goes wrong, the original is whole\n");
	put("PlayStation/Bad.cue", "FILE \"bad.bin\" BINARY\nREM BAD\n"); put("PlayStation/bad.bin", "1");
	CK(work("PlayStation", "Bad.cue") == CV_CHECK && there("PlayStation/Bad.cue") && there("PlayStation/bad.bin") && !there("PlayStation/Bad.chd"),
	   "a .chd that doesn't check");
	put("PlayStation/Fail.cue", "FILE \"f.bin\" BINARY\nREM FAIL\n"); put("PlayStation/f.bin", "1");
	CK(work("PlayStation", "Fail.cue") == CV_CONVERT && there("PlayStation/Fail.cue") && there("PlayStation/f.bin") && !there("PlayStation/Fail.chd"),
	   "a disc chdman can't read");
	sh("head -c 200 /dev/urandom > %s/r && cd %s && mkdir z && echo 'FILE \"t.bin\" BINARY' > z/q.cue && cat r > z/t.bin && cd z && zip -q0r ../PlayStation/Torn.zip . && cd .. && printf 'XXXX' | dd of=PlayStation/Torn.zip bs=1 seek=220 conv=notrunc 2>/dev/null; rm -rf z", R, R);
	CK(work("PlayStation", "Torn.zip") == CV_UNZIP && there("PlayStation/Torn.zip") && !there("PlayStation/Torn.chd"), "a damaged .zip");
	sh("cd %s && mkdir z && echo 'FILE \"t.bin\" BINARY' > z/q.cue && seq 90000 > z/t.bin && cd z && zip -q ../PlayStation/Torn2.zip * && cd .. && printf 'XXXXXX' | dd of=PlayStation/Torn2.zip bs=1 seek=90000 conv=notrunc 2>/dev/null; mv z z2", R);
	CK(work("PlayStation", "Torn2.zip") == CV_UNZIP && there("PlayStation/Torn2.zip"), "damaged where it is packed");
	/* and one that says it has less in it than it has: it would fill the card */
	sh("cd %s && cp -r z2 z3 && cd z3 && zip -q ../PlayStation/Bomb.zip * && python3 -c \"p='../PlayStation/Bomb.zip'; b=bytearray(open(p,'rb').read()); i=b.rfind(b'PK\\\\x01\\\\x02'); b[i+24:i+28]=(99).to_bytes(4,'little'); open(p,'wb').write(b)\"", R);
	CK(work("PlayStation", "Bomb.zip") == CV_UNZIP, "longer than it says");
	sh("cd %s && python3 -c \"import zipfile as z\nf=z.ZipFile('PlayStation/Out.zip','w'); f.writestr('../out.cue','x'); f.writestr('a/../../o.bin','x'); f.writestr('In.cue','FILE \\\\'t.bin\\\\' BINARY'); f.close()\"", R);
	(void)work("PlayStation", "Out.zip");
	CK(!there("out.cue") && !there("PlayStation/out.cue") && !there("o.bin") && !there("PlayStation/o.bin"), "nothing is unpacked outside its folder");
	it[0] = *find("PlayStation", "Plain.iso"); it[0].bytes = 1ull << 60;
	CK(cv_work(R, &it[0], CD, 1) == CV_FULL && there("PlayStation/Plain.iso"), "no room on the card: not begun");
	/* stopped in the middle: the player, an empty battery */
	tools("[ $1 = createcd ] && { echo half > \"$6\"; exec sleep 30; }");
	{
		cv_item one = *find("PlayStation", "Plain.iso");
		pid_t p = fork();

		if (p == 0) { setpgid(0, 0); cv_work(R, &one, CD, open("/dev/null", O_WRONLY)); _exit(0); }
		usleep(400000);
		kill(-p, SIGKILL);
		waitpid(p, NULL, 0);
		CK(there("PlayStation/Plain.iso") && !there("PlayStation/Plain.chd"), "stopped in the middle: the original is there, and no half .chd");
		CK(there("PlayStation/" CV_WORK), "(what it was at is left)");
		cv_clean(R, "PlayStation");
		CK(!there("PlayStation/" CV_WORK) && there("PlayStation/Plain.iso"), "till the next look clears it");
	}
	if (argc > 1 && access(argv[1], X_OK) == 0) {
		printf("with chdman itself\n");
		snprintf(CD, sizeof CD, "%s", argv[1]);
		sh("cd %s/PlayStation && head -c 2352000 /dev/urandom > real.bin && printf 'FILE \"real.bin\" BINARY\\n  TRACK 01 MODE2/2352\\n    INDEX 01 00:00:00\\n' > Real.cue && cp real.bin ../real.was", R);
		CK(work("PlayStation", "Real.cue") == CV_OK && there("PlayStation/Real.chd"), "a disc of chance is converted and checks");
		sh("cd %s && %s extractcd -i PlayStation/Real.chd -o r.cue -ob r.bin > /dev/null 2>&1 && cmp r.bin real.was && touch same", R, CD);
		CK(there("same"), "and comes back out byte for byte");
	}
	sh("rm -rf '%s'", R);
	printf("cdconv-check: %s\n", fails ? "FAILED" : "ok");
	return fails != 0;
}
