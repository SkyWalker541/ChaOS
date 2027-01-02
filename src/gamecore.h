/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef CHAOS_GAMECORE_H
#define CHAOS_GAMECORE_H

#include <stdbool.h>

/* ChaOS: core options for one game, sent after its folder's (platform.c's
 * coreopt.<tag>.*), so they win.
 *
 * THE MACHINE A GAME BOY GAME PLAYS ON. Game Boy and Game Boy Color are one
 * core here (mGBA), and their folders take each other's files (systems.cfg),
 * because homebrew - GB Studio's especially - names them as it likes. So the
 * cartridge decides, as it does on real hardware: header byte 0x143 with its
 * top bit set (0x80, made for the Color; 0xC0, made only for it) plays on a
 * Game Boy Color, in its own colors, and anything else plays on a Game Boy, as
 * it was meant to - never colorized by a Color's or a Super Game Boy's
 * palettes. The folder still decides the shelf's settings, shader, overlay and
 * buttons. A .zip is looked into: its first Game Boy file, inflated as far as
 * the header.
 *
 * PT SKYWALKER541'S CORE SETTINGS. The shader is tuned with the emulator set
 * a certain way (its README's "Emulator core settings", for Gambatte and
 * SameBoy on the Game Boys and mGBA on the GBA; here all mGBA), by the
 * shader's own Game System:
 *
 *     1 Game Boy / Pocket   color correction off, interframe blending off,
 *                           and no colorization: the grayscale palette
 *     2 Game Boy Color      color correction GBC, blending off
 *     3 GBA SP              color correction GBA, blending Smart
 *     4 GBA (original)      color correction GBA, blending LCD ghosting
 *     0 Manual              nothing set
 *
 * With PT not in use (off, another shader, its lcd3x style) the same options
 * are stated at mGBA's own defaults - off, off, and the folder's palette - so
 * a game changed in the in-game menu goes back as it should.
 *
 * None of these needs a restart: mGBA reads color correction, blending and
 * the palette again whenever an option changes (its retro_run, built 16-bit
 * 5:6:5 as ChaOS's is), so a change in the in-game menu shows at once. Only
 * the machine (mgba_gb_model) is read at load, and that never changes while
 * a game plays. */

#define GC_MAX 6
#define GC_LEN 64

/* PT's Game System when PT SkyWalker541 is the shader in use, else -1 */
int gc_options(const char *tag, const char *rom, int pt_system, char out[GC_MAX][GC_LEN]);

/* ChaOS: what the console's look asks of its core, after gc_options' `n`:
 * a PlayStation with a look too heavy for Auto (look.h, look_heavy) draws on
 * PCSX's main thread, its threaded rendering off; otherwise on, src/db.c's
 * default, so turning the shader off in the game's menu puts it back. What
 * broke: with crt-lottes-fast, 21-22 ms of a PAL game's 20 ms frame even at
 * Performance, PCSX's GPU thread now and then hadn't finished when the frame
 * was handed over, and a half-drawn frame flashed (the maintainer's Brick
 * Pro, Colin McRae Rally 2.0, 2026-12-10). On the main thread a frame is
 * whole when it is handed over. Returns the new count. */
int gc_look_options(const char *tag, int heavy_look, char out[GC_MAX][GC_LEN], int n);

/* The cartridge's header byte 0x143 (its Color flag), read from the file or
 * from inside a .zip; -1 if it can't be read */
int gc_cgb_flag(const char *rom);

/* ChaOS: whether a Neo Geo Pocket cartridge is made for the Color, as Beetle
 * NeoPop plays it: 0x80 for Color, 0 for mono (header byte 0x23, mode, after
 * the core's three overrides), from the file, the first Neo Geo Pocket file in
 * a .zip or the largest in a .7z; -1 if it can't be read or its header isn't
 * SNK's */
int gc_ngp_color(const char *rom);

/* ChaOS: whether a TurboGrafx game is a SuperGrafx's, which the shelf's core
 * can't play (a white screen, 2027-01-01) and Beetle SuperGrafx can: one of the
 * five made for it, by its contents, as they are usually named .pce, in a .zip
 * or .7z too; or any other named .sgx (a translation). Darius Plus plays on
 * both, so it stays where its save states are. */
bool gc_supergrafx(const char *rom);
#define SUPERGRAFX_CORE "mednafen_supergrafx"

#endif
