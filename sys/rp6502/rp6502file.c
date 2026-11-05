/* NetHack 3.6	rp6502file.c */
/* NetHack may be freely redistributed.  See license for details. */

/* Buffered reads and unbuffered writes over the RP6502 file API.  The API
   moves at most 0x200 bytes per read or write, so larger transfers are
   split.  Reads go through a small buffer, which keeps byte-at-a-time
   readers from making one API call per byte.  Writes go straight to the
   file, so flushing is a no-op. */

#include "config.h"
#include "rp6502file.h"
#include <fcntl.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define RP6502FILE_IOMAX 512
#define RP6502FILE_FMTMAX 256

static int
rp6502_flags(const char *mode)
{
    int plus = strchr(mode, '+') != 0;

    switch (mode[0]) {
    case 'r':
        return plus ? O_RDWR : O_RDONLY;
    case 'w':
        return (plus ? O_RDWR : O_WRONLY) | O_CREAT | O_TRUNC;
    case 'a':
        return (plus ? O_RDWR : O_WRONLY) | O_CREAT | O_APPEND;
    default:
        return -1;
    }
}

/* give back buffered read-ahead so the file position is the logical one */
static void
rp6502_unread(RP6502FILE *f)
{
    if (f->rlen != f->rpos)
        lseek(f->fd, -(off_t) (f->rlen - f->rpos), SEEK_CUR);
    f->rlen = f->rpos = 0;
}

/* refill the read buffer if it is empty; false at end of file or error */
static int
rp6502_fill(RP6502FILE *f)
{
    int n;

    if (f->rpos < f->rlen)
        return 1;
    n = read(f->fd, f->rbuf, RP6502FILE_RBUF);
    f->rlen = f->rpos = 0;
    if (n <= 0)
        return 0;
    f->rlen = (unsigned) n;
    return 1;
}

RP6502FILE *
rp6502_fopen(const char *name, const char *mode)
{
    int flags = rp6502_flags(mode);
    int fd;
    RP6502FILE *f;

    if (flags < 0)
        return 0;
#ifdef RP6502_HOST
    /* glibc requires a mode when O_CREAT is set; the RP6502 API has none */
    fd = open(name, flags, 0644);
#else
    fd = open(name, flags);
#endif
    if (fd < 0)
        return 0;
    f = malloc(sizeof *f);
    if (!f) {
        close(fd);
        return 0;
    }
    f->fd = fd;
    f->rlen = f->rpos = 0;
    return f;
}

int
rp6502_fclose(RP6502FILE *f)
{
    int r = close(f->fd);

    free(f);
    return r;
}

size_t
rp6502_fread(void *buf, size_t size, size_t count, RP6502FILE *f)
{
    unsigned char *p = buf;
    size_t total, done = 0;

    if (size == 0 || count == 0)
        return 0;
    total = size * count;
    while (done < total) {
        size_t want = total - done;
        unsigned avail = f->rlen - f->rpos;

        if (avail) {
            unsigned n = want < avail ? (unsigned) want : avail;

            memcpy(p + done, f->rbuf + f->rpos, n);
            f->rpos += n;
            done += n;
        } else if (want >= RP6502FILE_RBUF) {
            unsigned chunk = want < RP6502FILE_IOMAX
                                 ? (unsigned) want : RP6502FILE_IOMAX;
            int n = read(f->fd, p + done, chunk);

            if (n <= 0)
                break;
            done += (size_t) n;
        } else {
            if (!rp6502_fill(f))
                break;
        }
    }
    return done / size;
}

size_t
rp6502_fwrite(const void *buf, size_t size, size_t count, RP6502FILE *f)
{
    const unsigned char *p = buf;
    size_t total, done = 0;

    if (size == 0 || count == 0)
        return 0;
    total = size * count;
    rp6502_unread(f);
    while (done < total) {
        size_t want = total - done;
        unsigned chunk = want < RP6502FILE_IOMAX
                             ? (unsigned) want : RP6502FILE_IOMAX;
        int n = write(f->fd, p + done, chunk);

        if (n <= 0)
            break;
        done += (size_t) n;
    }
    return done / size;
}

char *
rp6502_fgets(char *buf, int len, RP6502FILE *f)
{
    int c, i = 0;

    if (len <= 0)
        return 0;
    while (i < len - 1) {
        c = rp6502_fgetc(f);
        if (c == EOF)
            break;
        buf[i++] = (char) c;
        if (c == '\n')
            break;
    }
    if (i == 0)
        return 0;
    buf[i] = '\0';
    return buf;
}

int
rp6502_fgetc(RP6502FILE *f)
{
    if (!rp6502_fill(f))
        return EOF;
    return f->rbuf[f->rpos++];
}

int
rp6502_fseek(RP6502FILE *f, long off, int whence)
{
    rp6502_unread(f);
    return lseek(f->fd, (off_t) off, whence) < 0 ? -1 : 0;
}

long
rp6502_ftell(RP6502FILE *f)
{
    off_t pos = lseek(f->fd, 0, SEEK_CUR);

    if (pos < 0)
        return -1L;
    return (long) pos - (long) (f->rlen - f->rpos);
}

void
rp6502_rewind(RP6502FILE *f)
{
    rp6502_fseek(f, 0L, SEEK_SET);
}

/* a formatted line longer than the buffer is cut short; the callers'
   records are well under it */
int
rp6502_fprintf(RP6502FILE *f, const char *fmt, ...)
{
    char line[RP6502FILE_FMTMAX];
    va_list ap;
    int n;

    va_start(ap, fmt);
    n = vsnprintf(line, sizeof line, fmt, ap);
    va_end(ap);
    if (n < 0)
        return -1;
    if (n >= (int) sizeof line)
        n = (int) sizeof line - 1;
    if (rp6502_fwrite(line, 1, (size_t) n, f) != (size_t) n)
        return -1;
    return n;
}

int
rp6502_fflush(RP6502FILE *f)
{
    (void) f;
    return 0;
}
