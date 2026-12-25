/* SPDX-License-Identifier: GPL-3.0-or-later */
/* ChaOS: when Deadcast lets a Brick Pro's speaker amplifier go (its
 * core/audio/audiostream.cpp, ampFollow): soon after the console's own start-up
 * sound, and as ever once the game plays. The first try (test image 4) was used
 * up by the silence before that sound, so the squelch after it stayed (the
 * maintainer, 2026-12-25). launcher-check.sh puts Deadcast's lines in amp.inc. */
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
typedef int16_t s16; typedef uint32_t u32; typedef uint64_t u64;
struct SoundFrame { s16 l, r; };
static u64 now;
static u64 getTimeMs() { return now; }
static std::string hold = "1500";
#define NOTICE_LOG(...) (void)0
namespace deadcast::device { static bool chaos() { return true; } }
static FILE *ampOpen(const char *, const char *how) { return *how == 'r' ? fmemopen(&hold[0], hold.size(), "r") : tmpfile(); }
static int ampPuts(const char *s, FILE *) { hold = s; return 0; }
#define fopen ampOpen
#define fputs ampPuts
#include "amp.inc"
static int bad;
static void ck(bool ok, const char *what) { if (!ok) { bad++; printf("  FAIL: %s (hold %s)\n", what, hold.c_str()); } }
static void play(int ms, s16 v) { SoundFrame f[512]; for (auto& x : f) x = { v, v }; for (u64 to = now + ms; now < to; now += 11) ampFollow(f, 512); }
int main()
{
	now = 5000;
	firstLoad(true);
	play(900, 0); ck(hold == "1500", "nothing before the first sound");
	play(500, 700); ck(hold == "100", "short from the console's start-up sound on");
	ampHold(false); play(20, 700); ck(hold == "100", "and again after the menu, which puts it back");
	play(7000, 20000); play(6000, 0); ck(hold == "100", "and through the silence after it");
	play(50, 3000); ck(hold == "1500", "as ever from the game's first sound");
	play(9000, 3000); play(700, 0); ck(hold == "1500", "and in every silence after"); play(100, 3000); play(5000, 0); ck(hold == "1500", "a long one too");
	firstLoad(true); play(400, 0); play(300, 5000); ck(hold == "100", "a game reset starts so again");
	play(11000, 5000); ck(hold == "1500", "for 10 s at most, with no silence to end it");
	firstLoad(true); play(300, 5000); play(400, 0); play(20, 5000); ck(hold == "1500", "one gap ends it: never off between two of a game's sounds twice");
	firstLoad(true); play(300, 5000); firstLoad(false); play(20, 0); ck(hold == "1500", "a state loaded ends it");
	play(3000, 5000); ck(hold == "1500", "for good");
	puts(bad ? "amp-check: FAILED" : "amp-check: ok");
	return bad != 0;
}
