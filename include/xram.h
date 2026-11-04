/* NetHack RP6502 XRAM map. Each XRAM address the port uses is defined here.
 * CMakeLists.txt reads MONS_XRAM_ADDR and OBJS_XRAM_ADDR from this file to
 * place the table images, so keep each definition on one line in this form.
 *
 * Layout (sizes from the tables, with the terminator record; rp6502xram.c
 * and rp6502lev.c check them at compile time):
 *   $0000-$0FFF  overlay directory, see ovlpack.py (8 bytes per overlay)
 *   $1000-$5DD7  mons[]     382 records x 52 bytes
 *   $6100-$8F1B  objects[]  454 records x 26 bytes
 *   $9000-$B79F  level map  80 x 21 cells x 6 bytes (see rm.h)
 *   $B7A0-$BE2F  lastseentyp  80 x 21 bytes (see rm.h)
 *   $BE30-$C4BF  SpLev_Map    80 x 21 bytes (sp_lev.c, see rm.h)
 *   $C4C0-$D86F  glyph buffer 21 x 80 entries (display.c, see rm.h)
 *   $D880-$DF0F  vision clear map 21 x 80 bytes (vision.c, vcl_*)
 *   $DF10-$E59F  LOS left pointers 21 x 80 bytes (vision.c, lpt_*)
 *   $E5A0-$EC2F  LOS right pointers 21 x 80 bytes (vision.c, rpt_*)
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
/* Last seen dungeon type per location (lastseentyp[][]), one byte each. */
#define LST_XRAM_ADDR 0xB7A0
/* Special-level map flags (SpLev_Map[][]), one byte each. */
#define SPLM_XRAM_ADDR 0xBE30
/* Glyph buffer of the map window (display.c gbuf), one entry per cell. */
#define GB_XRAM_ADDR 0xC4C0
/* Vision planes (vision.c), one byte per cell. */
#define VCL_XRAM_ADDR 0xD880
#define LPT_XRAM_ADDR 0xDF10
#define RPT_XRAM_ADDR 0xE5A0
/* Overlay runtime: descriptor cache base and directory (the packer's
 * defaults).  The cache is 4 KB; OVL_DESC_XRAM must match the plan. */
#define OVL_DESC_XRAM 0xF000
#define OVL_DIR_XRAM 0x0000

#endif /* RP6502_XRAM_H */
