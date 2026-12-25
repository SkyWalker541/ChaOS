/* ChaOS: lbox.c's readers against LaunchBox's pages as they were on
 * 2026-11-19 (tools/fixtures/lbox). No network. */
#include "lbox.h"
#include "net.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

/* A stand-in LaunchBox for lbox_search: a page for the words it knows, "no
 * games" for the rest, and no answer from the g_down'th question on. */
static struct { const char *words, *page; } g_site[4];
static char g_asked[8][256];
static int g_nasked, g_down = 99;
/* a site that answers as late as it is let, on a clock that goes by it */
static int g_slow, g_waited;
int __wrap_clock_gettime(clockid_t c, struct timespec *t);
int __wrap_clock_gettime(clockid_t c, struct timespec *t)
{
	(void)c;
	t->tv_sec = 1000 + g_waited;
	t->tv_nsec = 0;
	return 0;
}
long net_request(const net_req *r, char *out, size_t outn, int *http)
{
	const char *q = strstr(r->url, "searchText=");
	const char *page = "<html>none</html>";
	int i;

	q = q ? q + 11 : "";
	if (g_slow) g_waited += r->timeout_s;
	if (g_nasked < 8) snprintf(g_asked[g_nasked], sizeof g_asked[0], "%s", q);
	if (++g_nasked >= g_down) { *http = 0; return -1; }
	for (i = 0; i < 4; i++) if (g_site[i].words && !strcmp(g_site[i].words, q)) page = g_site[i].page;
	*http = 200;
	return snprintf(out, outn, "%s", page);
}
#define CARD(id, title, plat) "<a href=\"/games/details/" #id "-x\"><h3>" title "</h3><p>" plat "</p></a>"
static int search(const char *words, const char *tag, lbox_game *g, int max)
{
	g_nasked = 0;
	return lbox_search(words, tag, g, max);
}
void net_urlencode(const char *in, char *out, size_t outn) { snprintf(out, outn, "%s", in); }

static int fails;
#define CHECK(c, what) do { if (!(c)) { printf("FAIL: %s\n", what); fails++; } } while (0)

static char *slurp(const char *p)
{
	FILE *f = fopen(p, "rb");
	long n;
	char *b;
	if (!f) { perror(p); exit(2); }
	fseek(f, 0, SEEK_END); n = ftell(f); rewind(f);
	b = malloc((size_t)n + 1);
	if (fread(b, 1, (size_t)n, f) != (size_t)n) exit(2);
	b[n] = 0; fclose(f);
	return b;
}

