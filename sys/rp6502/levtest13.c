/* NetHack 1.3d on the RP6502: self-check of the level map in XRAM (rm.h,
 * nh13d/rplev.c). Run on the emulator by tools/levtest13.sh; the expected
 * last line is "levl: 0 bad of N".
 *
 * It uses the names the game uses (rm_at, rm_*, lev_*, lev_clear), so the
 * macros of rm.h are checked together with the functions under them:
 *   1. after lev_clear every field of every cell is 0;
 *   2. a different value in every field of every cell reads back, after
 *      all the cells were written (a write that reached another cell or
 *      another field would show);
 *   3. changing one field leaves the other four as they were;
 *   4. a position off the map gets the spare cell, and writing there
 *      changes nothing on the map;
 *   5. the map goes to a file and comes back with the calls that savelev
 *      and getlev use (write_xram, read_xram);
 *   6. the XRAM bytes just below and just above the map are untouched.
 */
#include "hack.h"
#include "rpxram.h"
#include <rp6502.h>
#include <stdio.h>

#define TESTFILE "levtest.tmp"

static unsigned long checked;
static unsigned bad;

static void
expect(int ok, const char *what, int x, int y)
{
	checked++;
	if(!ok) {
		if(bad < 8)
			printf("bad %s at (%d,%d)\n", what, x, y);
		bad++;
	}
}

/* Field values that differ from cell to cell and from field to field. */
static unsigned char
pat(unsigned char k, unsigned char x, unsigned char y)
{
	return(k * 131 + x * 37 + y * 11 + (x ^ y));
}
#define P_TYP(x,y)	(pat(1,x,y) % (THRONE + 1))
#define P_NEW(x,y)	(pat(2,x,y) >> 3 & 1)
#define P_SEEN(x,y)	(pat(3,x,y) >> 2 & 1)
#define P_LIT(x,y)	(pat(4,x,y) >> 4 & 1)
#define P_SYM(x,y)	((char) pat(5,x,y))

static void
fill(void)
{
	int x, y;
	rmref r;

	/* odd columns through a cell reference, even ones by position */
	for(x = 0; x < COLNO; x++) for(y = 0; y < ROWNO; y++)
		if(x & 1) {
			r = rm_at(x,y);
			rm_set_scrsym(r, P_SYM(x,y));
			rm_set_lit(r, P_LIT(x,y));
			rm_set_seen(r, P_SEEN(x,y));
			rm_set_new(r, P_NEW(x,y));
			rm_set_typ(r, P_TYP(x,y));
		} else {
			lev_set_typ(x,y, P_TYP(x,y));
			lev_set_new(x,y, P_NEW(x,y));
			lev_set_seen(x,y, P_SEEN(x,y));
			lev_set_lit(x,y, P_LIT(x,y));
			lev_set_scrsym(x,y, P_SYM(x,y));
		}
}

static void
verify(const char *stage)
{
	int x, y;
	rmref r;

	for(x = 0; x < COLNO; x++) for(y = 0; y < ROWNO; y++)
		if(x & 1) {
			expect(lev_typ(x,y) == P_TYP(x,y), stage, x, y);
			expect(lev_new(x,y) == P_NEW(x,y), stage, x, y);
			expect(lev_seen(x,y) == P_SEEN(x,y), stage, x, y);
			expect(lev_lit(x,y) == P_LIT(x,y), stage, x, y);
			expect(lev_scrsym(x,y) == P_SYM(x,y), stage, x, y);
		} else {
			r = rm_at(x,y);
			expect(rm_typ(r) == P_TYP(x,y), stage, x, y);
			expect(rm_new(r) == P_NEW(x,y), stage, x, y);
			expect(rm_seen(r) == P_SEEN(x,y), stage, x, y);
			expect(rm_lit(r) == P_LIT(x,y), stage, x, y);
			expect(rm_scrsym(r) == P_SYM(x,y), stage, x, y);
		}
}

static void
verify_zero(const char *stage)
{
	int x, y;
	rmref r;

	for(x = 0; x < COLNO; x++) for(y = 0; y < ROWNO; y++) {
		r = rm_at(x,y);
		expect(rm_typ(r) == 0, stage, x, y);
		expect(rm_new(r) == 0, stage, x, y);
		expect(rm_seen(r) == 0, stage, x, y);
		expect(rm_lit(r) == 0, stage, x, y);
		expect(rm_scrsym(r) == 0, stage, x, y);
	}
}

