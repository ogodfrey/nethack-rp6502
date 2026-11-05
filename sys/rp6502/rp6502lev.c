/* NetHack RP6502 port: the level map kept in XRAM (see rm.h, RP6502_LEV_XRAM).
 *
 * Cell (x, y) is an rm record at LEV_XRAM_ADDR + (x * ROWNO + y) * sizeof
 * (struct rm). Only the target build has this file; the host harness has its
 * own copy in rp6502xram_host.c.
 */
#include "config.h"
#include "hack.h"
#include "vision.h"
#include "xram.h"
#include "permonst.h"
#include "objclass.h"
#include "pm.h"     /* NUMMONS */
#include "onames.h" /* NUM_OBJECTS */
#include <rp6502.h>

/* Portal 0 without a call: set ADDR0, then each access to RW0 moves on by
 * STEP0 (set to 1 here). The same operations xram0_read and xram0_write do. */
static void
ria_read(void *dest, unsigned src, unsigned count)
{
    unsigned char *p = dest;

    RIA.addr0 = src;
    RIA.step0 = 1;
    while (count--)
        *p++ = RIA.rw0;
}

static void
ria_write(unsigned dst, const void *src, unsigned count)
{
    const unsigned char *p = src;

    RIA.addr0 = dst;
    RIA.step0 = 1;
    while (count--)
        RIA.rw0 = *p++;
}

_Static_assert(LEV_XRAM_ADDR + COLNO * ROWNO * sizeof(struct rm)
                   <= LST_XRAM_ADDR,
               "the level map overlaps lastseentyp in XRAM");
_Static_assert(LST_XRAM_ADDR + COLNO * ROWNO <= SPLM_XRAM_ADDR,
               "lastseentyp overlaps SpLev_Map in XRAM");
_Static_assert(SPLM_XRAM_ADDR + COLNO * ROWNO <= GB_XRAM_ADDR,
               "SpLev_Map overlaps the glyph buffer in XRAM");
_Static_assert(GB_XRAM_ADDR + ROWNO * COLNO * sizeof(gbuf_entry)
                   <= VCL_XRAM_ADDR,
               "the glyph buffer overlaps the vision clear map in XRAM");
_Static_assert(VCL_XRAM_ADDR + ROWNO * COLNO <= LPT_XRAM_ADDR,
               "the vision clear map overlaps the left pointers in XRAM");
_Static_assert(LPT_XRAM_ADDR + ROWNO * COLNO <= RPT_XRAM_ADDR,
               "the left pointers overlap the right pointers in XRAM");
_Static_assert(RPT_XRAM_ADDR + ROWNO * COLNO <= OVL_DESC_XRAM,
               "the right pointers overlap the overlay descriptor in XRAM");
_Static_assert(GB_XRAM_ADDR + ROWNO * COLNO * sizeof(gbuf_entry)
                   <= OVL_DESC_XRAM,
               "the glyph buffer overlaps the overlay descriptor in XRAM");

#define LEV_ADDR(x, y) \
    ((unsigned) (LEV_XRAM_ADDR + ((x) * ROWNO + (y)) * sizeof(struct rm)))

struct rm
rpl_get(int x, int y)
{
    struct rm r;

    ria_read(&r, LEV_ADDR(x, y), sizeof r);
    return r;
}

void
rpl_put(int x, int y, struct rm v)
{
    ria_write(LEV_ADDR(x, y), &v, sizeof v);
}

/* XRAM holds no defined data at power-up: zero the map before the first
 * level is made. Each column is one write, since its cells are contiguous. */
void
rpl_clear(void)
{
    static const unsigned char zero[ROWNO * sizeof(struct rm)];
    int x;

    for (x = 0; x < COLNO; x++)
        ria_write(LEV_ADDR(x, 0), zero, sizeof zero);
}

#define BYTE_ADDR(base, x, y) ((unsigned) ((base) + (x) * ROWNO + (y)))

schar
rpl_lst_get(int x, int y)
{
    schar v;

    ria_read(&v, BYTE_ADDR(LST_XRAM_ADDR, x, y), 1);
    return v;
}

