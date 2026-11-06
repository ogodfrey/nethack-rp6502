/* Packed XRAM cells for lastseentyp[][], SpLev_Map[][] and the glyph buffer.
 * Shared by the target (rp6502lev.c) and the host harness
 * (rp6502xram_host.c), so the host runs the same packing as the target.
 *
 * The includer defines, before including this file:
 *   PACK_READ(addr, dst, n)   copy n XRAM bytes at addr to dst
 *   PACK_WRITE(addr, src, n)  copy n bytes from src to XRAM at addr
 * and includes xram.h and rm.h first.
 *
 * Layouts (cell i = x * ROWNO + y, column major, as the level map):
 *   lastseentyp  LST_BITS bits per cell; cell i starts at bit i * LST_BITS
 *   SpLev_Map    1 bit per cell; cell i is bit i
 *   glyph buffer 2 bytes per entry, row-major: glyph in bits 0-14, new in bit 15
 */
#define LST_BITS 6 /* dungeon types run 0 .. MAX_TYPE - 1 (rm.h) */
#define LST_XRAM_BYTES ((COLNO * ROWNO * LST_BITS) / 8)
#define SPLM_XRAM_BYTES ((COLNO * ROWNO) / 8)
#define GB_ENTRY_BYTES 2
#define GB_XRAM_BYTES (ROWNO * COLNO * GB_ENTRY_BYTES)

static void
pk_zero(unsigned addr, unsigned n)
{
    static const unsigned char zero[32];

    while (n) {
        unsigned k = n < sizeof zero ? n : sizeof zero;

        PACK_WRITE(addr, zero, k);
        addr += k;
        n -= k;
    }
}

static schar
pk_lst_get(unsigned cell)
{
    unsigned b = cell * LST_BITS;
    unsigned addr = LST_XRAM_ADDR + (b >> 3);
    unsigned sh = b & 7;
    unsigned char lo, hi;
    unsigned w;

    PACK_READ(addr, &lo, 1);
    w = lo;
    if (sh > 8 - LST_BITS) {
        PACK_READ(addr + 1, &hi, 1);
        w |= (unsigned) hi << 8;
    }
    return (schar) ((w >> sh) & ((1u << LST_BITS) - 1));
}

static void
pk_lst_put(unsigned cell, schar v)
{
    unsigned b = cell * LST_BITS;
    unsigned addr = LST_XRAM_ADDR + (b >> 3);
    unsigned sh = b & 7;
    unsigned mask = ((1u << LST_BITS) - 1) << sh;
    int span = sh > 8 - LST_BITS;
    unsigned char lo, hi = 0;
    unsigned w;

    PACK_READ(addr, &lo, 1);
    w = lo;
    if (span) {
        PACK_READ(addr + 1, &hi, 1);
        w |= (unsigned) hi << 8;
    }
    w = (w & ~mask) | (((unsigned) v << sh) & mask);
    lo = (unsigned char) w;
    PACK_WRITE(addr, &lo, 1);
    if (span) {
        hi = (unsigned char) (w >> 8);
        PACK_WRITE(addr + 1, &hi, 1);
    }
}

static char
pk_bit_get(unsigned base, unsigned cell)
{
    unsigned char v;

    PACK_READ(base + (cell >> 3), &v, 1);
    return (char) ((v >> (cell & 7)) & 1);
}

static void
pk_bit_put(unsigned base, unsigned cell, int on)
{
    unsigned addr = base + (cell >> 3);
    unsigned char bit = (unsigned char) (1u << (cell & 7));
    unsigned char v;

    PACK_READ(addr, &v, 1);
    v = on ? (unsigned char) (v | bit) : (unsigned char) (v & ~bit);
    PACK_WRITE(addr, &v, 1);
}

static gbuf_entry
pk_gb_get(unsigned addr)
{
    unsigned short w;
    gbuf_entry e;

    PACK_READ(addr, &w, sizeof w);
    e.new = (xchar) ((w >> 15) & 1);
    e.glyph = (int) (w & 0x7fff);
    return e;
}

static void
pk_gb_put(unsigned addr, gbuf_entry e)
{
    unsigned short w = (unsigned short) (((unsigned) e.glyph & 0x7fff)
                                         | (e.new ? 0x8000u : 0));

    PACK_WRITE(addr, &w, sizeof w);
}
