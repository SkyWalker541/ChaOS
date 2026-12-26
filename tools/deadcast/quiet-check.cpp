/* ChaOS: Deadcast's own sound output (core/audio/audiobackend_sdl2.cpp) while
 * the launcher's music is heard: no sound device open, a Bluetooth headset
 * taking one player at a time, and the game still kept to time by it.
 * launcher-check.sh builds it, the rest of Deadcast stood in for. */
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <mutex>
#include "standin.h"
struct cResetEvent
{
	std::mutex m; std::condition_variable c; bool on = false;
	void Set() { std::lock_guard<std::mutex> l(m); on = true; c.notify_all(); }
	void Wait() { std::unique_lock<std::mutex> l(m); c.wait(l, [this] { return on; }); on = false; }
};
std::atomic<u32> audioFramesIn, audioFramesOut, audioFillPermille, audioUnderruns;
static void perfTrace(char) {}
static int opened, closed;
#include <SDL.h>
#define SDL_OpenAudioDevice(...) (opened++, SDL_OpenAudioDevice(__VA_ARGS__))
#define SDL_CloseAudioDevice(d) (closed++, SDL_CloseAudioDevice(d))
#define USE_SDL_AUDIO
#define INFO_LOG LOGS
#define DEBUG_LOG(...) ((void)0)
namespace config { static int AudioBufferSize = 2822; }
#include "backend.inc"

std::vector<AudioBackend *> *AudioBackend::backends;
static bool quietNow;
void setQuiet(bool on) { quietNow = on; }
bool isQuiet() { return quietNow; }
static int bad;
static void ck(bool ok, const char *what) { printf("%s %s\n", ok ? "ok  " : "FAIL", what); bad |= !ok; }
static double play(AudioBackend *b, double secs)
{
	static u32 frames[SAMPLE_COUNT];
	const auto t = std::chrono::steady_clock::now();
	for (int n = (int)(secs * 44100 / SAMPLE_COUNT); n > 0; n--) b->push(frames, SAMPLE_COUNT, true);
	return std::chrono::duration<double>(std::chrono::steady_clock::now() - t).count();
}

int main()
{
	AudioBackend *b = AudioBackend::getBackend((size_t)0);
	setQuiet(true);
	ck(b->init() && opened == 0, "quiet: it starts with no sound device");
	const double s = play(b, 1.5);
	ck(s > 1.2 && s < 1.7, "and still keeps the game to time");
	ck(audioFramesOut > 44100, "its sound taken as it comes");
	ck(audioFillPermille > 333, "and its buffer as full as with a device: no frame skipped for it (ta_ctx.cpp)");
	b->term(); b->term();
	ck(closed == 0, "nothing to close");
	setQuiet(false);
	const bool ok = b->init();
	ck(ok && opened == 1, "heard again: the device opened");
	play(b, 0.3);
	b->term();
	ck(closed == 1, "and let go");
	for (int i = 0; i < 40; i++) { setQuiet(i % 2 == 0); b->init(); if (i % 3) play(b, 0.02); b->term(); }
	ck(opened == 21 && closed == 21, "over and over");
	return bad;
}
