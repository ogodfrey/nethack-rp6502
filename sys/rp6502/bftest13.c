/* NetHack 1.3d on the RP6502: self-check of the compiler's bit-fields in the
 * game's structures (Bitfield in nh13d/config.h is a real bit-field on the
 * RP6502). Run on the emulator by tools/bftest13.sh; the expected last line
 * is "bitfields: 0 bad of N".
 *
 * For every bit-field of struct monst, obj, trap, objclass, u_event, wseg
 * and rm:
 *   1. set to its largest value in a structure of zero bytes, it reads
 *      back and exactly as many bits of the structure are set as it is
 *      wide (so nothing else in the structure changed);
 *   2. set to 0 in a structure of 0xff bytes, it reads 0 and exactly that
 *      many bits are clear;
 *   3. with all the fields of a structure given different values, each
 *      reads back its own (two fields do not share bits).
 * The values come from volatile variables, so the compiler cannot work the
 * answers out beforehand; the options are the game's (see bftest13.sh).
 */
#include "hack.h"
#include "wseg.h"
#include <stdio.h>

#define MONST_FIELDS(X) \
	X(mimic,1) X(mdispl,1) X(minvis,1) X(cham,1) X(mhide,1) \
	X(mundetected,1) X(mspeed,2) X(msleep,1) X(mfroz,1) X(mconf,1) \
	X(mflee,1) X(mfleetim,8) X(mcan,1) X(mtame,1) X(mpeaceful,1) \
	X(isshk,1) X(isgd,1) X(mcansee,1) X(mblinded,8) X(mtrapped,1) \
	X(mnamelth,6) X(wormno,5) X(mleashed,1)
#define OBJ_FIELDS(X) \
	X(oinvis,1) X(odispl,1) X(known,1) X(dknown,1) X(cursed,8) \
	X(unpaid,1) X(rustfree,1) X(no_charge,1) X(onamelth,6)
#define TRAP_FIELDS(X) X(ttyp,5) X(tseen,1) X(once,1)
#define OBJCLASS_FIELDS(X) X(oc_name_known,1) X(oc_merge,1)
#define UEVENT_FIELDS(X) \
	X(gehennom_entered,1) X(uhand_of_elbereth,2) X(udemigod,1) \
	X(ascended,1)
#define WSEG_FIELDS(X) X(wdispl,1)
#define RM_FIELDS(X) X(typ,5) X(new,1) X(seen,1) X(lit,1)

static struct monst t_monst;
static struct obj t_obj;
static struct trap t_trap;
static struct objclass t_objclass;
static struct u_event t_uevent;
static struct wseg t_wseg;
static struct rm t_rm;

static unsigned long checked;
static unsigned bad;
static volatile unsigned char v_ones = 0xff, v_zero = 0, v_seed = 1;

static void
expect(int ok, const char *what, const char *field)
{
	checked++;
	if(!ok) {
		if(bad < 8)
			printf("bad %s: %s\n", what, field);
		bad++;
	}
}

static void
fill(char *p, unsigned n, char c)
{
	while(n--) *p++ = c;
}

/* Number of 1 bits in a structure. */
static unsigned
bits(char *p, unsigned n)
{
	unsigned cnt = 0;
	unsigned char b;

	while(n--)
		for(b = *p++; b; b >>= 1)
			cnt += b & 1;
	return(cnt);
}

/* The largest value of an n-bit field, and a value for the k-th field. */
static unsigned char
maxv(unsigned char n)
{
	return(v_ones >> (8 - n));
}

static unsigned char
patv(unsigned char k, unsigned char n)
{
	return((unsigned char) (k * 37 + v_seed * 91 + (k >> 1)) & maxv(n));
}

#define ALONE(f,n) \
	fill((char *) &S, sizeof S, 0); \
	S.f = maxv(n); \
	expect(S.f == maxv(n) && bits((char *) &S, sizeof S) == n, \
		"set alone", #f); \
	fill((char *) &S, sizeof S, 0xff); \
	S.f = v_zero; \
	expect(S.f == 0 && bits((char *) &S, sizeof S) == sizeof S * 8 - n, \
		"cleared alone", #f);
#define PUT(f,n)	S.f = patv(k++, n); total += n;
#define GET(f,n)	expect(S.f == patv(k++, n), "among the others", #f);

#define CHECK(FIELDS) { \
	unsigned char k; \
	unsigned total = 0; \
	FIELDS(ALONE) \
	fill((char *) &S, sizeof S, 0); \
	k = 0; FIELDS(PUT) \
	k = 0; FIELDS(GET) \
	fill((char *) &S, sizeof S, 0); \
	k = 0; FIELDS(PUTMAX) \
	expect(bits((char *) &S, sizeof S) == total, "bits of all fields", \
		#FIELDS); \
}
#define PUTMAX(f,n)	S.f = maxv(n);

int
main(void)
{
#define S t_monst
	CHECK(MONST_FIELDS)
#undef S
#define S t_obj
	CHECK(OBJ_FIELDS)
#undef S
#define S t_trap
	CHECK(TRAP_FIELDS)
#undef S
#define S t_objclass
	CHECK(OBJCLASS_FIELDS)
#undef S
#define S t_uevent
	CHECK(UEVENT_FIELDS)
#undef S
#define S t_wseg
	CHECK(WSEG_FIELDS)
#undef S
#define S t_rm
	CHECK(RM_FIELDS)
#undef S

	printf("sizes: obj %u monst %u you %u objclass %u trap %u rm %u\n",
		(unsigned) sizeof(struct obj), (unsigned) sizeof(struct monst),
		(unsigned) sizeof(struct you), (unsigned) sizeof(struct objclass),
		(unsigned) sizeof(struct trap), (unsigned) sizeof(struct rm));
	printf("bitfields: %u bad of %lu\n", bad, checked);
	return(bad != 0);
}
