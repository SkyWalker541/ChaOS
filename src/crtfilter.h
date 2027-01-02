#ifndef CHAOS_CRTFILTER_H
#define CHAOS_CRTFILTER_H
/* ChaOS: Appearance > CRT Filter: a television's screen over the launcher's own,
 * never over a game, a port or PICO-8 (the maintainer, 2027-01-02).
 *
 * One picture the size of the screen, which each frame is multiplied by as it is
 * shown: its lines, its phosphors and its dark corners. Worked out in light, not
 * in numbers, and evened out so that a grey is as light with it as without; what
 * is white already can only lose a little. No SDL here. */
#include <stdbool.h>
#include <stdint.h>

enum { CRT_OFF, CRT_LINES, CRT_GRILLE, CRT_PHOSPHOR, CRT_ARCADE, CRT_LOOKS };

/* What a look is made of, each the player's to set, in steps that were each tried
 * (the maintainer, 2027-01-02: steps that look right and leave words alone;
 * tools/crtfilter-check.c holds every mix of them to it) */
typedef struct {
	int lines;       /* how dark between them, of CRT_STEP */
	int line_size;   /* of CRT_LINE_SIZE */
	int mask;        /* how strong its stripes, dots or slots, of CRT_STEP */
} crt_set;

typedef struct {
	const char *id, *name, *hint;
	const char *mask;            /* what its stripes are called; NULL, it has none */
	int         dot;             /* pixels to a color */
	crt_set     usual;
} crt_look;

#define CRT_STEPS      3         /* Light, Medium, Strong */
#define CRT_LINE_SIZES 3
#define CRT_CORNERS    4
#define CRT_BRIGHTS    3
#define CRT_BRIGHT_USUAL 1
typedef struct { const char *name; int v; } crt_step;
extern const crt_look CRT_LOOK[CRT_LOOKS];
extern const char *const CRT_STEP[CRT_STEPS];
extern const crt_step CRT_LINE_SIZE[CRT_LINE_SIZES], CRT_CORNER[CRT_CORNERS], CRT_BRIGHT[CRT_BRIGHTS];

int crt_look_of(const char *id);                      /* CRT_OFF when it is none */

/* The picture, w x h of ARGB8888, `pitch` in bytes: a part of 255 is twice itself,
 * so 128 leaves a color as it is and 255 is the lightest, about 2 */
#define CRT_ONE 127.5f
/* with no dark corners, the picture is this many of its own lines over and over */
#define CRT_REPEATS 24
void crt_make(uint32_t *px, int w, int h, int pitch, int look, const crt_set *s, int corners, int bright);

/* `from` through the picture into `to`, `n` pixels, opaque: what the GPU does, for
 * the pictures the CPU puts on the panel itself (Dreamcast's menus, a port's) */
void crt_through(uint32_t *to, const uint32_t *from, const uint32_t *picture, int n);

#endif
