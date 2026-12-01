/*	SCCS Id: @(#)rm.h	1.3	87/07/14
/* Copyright (c) Stichting Mathematisch Centrum, Amsterdam, 1985. */
/* rm.h - version 1.0.2 */

/* Level location types */
#define	HWALL 1
#define	VWALL 2
#define	SDOOR 3
#define	SCORR 4
#define	LDOOR 5
#define	POOL	6	/* not yet fully implemented */
			/* this should in fact be a bit like lit */
#define	DOOR 7
#define	CORR 8
#define	ROOM 9
#define	STAIRS 10
#define FOUNTAIN 11
#define THRONE 12

/*
 * Avoid using the level types in inequalities:
 *  these types are subject to change.
 * Instead, use one of the macros below.
 */
#define	IS_WALL(typ)	((typ) <= VWALL)
#define IS_ROCK(typ)	((typ) < POOL)		/* absolutely nonaccessible */
#define	ACCESSIBLE(typ)	((typ) >= DOOR)			/* good position */
#define	IS_ROOM(typ)		((typ) >= ROOM)		/* ROOM or STAIRS */
#define	ZAP_POS(typ)		((typ) > DOOR)
#define IS_POOL(typ)    ((typ) == POOL)
#define IS_THRONE(typ)    ((typ) == THRONE)
#define IS_FOUNTAIN(typ)        ((typ) == FOUNTAIN)

/*
 * A few of the associated symbols are not hardwired.
 */
#ifdef QUEST
#define	CORR_SYM	':'
#else
#define	CORR_SYM	'#'
#endif
#define	POOL_SYM	'}'
#define FOUNTAIN_SYM    '{'
#define THRONE_SYM      '\\'
#define WEB_SYM         '"'
#define DOOR_SYM	'+'

#define	ERRCHAR	']'

/*
 * The structure describing a coordinate position.
 * Before adding fields, remember that this will significantly affect
 * the size of temporary files and save files.
 */
#ifdef MSDOS
/* Save disk space by using unsigned char's instead of unsigned ints
 */
struct rm {
	uchar scrsym;
	uchar typ:5;
	uchar new:1;
	uchar seen:1;
	uchar lit:1;
};
#else
struct rm {
	char scrsym;
	Bitfield(typ,5);
	Bitfield(new,1);
	Bitfield(seen,1);
	Bitfield(lit,1);
};
#endif /* MSDOS /**/

/*
 * The level map is reached only through the names below, so that it can be
 * kept outside RAM. An rmref stands for one position of the map, as a
 * `struct rm *' into levl did: it stays valid when the level changes, and
 * every read through it gets the current value.
 *	rm_at(x,y)			was &levl[x][y]
 *	rm_typ(r), rm_set_typ(r,v)	was r->typ, r->typ = v
 *	lev_typ(x,y), lev_set_typ(x,y,v) was levl[x][y].typ, levl[x][y].typ = v
 * and the same for scrsym, new, seen and lit. A set is a statement, not a
 * value: write two sets for `a->seen = a->new = 1'.
 */
#if defined(RP6502) && !defined(RP6502_HOST)
#define LEVL_XRAM	/* the level map is in XRAM, see rpxram.h and rplev.c */
#endif

#ifdef LEVL_XRAM
/*
 * A cell is two bytes in XRAM: the flags (typ in bits 0-4, then new, seen
 * and lit) and scrsym. An rmref is the XRAM address of the cell. The
 * functions are in rplev.c; their names start with __ because the overlay
 * packer keeps such functions resident, and a call to them must not load
 * an overlay.
 */
#define RM_TYP	0x1f
#define RM_NEW	0x20
#define RM_SEEN	0x40
#define RM_LIT	0x80

typedef unsigned rmref;

extern rmref __rm_at(unsigned char, unsigned char);
extern unsigned char __rm_flags(rmref);
extern void __rm_setf(rmref, unsigned char, unsigned char);
extern char __rm_scrsym(rmref);
extern void __rm_setsym(rmref, char);
extern void lev_clear(void);

#define rm_at(x,y)	__rm_at(x,y)

#define rm_typ(r)	(__rm_flags(r) & RM_TYP)
#define rm_new(r)	((__rm_flags(r) & RM_NEW) != 0)
#define rm_seen(r)	((__rm_flags(r) & RM_SEEN) != 0)
#define rm_lit(r)	((__rm_flags(r) & RM_LIT) != 0)
#define rm_scrsym(r)	__rm_scrsym(r)

#define rm_set_typ(r,v)		__rm_setf(r, RM_TYP, v)
#define rm_set_new(r,v)		__rm_setf(r, RM_NEW, (v) ? RM_NEW : 0)
#define rm_set_seen(r,v)	__rm_setf(r, RM_SEEN, (v) ? RM_SEEN : 0)
#define rm_set_lit(r,v)		__rm_setf(r, RM_LIT, (v) ? RM_LIT : 0)
#define rm_set_scrsym(r,v)	__rm_setsym(r, v)

#define lev_typ(x,y)	rm_typ(rm_at(x,y))
#define lev_new(x,y)	rm_new(rm_at(x,y))
#define lev_seen(x,y)	rm_seen(rm_at(x,y))
#define lev_lit(x,y)	rm_lit(rm_at(x,y))
#define lev_scrsym(x,y)	rm_scrsym(rm_at(x,y))

#define lev_set_typ(x,y,v)	rm_set_typ(rm_at(x,y), v)
#define lev_set_new(x,y,v)	rm_set_new(rm_at(x,y), v)
#define lev_set_seen(x,y,v)	rm_set_seen(rm_at(x,y), v)
#define lev_set_lit(x,y,v)	rm_set_lit(rm_at(x,y), v)
#define lev_set_scrsym(x,y,v)	rm_set_scrsym(rm_at(x,y), v)

#else /* LEVL_XRAM */

extern struct rm levl[COLNO][ROWNO];

typedef struct rm *rmref;

#define rm_at(x,y)	(&levl[x][y])

#define rm_typ(r)	((r)->typ)
#define rm_new(r)	((r)->new)
#define rm_seen(r)	((r)->seen)
#define rm_lit(r)	((r)->lit)
#define rm_scrsym(r)	((r)->scrsym)

#define rm_set_typ(r,v)		((r)->typ = (v))
#define rm_set_new(r,v)		((r)->new = (v))
#define rm_set_seen(r,v)	((r)->seen = (v))
#define rm_set_lit(r,v)		((r)->lit = (v))
#define rm_set_scrsym(r,v)	((r)->scrsym = (v))

#define lev_typ(x,y)	(levl[x][y].typ)
#define lev_new(x,y)	(levl[x][y].new)
#define lev_seen(x,y)	(levl[x][y].seen)
#define lev_lit(x,y)	(levl[x][y].lit)
#define lev_scrsym(x,y)	(levl[x][y].scrsym)

#define lev_set_typ(x,y,v)	(levl[x][y].typ = (v))
#define lev_set_new(x,y,v)	(levl[x][y].new = (v))
#define lev_set_seen(x,y,v)	(levl[x][y].seen = (v))
#define lev_set_lit(x,y,v)	(levl[x][y].lit = (v))
#define lev_set_scrsym(x,y,v)	(levl[x][y].scrsym = (v))

#endif /* LEVL_XRAM */

#ifdef DGK
#define ACTIVE	1
#define SWAPPED	2

struct finfo {
	int	where;
	long	time;
	long	size;
};
extern struct finfo fileinfo[];
#endif
