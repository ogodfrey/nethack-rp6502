/* NetHack RP6502 XRAM map. Each XRAM address the port uses is defined here.
 * CMakeLists.txt reads MONS_XRAM_ADDR and OBJS_XRAM_ADDR from this file to
 * place the table images, so keep each definition on one line in this form.
 *
 * Layout (sizes from the tables, with the terminator record; rp6502xram.c
 * and rp6502lev.c check them at compile time):
 *   $0000-$0AA7  overlay directory, see ovlpack.py (341 overlays x 8 bytes)
 *   $0AA8-$0FFF  monsters grid piece 1 (MON_P1_XRAM, free gap)
 *   $1000-$5DD7  mons[]     382 records x 52 bytes
 *   $5DD8-$60FF  monsters grid piece 2 (MON_P2_XRAM, free gap)
 *   $6100-$8F1B  objects[]  454 records x 26 bytes
 *   $8F1C-$8FFF  monsters grid piece 4 (MON_P4_XRAM, free gap)
 *   $9000-$B75F  level map  80 x 21 cells x 6 bytes (see rm.h)
 *   $B760-$B79F  monsters grid piece 5 (MON_P5_XRAM, free gap)
 *   $B7A0-$BC8B  lastseentyp  80 x 21 cells, 6 bits each (rp6502pack.h)
 *   $BC8C-$BD5D  SpLev_Map    80 x 21 cells, 1 bit each (sp_lev.c, rp6502pack.h)
 *   $BD5E-$CA7D  glyph buffer 21 x 80 entries, 2 bytes each (display.c,
 *                rp6502pack.h)
 *   $CA7E-$D79D  could_see planes 2 x 21 x 80 bytes (vision.c, cs_*)
 *   $D79E-$D87F  free
 *   $D880-$DF0F  vision clear map 21 x 80 bytes (vision.c, vcl_*)
 *   $DF10-$E59F  LOS left pointers 21 x 80 bytes (vision.c, lpt_*)
 *   $E5A0-$EC2F  LOS right pointers 21 x 80 bytes (vision.c, rpt_*)
 *   $EC30-$EFFF  monsters grid piece 3 (MON_P3_XRAM, free gap)
 *   $F000-$FFFF  overlay descriptor cache: 64 lines x 64 bytes, filled from
 *                nethack.dsc (see ovlpack.py, ovlload.c __ovl_dmiss)
 * The SDK does not reserve XRAM; a device (keyboard, sound, video) needs its
 * own area here before the program maps it.
 */
#ifndef RP6502_XRAM_H
#define RP6502_XRAM_H

/* Monster table (mons[], permonst records) when it lives in XRAM. */
#define MONS_XRAM_ADDR 0x1000
/* Object table (objects[], objclass records) when it lives in XRAM. */
#define OBJS_XRAM_ADDR 0x6100
/* Level map (levl[][], rm records) when it lives in XRAM. */
#define LEV_XRAM_ADDR 0x9000
/* Last seen dungeon type per location (lastseentyp[][]), 6 bits each. */
#define LST_XRAM_ADDR 0xB7A0
/* Special-level map flags (SpLev_Map[][]), 1 bit each. */
#define SPLM_XRAM_ADDR 0xBC8C
/* Glyph buffer of the map window (display.c gbuf), 2 bytes per entry. */
#define GB_XRAM_ADDR 0xBD5E
/* could_see planes (vision.c), two planes of ROWNO x COLNO bytes. */
#define CS_XRAM_ADDR 0xCA7E
/* Vision planes (vision.c), one byte per cell. */
#define VCL_XRAM_ADDR 0xD880
#define LPT_XRAM_ADDR 0xDF10
#define RPT_XRAM_ADDR 0xE5A0
/* Overlay runtime: descriptor cache base and directory (the packer's
 * defaults).  The cache is 4 KB; OVL_DESC_XRAM must match the plan. */
#define OVL_DESC_XRAM 0xF000
#define OVL_DIR_XRAM 0x0000
/* End of the overlay directory: 341 overlays x 8 bytes. Keep in step with
 * the plan that ovlpack.py emits for the build. */
#define OVL_DIR_END_XRAM 0x0AA8
/* Monsters grid (level.monsters[][]): five pieces in the gaps left between
 * the tables above. rp6502lev.c mon_pieces[] says which columns each holds. */
#define MON_P1_XRAM OVL_DIR_END_XRAM
#define MON_P2_XRAM 0x5DD8
#define MON_P3_XRAM 0xEC30
#define MON_P4_XRAM 0x8F1C
#define MON_P5_XRAM 0xB760

#endif /* RP6502_XRAM_H */
