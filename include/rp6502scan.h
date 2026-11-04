/* NetHack RP6502 port: small field readers in place of scanf()/sscanf().
 * The scanf engine costs about 3.5 KB of RAM-resident code. Each reader
 * takes a cursor, skips what the matching scanf conversion would skip,
 * stores the value, and advances the cursor. Each returns 1 on success and
 * 0 on failure, leaving the cursor unchanged on failure.
 */
#ifndef RP6502_SCAN_H
#define RP6502_SCAN_H

static inline int
rp6502_isspace(int c)
{
    return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\v'
           || c == '\f';
}

static inline void
rp6502_skipws(const char **pp)
{
    while (rp6502_isspace((unsigned char) **pp))
        (*pp)++;
}

static inline void
rp6502_skipblank(const char **pp)
{
    while (**pp == ' ' || **pp == '\t')
        (*pp)++;
}

/* %ld */
static inline int
rp6502_getlong(const char **pp, long *out)
{
    const char *p = *pp;
    int neg = 0, any = 0;
    long v = 0;

    rp6502_skipws(&p);
    if (*p == '+' || *p == '-') {
        neg = (*p == '-');
        p++;
    }
    while (*p >= '0' && *p <= '9') {
        v = v * 10 + (*p - '0');
        p++;
        any = 1;
    }
    if (!any)
        return 0;
    *out = neg ? -v : v;
    *pp = p;
    return 1;
}

/* %d */
static inline int
rp6502_getint(const char **pp, int *out)
{
    long v;

    if (!rp6502_getlong(pp, &v))
        return 0;
    *out = (int) v;
    return 1;
}

/* %lx */
static inline int
rp6502_gethex(const char **pp, unsigned long *out)
{
    const char *p = *pp;
    int any = 0;
    unsigned long v = 0;

    rp6502_skipws(&p);
    for (;; p++) {
        int d;

        if (*p >= '0' && *p <= '9')
            d = *p - '0';
        else if (*p >= 'a' && *p <= 'f')
            d = *p - 'a' + 10;
        else if (*p >= 'A' && *p <= 'F')
            d = *p - 'A' + 10;
        else
            break;
        v = v * 16 + (unsigned long) d;
        any = 1;
    }
    if (!any)
        return 0;
    *out = v;
    *pp = p;
    return 1;
}

/* %s: at least one non-space character, at most n-1 copied */
static inline int
rp6502_getword(const char **pp, char *buf, int n)
{
    const char *p = *pp;
    int len = 0;

    rp6502_skipws(&p);
    while (*p != '\0' && !rp6502_isspace((unsigned char) *p) && len < n - 1)
        buf[len++] = *p++;
    if (len == 0)
        return 0;
    buf[len] = '\0';
    *pp = p;
    return 1;
}

/* %[^stop]: at least one character, no leading whitespace skip, at most
 * n-1 copied. Stops at stop, at the end of the string, or at the width
 * limit, as scanf does. */
static inline int
rp6502_getuntil(const char **pp, char stop, char *buf, int n)
{
    const char *p = *pp;
    int len = 0;

    while (*p != '\0' && *p != stop && len < n - 1)
        buf[len++] = *p++;
    if (len == 0)
        return 0;
    buf[len] = '\0';
    *pp = p;
    return 1;
}

/* %c: one character, no whitespace skip */
static inline int
rp6502_getchar(const char **pp, char *out)
{
    if (**pp == '\0')
        return 0;
    *out = *(*pp)++;
    return 1;
}

/* A literal character from the format string, no whitespace skip */
static inline int
rp6502_lit(const char **pp, char c)
{
    if (**pp != c)
        return 0;
    (*pp)++;
    return 1;
}

#endif /* RP6502_SCAN_H */