void
rpl_lst_put(int x, int y, schar v)
{
    ria_write(BYTE_ADDR(LST_XRAM_ADDR, x, y), &v, 1);
}

void
rpl_lst_clear(void)
{
    static const unsigned char zero[ROWNO];
    int x;

    for (x = 0; x < COLNO; x++)
        ria_write(BYTE_ADDR(LST_XRAM_ADDR, x, 0), zero, sizeof zero);
}

char
rpl_splm_get(int x, int y)
{
    char v;

    ria_read(&v, BYTE_ADDR(SPLM_XRAM_ADDR, x, y), 1);
    return v;
}

void
rpl_splm_put(int x, int y, char v)
{
    ria_write(BYTE_ADDR(SPLM_XRAM_ADDR, x, y), &v, 1);
}

void
rpl_splm_clear(void)
{
    static const unsigned char zero[ROWNO];
    int x;

    for (x = 0; x < COLNO; x++)
        ria_write(BYTE_ADDR(SPLM_XRAM_ADDR, x, 0), zero, sizeof zero);
}

/* The glyph buffer is row-major: entry (row, col) is at row * COLNO + col. */
#define GBUF_ADDR(row, col) \
    ((unsigned) (GB_XRAM_ADDR + ((row) * COLNO + (col)) * sizeof(gbuf_entry)))

gbuf_entry
rpg_get(int row, int col)
{
    gbuf_entry e;

    ria_read(&e, GBUF_ADDR(row, col), sizeof e);
    return e;
}

void
rpg_put(int row, int col, gbuf_entry e)
{
    ria_write(GBUF_ADDR(row, col), &e, sizeof e);
}

void
rpg_clear(void)
{
    static const unsigned char zero[COLNO * sizeof(gbuf_entry)];
    int y;

    for (y = 0; y < ROWNO; y++)
        ria_write(GBUF_ADDR(y, 0), zero, sizeof zero);
}

/* The vision planes are row-major by row: entry (r, c) is at r * COLNO + c.
 * vision.c reads and writes them through the vcl_, lpt_ and rpt_ names. */
#define VIS_ADDR(base, r, c) ((unsigned) ((base) + (r) * COLNO + (c)))

char
rpv_vcl_get(int r, int c)
{
    char v;

    ria_read(&v, VIS_ADDR(VCL_XRAM_ADDR, r, c), 1);
    return v;
}

void
rpv_vcl_put(int r, int c, char v)
{
    ria_write(VIS_ADDR(VCL_XRAM_ADDR, r, c), &v, 1);
}

char
rpv_lpt_get(int r, int c)
{
    char v;

    ria_read(&v, VIS_ADDR(LPT_XRAM_ADDR, r, c), 1);
    return v;
}

void
rpv_lpt_put(int r, int c, char v)
{
    ria_write(VIS_ADDR(LPT_XRAM_ADDR, r, c), &v, 1);
}

char
rpv_rpt_get(int r, int c)
{
    char v;

    ria_read(&v, VIS_ADDR(RPT_XRAM_ADDR, r, c), 1);
    return v;
}

void
rpv_rpt_put(int r, int c, char v)
{
    ria_write(VIS_ADDR(RPT_XRAM_ADDR, r, c), &v, 1);
}

void
rpv_planes_clear(void)
{
    static const unsigned char zero[COLNO];
    int r;

    for (r = 0; r < ROWNO; r++) {
        ria_write(VIS_ADDR(VCL_XRAM_ADDR, r, 0), zero, sizeof zero);
        ria_write(VIS_ADDR(LPT_XRAM_ADDR, r, 0), zero, sizeof zero);
        ria_write(VIS_ADDR(RPT_XRAM_ADDR, r, 0), zero, sizeof zero);
    }
}

/* The monsters grid (level.monsters[x][y], one struct monst pointer per cell)
 * lives in the gaps the other XRAM tables leave (MON_P*_XRAM in xram.h). Each
 * piece holds a run of whole columns, ROWNO pointers per column. */
