/* RP6502 NetHack overlay loader: the slow path of the overlay manager
 * (ovlrt.s).
 *
 * Overlay images are in the ROM asset "nethack.ovl"; the directory of
 * overlays is preloaded into XRAM at __ovl_dir_xram, 8 bytes per overlay:
 *
 *     uint32 file offset, uint16 image size, uint16 relocation count
 *
 * At the file offset is the image as linked in slot 0, followed by the
 * relocations: uint16 offsets of bytes that hold the high byte of an
 * address inside the overlay.  Slots are page aligned, so loading into
 * another slot only adds that slot's page offset to those bytes.
 */
#include <fcntl.h>
#include <rp6502.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#include "ovlcfg.h"

extern uint8_t __ovl_slot_ovl_lo[OVL_NSLOTS], __ovl_slot_ovl_hi[OVL_NSLOTS],
    __ovl_slot_pin[OVL_NSLOTS], __ovl_slot_age[OVL_NSLOTS];
extern const uint8_t __ovl_slot_page[OVL_NSLOTS];
extern uint8_t __ovl_clock, __ovl_cur, __ovl_sp;
extern uint16_t __ovl_id;
extern uint8_t __ovl_dtag[64];
extern char __ovl_slot0[];
extern char __ovl_dir_xram[]; /* an XRAM address, not a RAM one */

unsigned long __ovl_loads, __ovl_forced, __ovl_dmisses;

static int ovl_fd = -1;
static int dsc_fd = -1;

void __ovl_panic(uint8_t code);

/* Runs before main, so the first call into an overlay finds the files open.
   A program may still call it; the second call does nothing. */
__attribute__((constructor)) void
__ovl_init(void)
{
    uint8_t i;

    if (ovl_fd >= 0)
        return;
    for (i = 0; i < OVL_NSLOTS; i++)
        __ovl_slot_ovl_lo[i] = __ovl_slot_ovl_hi[i] = 0xFF;
    for (i = 0; i < 64; i++)
        __ovl_dtag[i] = 0xFF;
    __ovl_cur = 0xFF;
    __ovl_sp = 0;
    ovl_fd = open("ROM:" OVL_FILE, O_RDONLY);
    if (ovl_fd < 0)
        __ovl_panic(2);
    dsc_fd = open("ROM:" OVL_DESC_FILE, O_RDONLY);
    if (dsc_fd < 0)
        __ovl_panic(4);
}

uint8_t
__ovl_pick(void)
{
    uint8_t i, best = 0xFF, best_pin = 1, best_age = 0, pin, age;

    /* An empty slot, else the least recently entered unpinned slot, else
       (every slot pinned) the least recently entered slot. */
    for (i = 0; i < OVL_NSLOTS; i++) {
        pin = __ovl_slot_pin[i] != 0;
        if (__ovl_slot_ovl_lo[i] == 0xFF && __ovl_slot_ovl_hi[i] == 0xFF
            && !pin)
            return i;
        age = (uint8_t) (__ovl_clock - __ovl_slot_age[i]);
        if (best == 0xFF || pin < best_pin
            || (pin == best_pin && age > best_age)) {
            best = i;
            best_pin = pin;
            best_age = age;
        }
    }
    if (best_pin)
        __ovl_forced++;
    return best;
}

static uint16_t
xram_word(void)
{
    uint16_t w = RIA.rw1;

    return w | ((uint16_t) RIA.rw1 << 8);
}

void
__ovl_load(uint8_t slot)
{
    static uint16_t rel[32];
    uint32_t off;
    uint16_t id = __ovl_id, size, nrel, n, i;
    uint8_t delta = __ovl_slot_page[slot];
    char *base = __ovl_slot0 + ((uint16_t) delta << 8);

    RIA.addr1 = (uint16_t) (uintptr_t) __ovl_dir_xram + id * 8;
    RIA.step1 = 1;
    off = xram_word();
    off |= (uint32_t) xram_word() << 16;
    size = xram_word();
    nrel = xram_word();

    __ovl_slot_ovl_lo[slot] = __ovl_slot_ovl_hi[slot] = 0xFF;
    if (lseek(ovl_fd, (off_t) off, SEEK_SET) < 0
        || read(ovl_fd, base, size) != (int) size)
        __ovl_panic(3);
    if (delta) {
        while (nrel) {
            n = nrel > 32 ? 32 : nrel;
            if (read(ovl_fd, rel, n * 2) != (int) (n * 2))
                __ovl_panic(3);
            for (i = 0; i < n; i++)
                base[rel[i]] += delta;
            nrel -= n;
        }
    }
    __ovl_slot_ovl_lo[slot] = id & 0xFF;
    __ovl_slot_ovl_hi[slot] = id >> 8;
    __ovl_loads++;
}

/* Fill descriptor cache line `line` with block `blk`.  The tag is cleared
   first so a failed read cannot leave a stale block looking valid. */
void
__ovl_dmiss(uint8_t blk, uint8_t line)
{
    off_t off = (off_t) blk * OVL_DESC_BLOCK_BYTES;

    __ovl_dtag[line] = 0xFF;
    if (lseek(dsc_fd, off, SEEK_SET) < 0
        || read_xram(OVL_DCACHE_XRAM + (unsigned) line * 64,
                     OVL_DESC_BLOCK_BYTES, dsc_fd)
               != OVL_DESC_BLOCK_BYTES)
        __ovl_panic(5);
    __ovl_dtag[line] = blk;
    __ovl_dmisses++;
}

void
__ovl_panic(uint8_t code)
{
    static const char *const why[] = { "?", "overlay stack overflow",
                                       "cannot open " OVL_FILE,
                                       "cannot read " OVL_FILE,
                                       "cannot open " OVL_DESC_FILE,
                                       "cannot read " OVL_DESC_FILE };

    printf("\r\noverlay manager: %s\r\n", why[code < 6 ? code : 0]);
    exit(1);
}
