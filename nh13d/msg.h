/* NetHack 1.3d for the RP6502: message text read from storage on demand.
 *
 * This is the 1.3d build's copy of include/msg.h (the header of the shelved
 * 3.6.7 tree), kept here so that the 1.3d build needs no include path outside
 * nh13d/. The reader is sys/rp6502/msgfetch.c.
 *
 * sys/rp6502/tools/strtab.py --call-args rewrites a string literal that is
 * passed straight to a function into MSG(id, "text"). MSG returns the text
 * of string number id, read from msg.idx and msg.dat. The returned pointer
 * is good until MSG_SLOTS (8) more strings have been fetched, so it must be
 * used at once and never stored. Literals that the source stores (an
 * assignment, a return value, a table, an argument of one of the functions
 * listed with --keep-callee) are left in RAM by the rewriter.
 *
 * With MSG_CHECK (host tests) the fetched text is compared with the literal
 * in the source, so any mismatch aborts the game.
 */
#ifndef RP6502_MSG_H
#define RP6502_MSG_H

const char *msg_get(unsigned id);
char *msg_copy(char *buf, unsigned size, unsigned id);
unsigned msg_count(void);

typedef unsigned short msgid_t;
#define MSGID(n) ((msgid_t) (n))
#define MSGNULL ((msgid_t) 0xFFFF)
#define MSGTXT(x) msg_get((unsigned) (x))

#ifdef MSG_CHECK
const char *msg_check(unsigned id, const char *lit);
#define MSG(id, lit) msg_check((id), (lit))
#else
#define MSG(id, lit) msg_get(id)
#endif

#endif /* RP6502_MSG_H */
