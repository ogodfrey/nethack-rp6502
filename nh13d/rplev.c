/* NetHack 1.3d on the RP6502: the level map kept in XRAM (see rm.h).
 *
 * Cell (x,y) is two bytes at LEVL_XRAM_ADDR + (y*COLNO + x) * 2: the flags
 * byte (typ in bits 0-4, new, seen, lit) and then scrsym. The functions
 * whose names start with __ are called for every use of the map, so they
 * must be resident: the overlay packer keeps names that start with __ out
 * of the overlays. Keep them small, and do not give this file static
 * functions (the packer would put those in an overlay).
 *
 * Each access sets ADDR0 itself and so does not depend on STEP0. Portal 1
 * is left alone: it belongs to the overlay manager.
 */
#include "hack.h"

#ifdef LEVL_XRAM
#include <rp6502.h>
#include "rpxram.h"

_Static_assert(LEVL_XRAM_ADDR >= OVL_DIR_XRAM_END,
	"the level map overlaps the overlay directory in XRAM");
_Static_assert(LEVL_XRAM_END <= OVL_DESC_XRAM,
	"the level map overlaps the overlay descriptor cache in XRAM");
_Static_assert(THRONE <= RM_TYP, "a level type does not fit the typ bits");

_Static_assert(ROWNO == 22, "rowlo[] and rowhi[] need an entry for each row");
_Static_assert(COLNO * LEVL_XRAM_CELL <= 256, "x * 2 must fit a byte");

/* XRAM address of the first cell of each row, low and high bytes: a 16-bit
 * multiplication for every use of the map would cost more time than these
 * 44 bytes are worth. */
#define ROWADDR(y) (LEVL_XRAM_ADDR + (y) * COLNO * LEVL_XRAM_CELL)
#define ROWTAB(part) { \
	part(0), part(1), part(2), part(3), part(4), part(5), part(6), \
	part(7), part(8), part(9), part(10), part(11), part(12), part(13), \
	part(14), part(15), part(16), part(17), part(18), part(19), part(20), \
	part(21) }
#define ROWLO(y) (ROWADDR(y) & 0xff)
#define ROWHI(y) (ROWADDR(y) >> 8)
static const unsigned char rowlo[ROWNO] = ROWTAB(ROWLO);
static const unsigned char rowhi[ROWNO] = ROWTAB(ROWHI);

/* The cell at (x,y). A position off the map gets the one cell kept for
 * that purpose, so that a stray index cannot reach the rest of XRAM (with
 * the array it would have reached the neighbouring variables). */
rmref
__rm_at(unsigned char x, unsigned char y)
{
	if(x >= COLNO || y >= ROWNO)
		return(LEVL_XRAM_SINK);
	return(((unsigned) rowhi[y] << 8) + rowlo[y] + (unsigned char) (x << 1));
}

unsigned char
__rm_flags(rmref r)
{
	RIA.addr0 = r;
	return(RIA.rw0);
}

/* Replace the flag bits selected by mask. */
void
__rm_setf(rmref r, unsigned char mask, unsigned char bits)
{
	unsigned char f;

	RIA.addr0 = r;
	f = RIA.rw0;
	RIA.addr0 = r;
	RIA.rw0 = (f & ~mask) | (bits & mask);
}

char
__rm_scrsym(rmref r)
{
	RIA.addr0 = r + 1;
	return(RIA.rw0);
}

void
__rm_setsym(rmref r, char c)
{
	RIA.addr0 = r + 1;
	RIA.rw0 = c;
}

/* Zero the whole map and the off-map cell. XRAM holds no defined data at
 * power-up, and a new level starts from an empty map. */
void
lev_clear(void)
{
	register unsigned n = LEVL_XRAM_END - LEVL_XRAM_ADDR;

	RIA.addr0 = LEVL_XRAM_ADDR;
	RIA.step0 = 1;
	do
		RIA.rw0 = 0;
	while(--n);
}
#endif /* LEVL_XRAM */
