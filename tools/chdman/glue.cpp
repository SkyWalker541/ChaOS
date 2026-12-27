// ChaOS: what chdman wants of MAME's build and desktop code, without either:
// its version, and the environment (osdlib_unix.cpp, which needs SDL's
// clipboard for a program that has none)
#include <cstdlib>
extern const char build_version[];
extern const char bare_build_version[];
extern const char bare_vcs_revision[];
const char build_version[] = "0.273 (mame0273, ChaOS)";
const char bare_build_version[] = "0.273";
const char bare_vcs_revision[] = "mame0273";
const char *osd_getenv(const char *name) { return std::getenv(name); }
