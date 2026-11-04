/* Fetch cache for the tables kept in XRAM (see include/rp6502xram.h). */
#include "config.h"
#include "permonst.h"
#include "objclass.h"
#include "rp6502xram.h"
#include "pm.h"     /* NUMMONS */
#include "onames.h" /* NUM_OBJECTS */
#include <rp6502.h>
#include <stdint.h>
#ifdef RP6502_TABLES_FILE
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#endif

/* The XRAM map (include/xram.h) must keep the tables apart. Each array has a
 * terminator record past NUMMONS / NUM_OBJECTS. */
_Static_assert(MONS_XRAM_ADDR + (NUMMONS + 1) * sizeof(struct permonst)
                   <= OBJS_XRAM_ADDR,
               "mons[] overlaps objects[] in XRAM");
_Static_assert(OBJS_XRAM_ADDR + (NUM_OBJECTS + 1) * sizeof(struct objclass)
                   <= LEV_XRAM_ADDR,
               "objects[] overlaps the level map in XRAM");
_Static_assert(OVL_DIR_XRAM + 0x1000 <= MONS_XRAM_ADDR,
               "the overlay directory must fit below mons[] in XRAM");

#define PM_SLOTS 4

static struct permonst pm_slot[PM_SLOTS];
static unsigned char pm_next;
static struct objclass oc_slot[PM_SLOTS];
static unsigned char oc_next;

#ifdef RP6502_TABLES_FILE
/* With RP6502_TABLES_FILE the tables are not in XRAM. Each game start copies
 * the ROM images (ROM:mons.bin and ROM:objects.bin, packaged by CMakeLists.txt)
 * to working files on the save drive, and records are read and written there
 * at the index the XRAM address gives. The files are 8.3 names, which every
 * FAT driver accepts. */
#define TABLE_CHUNK 64
#define MONS_ROM "ROM:mons.bin"
#define MONS_SAVE "SAVE:NHMONS.TAB"
#define OBJS_ROM "ROM:objects.bin"
#define OBJS_SAVE "SAVE:NHOBJS.TAB"

static int mons_fd = -1;
static int objs_fd = -1;
static unsigned long table_ops;

static void
table_fatal(const char *what)
{
    printf("\r\ntables: %s\r\n", what);
    exit(1);
}

/* Copies the ROM image to a new working file and returns it open for
 * reading and writing. The ROM file and the working file are never open
 * for writing at the same time. */
static int
table_copy(const char *rom, const char *save, unsigned long bytes)
{
    static unsigned char chunk[TABLE_CHUNK];
    int in = open(rom, O_RDONLY);
    int out = open(save, O_RDWR | O_CREAT | O_TRUNC);
    unsigned long left = bytes;

    if (in < 0 || out < 0)
        table_fatal("cannot open a table file");
    while (left) {
        unsigned n = left < TABLE_CHUNK ? (unsigned) left : TABLE_CHUNK;

        if (read(in, chunk, n) != (int) n || write(out, chunk, n) != (int) n)
            table_fatal("cannot copy a table");
        left -= n;
    }
    close(in);
    return out;
}

static int
mons_table(void)
{
    if (mons_fd < 0)
        mons_fd = table_copy(MONS_ROM, MONS_SAVE,
                             (unsigned long) (NUMMONS + 1) * sizeof(struct permonst));
    return mons_fd;
}

static int
objs_table(void)
{
    if (objs_fd < 0)
        objs_fd = table_copy(OBJS_ROM, OBJS_SAVE,
                             (unsigned long) (NUM_OBJECTS + 1) * sizeof(struct objclass));
    return objs_fd;
}

static void
table_read(int fd, unsigned index, void *rec, unsigned size)
{
    if (lseek(fd, (off_t) index * size, SEEK_SET) < 0
        || read(fd, rec, size) != (int) size)
        table_fatal("cannot read a record");
    table_ops++;
}

static void
table_write(int fd, unsigned index, const void *rec, unsigned size)
{
    if (lseek(fd, (off_t) index * size, SEEK_SET) < 0
        || write(fd, rec, size) != (int) size)
        table_fatal("cannot write a record");
    table_ops++;
}
#endif /* RP6502_TABLES_FILE */

struct permonst *
rpm_pm_get(const struct permonst *p)
{
    struct permonst *s = &pm_slot[pm_next];

    pm_next = (pm_next + 1) % PM_SLOTS;
#ifdef RP6502_TABLES_FILE
    table_read(mons_table(), rpm_index(p), s, sizeof *s);
#else
    xram0_read(s, (unsigned) (uintptr_t) p, sizeof *s);
#endif
    return s;
}

void
rpm_pm_put(struct permonst *p, const struct permonst *rec)
{
#ifdef RP6502_TABLES_FILE
    table_write(mons_table(), rpm_index(p), rec, sizeof *rec);
#else
    xram0_write((unsigned) (uintptr_t) p, rec, sizeof *rec);
#endif
}

int
rpm_index(const struct permonst *p)
{
    return (int) (((uintptr_t) p - MONS_XRAM_ADDR) / sizeof(struct permonst));
}

struct objclass *
rpo_get(const struct objclass *p)
{
    struct objclass *s = &oc_slot[oc_next];

    oc_next = (oc_next + 1) % PM_SLOTS;
#ifdef RP6502_TABLES_FILE
    table_read(objs_table(), ((uintptr_t) p - OBJS_XRAM_ADDR)
                                 / sizeof(struct objclass),
               s, sizeof *s);
#else
    xram0_read(s, (unsigned) (uintptr_t) p, sizeof *s);
#endif
    return s;
}

void
rpo_put(struct objclass *p, const struct objclass *rec)
{
#ifdef RP6502_TABLES_FILE
    table_write(objs_table(), ((uintptr_t) p - OBJS_XRAM_ADDR)
                                  / sizeof(struct objclass),
                rec, sizeof *rec);
#else
    xram0_write((unsigned) (uintptr_t) p, rec, sizeof *rec);
#endif
}

#if defined(RP6502_TABLES_FILE) && defined(RP6502_TABLE_STATS)
/* Prints the table records moved since the last call, once per game turn. */
void
rpx_table_turn(void)
{
    static unsigned long last;

    printf("tables: %lu ops this turn, %lu total\r\n",
           table_ops - last, table_ops);
    last = table_ops;
}
#endif