#define MON_COL_BYTES (ROWNO * sizeof(struct monst *))

struct mon_piece {
    unsigned base;      /* XRAM address of the piece */
    unsigned first_col; /* first column the piece holds */
    unsigned ncols;     /* number of columns it holds */
};

static const struct mon_piece mon_pieces[] = {
    { MON_P1_XRAM, 0, 32 },
    { MON_P2_XRAM, 32, 19 },
    { MON_P3_XRAM, 51, 23 },
    { MON_P4_XRAM, 74, 5 },
    { MON_P5_XRAM, 79, 1 },
};

_Static_assert(32 + 19 + 23 + 5 + 1 == COLNO,
               "the monsters grid pieces must hold every column");
_Static_assert(MON_P1_XRAM + 32 * MON_COL_BYTES <= MONS_XRAM_ADDR,
               "monsters grid piece 1 overlaps mons[] in XRAM");
_Static_assert(MONS_XRAM_ADDR + (NUMMONS + 1) * sizeof(struct permonst)
                   <= MON_P2_XRAM,
               "mons[] overlaps monsters grid piece 2 in XRAM");
_Static_assert(MON_P2_XRAM + 19 * MON_COL_BYTES <= OBJS_XRAM_ADDR,
               "monsters grid piece 2 overlaps objects[] in XRAM");
_Static_assert(OBJS_XRAM_ADDR + (NUM_OBJECTS + 1) * sizeof(struct objclass)
                   <= MON_P4_XRAM,
               "objects[] overlaps monsters grid piece 4 in XRAM");
_Static_assert(MON_P4_XRAM + 5 * MON_COL_BYTES <= LEV_XRAM_ADDR,
               "monsters grid piece 4 overlaps the level map in XRAM");
_Static_assert(LEV_XRAM_ADDR + COLNO * ROWNO * sizeof(struct rm) <= MON_P5_XRAM,
               "the level map overlaps monsters grid piece 5 in XRAM");
_Static_assert(MON_P5_XRAM + MON_COL_BYTES <= LST_XRAM_ADDR,
               "monsters grid piece 5 overlaps lastseentyp in XRAM");
_Static_assert(RPT_XRAM_ADDR + ROWNO * COLNO <= MON_P3_XRAM,
               "the vision right pointers overlap monsters grid piece 3");
_Static_assert(MON_P3_XRAM + 23 * MON_COL_BYTES <= OVL_DESC_XRAM,
               "monsters grid piece 3 overlaps the overlay descriptor in XRAM");

/* Address of cell (x, y) in the monsters grid, or 0 if (x, y) is off the map. */
static int
mon_addr(int x, int y, unsigned *addr)
{
    unsigned i;

    if ((unsigned) y >= ROWNO)
        return 0;
    for (i = 0; i < sizeof mon_pieces / sizeof mon_pieces[0]; i++) {
        const struct mon_piece *p = &mon_pieces[i];
        unsigned col = (unsigned) x - p->first_col;

        if (col < p->ncols) {
            *addr = p->base + col * MON_COL_BYTES
                    + (unsigned) y * sizeof(struct monst *);
            return 1;
        }
    }
    return 0;
}

struct monst *
rpl_mon_get(int x, int y)
{
    struct monst *m = (struct monst *) 0;
    unsigned addr;

    if (mon_addr(x, y, &addr))
        ria_read(&m, addr, sizeof m);
    return m;
}

void
rpl_mon_put(int x, int y, struct monst *m)
{
    unsigned addr;

    if (mon_addr(x, y, &addr))
        ria_write(addr, &m, sizeof m);
}

/* XRAM holds no defined data at power-up: zero the grid before the first
 * level is made. */
void
rpl_mon_clear(void)
{
    static const unsigned char zero[MON_COL_BYTES];
    int x;
    unsigned addr;

    for (x = 0; x < COLNO; x++)
        if (mon_addr(x, 0, &addr))
            ria_write(addr, zero, sizeof zero);
}
