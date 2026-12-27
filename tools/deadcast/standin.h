/* What Deadcast's launcher.cpp needs of the rest of Deadcast, stood in for, so
 * the lines it speaks with ChaOS's launcher are checked with no GPU, disc or
 * BIOS (tools/launcher-check.py; launcher-game.cpp is the game). Each of its
 * includes is a file with only this in it, made by the check. */
#pragma once
#include <cstdint>
#include <map>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>
#include <time.h>
#include <stdio.h>
#include <string.h>
typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32; typedef uint64_t u64; typedef int16_t s16;
struct FlycastException : std::runtime_error { using std::runtime_error::runtime_error; };
#define LOGS(cat, ...) (fprintf(stderr, __VA_ARGS__), fputc('\n', stderr))
#define ERROR_LOG LOGS
#define WARN_LOG LOGS
#define NOTICE_LOG LOGS
inline u64 getTimeMs() { timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1000ull + t.tv_nsec / 1000000; }

extern int moment;		// all this game's state
struct GraphicsContext
{
	struct Corner { std::vector<u32> pixels; int width = 0, height = 0; bool right = false; int bottom = 0, left = 0; };
	static GraphicsContext *Instance() { static GraphicsContext c; return &c; }
	void drainFrames() {}
	void present() {}
	unsigned long long framesShown();
};
struct Renderer { bool GetLastFrame(std::vector<u8>& rgb, int& w, int& h); };
extern Renderer *renderer;
struct Serializer
{
	int *to = nullptr;
	Serializer() {}
	Serializer(void *p, size_t) : to((int *)p) {}
	size_t size() const { return sizeof(int); }
};
struct Deserializer { const int *from; Deserializer(const void *p, size_t) : from((const int *)p) {} };
inline void dc_serialize(Serializer& s) { if (s.to) *s.to = moment; }
struct Emulator { void loadstate(Deserializer& d) { moment = *d.from; } void start(); void stop(); };
extern Emulator emu;
bool dc_savestateAllowed();
void dc_savestate(int);
void dc_loadstate(int);
namespace hostfs { extern std::string statePath; inline std::string getVmuPath(const char *, bool) { return getenv("GAME_VMU") ? getenv("GAME_VMU") : "/nonexistent"; } }
extern u32 kcode[4]; extern u16 lt[4], rt[4]; extern s16 joyx[4], joyy[4];
void setDpadStick(bool on);
void firstLoad(bool on);
void setQuiet(bool on);
bool isQuiet();
struct Settings { struct { bool fastForwardMode = false; } input; struct { std::string gameId; } content; }; extern Settings settings;
namespace config
{
template<typename T> struct Option
{
	T value; bool saved = false;
	Option(T v) : value(v) {}
	T get() const { return value; }
	operator T() const { return value; }
	void set(T v) { value = v; }
	void save() { saved = true; fprintf(stderr, "kept\n"); }
};
extern Option<bool> ThreadedAudio; extern Option<int> Sh4Clock;
}
namespace aica { inline void applyThreadedAudio() {} }
namespace deadui::options
{
struct Setting { const char *section, *key, *name, *desc; std::vector<std::pair<const char *, int>> choices; bool flag; int fallback; };
struct Page { const char *name, *desc; std::vector<Setting> settings; };
const std::vector<Page>& pages();
}
namespace deadcast::rows { struct Bound { config::Option<bool> *flag = nullptr; config::Option<int> *number = nullptr; }; Bound option(const deadui::options::Setting&); }
namespace deadcast::device { inline bool chaos() { return true; } constexpr u32 PadUp = 256; }
namespace deadcast::shaders { inline void save() {} inline bool remove(std::string&) { return true; } }
namespace deadcast::codecache { inline void recompile() { fprintf(stderr, "recompiled\n"); } }
namespace deadcast::discs
{
bool changeable(); std::vector<std::string> names(); int picked(); void pick(int); void menuClosed(bool); bool changing();
bool stateSaved(const std::string&, std::string&); std::string stateRecord(const std::string&); bool beforeLoad(const std::string&, std::string&);
}
