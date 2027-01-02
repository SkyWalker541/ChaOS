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

/* What a look is made of, each the player's to set; a look has its own */
typedef struct {
	int lines;       /* how dark between them, of 100 */
	int line_size;   /* of CRT_LINE_SIZE */
	int mask;        /* how strong its stripes, dots or slots, of 100 */
	int mask_size;   /* 0 fine: a pixel to a color; 1 large: two */
} crt_set;

typedef struct {
	const char *id, *name, *hint;
	const char *mask;            /* what its stripes are called; NULL, it has none */
	crt_set     usual;
} crt_look;

#define CRT_LINE_SIZES 3
extern const crt_look CRT_LOOK[CRT_LOOKS];
extern const struct crt_size { const char *name; int px; } CRT_LINE_SIZE[CRT_LINE_SIZES];

int crt_look_of(const char *id);                      /* CRT_OFF when it is none */
int crt_step(int now, int d, int least, int most);    /* by 10, and round */

/* The picture, w x h of ARGB8888, `pitch` in bytes: a part of 255 is twice itself,
 * so 128 leaves a color as it is and 255 is the lightest, about 2. Corners of 100;
 * bright 100 is as light as with no filter. */
#define CRT_ONE 127.5f
void crt_make(uint32_t *px, int w, int h, int pitch, int look, const crt_set *s, int corners, int bright);

#endif