int main(void)
{
	lbox_game g[10];
	lbox_image im[40];
	char *h = slurp("tools/fixtures/lbox/results.html");
	int n = lbox_parse_results(h, g, 10), i;

	CHECK(n == 3, "three games");
	CHECK(g[0].id == 140732 && !strcmp(g[0].title, "Pok\xc3\xa9mon Chaos 2"), "first: id, and its title decoded");
	CHECK(!strcmp(g[0].platform, "Nintendo Game Boy Advance"), "first: platform");
	CHECK(g[1].id == 2243 && !strcmp(g[1].title, "Pok\xc3\xa9mon Emerald Version"), "second");
	CHECK(!strcmp(g[2].title, "Freezai's Mountain & More") && !strcmp(g[2].platform, "Nintendo Game Boy"), "entities");
	free(h);

	h = slurp("tools/fixtures/lbox/images-2243.html");
	n = lbox_parse_images(h, im, 40, NULL);
	printf("lbox: %d cover pictures for Pokemon Emerald\n", n);
	CHECK(n >= 3, "some cover pictures");
	CHECK(n > 0 && !strcmp(im[0].kind, "Box - Front") && !strcmp(im[0].region, "North America"),
	      "a North American box front first");
	CHECK(n > 0 && !strncmp(im[0].url, "https://images.launchbox-app.com/", 33), "its picture's address");
	CHECK(n > 0 && im[0].thumb[0], "and a thumbnail");
	for (i = 0; i < n; i++) {
		CHECK(strcmp(im[i].kind, "Box - Back") && strncmp(im[i].kind, "Screenshot - Gameplay", 21) &&
		      strncmp(im[i].kind, "Clear Logo", 10), "no backs, gameplay or logos");
		if (i < 6) printf("  %s (%s)\n", im[i].kind, im[i].region);
	}
	n = lbox_parse_images(h, im, 40, "Germany");
	CHECK(n > 0 && !strcmp(im[0].region, "Germany"), "a preferred region first");
	CHECK(lbox_platform("gba") && !strcmp(lbox_platform("gba"), "Nintendo Game Boy Advance"), "gba's platform");
	free(h);
	/* A card's file name has " - " where the title has a colon, and
	 * LaunchBox finds nothing by it ("RayCrisis - Series Termination", a
	 * tester, 2026-12-23): asked for both ways, as some titles have a dash. */
	g_site[0].words = "RayCrisis: Series Termination";
	g_site[0].page = CARD(5, "RayCrisis: Series Termination", "Sony Playstation");
	n = search("RayCrisis - Series Termination", "PS", g, 10);
	CHECK(n == 1 && g[0].id == 5, "a dash for a colon: found");
	CHECK(g_nasked == 2 && !strcmp(g_asked[0], "RayCrisis - Series Termination"), "as typed first, then the colon");
	g_site[1].words = "RayCrisis - Series Termination";
	g_site[1].page = CARD(9, "Ray Tracers", "Sony Playstation") CARD(5, "RayCrisis: Series Termination", "Sony Playstation 2");
	g_site[0].page = CARD(5, "RayCrisis: Series Termination", "Sony Playstation 2") CARD(6, "RayCrisis: Series Termination", "Sony Playstation");
	n = search("RayCrisis - Series Termination", "PS", g, 10);
	CHECK(g_nasked == 2 && n == 3 && g[0].id == 6, "the title found as typed, on another console: the colon still asked for");
	g_site[1].page = CARD(9, "Ray Tracers", "Sony Playstation");
	n = search("RayCrisis - Series Termination", "PS", g, 10);
	CHECK(g_nasked == 2 && n == 3 && g[0].id == 6 && g[1].id == 9 && g[2].id == 5,
	      "others found as typed: asked again, this console's first, the title itself before others, none twice");
	g_site[0].words = "Bust-A-Move - Special";
	g_site[0].page = CARD(7, "Bust-A-Move - Special", "Sony Playstation");
	n = search("Bust-A-Move - Special", "PS", g, 10);
	CHECK(n == 1 && g[0].id == 7, "a title that has a dash is found as it is");
	/* two games that differ by the dash and the colon alone: both listed */
	g_site[1].words = "Bust-A-Move: Special";
	g_site[1].page = CARD(12, "Bust-A-Move: Special", "Sony Playstation") CARD(7, "Bust-A-Move - Special", "Sony Playstation");
	n = search("Bust-A-Move - Special", "PS", g, 10);
	CHECK(g_nasked == 2 && n == 2 && g[0].id == 7 && g[1].id == 12, "one with a dash and one with a colon: both, each once");
	g_site[1].words = NULL;
	g_site[0].words = "The Legend of Zelda: A Link to the Past";
	g_site[0].page = CARD(8, "The Legend of Zelda: A Link to the Past", "Super Nintendo Entertainment System");
	n = search("Legend of Zelda, The - A Link to the Past", "SFC", g, 10);
	CHECK(n == 1 && g[0].id == 8 && g_nasked == 2, "\", The\" goes back to the front");
	g_site[0].words = "Obscure Game";
	g_site[0].page = CARD(11, "Obscure Game", "Arcade");
	n = search("Obscure Game - Wrong Subtitle", "PS", g, 10);
	CHECK(n == 1 && g_nasked == 3, "nothing by either: the title before the dash");
	n = search("Nothing At All", "PS", g, 10);
	CHECK(n == 0 && g_nasked == 1, "no dash and nothing found: asked once");
	g_down = 1;
	CHECK(search("A - B", "PS", g, 10) == -1, "no answer: said so");
	g_down = 2;
	CHECK(search("A - B", "PS", g, 10) == -1, "nothing, then no answer: not called nothing found");
	g_site[1].words = "A - B";
	CHECK(search("A - B", "PS", g, 10) == 2, "something, then no answer: what was found");
	g_down = 99;

	/* the console beside a title, short */
	CHECK(!strcmp(lbox_short("Super Nintendo Entertainment System"), "SNES") && !strcmp(lbox_short("Sony Playstation"), "PS1") &&
	      !strcmp(lbox_short("Nintendo Game Boy Advance"), "GBA") && !strcmp(lbox_short("Arcade"), "Arcade"), "short names");
	CHECK(!strcmp(lbox_short("Microsoft Xbox 360"), "Xbox 360") && !strcmp(lbox_short("Nintendo Wii U"), "Wii U"), "its maker's off");
	CHECK(strlen(lbox_short("Some Console Nobody Has Heard Of")) < LBOX_SHORT, "an unlisted long one cut");
	CHECK(!strcmp(lbox_short("Fourteen byte\xc3\xa9\xc3\xa9"), "Fourteen byte\xc3\xa9"), "and at a whole letter");
	CHECK(!strcmp(lbox_short(""), "") && !strcmp(lbox_short(NULL), ""), "none is none");

	/* no button is answered while a question is out: twenty seconds for them
	 * all, where three slow answers took forty-five */
	memset(g_site, 0, sizeof g_site);
	g_down = 99;
	g_slow = 1;
	g_waited = 0;
	CHECK(search("Alpha - Beta", "PS", g, 10) == 0 && g_nasked == 2 && g_waited <= 20, "a slow site: twenty seconds at most");
	g_slow = 0;
	printf(fails ? "lbox: %d FAILED\n" : "lbox: all passed\n", fails);
	return fails != 0;
}