/* Change each field in turn and check the other four; then put it back. */
static void
one_field(void)
{
	int x, y;
	rmref r;
	unsigned char typ, new, seen, lit;
	char sym;

	for(x = 0; x < COLNO; x++) for(y = 0; y < ROWNO; y++) {
		r = rm_at(x,y);
		typ = P_TYP(x,y); new = P_NEW(x,y); seen = P_SEEN(x,y);
		lit = P_LIT(x,y); sym = P_SYM(x,y);

		rm_set_typ(r, typ ^ 0x1f);
		expect(rm_typ(r) == (typ ^ 0x1f) && rm_new(r) == new
			&& rm_seen(r) == seen && rm_lit(r) == lit
			&& rm_scrsym(r) == sym, "typ alone", x, y);
		rm_set_typ(r, typ);

		rm_set_new(r, !new);
		expect(rm_typ(r) == typ && rm_new(r) == !new
			&& rm_seen(r) == seen && rm_lit(r) == lit
			&& rm_scrsym(r) == sym, "new alone", x, y);
		rm_set_new(r, new);

		rm_set_seen(r, !seen);
		expect(rm_typ(r) == typ && rm_new(r) == new
			&& rm_seen(r) == !seen && rm_lit(r) == lit
			&& rm_scrsym(r) == sym, "seen alone", x, y);
		rm_set_seen(r, seen);

		rm_set_lit(r, !lit);
		expect(rm_typ(r) == typ && rm_new(r) == new
			&& rm_seen(r) == seen && rm_lit(r) == !lit
			&& rm_scrsym(r) == sym, "lit alone", x, y);
		rm_set_lit(r, lit);

		rm_set_scrsym(r, ~sym);
		expect(rm_typ(r) == typ && rm_new(r) == new
			&& rm_seen(r) == seen && rm_lit(r) == lit
			&& rm_scrsym(r) == (char) ~sym, "scrsym alone", x, y);
		rm_set_scrsym(r, sym);
	}
}

static void
off_map(void)
{
	static const signed char pos[][2] = {
		{ -1, 0 }, { 0, -1 }, { COLNO, 0 }, { 0, ROWNO },
		{ COLNO, ROWNO }, { -1, -1 }, { 127, 5 }, { 5, 127 }
	};
	int i, x, y;

	for(i = 0; i < SIZE(pos); i++) {
		x = pos[i][0]; y = pos[i][1];
		expect(rm_at(x,y) == LEVL_XRAM_SINK, "off-map cell", x, y);
		lev_set_typ(x,y, STAIRS);
		lev_set_lit(x,y, 1);
		lev_set_scrsym(x,y, '<');
		expect(lev_typ(x,y) == STAIRS, "off-map typ", x, y);
	}
	for(x = 0; x < COLNO; x++) for(y = 0; y < ROWNO; y++)
		expect(rm_at(x,y) == LEVL_XRAM_ADDR
			+ (y * COLNO + x) * LEVL_XRAM_CELL, "cell address", x, y);
}

static void
to_file_and_back(void)
{
	int fd, n;

	fd = open(TESTFILE, O_WRONLY | O_CREAT | O_TRUNC);
	expect(fd >= 0, "create " TESTFILE, 0, 0);
	if(fd < 0) return;
	n = write_xram(LEVL_XRAM_ADDR, LEVL_XRAM_SIZE, fd);
	expect(n == LEVL_XRAM_SIZE, "write_xram count", n, 0);
	(void) close(fd);

	lev_clear();
	verify_zero("clear before reading the file");

	fd = open(TESTFILE, O_RDONLY);
	expect(fd >= 0, "open " TESTFILE, 0, 0);
	if(fd < 0) return;
	n = read_xram(LEVL_XRAM_ADDR, LEVL_XRAM_SIZE, fd);
	expect(n == LEVL_XRAM_SIZE, "read_xram count", n, 0);
	(void) close(fd);
	(void) unlink(TESTFILE);
	verify("after the file");
}

int
main(void)
{
	/* guards: the bytes next to the map in XRAM */
	RIA.addr0 = LEVL_XRAM_ADDR - 1;
	RIA.rw0 = 0xA5;
	RIA.addr0 = LEVL_XRAM_END;
	RIA.rw0 = 0x5A;

	lev_clear();
	verify_zero("after lev_clear");
	fill();
	verify("after fill");
	one_field();
	verify("after one field at a time");
	off_map();
	verify("after off-map writes");
	to_file_and_back();

	RIA.addr0 = LEVL_XRAM_ADDR - 1;
	expect(RIA.rw0 == 0xA5, "guard below the map", 0, 0);
	RIA.addr0 = LEVL_XRAM_END;
	expect(RIA.rw0 == 0x5A, "guard above the map", 0, 0);

	printf("levl: %u bad of %lu\n", bad, checked);
	return(bad != 0);
}
