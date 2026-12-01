/* NetHack 1.3d on the RP6502: the XRAM map. Every XRAM address the game
 * uses is defined here, so that two users cannot take the same bytes.
 *
 * XRAM is 64 KB that the 6502 reaches only through the RIA portals; it
 * cannot hold code. Portal 1 belongs to the overlay manager, so the game
 * uses portal 0 only.
 *
 *   $0000-$0FFF  overlay directory, 8 bytes per overlay (ovlpack.py,
 *                sys/rp6502/ovl/ovlload.c)
 *   $1000-$1DBF  level map: COLNO x ROWNO cells of 2 bytes (rm.h, rplev.c)
 *   $1DC0-$1DC1  the cell that stands for every position off the map
 *   $1DC2-$EFFF  free
 *   $F000-$FFFF  overlay descriptor cache (sys/rp6502/ovl/ovlrt.s)
 */
#ifndef RPXRAM_H
#define RPXRAM_H

/* Overlay runtime; the values are the packer's defaults. */
#define OVL_DIR_XRAM	0x0000
#define OVL_DIR_XRAM_END 0x1000
#define OVL_DESC_XRAM	0xF000

/* Level map: cell (x,y) is 2 bytes at LEVL_XRAM_ADDR + (y*COLNO + x) * 2. */
#define LEVL_XRAM_ADDR	0x1000
#define LEVL_XRAM_CELL	2
#define LEVL_XRAM_SIZE	(COLNO * ROWNO * LEVL_XRAM_CELL)
#define LEVL_XRAM_SINK	(LEVL_XRAM_ADDR + LEVL_XRAM_SIZE)
#define LEVL_XRAM_END	(LEVL_XRAM_SINK + LEVL_XRAM_CELL)

/* First free XRAM address. */
#define FREE_XRAM_ADDR	LEVL_XRAM_END

#endif /* RPXRAM_H */
