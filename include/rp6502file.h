/* NetHack 3.6	rp6502file.h */
/* NetHack may be freely redistributed.  See license for details. */

/* Minimal buffered stdio replacement over the RP6502 file API (open, read,
   write, lseek, close).  Used instead of libc stdio to save resident RAM.
   Reached through nhfile.h; not included directly. */

#ifndef RP6502FILE_H
#define RP6502FILE_H

#include <stddef.h>

#define RP6502FILE_RBUF 128

typedef struct rp6502file {
    int fd;
    unsigned rlen, rpos;   /* buffered bytes and read position in rbuf */
    unsigned char rbuf[RP6502FILE_RBUF];
} RP6502FILE;

RP6502FILE *rp6502_fopen(const char *name, const char *mode);
int rp6502_fclose(RP6502FILE *f);
size_t rp6502_fread(void *buf, size_t size, size_t count, RP6502FILE *f);
size_t rp6502_fwrite(const void *buf, size_t size, size_t count, RP6502FILE *f);
char *rp6502_fgets(char *buf, int len, RP6502FILE *f);
int rp6502_fgetc(RP6502FILE *f);
int rp6502_fseek(RP6502FILE *f, long off, int whence);
long rp6502_ftell(RP6502FILE *f);
void rp6502_rewind(RP6502FILE *f);
int rp6502_fprintf(RP6502FILE *f, const char *fmt, ...);
int rp6502_fflush(RP6502FILE *f);

#endif /* RP6502FILE_H */
