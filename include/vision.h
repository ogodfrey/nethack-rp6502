/* NetHack 3.6	vision.h	$NHDT-Date: 1559994624 2019/06/08 11:50:24 $  $NHDT-Branch: NetHack-3.6 $:$NHDT-Revision: 1.10 $ */
/* Copyright (c) Dean Luick, with acknowledgements to Dave Cohrs, 1990. */
/* NetHack may be freely redistributed.  See license for details.	*/

#ifndef VISION_H
#define VISION_H

#define COULD_SEE 0x1 /* location could be seen, if it were lit */
#define IN_SIGHT 0x2  /* location can be seen */
#define TEMP_LIT 0x4  /* location is temporarily lit */

/*
 * Light source sources
 */
#define LS_OBJECT 0
#define LS_MONSTER 1

/*
 *  cansee()	- Returns true if the hero can see the location.
 *
 *  couldsee()	- Returns true if the hero has a clear line of sight to
 *		  the location.
 *
 * viz_array is the base index of the could_see plane the hero is reading
 * (0 or ROWNO*COLNO); the cell is at viz_array + y*COLNO + x.
 */
#define cansee(x, y) (viz_get((x), (y)) & IN_SIGHT)
#define couldsee(x, y) (viz_get((x), (y)) & COULD_SEE)
#define templit(x, y) (viz_get((x), (y)) & TEMP_LIT)

/*
 *  The following assume the monster is not blind.
 *
 *  m_cansee()	- Returns true if the monster can see the given location.
 *
 *  m_canseeu() - Returns true if the monster could see the hero.  Assumes
 *		  that if the hero has a clear line of sight to the monster's
 *		  location and the hero is visible, then monster can see the
 *		  hero.
 */
#define m_cansee(mtmp, x2, y2) clear_path((mtmp)->mx, (mtmp)->my, (x2), (y2))

/*
 * The vision planes (vision.c) live in XRAM with RP6502_LEV_XRAM; the
 * accessors are defined in rp6502lev.c (target) and rp6502xram_host.c.
 * Otherwise could_see is a plain RAM array (viz_cs, defined in vision.c).
 */
#ifdef RP6502_LEV_XRAM
char rpv_vcl_get(int, int);
void rpv_vcl_put(int, int, char);
char rpv_lpt_get(int, int);
void rpv_lpt_put(int, int, char);
char rpv_rpt_get(int, int);
void rpv_rpt_put(int, int, char);
void rpv_planes_clear(void);
char rpv_cs_get(int);
void rpv_cs_put(int, char);
void rpv_cs_clear(int);
#define cs_get(i) rpv_cs_get(i)
#define cs_put(i, v) rpv_cs_put((i), (v))
#else
extern char viz_cs[];
#define cs_get(i) (viz_cs[i])
#define cs_put(i, v) (viz_cs[i] = (v))
#endif

#define viz_get(x, y) cs_get(viz_array + (y) * COLNO + (x))
#define viz_put(x, y, v) cs_put(viz_array + (y) * COLNO + (x), (v))

#define m_canseeu(m) \
    ((!Invis || perceives((m)->data))                      \
     && !Underwater                                        \
     && couldsee((m)->mx, (m)->my))

/*
 *  Circle information
 */
#define MAX_RADIUS 15 /* this is in points from the source */

/* Use this macro to get a list of distances of the edges (see vision.c). */
#define circle_ptr(z) (&circle_data[(int) circle_start[z]])

/* howmonseen() bitmask values */
#define MONSEEN_NORMAL   0x0001 /* normal vision */
#define MONSEEN_SEEINVIS 0x0002 /* seeing invisible */
#define MONSEEN_INFRAVIS 0x0004 /* via infravision */
#define MONSEEN_TELEPAT  0x0008 /* via telepathy */
#define MONSEEN_XRAYVIS  0x0010 /* via Xray vision */
#define MONSEEN_DETECT   0x0020 /* via extended monster detection */
#define MONSEEN_WARNMON  0x0040 /* via type-specific warning */

#endif /* VISION_H */
