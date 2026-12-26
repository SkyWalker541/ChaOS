/* A game for Deadcast's launcher.cpp to be the launcher's side of: its state
 * is one number, counted up at each frame; two discs. Standard input is the
 * pad: "<button> <1|0>", or a chord by its name. What it does is told on
 * standard output. See standin.h. */
#include "standin.h"
#include "launcher.h"
#include <poll.h>
#include <unistd.h>
#include <sys/stat.h>

using namespace deadcast;
int moment = 1000;
static bool running;
static int inDrive = 1, disc = 0;
bool dcSavestateOk;
Emulator emu; Settings settings; static Renderer theRenderer; Renderer *renderer = &theRenderer;
u32 kcode[4]; u16 lt[4], rt[4]; s16 joyx[4], joyy[4];
std::string hostfs::statePath;
config::Option<bool> config::ThreadedAudio(true); config::Option<int> config::Sh4Clock(200);
static config::Option<int> region(1); static config::Option<bool> showFps(true);
#define SAY(...) (printf(__VA_ARGS__), putchar('\n'), fflush(stdout))
void Emulator::start() { running = true; }
void Emulator::stop() { running = false; }
unsigned long long GraphicsContext::framesShown() { return getenv("GAME_STILL") ? 0 : moment; }
bool dc_savestateAllowed() { return true; }
void firstLoad(bool on) { SAY("console's start %d", on); }
static bool quiet;
void setQuiet(bool on) { quiet = on; SAY("quiet %d while %s", on, running ? "running" : "stopped"); }
bool isQuiet() { return quiet; }
void setDpadStick(bool on) { SAY("dpadstick %d", on); }
void dc_savestate(int)
{
	FILE *f = fopen(hostfs::statePath.c_str(), "wb");
	if (!f) return;
	SAY("saved while %s", running ? "running" : "stopped");
	dcSavestateOk = fwrite(&moment, 4, 1, f) == 1;
	fclose(f);
}
void dc_loadstate(int)
{
	FILE *f = fopen(hostfs::statePath.c_str(), "rb");
	int m = 0;
	if (!f) return;
	SAY("loaded while %s", running ? "running" : "stopped");
	if (fread(&m, 4, 1, f) == 1 && m >= 1000) { moment = m; dcSavestateOk = true; }
	else moment = -1;		// one that is no state spoils the game halfway in
	fclose(f);
}
bool Renderer::GetLastFrame(std::vector<u8>& rgb, int& w, int& h)
{
	w = 640; h = 480; rgb.resize(w * h * 3);
	for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) { u8 *p = &rgb[(y * w + x) * 3]; p[0] = x / 3; p[1] = y / 2; p[2] = (x / 40 + y / 40) % 2 * 120; }
	if (showFps) for (int y = 440; y < h; y++) for (int x = 0; x < 100; x++) memset(&rgb[(y * w + x) * 3], 255, 3);
	return true;
}
const std::vector<deadui::options::Page>& deadui::options::pages()
{
	static const std::vector<Page> p { { "Console", "", {
		{ "config", "Region", "Region", "Applies on restart.", { { "Japan", 0 }, { "USA", 1 }, { "Europe", 2 }, { "Default", 3 } }, false, 3 },
		{ "config", "Sh4Clock", "SH-4 CPU Frequency", "Overclock. Can smooth some games.", { { "Default", 200 }, { "240 MHz", 240 } }, false, 200 } } },
		{ "Emulator", "", { { "aica", "ThreadedAudio", "Threaded Audio", "Turning off can fix some games.", { { "Off", 0 }, { "On", 1 } }, true, 1 },
			{ "rend", "rend.ShowFPS", "Show FPS", "Frame rate overlay.", { { "Off", 0 }, { "On", 1 } }, true, 0 } } } };
	return p;
}
rows::Bound rows::option(const deadui::options::Setting& s)
{
	Bound b;
	if (!strcmp(s.key, "Region")) b.number = &region;
	else if (!strcmp(s.key, "Sh4Clock")) b.number = &config::Sh4Clock;
	else if (!strcmp(s.key, "rend.ShowFPS")) b.flag = &showFps;
	else b.flag = &config::ThreadedAudio;
	return b;
}
bool discs::changeable() { return !getenv("GAME_ONE_DISC"); }
std::vector<std::string> discs::names() { return { "Disc 1", "Disc 2" }; }
int discs::picked() { return disc; }
void discs::pick(int i) { disc = i; }
void discs::menuClosed(bool to) { if (to) inDrive = disc + 1; disc = inDrive - 1; SAY("disc %d", inDrive); }
bool discs::changing() { return false; }
std::string discs::stateRecord(const std::string& s) { return s + ".disc"; }
bool discs::stateSaved(const std::string& s, std::string&) { FILE *f = fopen((s + ".disc").c_str(), "w"); if (!f) return false; fprintf(f, "T-0001 %d/2\n", inDrive); return fclose(f) == 0; }
bool discs::beforeLoad(const std::string& s, std::string& e)
{
	char p[32]; int n = 1, c = 0;
	if (FILE *f = fopen((s + ".disc").c_str(), "r")) { int k = fscanf(f, "%31s %d/%d", p, &n, &c); fclose(f); if (k != 3) { e = "damaged"; return false; } }
	inDrive = n; disc = n - 1; SAY("disc %d", inDrive); return true;
}
static void press(void *, u32 code, bool down) { SAY("%s %u", down ? "down" : "up", code); }

int main(int argc, char **argv)
{
	setvbuf(stdin, nullptr, _IONBF, 0);
	if (const char *id = getenv("GAME_ID")) settings.content.gameId = id;
	launcher::start();
	if (argc > 1 && !strcmp(argv[1], "--broken")) { usleep(300000); launcher::failed("not a disc"); launcher::stop(); return 1; }
	usleep(300000);
	launcher::loaded(); emu.start(); launcher::started();
	SAY("moment %d", moment);
	for (;;)
	{
		launcher::Result r = launcher::paused() ? launcher::frame() : launcher::playing();
		if (launcher::paused() ? false : r == launcher::Result::Resume && !running) emu.start();
		else if (r == launcher::Result::Resume && !launcher::paused() && running) { emu.stop(); if (!launcher::pause()) emu.start(); }
		if (r == launcher::Result::Quit) break;
		if (r == launcher::Result::Restart) { emu.stop(); moment = 1000; launcher::loaded(); emu.start(); launcher::started(); SAY("restarted"); }
		if (!launcher::paused()) launcher::turbo(press, nullptr);
		GraphicsContext::Corner c; bool shown;
		if (launcher::notice(c, shown)) SAY(shown ? "notice %dx%d" : "no notice", c.width, c.height);
		if (running) moment++;
		pollfd p { 0, POLLIN, 0 };
		if (poll(&p, 1, 16) > 0)
		{
			char b[64] = ""; int n, d;
			if (!fgets(b, sizeof b, stdin)) { for (;;) { pollfd q { 0, 0, 0 }; (void)q; close(0); break; } }
			else if (!strcmp(b, "menu\n")) { emu.stop(); if (!launcher::pause()) { emu.start(); SAY("nobody"); } }
			else if (!strcmp(b, "quit\n")) launcher::quit();
			else if (!strcmp(b, "ff\n")) launcher::fastForward();
			else if (!strcmp(b, "moment\n")) SAY("moment %d", moment);
			else if (!strcmp(b, "die\n")) _exit(9);
			else if (sscanf(b, "stick %d %d", &n, &d) == 2) launcher::stickAsDpad(n, d, press, nullptr);
			else if (sscanf(b, "%d %d", &n, &d) == 2) launcher::button(n, d, press, nullptr);
			else { b[strcspn(b, "\n")] = 0; launcher::hotkey(b); }
		}
	}
	launcher::stop();
	return 0;
}
